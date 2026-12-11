#!/usr/bin/env python3
"""Buffy bridge.

Reads the live Freebuff thread model, the Freebuff session/quota window and the
agent state, sends them to the ESP32 over USB, serves a live preview on the
local network, and reads the face state from the board's WiFi /status.
No mode buttons, no model fields. It accepts POST /hook so a Freebuff hook can
keep the face awake while a tool runs. The agent writes done itself, because
Freebuff runs no end-of-turn hook today.

The agent writes buffy_state.json in Application Support/Buffy (see AGENTS.md).
The model comes from Freebuff's project database. The time comes from the
Freebuff session endpoint that the PhoneBox Freebuff widget already uses.

Run:  python3 buffy_bridge.py
Test: python3 buffy_bridge.py --print
"""

import argparse
import errno
import fcntl
import glob
import json
import os
import re
import select
import signal
import sqlite3
import struct
import subprocess
import sys
import termios
import threading
import time
import urllib.error
import urllib.request
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qsl, urlsplit

BUFFY_HOME = Path.home() / "Library" / "Application Support" / "Buffy"
STATE_FILE = BUFFY_HOME / "buffy_state.json"
PROJECT_ID_FILE = BUFFY_HOME / "project-id"
FREEBUFF_CONFIG = Path.home() / ".config" / "freebuff-desktop"
TOKEN_FILE = Path.home() / ".config" / "phonebox" / "freebuff-token"
CLI_CREDENTIALS = Path.home() / ".config" / "manicode" / "credentials.json"

API_BASE = os.environ.get("FREEBUFF_API_BASE", "https://www.codebuff.com").rstrip("/")
DEFAULT_PORT = int(os.environ.get("BUFFY_PORT", "8790"))
BAUD = 921600
BOARD_STATUS_URL = "http://buffy.local/status"
BOARD_STATUS_OVERRIDE = os.environ.get("BUFFY_BOARD_URL", "").strip()
BOARD_STATUS_SECONDS = 2.0
BOARD_STATUS_TIMEOUT = 1.0
IOSSIOSPEED = 0x80045402
STATES = {"idle", "thinking", "waiting", "error", "done"}
STATE_ALIASES = {"working": "thinking", "blocked": "waiting", "completed": "done"}


def env_seconds(name, default):
    try:
        return max(0.0, float(os.environ.get(name, "")))
    except ValueError:
        return default


def env_flag(name, default=False):
    text = os.environ.get(name, "").strip().lower()
    if not text:
        return default
    return text not in ("0", "false", "no", "off")


# Seconds of no signal before a thinking turn goes back to the calm face. This
# is a stale-turn guard, not the end of a turn: it never shows the checks.
TURN_QUIET = env_seconds("BUFFY_TURN_QUIET", 45.0)
# Seconds the check eyes stay after an explicit "done".
DONE_HOLD = env_seconds("BUFFY_DONE_HOLD", 10.0)
# Old behaviour, off by default: a quiet turn shows the checks. It is what made
# the checks appear in the middle of a reply, so turn it on only if you want it.
DONE_ON_QUIET = env_flag("BUFFY_DONE_ON_QUIET", False)
# A tool call that never sends its post hook stops holding the face after this.
TOOL_STALE = env_seconds("BUFFY_TOOL_STALE", 900.0)


def log(message):
    print(time.strftime("%H:%M:%S"), message, flush=True)


def normalize_state(value):
    """A valid face state from any spelling, or ''."""
    text = str(value or "").strip().lower()
    text = STATE_ALIASES.get(text, text)
    return text if text in STATES else ""


def write_state_file(state):
    """Replace buffy_state.json in one step, so readers never see half a file."""
    try:
        BUFFY_HOME.mkdir(parents=True, exist_ok=True)
        data = {}
        try:
            loaded = json.loads(STATE_FILE.read_text(encoding="utf-8"))
            if isinstance(loaded, dict):
                data = loaded
        except (OSError, ValueError):
            pass
        data["state"] = state
        data["updated"] = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
        temp = STATE_FILE.with_name(STATE_FILE.name + ".tmp")
        temp.write_text(json.dumps(data) + "\n", encoding="utf-8")
        os.replace(temp, STATE_FILE)
        return True
    except OSError as error:
        log("state file: %s" % error)
        return False


def parse_iso(value):
    if not value:
        return None
    try:
        moment = datetime.fromisoformat(str(value).replace("Z", "+00:00"))
    except ValueError:
        return None
    if moment.tzinfo is None:
        moment = moment.replace(tzinfo=timezone.utc)
    return moment


def short_model(full):
    if not full:
        return "unknown"
    tail = str(full).rsplit("/", 1)[-1]
    clean = re.sub(r"[^A-Za-z0-9 ._+-]", "", tail).strip()
    return clean[:18] or "unknown"


def project_db():
    try:
        project_id = PROJECT_ID_FILE.read_text(encoding="utf-8").strip()
    except OSError:
        project_id = ""
    if project_id:
        matches = sorted(FREEBUFF_CONFIG.glob("projects/*-" + project_id + "/desktop-v2.db"))
        if matches:
            return matches[0]
    matches = sorted(
        FREEBUFF_CONFIG.glob("projects/*/desktop-v2.db"),
        key=lambda path: path.stat().st_mtime,
        reverse=True,
    )
    return matches[0] if matches else None


def read_thread():
    db = project_db()
    if db is None:
        return {}
    try:
        con = sqlite3.connect("file:%s?mode=ro" % db, uri=True, timeout=2)
        con.row_factory = sqlite3.Row
        try:
            row = con.execute(
                "select model, turn_state, last_turn_outcome, attention_reason, "
                "last_turn_finished_at, updated_at from threads "
                "order by updated_at desc limit 1"
            ).fetchone()
        finally:
            con.close()
        return dict(row) if row else {}
    except sqlite3.Error as error:
        return {"error": str(error)[:120]}


def freebuff_token():
    token = os.environ.get("FREEBUFF_TOKEN", "").strip()
    if token:
        return token
    try:
        token = TOKEN_FILE.read_text(encoding="utf-8").strip()
        if token:
            return token
    except OSError:
        pass
    try:
        profile = json.loads(CLI_CREDENTIALS.read_text(encoding="utf-8")).get("default") or {}
        token = str(profile.get("authToken") or "").strip()
        if token:
            return token
    except (OSError, ValueError):
        pass
    return ""


class Usage:
    """Freebuff session + quota, refreshed once a minute in the background."""

    def __init__(self):
        self._lock = threading.Lock()
        self._halt = threading.Event()
        self.data = {
            "ok": False, "plan": "", "today": "", "left": 0,
            "kind": "none", "model": "", "status": "", "error": "",
        }

    def start(self):
        threading.Thread(target=self._loop, name="freebuff-usage", daemon=True).start()

    def stop(self):
        self._halt.set()

    def _loop(self):
        while not self._halt.is_set():
            self.refresh()
            if self._halt.wait(60.0):
                return

    def refresh(self):
        token = freebuff_token()
        if not token:
            with self._lock:
                self.data = dict(self.data, ok=False, error="no Freebuff token")
            return
        request = urllib.request.Request(API_BASE + "/api/v1/freebuff/session", method="GET")
        request.add_header("Authorization", "Bearer " + token)
        request.add_header("Accept", "application/json")
        try:
            with urllib.request.urlopen(request, timeout=10) as response:
                payload = json.loads(response.read().decode("utf-8", "replace"))
            parsed = self._parse(payload)
        except (urllib.error.URLError, TimeoutError, OSError, ValueError) as error:
            with self._lock:
                self.data = dict(self.data, ok=False, error=str(error)[:120])
            return
        with self._lock:
            self.data = parsed

    def snapshot(self):
        with self._lock:
            return dict(self.data)

    @staticmethod
    def _parse(data):
        subscription = data.get("subscription") or {}
        usage = subscription.get("usage") or {}
        now = datetime.now(timezone.utc)
        status = str(data.get("status") or "")
        active = status == "active"
        left = 0
        kind = "resets"
        if active:
            remaining = data.get("remainingMs")
            expires = parse_iso(data.get("expiresAt"))
            if isinstance(remaining, (int, float)) and remaining > 0:
                left = int(remaining // 1000)
            elif expires:
                left = max(0, int((expires - now).total_seconds()))
            kind = "session"
        else:
            reset = parse_iso(usage.get("dayResetAt"))
            if reset:
                left = max(0, int((reset - now).total_seconds()))
        used = usage.get("dayUsed", 0)
        limit = usage.get("dayLimit", 0)
        today = "%s / %s" % (("%g" % used) if isinstance(used, (int, float)) else "0",
                             ("%g" % limit) if isinstance(limit, (int, float)) else "0")
        model = str(data.get("model") or "") if active else ""
        return {
            "ok": True,
            "plan": str(subscription.get("tierId") or "free"),
            "today": today,
            "left": left,
            "kind": kind,
            "model": model,
            "status": status,
            "error": "",
        }


class Agent:
    """The state file, the Freebuff thread's turn state and the hook state."""

    def __init__(self):
        self._lock = threading.RLock()
        self._state = "idle"
        self._done_since = None
        self._last_event = time.monotonic()
        self._file_stamp = None
        self._pending = {}          # tool name -> monotonic start time
        self._read()

    @staticmethod
    def _file_stamp_now():
        try:
            info = STATE_FILE.stat()
            return (info.st_mtime_ns, info.st_size, info.st_ino)
        except OSError:
            return None

    def _read(self):
        """Read buffy_state.json when it has changed.

        The file's own write time is the signal, not a field inside it. A tiny
        printf rewrite may not change the bytes at all, but it still means the
        agent is alive. A half-written file is ignored, so the face never
        blinks to idle in the middle of a write.
        """
        with self._lock:
            stamp = self._file_stamp_now()
            if stamp is None:
                self._state = "idle"
                self._file_stamp = None
                self._pending.clear()
                return
            if stamp == self._file_stamp:
                return
            self._file_stamp = stamp
            try:
                data = json.loads(STATE_FILE.read_text(encoding="utf-8"))
            except (OSError, ValueError):
                # Keep the last face. The next write will be whole.
                return
            if not isinstance(data, dict):
                return
            state = normalize_state(data.get("state"))
            if not state:
                return
            now = time.monotonic()
            self._last_event = now
            self._done_since = None
            if state == "thinking":
                pass  # the turn is live; a running tool keeps it awake
            elif state == "done":
                self._done_since = now
                self._pending.clear()
            else:
                self._pending.clear()
            self._state = state

    def set_state(self, state):
        """Save a state from a hook or the agent. Returns it, or ''."""
        state = normalize_state(state)
        if not state:
            return ""
        with self._lock:
            if not write_state_file(state):
                return ""
            self._state = state
            self._done_since = time.monotonic() if state == "done" else None
            self._last_event = time.monotonic()
            if state != "thinking":
                self._pending.clear()
            # Do not record the post-write stamp: the agent may have written
            # between our write and this stat. A None stamp makes the next
            # read parse the file again and keep that newer state.
            self._file_stamp = None
        return state

    def begin_tool(self, tool):
        """Remember that a tool is running, so the face stays awake."""
        with self._lock:
            key = str(tool or "").strip().lower() or "tool"
            self._pending[key] = time.monotonic()

    def end_tool(self, tool):
        with self._lock:
            key = str(tool or "").strip().lower() or "tool"
            if key in self._pending:
                del self._pending[key]
            elif self._pending:
                # A post with no matching pre: end the oldest run.
                oldest = min(self._pending, key=lambda name: self._pending[name])
                del self._pending[oldest]

    def _tool_running(self):
        """True while a tool has started and its post hook has not arrived."""
        now = time.monotonic()
        for key in list(self._pending):
            if now - self._pending[key] > TOOL_STALE:
                del self._pending[key]
        return bool(self._pending)

    def fresh_state(self):
        """A waiting, error or done state the agent wrote just now, or ''.

        A tool that writes buffy_state.json ends after the write, so its post
        hook arrives with the new state already on disk. That post must not
        wipe the state the agent just asked for. A newer pre hook still wins.
        """
        with self._lock:
            self._read()
            if self._state not in ("waiting", "error", "done"):
                return ""
            try:
                age = time.time() - STATE_FILE.stat().st_mtime
            except OSError:
                return ""
            return self._state if age < 5.0 else ""

    def settle(self, turn_state=""):
        """Return thinking to idle when a turn goes quiet.

        The bridge never invents 'done'. Only the agent's own state write, an
        explicit hook state, or a Stop hook starts the check eyes. A guess
        after N quiet seconds is how the checks used to appear in the middle
        of a reply. A quiet turn goes back to the calm face instead.
        """
        with self._lock:
            self._read()
            stamp = self._file_stamp
            remote = str(turn_state or "").strip().lower()
            if self._state != "thinking":
                return ""
            if remote in ("running", "working", "thinking", "streaming",
                          "generating", "busy"):
                self._last_event = time.monotonic()
                return ""
            if self._tool_running():
                return ""
            if time.monotonic() - self._last_event < TURN_QUIET:
                return ""
            # The agent may have written waiting or done since the read.
            # Never overwrite a newer write with this stale-turn guess.
            if self._file_stamp_now() != stamp:
                return ""
            state = "done" if DONE_ON_QUIET else "idle"
            if not write_state_file(state):
                return ""
            self._state = state
            self._done_since = time.monotonic() if state == "done" else None
            self._file_stamp = None
            return state

    def state(self, turn_state=""):
        with self._lock:
            self._read()
            remote = str(turn_state or "").strip().lower()
            # The file is the agent's own word, so it is stronger than the
            # database hint. A stale "running" row must not wipe the waiting
            # face while a question is open, or the done checks at the end.
            if self._state in ("waiting", "error"):
                return self._state
            if self._state == "done":
                if self._done_since is None:
                    self._done_since = time.monotonic()
                if time.monotonic() - self._done_since < DONE_HOLD:
                    return "done"
                # The checks are over. Make the file say what the face shows,
                # so a bridge restart does not bring the checks back. Only do
                # this when the file is still the one that held the done state.
                if (self._file_stamp_now() == self._file_stamp
                        and write_state_file("idle")):
                    self._state = "idle"
                    self._done_since = None
                    self._file_stamp = None
                return "idle"
            # Freebuff's turn state is a hint; on this Mac it is usually idle.
            # It can wake the face or show waiting, but it must not replace a
            # state the agent wrote.
            if remote in ("waiting", "awaiting_input", "awaiting-input",
                          "needs_input", "input", "blocked"):
                return "waiting"
            if remote in ("error", "failed"):
                return "error"
            if remote in ("running", "working", "thinking", "streaming",
                          "generating", "busy"):
                self._last_event = time.monotonic()
                return "thinking"
            if self._state == "thinking":
                if self._tool_running():
                    return "thinking"
                if time.monotonic() - self._last_event >= TURN_QUIET:
                    return "idle"
                return "thinking"
            return "idle"


class Frames:
    def __init__(self):
        self._lock = threading.Lock()
        self.data = bytes(128 * 64 // 8)
        self.count = 0
        self.last = 0.0

    def put(self, frame):
        with self._lock:
            self.data = frame
            self.count += 1
            self.last = time.monotonic()

    def get(self):
        with self._lock:
            return self.data


class Board(threading.Thread):
    """USB serial link to the ESP32. Reconnects by itself."""

    def __init__(self, agent, frames):
        super().__init__(name="buffy-usb", daemon=True)
        self.agent = agent
        self.frames = frames
        self._thread = read_thread()
        self._fd = None
        self._port = None
        self._rx = bytearray()
        self._out = bytearray()
        self._out_lock = threading.Lock()
        self._ignore_until = 0.0
        self._next_auto = 0.0
        self._next_stream = 0.0
        self._next_db = 0.0
        self._last_open_log = 0.0
        self._last_open_error = ""
        self._waiting = False
        self._tail = b""
        self._tail_logged = set()
        self.net_ip = ""
        self._net_tail = b""
        self._halt = threading.Event()
        self.connected = False
        self.error = ""

    def stop(self):
        self._halt.set()

    @property
    def port(self):
        return self._port

    def status_url(self):
        if BOARD_STATUS_OVERRIDE:
            return BOARD_STATUS_OVERRIDE
        if self.net_ip:
            return "http://%s/status" % self.net_ip
        return BOARD_STATUS_URL

    @property
    def thread_row(self):
        return self._thread

    def run(self):
        while not self._halt.is_set():
            if self._fd is None:
                self._open()
                if self._fd is None:
                    self._halt.wait(2.0)
                    continue
            try:
                self._read()
                self._pump()
                self._tick()
            except Exception as error:  # keep the bridge alive on USB faults
                log("usb: %s" % error)
                self._close()
                self._halt.wait(1.0)
            self._halt.wait(0.02)
        self._close()

    def _ports(self):
        explicit = os.environ.get("BUFFY_SERIAL_PORT", "").strip()
        if explicit:
            return [explicit]
        patterns = [
            "/dev/cu.SLAB*", "/dev/cu.usbserial*",
            "/dev/cu.wchusbserial*", "/dev/cu.CH340*",
        ]
        found = []
        for pattern in patterns:
            found.extend(glob.glob(pattern))
        return sorted(set(found))

    def _open(self):
        for port in self._ports():
            if not os.path.exists(port):
                continue
            fd = None
            try:
                fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
                self._configure(fd)
            except (OSError, termios.error) as error:
                if fd is not None:
                    try:
                        os.close(fd)
                    except OSError:
                        pass
                now = time.monotonic()
                message = str(error)
                # One line per new problem, not one every retry.
                if message != self._last_open_error or now - self._last_open_log > 600:
                    log("usb %s: %s" % (port, message))
                    self._last_open_error = message
                    self._last_open_log = now
                continue
            self._fd = fd
            self._port = port
            self.connected = True
            self._waiting = False
            self._last_open_error = ""
            self.error = ""
            self._rx.clear()
            with self._out_lock:
                self._out.clear()
            self._tail = b""
            self._tail_logged.clear()
            self._ignore_until = time.monotonic() + 2.5
            self._next_auto = time.monotonic() + 1.0
            self._next_stream = time.monotonic() + 3.0
            self._next_db = 0.0
            log("board: %s" % port)
            return
        now = time.monotonic()
        if not self._waiting:
            # No cable is normal: the WiFi face and the dashboard still work.
            log("board: serial link down; WiFi face and dashboard keep working")
            self._waiting = True
            self._last_open_log = now
        elif now - self._last_open_log > 600:
            log("board: still no USB serial")
            self._last_open_log = now

    def _configure(self, fd):
        attrs = termios.tcgetattr(fd)
        attrs[0] = 0
        attrs[1] = 0
        attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        attrs[3] = 0
        speed = getattr(termios, "B115200", termios.B38400)
        attrs[4] = speed
        attrs[5] = speed
        attrs[6][termios.VMIN] = 0
        attrs[6][termios.VTIME] = 0
        termios.tcsetattr(fd, termios.TCSANOW, attrs)
        fcntl.ioctl(fd, IOSSIOSPEED, struct.pack("I", BAUD))
        termios.tcflush(fd, termios.TCIOFLUSH)

    def _close(self):
        if self._fd is not None:
            try:
                os.close(self._fd)
            except OSError:
                pass
        self._fd = None
        self._port = None
        self.connected = False
        with self._out_lock:
            self._out.clear()
        self._rx.clear()

    def _read(self):
        ready, _, _ = select.select([self._fd], [], [], 0.02)
        if not ready:
            return
        chunk = os.read(self._fd, 4096)
        if not chunk:
            raise OSError("serial closed")
        self._tail = (self._tail + chunk)[-512:]
        # The board prints NET|<ip> on connect and every 10 s. The USB link is
        # the fastest way to find its WiFi address, without mDNS or a fixed IP.
        self._net_tail = (self._net_tail + chunk)[-128:]
        net = re.search(rb"NET\|(\d{1,3}(?:\.\d{1,3}){3})", self._net_tail)
        if net:
            ip = net.group(1).decode("ascii", "replace")
            if ip != self.net_ip:
                self.net_ip = ip
                log("board: network %s" % ip)
        for phrase in (b"auto link lost",):
            if phrase in self._tail and phrase not in self._tail_logged:
                self._tail_logged.add(phrase)
                log("board: " + phrase.decode("ascii", "replace"))
        if time.monotonic() < self._ignore_until:
            return
        if self._ignore_until:
            self._ignore_until = 0.0
            self._rx.clear()
        self._rx.extend(chunk)
        while True:
            start = self._rx.find(b"\xa5\x5a")
            if start < 0:
                if len(self._rx) > 4096:
                    del self._rx[:-1]
                return
            if len(self._rx) - start < 128 * 64 // 8 + 2:
                if start:
                    del self._rx[:start]
                return
            frame = bytes(self._rx[start + 2:start + 2 + 128 * 64 // 8])
            del self._rx[:start + 2 + 128 * 64 // 8]
            self.frames.put(frame)

    def _queue(self, text):
        with self._out_lock:
            if len(self._out) < 4096:
                self._out.extend(text.encode("ascii", "replace"))

    def push_state(self, state):
        """Send a state on the serial link now. False when no link is open."""
        if self._fd is None:
            return False
        self._queue("AUTO|%s\n" % state)
        return True

    def _pump(self):
        with self._out_lock:
            if not self._out:
                return
            pending = bytes(self._out)
        try:
            written = os.write(self._fd, pending)
        except BlockingIOError:
            return
        if written:
            with self._out_lock:
                del self._out[:written]

    def _tick(self):
        now = time.monotonic()
        if now >= self._next_db:
            self._thread = read_thread()
            self._next_db = now + 5.0
        if now < self._next_auto:
            return
        self._next_auto = now + 1.0
        state = self.agent.state((self._thread or {}).get("turn_state") or "")
        self._queue("AUTO|%s\n" % state)
        if now >= self._next_stream:
            self._queue("STREAM|1\n")
            # Repeat often so a board reboot recovers the preview in seconds.
            self._next_stream = now + 5.0


class Settle(threading.Thread):
    """Returns a quiet turn to idle, with or without a USB link."""

    def __init__(self, agent, board):
        super().__init__(name="buffy-settle", daemon=True)
        self.agent = agent
        self.board = board
        self._halt = threading.Event()

    def stop(self):
        self._halt.set()

    def run(self):
        while not self._halt.wait(0.5):
            thread = self.board.thread_row
            turn_state = (thread or {}).get("turn_state") or ""
            state = self.agent.settle(turn_state)
            if state:
                self.board.push_state(state)
                log("face: %s after %gs without a signal" % (state, TURN_QUIET))


class BoardFace(threading.Thread):
    """Reads the face state from the board's WiFi /status endpoint."""

    def __init__(self, board=None):
        super().__init__(name="buffy-face", daemon=True)
        self.board = board
        self._lock = threading.Lock()
        self._state = ""
        self._seen = 0.0
        self._last_error = 0.0
        self._halt = threading.Event()

    def stop(self):
        self._halt.set()

    def run(self):
        while not self._halt.is_set():
            self._check()
            if self._halt.wait(BOARD_STATUS_SECONDS):
                return

    def _check(self):
        url = self.board.status_url() if self.board is not None else BOARD_STATUS_URL
        if not url:
            return
        try:
            with urllib.request.urlopen(
                    url, timeout=BOARD_STATUS_TIMEOUT) as response:
                data = json.loads(response.read(512).decode("utf-8", "replace"))
            state = str(data.get("state") or "").lower()
        except (urllib.error.URLError, TimeoutError, OSError, ValueError) as error:
            now = time.monotonic()
            if now - self._last_error > 60:
                log("board face check failed: %s" % error)
                self._last_error = now
            return
        with self._lock:
            self._state = state
            self._seen = time.monotonic()

    def state(self):
        with self._lock:
            if self._state and time.monotonic() - self._seen < 6.0:
                return self._state
        return ""


def state_label(state):
    return {
        "thinking": "THINKING", "waiting": "NEEDS INPUT", "error": "ERROR",
        "done": "DONE", "idle": "IDLE",
    }.get(state, state.upper())


def hook_state(payload):
    """The face state for a hook payload, or an empty string."""
    raw = payload.get("state")
    if not str(raw or "").strip():
        raw = (payload.get("event") or payload.get("hook_event_name")
               or payload.get("type") or payload.get("name") or "")
    text = str(raw or "").strip().lower()
    state = normalize_state(text)
    if state:
        return state
    key = re.sub(r"[^a-z]", "", text)
    if key.startswith("pre") or key.startswith("post"):
        # A tool started or ended. Never "done": Freebuff has no end-of-turn
        # hook that runs today, and a tool ending says nothing about the reply.
        return "thinking"
    if key.startswith(("stop", "turnend", "turnfinished", "sessionend")):
        # Ready for the day Freebuff runs its Stop hook.
        return "done"
    if key.startswith(("userprompt", "sessionstart")):
        return "thinking"
    if key.startswith(("notification", "permission")):
        return "waiting"
    return ""


def tool_is_question(tool):
    """True for the tool that puts a question in front of the user."""
    key = re.sub(r"[^a-z]", "", str(tool or "").lower())
    if not key:
        return False
    return (key.startswith("ask") or "question" in key
            or key in ("requestuserinput", "elicit"))


def status_payload(agent, usage, thread, board, port, board_state=""):
    # Report the face the bridge is sending, not the last state the board
    # reported. The board poll is a slow check, so using it here made the
    # dashboard show the old state for several seconds after a question.
    state = agent.state((thread or {}).get("turn_state") or "")
    data = usage.snapshot()
    full = str(data.get("model") or (thread or {}).get("model") or "").strip()
    kind = data.get("kind") if data.get("ok") else "none"
    if kind not in ("session", "resets"):
        kind = "none"
    return {
        "state": state,
        "stateLabel": state_label(state),
        "model": short_model(full),
        "modelFull": full,
        "left": int(data.get("left") or 0),
        "leftKind": kind,
        "plan": data.get("plan") or "",
        "today": data.get("today") or "",
        "status": data.get("status") or "",
        "board": bool(board),
        "boardState": board_state or "",
        "port": port or "",
        "error": data.get("error") or "",
        "updated": int(time.time()),
    }


def lan_ip():
    try:
        out = subprocess.run(
            ["route", "-n", "get", "default"], capture_output=True, text=True, timeout=2
        ).stdout
        match = re.search(r"interface:\s*(\S+)", out)
        if not match:
            return "127.0.0.1"
        out = subprocess.run(
            ["ipconfig", "getifaddr", match.group(1)], capture_output=True, text=True, timeout=2
        ).stdout.strip()
        if re.match(r"^\d+\.\d+\.\d+\.\d+$", out):
            return out
    except (OSError, subprocess.SubprocessError):
        pass
    return "127.0.0.1"


class Server(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True


def bridge_on_port(port):
    """True when a Buffy bridge already answers on this local port."""
    request = urllib.request.Request("http://127.0.0.1:%d/health" % port, method="GET")
    try:
        with urllib.request.urlopen(request, timeout=1.0) as response:
            return response.headers.get("Server", "").startswith(Handler.server_version)
    except (urllib.error.URLError, TimeoutError, OSError):
        return False


def open_server(host, port, tries=5, delay=0.5):
    """Bind a server, with a short retry while an old process closes its port."""
    error = ""
    for _ in range(tries):
        try:
            return Server((host, port), Handler), ""
        except OSError as failure:
            error = str(failure)
            if failure.errno != errno.EADDRINUSE:
                break
            time.sleep(delay)
    return None, error


class Handler(BaseHTTPRequestHandler):
    app = None
    server_version = "BuffyBridge/1.0"

    def log_message(self, fmt, *args):
        return

    def _send(self, code, body, content_type):
        try:
            self.send_response(code)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            pass

    def do_GET(self):
        path = urlsplit(self.path).path
        if path == "/":
            self._send(200, PAGE.encode("utf-8"), "text/html; charset=utf-8")
        elif path == "/status":
            self._send(200, json.dumps(self.app.status()).encode("utf-8"),
                       "application/json")
        elif path == "/frame":
            self._send(200, self.app.frames.get(), "application/octet-stream")
        elif path == "/health":
            self._send(200, b"ok", "text/plain")
        else:
            self._send(404, b"not found", "text/plain")

    def do_POST(self):
        parts = urlsplit(self.path)
        if parts.path != "/hook":
            self._send(404, b"not found", "text/plain")
            return
        try:
            length = int(self.headers.get("Content-Length") or 0)
        except ValueError:
            length = 0
        if length < 0:
            length = 0
        if length > 65536:
            self._send(413, b"body too large", "text/plain")
            return
        kind = (self.headers.get("Content-Type") or "").split(";")[0].strip().lower()
        if kind and kind != "application/json":
            # A browser form or plain-text post cannot use a JSON type, so this
            # also stops a web page from changing the face.
            self._send(415, b"send application/json", "text/plain")
            return
        raw = self.rfile.read(length) if length > 0 else b""
        result = self.app.hook(raw, parts.query)
        code = 200 if result.get("ok") else 400
        self._send(code, json.dumps(result).encode("utf-8"), "application/json")


class App:
    def __init__(self):
        self.agent = Agent()
        self.usage = Usage()
        self.frames = Frames()
        self.board = Board(self.agent, self.frames)
        self.settle = Settle(self.agent, self.board)
        self.face = BoardFace(self.board)

    def start(self):
        self.usage.start()
        self.board.start()
        self.settle.start()
        self.face.start()

    def stop(self):
        self.face.stop()
        self.settle.stop()
        self.board.stop()
        self.usage.stop()

    def status(self):
        return status_payload(self.agent, self.usage, self.board.thread_row,
                              self.board.connected, self.board.port,
                              self.face.state())

    def hook(self, raw, query=""):
        """Set the face state from a Freebuff hook body."""
        payload = {}
        text = raw.decode("utf-8", "replace").strip()
        if text:
            try:
                payload = json.loads(text)
            except ValueError:
                payload = {"state": text}
            if not isinstance(payload, dict):
                payload = {"state": str(payload)}
        if not payload and query:
            payload = dict(parse_qsl(query))
        state = hook_state(payload)
        if not state:
            seen = str(payload.get("state") or payload.get("event")
                       or payload.get("hook_event_name") or "")[:60]
            log("hook: ignored %r" % seen)
            return {"ok": False, "error": "no pre_tool, post_tool or valid state",
                    "states": sorted(STATES)}
        event = str(payload.get("hook_event_name") or payload.get("event")
                    or payload.get("type") or "")[:40]
        tool = str(payload.get("tool_name") or payload.get("tool")
                   or payload.get("toolName") or "")[:60]
        key = re.sub(r"[^a-z]", "", event.lower())
        pre = key.startswith("pre")
        post = key.startswith("post")
        explicit = normalize_state(payload.get("state"))
        if pre:
            self.agent.begin_tool(tool)
        elif post:
            self.agent.end_tool(tool)
        # A question tool means the user must answer. Before it runs, show the
        # asking face; after it returns, the answer is in and work goes on.
        if explicit:
            shown = explicit
        elif tool_is_question(tool) and pre:
            shown = "waiting"
        elif tool_is_question(tool) and post:
            shown = "thinking"
        else:
            shown = state
        # The tool that just ended may be the one that wrote done, waiting or
        # error. Keep that fresh state; do not reset its hold with a write.
        kept = (self.agent.fresh_state()
                if post and not explicit and not tool_is_question(tool) else "")
        if kept:
            usb = self.board.push_state(kept)
            log("hook: kept %s event=%r tool=%r" % (kept, event, tool))
            return {"ok": True, "state": kept, "usb": usb, "event": event,
                    "tool": tool, "kept": True}
        if not self.agent.set_state(shown):
            log("hook: state file is not writable")
            return {"ok": False, "error": "state file is not writable", "state": shown}
        usb = self.board.push_state(shown)
        log("hook: %s%s event=%r tool=%r"
            % (shown, " (usb)" if usb else "", event, tool))
        return {"ok": True, "state": shown, "usb": usb, "event": event,
                "tool": tool}


PAGE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Buffy · live agent</title>
<style>
:root{--ink:#f2eee2;--dim:#8c877d;--bg:#08080a;--line:#28292e;--accent:#e8ddbd}
*{box-sizing:border-box}
body{margin:0;min-height:100vh;background:radial-gradient(circle at 50% -10%,#1b1c21,#070708 62%);color:var(--ink);font:16px/1.5 -apple-system,BlinkMacSystemFont,"Segoe UI",Helvetica,Arial,sans-serif;display:flex;align-items:center;justify-content:center;padding:30px 18px}
main{width:min(760px,100%)}
header{display:flex;align-items:center;justify-content:space-between;gap:12px;margin-bottom:18px}
.brand{font-size:14px;font-weight:600;letter-spacing:.24em;text-transform:uppercase}
.brand span{font-size:11px;font-weight:400;letter-spacing:.12em;color:var(--dim);margin-left:8px}
.live{font:11px ui-monospace,SFMono-Regular,Menlo,monospace;color:var(--dim);display:flex;align-items:center;gap:7px;white-space:nowrap}
.live i{width:6px;height:6px;border-radius:50%;background:#7fd7a2;box-shadow:0 0 8px #7fd7a2}
.live.off i{background:#6d6a64;box-shadow:none}
.stage{background:linear-gradient(180deg,#16171b,#0d0e11);border:1px solid var(--line);border-radius:20px;padding:22px;box-shadow:0 24px 70px rgba(0,0,0,.35)}
.bezel{background:#000;border:1px solid #35363c;border-radius:13px;padding:14px;box-shadow:inset 0 0 45px rgba(0,0,0,.95)}
canvas{display:block;width:100%;height:auto;aspect-ratio:2/1;image-rendering:pixelated;background:#000;border-radius:4px;filter:drop-shadow(0 0 14px rgba(242,238,226,.06))}
.meta{display:grid;grid-template-columns:1.05fr 1.45fr 1fr;gap:16px;margin-top:22px}
.label{display:block;font:10px ui-monospace,SFMono-Regular,Menlo,monospace;letter-spacing:.16em;color:var(--dim);text-transform:uppercase;margin-bottom:4px}
.value{display:block;font:15px ui-monospace,SFMono-Regular,Menlo,monospace;color:var(--ink);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.value.state{color:var(--accent);letter-spacing:.08em}
.bottom{display:flex;align-items:center;justify-content:space-between;gap:12px;border-top:1px solid var(--line);margin-top:18px;padding-top:12px;font:11px ui-monospace,Menlo,monospace;color:var(--dim)}
footer{margin-top:16px;text-align:center;color:#6f6b63;font-size:11px}
@media(max-width:600px){
  body{padding:20px 12px;align-items:flex-start}
  .stage{padding:16px}
  .meta{grid-template-columns:1fr 1fr}
  .meta .model{grid-column:1/-1;order:-1}
  .brand span{display:none}
}
</style>
</head>
<body>
<main>
<header>
  <div class="brand">Buffy <span>Freebuff display</span></div>
  <div class="live" id="live"><i></i><span id="link">USB</span></div>
</header>
<section class="stage">
  <div class="bezel"><canvas id="screen" width="128" height="64"></canvas></div>
  <div class="meta">
    <div><span class="label">State</span><strong class="value state" id="state">...</strong></div>
    <div class="model"><span class="label">Model</span><strong class="value" id="model">...</strong></div>
    <div><span class="label" id="timeLabel">Freebuff</span><strong class="value" id="time">—</strong></div>
  </div>
  <div class="bottom"><span id="plan">Freebuff</span><span id="today"></span></div>
</section>
<footer>Automatic. The face follows the agent; the model and time come from Freebuff.</footer>
</main>
<script>
const $ = (id) => document.getElementById(id);
function fmt(seconds) {
  seconds = Math.max(0, Math.floor(Number(seconds) || 0));
  const h = Math.floor(seconds / 3600);
  const m = Math.floor((seconds % 3600) / 60);
  return h ? h + 'H ' + String(m).padStart(2, '0') + 'M' : m + 'M';
}
async function refresh() {
  try {
    const response = await fetch('/status', {cache: 'no-store'})
    const s = await response.json()
    $('state').textContent = s.stateLabel || '—'
    $('model').textContent = s.model || 'unknown'
    $('model').title = s.modelFull || ''
    const labels = {session: 'Session left', resets: 'Today resets in', none: 'Freebuff'}
    $('timeLabel').textContent = labels[s.leftKind] || 'Freebuff'
    $('time').textContent = s.leftKind === 'none' ? '—' : fmt(s.left)
    $('plan').textContent = s.plan ? 'Freebuff · ' + s.plan : 'Freebuff'
    $('today').textContent = s.today ? 'today ' + s.today : ''
    $('link').textContent = s.board ? 'USB link' : 'no board'
    $('live').classList.toggle('off', !s.board)
  } catch (error) {
    $('live').classList.add('off')
    $('link').textContent = 'bridge offline'
  }
}
const canvas = $('screen');
const ctx = canvas.getContext('2d');
const image = ctx.createImageData(128, 64);
async function frame() {
  try {
    const response = await fetch('/frame', {cache: 'no-store'})
    const data = new Uint8Array(await response.arrayBuffer())
    if (data.length < 1024) return
    for (let y = 0; y < 64; y++) {
      for (let x = 0; x < 128; x++) {
        // U8g2 page buffer: 8 pages of 128 columns, LSB is the top pixel.
        const on = data[((y >> 3) * 128) + x] & (1 << (y & 7))
        const i = (y * 128 + x) * 4
        image.data[i] = on ? 242 : 9
        image.data[i + 1] = on ? 238 : 9
        image.data[i + 2] = on ? 222 : 11
        image.data[i + 3] = 255
      }
    }
    ctx.putImageData(image, 0, 0)
  } catch (error) {}
}
setInterval(refresh, 2000)
setInterval(frame, 250)
refresh()
frame()
</script>
</body>
</html>
"""

def stop_on_signal():
    """SIGTERM and SIGHUP stop the server cleanly, so a restart is quick."""
    def stop(signum, frame):
        raise KeyboardInterrupt
    for name in ("SIGTERM", "SIGHUP"):
        try:
            signal.signal(getattr(signal, name), stop)
        except (AttributeError, OSError, ValueError):
            pass

def main():
    parser = argparse.ArgumentParser(description="Send Freebuff state to Buffy and serve the preview.")
    parser.add_argument("--print", action="store_true", dest="print_once",
                        help="print the current automatic values and exit")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT, help="web dashboard port")
    parser.add_argument("--bind", default="", help="bind address (default: this Mac's LAN IP)")
    args = parser.parse_args()

    if args.print_once:
        agent = Agent()
        usage = Usage()
        usage.refresh()
        print(json.dumps(status_payload(agent, usage, read_thread(), False, None), indent=2))
        return

    app = App()
    Handler.app = app
    host = args.bind or lan_ip()
    server, error = open_server(host, args.port)
    if server is None:
        if bridge_on_port(args.port):
            log("web: bridge already running at http://%s:%d; this copy exits"
                % (host, args.port))
            app.stop()
            return
        log("web: port %d is busy (%s)" % (args.port, error))
        log("web: stop the other program, or start with --port %d" % (args.port + 2))
        app.stop()
        sys.exit(1)
    app.start()
    local = None
    if host not in ("127.0.0.1", "localhost"):
        local, local_error = open_server("127.0.0.1", args.port + 1, tries=3)
        if local is not None:
            threading.Thread(target=local.serve_forever, name="local-web", daemon=True).start()
        elif bridge_on_port(args.port + 1):
            log("local preview | already on http://127.0.0.1:%d" % (args.port + 1))
        else:
            log("local preview: port %d is busy (%s)" % (args.port + 1, local_error))
    log("buffy bridge | http://%s:%d" % (host, args.port))
    if local is not None:
        log("local preview | http://127.0.0.1:%d" % (args.port + 1))
    log("freebuff %s | state %s" % (app.status()["model"], app.status()["state"]))
    stop_on_signal()
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        if local is not None:
            local.shutdown()
            local.server_close()
        app.stop()


if __name__ == "__main__":
    main()