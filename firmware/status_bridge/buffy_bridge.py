#!/usr/bin/env python3
"""Buffy status bridge for Freebuff.

Two inputs drive one state:

1. ``POST http://127.0.0.1:8766/hook`` receives Freebuff Desktop's
   PreToolUse and PostToolUse hooks. The hook command sends its JSON on stdin:

       curl -s -m 2 -o /dev/null -X POST http://127.0.0.1:8766/hook \
         -H 'Content-Type: application/json' --data-binary @- || true

   Add one hook in Settings > Hooks for "Before a tool" and one for
   "After a tool". Both use the same command. The reply is discarded, so
   the hook adds no output to the agent's tool call.

2. The bridge polls the newest chat under
   ``~/.config/manicode/projects/<project>/chats/<time>/`` every 700 ms:
   ``log.jsonl`` gives the turn start and finish, and
   ``chat-messages.json`` gives an unresolved ``ask_user`` question.

The state is one of idle, working, blocked, completed or error. The bridge
sends ``{"state": "...", "timestamp": <ms>}`` to the ESP32 only when the state
changes. A tool post is not a turn end: the bridge stays working until the
chat log shows the turn finished (``completed``, 4 seconds) or no hook arrives
for ``HOOK_STALE_SECONDS`` and it returns to idle. The next pre-tool hook or
new turn starts working again. Every 5 seconds the bridge reads the
board's ``/status`` and resends the current state after a board reboot or a
WiFi reconnect.

Output is picked at the top of this file: HTTP, USB serial, or both.
No third-party Python packages are needed.

Run:  python3 buffy_bridge.py
Stop: Ctrl-C
"""

from __future__ import annotations

import glob
import json
import os
import queue
import re
import sys
import termios
import threading
import time
import urllib.error
import urllib.request
from collections import deque
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------

# Local hook server. Freebuff Desktop posts here.
HTTP_HOST = "127.0.0.1"
HTTP_PORT = 8766
HOOK_PATH = "/hook"

# Freebuff CLI sessions. The newest chat folder under this root is watched.
SESSION_ROOT = Path.home() / ".config" / "manicode" / "projects"

# "http", "serial", or "both".
OUTPUT = "http"

# HTTP output to the ESP32 receiver.
ESP32_IP = "buffy.local"
ESP32_PORT = 80
ESP32_PATH = "/status"
HTTP_TIMEOUT = 1.5
HEALTH_SECONDS = 5.0
HEALTH_TIMEOUT = 1.5

# USB serial output to the ESP32 receiver. Empty port finds a USB board.
SERIAL_PORT = ""
SERIAL_BAUD = 115200

# Timing.
POLL_SECONDS = 0.7          # session files and the newest chat
SCAN_SECONDS = 0.7          # look for a newer chat folder
COMPLETED_SECONDS = 4.0     # checkmark stays this long
HOOK_STALE_SECONDS = 45.0   # a quiet tool turn goes idle, not completed
ERROR_SECONDS = 10.0        # error stays this long
ACTIVE_FALLBACK_SECONDS = 2.5  # only when the log has no turn markers
TURN_STALE_SECONDS = 15 * 60.0  # a working turn with no writes goes idle
SESSION_MAX_AGE = 24 * 3600.0

ASK_TOOLS = {"ask_user", "ask_questions", "ask_question",
             "askuserquestion", "ask_user_question", "request_user_input"}
BOARD_STATE_NAMES = {
    "idle": "idle", "thinking": "working", "waiting": "blocked",
    "done": "completed", "error": "error",
}

START_PREFIXES = (
    "[send-message] Sending message",
    "[message-queue] Processing next message",
)
FINISH_MESSAGES = ("Main prompt finished",)
CANCEL_PREFIXES = ("Agent run cancelled by user",)
ERROR_PREFIXES = (
    "Error in AI SDK stream",
    "startAgentRun error",
    "finishAgentRun error",
)
TIMESTAMP_RE = re.compile(r'"timestamp"\s*:\s*"([^"]+)"')


def log(message):
    print(time.strftime("%H:%M:%S"), message, flush=True)


def parse_timestamp(value):
    """Return epoch seconds for an ISO timestamp, or 0."""
    if not value:
        return 0.0
    try:
        moment = datetime.fromisoformat(str(value).replace("Z", "+00:00"))
    except ValueError:
        return 0.0
    if moment.tzinfo is None:
        moment = moment.replace(tzinfo=timezone.utc)
    return moment.timestamp()


# ---------------------------------------------------------------------------
# Output
# ---------------------------------------------------------------------------


class Sender(threading.Thread):
    """Sends the newest state once. Never blocks the poll loop for long."""

    def __init__(self):
        super().__init__(name="buffy-send", daemon=True)
        self.items = queue.Queue(maxsize=1)
        self.count = 0
        self.last_error = ""
        self.serial_fd = None
        self.serial_name = ""
        self._halt = threading.Event()

    def send(self, state):
        payload = {"state": state, "timestamp": int(time.time() * 1000)}
        try:
            self.items.get_nowait()
        except queue.Empty:
            pass
        try:
            self.items.put_nowait(payload)
        except queue.Full:
            pass

    def stop(self):
        self._halt.set()
        try:
            self.items.put_nowait(None)
        except queue.Full:
            pass

    def run(self):
        while not self._halt.is_set():
            try:
                payload = self.items.get(timeout=0.5)
            except queue.Empty:
                continue
            if payload is None:
                return
            state = payload["state"]
            ok = False
            for attempt in range(2):
                ok = False
                if OUTPUT in ("http", "both"):
                    ok = self._http(payload) or ok
                if OUTPUT in ("serial", "both"):
                    ok = self._serial(payload) or ok
                if ok or attempt == 1:
                    break
                time.sleep(0.4)
            self.count += 1
            if not ok:
                log("send %s failed: %s" % (state, self.last_error or "no output"))

    def _http(self, payload):
        url = "http://%s:%d%s" % (ESP32_IP, ESP32_PORT, ESP32_PATH)
        body = json.dumps(payload, separators=(",", ":")).encode("utf-8")
        request = urllib.request.Request(
            url, data=body, method="POST",
            headers={"Content-Type": "application/json"},
        )
        try:
            with urllib.request.urlopen(request, timeout=HTTP_TIMEOUT) as response:
                response.read(256)
            self.last_error = ""
            log("sent %-9s -> %s" % (payload["state"], url))
            return True
        except (urllib.error.URLError, TimeoutError, OSError) as error:
            self.last_error = "http: %s" % error
            return False

    def _ports(self):
        if SERIAL_PORT:
            return [SERIAL_PORT]
        patterns = (
            "/dev/cu.SLAB*", "/dev/cu.usbserial*",
            "/dev/cu.wchusbserial*", "/dev/cu.CH340*",
        )
        found = []
        for pattern in patterns:
            found.extend(glob.glob(pattern))
        return sorted(set(found))

    def _open_serial(self):
        for port in self._ports():
            if not os.path.exists(port):
                continue
            fd = None
            try:
                fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
                attrs = termios.tcgetattr(fd)
                attrs[0] = 0
                attrs[1] = 0
                attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
                attrs[3] = 0
                speed = getattr(termios, "B%d" % SERIAL_BAUD, termios.B115200)
                attrs[4] = speed
                attrs[5] = speed
                attrs[6][termios.VMIN] = 0
                attrs[6][termios.VTIME] = 0
                termios.tcsetattr(fd, termios.TCSANOW, attrs)
                termios.tcflush(fd, termios.TCIOFLUSH)
            except (OSError, termios.error) as error:
                if fd is not None:
                    try:
                        os.close(fd)
                    except OSError:
                        pass
                self.last_error = "serial: %s" % error
                continue
            self.serial_fd = fd
            self.serial_name = port
            log("serial open %s at %d" % (port, SERIAL_BAUD))
            return True
        self.last_error = "serial: no port"
        return False

    def _serial(self, payload):
        if self.serial_fd is None and not self._open_serial():
            return False
        line = (json.dumps(payload, separators=(",", ":")) + "\n").encode("utf-8")
        try:
            os.write(self.serial_fd, line)
            self.last_error = ""
            log("sent %-9s -> %s" % (payload["state"], self.serial_name))
            return True
        except OSError as error:
            self.last_error = "serial: %s" % error
            try:
                os.close(self.serial_fd)
            except OSError:
                pass
            self.serial_fd = None
            return False


class BoardHealth(threading.Thread):
    """Reads the board state and repairs a missed state after a board reboot."""

    def __init__(self, bridge):
        super().__init__(name="buffy-health", daemon=True)
        self.bridge = bridge
        self._halt = threading.Event()
        self._last_error = 0.0

    def stop(self):
        self._halt.set()

    def run(self):
        while not self._halt.is_set():
            self._check()
            if self._halt.wait(HEALTH_SECONDS):
                return

    def _check(self):
        if OUTPUT not in ("http", "both"):
            return
        url = "http://%s:%d%s" % (ESP32_IP, ESP32_PORT, ESP32_PATH)
        try:
            with urllib.request.urlopen(url, timeout=HEALTH_TIMEOUT) as response:
                data = json.loads(response.read(512).decode("utf-8", "replace"))
        except (urllib.error.URLError, TimeoutError, OSError, ValueError) as error:
            now = time.monotonic()
            if now - self._last_error > 60:
                log("board check failed: %s" % error)
                self._last_error = now
            return
        board_state = BOARD_STATE_NAMES.get(str(data.get("state") or "").lower())
        if not board_state:
            return
        current = self.bridge.current_state()
        if board_state != current:
            log("resync %s (board %s)" % (current, board_state))
            self.bridge.sender.send(current)


# ---------------------------------------------------------------------------
# Freebuff session files
# ---------------------------------------------------------------------------


class Chat:
    """One chat folder: log.jsonl for the turn, chat-messages.json for asks."""

    def __init__(self, folder):
        self.folder = folder
        self.log_path = folder / "log.jsonl"
        self.messages_path = folder / "chat-messages.json"
        self.turn_active = False
        self.has_timeline = False
        self.chat_blocked = False
        self.messages_ok = False
        self.messages_mtime = 0.0
        self.log_mtime = 0.0
        self.pending_asks = {}
        self.events = deque(maxlen=128)
        self._log_inode = None
        self._log_offset = 0
        self._carry = b""
        self._messages_key = None
        self._prime_log()
        self._read_messages(force=True)

    def _prime_log(self):
        self.turn_active = False
        self.has_timeline = False
        self.pending_asks.clear()
        try:
            stat = self.log_path.stat()
        except OSError:
            self._log_inode = None
            self._log_offset = 0
            self._carry = b""
            return
        self._log_inode = stat.st_ino
        self.log_mtime = stat.st_mtime
        size = stat.st_size
        start = max(0, size - 512 * 1024)
        try:
            with open(self.log_path, "rb") as handle:
                handle.seek(start)
                data = handle.read()
        except OSError:
            return
        if start > 0:
            cut = data.find(b"\n")
            data = data[cut + 1:] if cut >= 0 else b""
        complete, _, tail = data.rpartition(b"\n")
        lines = complete.split(b"\n") if complete else []
        for raw in lines:
            self._ingest(raw, live=False)
        self._log_offset = size
        self._carry = tail

    def _read_log(self):
        try:
            stat = self.log_path.stat()
        except OSError:
            return
        if stat.st_ino != self._log_inode or stat.st_size < self._log_offset:
            self._prime_log()
            return
        self.log_mtime = stat.st_mtime
        if stat.st_size == self._log_offset:
            return
        try:
            with open(self.log_path, "rb") as handle:
                handle.seek(self._log_offset)
                data = handle.read(stat.st_size - self._log_offset)
        except OSError:
            return
        self._log_offset = stat.st_size
        chunk = self._carry + data
        parts = chunk.split(b"\n")
        self._carry = parts.pop()
        for raw in parts:
            self._ingest(raw, live=True)
        if len(self._carry) > 2 * 1024 * 1024:
            self._carry = b""

    @staticmethod
    def _message_of(text):
        """Read the top-level msg without parsing the whole log line."""
        at = text.rfind('"msg"')
        if at < 0:
            return "", 0.0
        colon = text.find(":", at + 5)
        if colon < 0:
            return "", 0.0
        start = colon + 1
        while start < len(text) and text[start] in " \t":
            start += 1
        if start >= len(text) or text[start] != '"':
            return "", 0.0
        start += 1
        end = start
        while end < len(text):
            code = text[end]
            if code == "\\":
                end += 2
                continue
            if code == '"':
                break
            end += 1
        raw = text[start:end]
        try:
            message = json.loads('"' + raw + '"')
        except ValueError:
            message = raw
        match = TIMESTAMP_RE.search(text)
        when = parse_timestamp(match.group(1)) if match else 0.0
        return message, when

    def _ingest(self, raw, live):
        text = raw.decode("utf-8", "replace").strip()
        if not text.startswith("{"):
            return
        message, when = self._message_of(text)
        if not message:
            return
        when = when or time.time()

        if message.startswith(START_PREFIXES):
            self.turn_active = True
            self.has_timeline = True
            self.pending_asks.clear()
            if live:
                self.events.append("start")
        elif message in FINISH_MESSAGES:
            self.turn_active = False
            self.has_timeline = True
            if live:
                self.events.append("finish")
        elif message.startswith(CANCEL_PREFIXES):
            self.turn_active = False
            self.has_timeline = True
            if live:
                self.events.append("cancel")
        elif message.startswith(ERROR_PREFIXES):
            self.turn_active = False
            self.has_timeline = True
            if live:
                self.events.append("error")

        if '"ask_user"' in text and ('"toolCalls"' in text or '"toolResults"' in text):
            try:
                item = json.loads(text)
            except ValueError:
                return
            data = item.get("data") if isinstance(item, dict) else None
            if not isinstance(data, dict):
                return
            for call in data.get("toolCalls") or []:
                if not isinstance(call, dict):
                    continue
                if call.get("toolName") == "ask_user" and call.get("toolCallId"):
                    self.pending_asks[str(call["toolCallId"])] = when
            for result in data.get("toolResults") or []:
                if not isinstance(result, dict):
                    continue
                if result.get("toolName") == "ask_user":
                    self.pending_asks.pop(str(result.get("toolCallId") or ""), None)

    def _read_messages(self, force=False):
        try:
            stat = self.messages_path.stat()
        except OSError:
            self.messages_ok = False
            self.chat_blocked = False
            self.messages_mtime = 0.0
            self._messages_key = None
            return
        key = (stat.st_mtime_ns, stat.st_size)
        self.messages_mtime = stat.st_mtime
        if not force and key == self._messages_key:
            return
        try:
            text = self.messages_path.read_text(encoding="utf-8", errors="replace")
            data = json.loads(text)
        except (OSError, ValueError):
            return
        self._messages_key = key
        self.messages_ok = True
        self.chat_blocked = self._find_blocked(data)

    @staticmethod
    def _message_list(data):
        if isinstance(data, list):
            return data
        if isinstance(data, dict):
            for key in ("messages", "chatMessages", "history"):
                value = data.get(key)
                if isinstance(value, list):
                    return value
        return []

    @classmethod
    def _find_blocked(cls, data):
        messages = cls._message_list(data)
        last_ai = -1
        last_user = -1
        for index, message in enumerate(messages):
            if not isinstance(message, dict):
                continue
            variant = str(
                message.get("variant") or message.get("role") or message.get("type") or ""
            ).lower()
            if variant in ("ai", "assistant", "agent", "model"):
                last_ai = index
            elif variant in ("user", "human"):
                last_user = index
        if last_ai < 0 or last_ai <= last_user:
            return False
        return cls._has_ask(messages[last_ai])

    @staticmethod
    def _has_ask(message):
        for key in ("blocks", "content", "parts"):
            blocks = message.get(key)
            if isinstance(blocks, str):
                if re.search(r"<ask_user\b|toolName\s*[:=]\s*[\"']ask_user", blocks):
                    return True
                continue
            if not isinstance(blocks, list):
                continue
            for block in blocks:
                if not isinstance(block, dict):
                    continue
                kind = str(block.get("type") or "").lower()
                if kind in ("ask-user", "ask_user", "askuser"):
                    return True
                name = str(
                    block.get("toolName") or block.get("tool_name")
                    or block.get("name") or ""
                ).lower()
                nested = block.get("function")
                if isinstance(nested, dict):
                    name = name or str(nested.get("name") or "").lower()
                if kind in ("tool", "tool-call", "tool_call", "tool_use", "function"):
                    if name == "ask_user":
                        return True
        return False

    def take_events(self):
        events = list(self.events)
        self.events.clear()
        return events

    def fallback_active(self, now):
        if self.has_timeline or not self.log_mtime:
            return False
        return now - self.log_mtime < ACTIVE_FALLBACK_SECONDS

    def poll(self):
        self._read_log()
        self._read_messages()


class Sessions:
    """Finds the newest chat folder and keeps its reader."""

    def __init__(self, root):
        self.root = root
        self.chat = None
        self._next_scan = 0.0
        self._missing_logged = False

    def refresh(self, force=False):
        now = time.monotonic()
        if not force and now < self._next_scan:
            return self.chat
        self._next_scan = now + SCAN_SECONDS
        if not self.root.is_dir():
            if not self._missing_logged:
                log("session dir not found: %s (hooks still work)" % self.root)
                self._missing_logged = True
            if self.chat is not None:
                self.chat = None
            return None
        self._missing_logged = False
        best = None
        best_score = 0.0
        best_path = ""
        try:
            projects = list(self.root.iterdir())
        except OSError:
            projects = []
        for project in projects:
            chats_dir = project / "chats"
            if not chats_dir.is_dir():
                continue
            try:
                folders = list(chats_dir.iterdir())
            except OSError:
                continue
            for folder in folders:
                if not folder.is_dir():
                    continue
                score = 0.0
                has_file = False
                for name in ("log.jsonl", "chat-messages.json"):
                    try:
                        score = max(score, (folder / name).stat().st_mtime)
                        has_file = True
                    except OSError:
                        pass
                if not has_file:
                    continue
                try:
                    score = max(score, folder.stat().st_mtime)
                except OSError:
                    continue
                if score > best_score or (score == best_score and str(folder) > best_path):
                    best, best_score, best_path = folder, score, str(folder)
        if best is None or time.time() - best_score > SESSION_MAX_AGE:
            if self.chat is not None:
                self.chat = None
            return None
        if self.chat is None or self.chat.folder != best:
            self.chat = Chat(best)
            log("session %s" % best)
        return self.chat


# ---------------------------------------------------------------------------
# State
# ---------------------------------------------------------------------------


class Bridge:
    def __init__(self):
        self.lock = threading.RLock()
        self.sessions = Sessions(SESSION_ROOT)
        self.sender = Sender()
        self.health = BoardHealth(self)
        self.chat = None
        self.hook_working = False
        self.hook_at = 0.0
        self.hook_blocked = False
        self.hook_blocked_at = 0.0
        self.chat_block_after = 0.0
        self.completed_at = None
        self.completed_expired = False
        self.error_at = None
        self.last_sent = None
        self.hook_count = 0
        self.wake = threading.Event()
        self._halt = threading.Event()

    def start(self):
        self.sender.start()
        self.health.start()

    def stop(self):
        self._halt.set()
        self.wake.set()
        self.health.stop()
        self.sender.stop()

    def accept_hook(self, action, tool=""):
        now = time.monotonic()
        wall = time.time()
        ask = tool.lower() in ASK_TOOLS
        with self.lock:
            self.hook_count += 1
            if action == "pre":
                self.hook_at = now
                if ask:
                    self.hook_blocked = True
                    self.hook_blocked_at = wall
                else:
                    self._unblock(wall)
                    self.hook_working = True
                    self.completed_at = None
                    self.completed_expired = False
                    self.error_at = None
            elif action == "post":
                self.hook_at = now
                if ask:
                    self._unblock(wall)
                    self.hook_working = True
                    self.completed_at = None
                    self.completed_expired = False
                else:
                    # A tool ending is not the end of the turn. Freebuff may
                    # still write a long reply. Keep working until the chat
                    # finish marker, or the stale timer, ends it.
                    self.hook_working = True
                    self.completed_at = None
                    self.completed_expired = False
            elif action == "working":
                self._unblock(wall)
                self.hook_at = now
                self.hook_working = True
                self.completed_at = None
                self.completed_expired = False
                self.error_at = None
            elif action == "blocked":
                self.hook_blocked = True
                self.hook_blocked_at = wall
            elif action == "completed":
                self.hook_working = False
                self.completed_at = now
                self.completed_expired = False
            elif action == "error":
                self.hook_working = False
                self.error_at = now
                self.completed_expired = False
            elif action == "idle":
                self.hook_working = False
                self.hook_blocked = False
                self.completed_at = None
                self.completed_expired = False
            state = self._compute(now)
        self.wake.set()
        return state

    def _unblock(self, wall):
        self.hook_blocked = False
        self.chat_block_after = wall

    def _blocked(self):
        if self.hook_blocked:
            return True
        chat = self.chat
        if chat is None:
            return False
        if chat.chat_blocked and chat.messages_mtime >= self.chat_block_after:
            return True
        if not chat.messages_path.exists() and chat.pending_asks:
            return True
        return False

    def _working(self):
        chat = self.chat
        if self.hook_working:
            return time.monotonic() - self.hook_at < HOOK_STALE_SECONDS
        if self.completed_expired:
            return False
        if chat is None:
            return False
        if chat.turn_active:
            return (chat.log_mtime > 0
                    and time.time() - chat.log_mtime < TURN_STALE_SECONDS)
        return chat.fallback_active(time.time())

    def current_state(self):
        with self.lock:
            return self._compute(time.monotonic())

    def _compute(self, now):
        if self.error_at is not None and now - self.error_at < ERROR_SECONDS:
            return "error"
        if self._blocked():
            return "blocked"
        if self.hook_working and now - self.hook_at > HOOK_STALE_SECONDS:
            self.hook_working = False
        if self.completed_at is not None:
            if now - self.completed_at < COMPLETED_SECONDS:
                return "completed"
            self.completed_expired = True
        if self._working():
            return "working"
        return "idle"

    def tick(self):
        now = time.monotonic()
        with self.lock:
            chat = self.sessions.refresh()
            if chat is not self.chat:
                self.chat = chat
                self.chat_block_after = 0.0
                self.hook_blocked = False
                self.completed_expired = False
                if chat is not None:
                    for kind in chat.take_events():
                        self._apply_chat_event(kind, now)
            if chat is not None:
                chat.poll()
                for kind in chat.take_events():
                    self._apply_chat_event(kind, now)
                if (self.hook_blocked and chat.messages_ok
                        and chat.messages_mtime > self.hook_blocked_at
                        and not chat.chat_blocked):
                    self.hook_blocked = False
            state = self._compute(now)
            if state != self.last_sent:
                self.last_sent = state
                self.sender.send(state)
                log("state -> %s" % state)

    def _apply_chat_event(self, kind, now):
        if kind == "start":
            self.hook_blocked = False
            self.completed_at = None
            self.completed_expired = False
            self.error_at = None
            self.chat_block_after = time.time()
        elif kind == "finish":
            self.hook_working = False
            self.completed_at = now
            self.completed_expired = False
        elif kind == "cancel":
            self.hook_working = False
            self.hook_blocked = False
            self.completed_at = now
            self.completed_expired = False
            self.error_at = None
        elif kind == "error":
            self.hook_working = False
            self.completed_expired = False
            self.error_at = now

    def run(self):
        self.start()
        log("listening on http://%s:%d%s" % (HTTP_HOST, HTTP_PORT, HOOK_PATH))
        log("session root %s" % SESSION_ROOT)
        log("output %s | completed %gs | poll %gs"
            % (OUTPUT, COMPLETED_SECONDS, POLL_SECONDS))
        while not self._halt.is_set():
            timeout = POLL_SECONDS
            now = time.monotonic()
            if self.completed_at is not None and not self.completed_expired:
                left = self.completed_at + COMPLETED_SECONDS - now
                if left > 0:
                    timeout = min(timeout, left)
            self.wake.wait(timeout)
            self.wake.clear()
            try:
                self.tick()
            except Exception as error:  # keep the bridge alive
                log("tick: %s" % error)
                self.wake.wait(0.5)

    def snapshot(self):
        with self.lock:
            state = self._compute(time.monotonic())
            chat = self.chat
            return {
                "state": state,
                "lastSent": self.last_sent,
                "chat": str(chat.folder) if chat else "",
                "turn": bool(chat and chat.turn_active),
                "blocked": self._blocked(),
                "hookBlocked": self.hook_blocked,
                "chatBlocked": bool(chat and chat.chat_blocked),
                "hooks": self.hook_count,
                "sent": self.sender.count,
                "output": OUTPUT,
                "error": self.sender.last_error,
            }


# ---------------------------------------------------------------------------
# Hook server
# ---------------------------------------------------------------------------


def state_from_text(value):
    value = str(value or "").strip().lower()
    aliases = {
        "idle": "idle",
        "working": "working", "thinking": "working", "running": "working",
        "busy": "working", "started": "working",
        "blocked": "blocked", "waiting": "blocked", "input": "blocked",
        "needs-input": "blocked", "needs_input": "blocked",
        "completed": "completed", "complete": "completed", "done": "completed",
        "finished": "completed",
        "error": "error", "failed": "error",
    }
    return aliases.get(value, "")


def event_action(value):
    lowered = str(value or "").strip().lower()
    lowered = lowered.replace("-", "").replace("_", "").replace(" ", "")
    if "pretooluse" in lowered or lowered in ("pre", "pretool"):
        return "pre"
    if "posttooluse" in lowered or lowered in ("post", "posttool"):
        return "post"
    if lowered in ("stop", "sessionend", "turnend", "turncomplete", "stophook"):
        return "completed"
    if lowered in ("userpromptsubmit", "sessionstart"):
        return "working"
    if "error" in lowered or "fail" in lowered:
        return "error"
    return ""


def parse_hook(body, query):
    """Return (action, tool). Action is pre, post, or an explicit state."""
    text = body.decode("utf-8", "replace").strip() if body else ""
    data = None
    if text.startswith("{"):
        try:
            data = json.loads(text)
        except ValueError:
            data = None
    params = parse_qs(query)
    query_event = (params.get("event") or [""])[0]
    query_tool = (params.get("tool") or [""])[0]
    explicit = ""
    for name in ("state", "status"):
        if params.get(name):
            explicit = state_from_text(params[name][0])
    if data is not None:
        for name in ("state", "status"):
            explicit = explicit or state_from_text(data.get(name))
        if data.get("error"):
            return "error", query_tool
        event = ""
        for name in ("hook_event_name", "event", "eventName", "hook", "type"):
            if isinstance(data.get(name), str):
                event = data[name]
                break
        tool = ""
        for name in ("tool_name", "toolName", "tool"):
            if isinstance(data.get(name), str):
                tool = data[name]
                break
        tool = tool or query_tool
        if explicit:
            return explicit, tool
        action = event_action(event) or event_action(query_event)
        return (action or "working"), tool
    if explicit:
        return explicit, query_tool
    action = event_action(query_event) or event_action(text)
    if action:
        return action, query_tool
    lowered = text.lower()
    if "error" in lowered or "fail" in lowered:
        return "error", query_tool
    if "post" in lowered or "after" in lowered:
        return "post", query_tool
    if "pre" in lowered or "before" in lowered:
        return "pre", query_tool
    return "working", query_tool or text[:120]


class HookServer(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True


class Handler(BaseHTTPRequestHandler):
    bridge = None
    server_version = "BuffyBridge/2.0"

    def log_message(self, fmt, *args):
        return

    def _send(self, code, payload):
        body = json.dumps(payload, separators=(",", ":")).encode("utf-8")
        try:
            self.send_response(code)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            pass

    def do_GET(self):
        path = urlsplit(self.path).path
        if path in ("/status", "/health"):
            self._send(200, self.bridge.snapshot())
        else:
            self._send(404, {"ok": False, "error": "not found"})

    def do_POST(self):
        split = urlsplit(self.path)
        if split.path != HOOK_PATH:
            self._send(404, {"ok": False, "error": "not found"})
            return
        try:
            length = int(self.headers.get("Content-Length") or "0")
        except ValueError:
            length = 0
        if length > 1024 * 1024:
            self._send(413, {"ok": False, "error": "body too large"})
            return
        body = self.rfile.read(length) if length else b""
        action, tool = parse_hook(body, split.query)
        state = self.bridge.accept_hook(action, tool)
        self._send(200, {
            "ok": True, "accepted": action, "state": state,
            "tool": tool,
        })


# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------


def main():
    if OUTPUT not in ("http", "serial", "both"):
        print("OUTPUT must be http, serial, or both", file=sys.stderr)
        return 1
    if OUTPUT in ("serial", "both") and not hasattr(termios, "B%d" % SERIAL_BAUD):
        print("SERIAL_BAUD %d is not a standard termios speed" % SERIAL_BAUD,
              file=sys.stderr)
        return 1
    bridge = Bridge()
    Handler.bridge = bridge
    try:
        server = HookServer((HTTP_HOST, HTTP_PORT), Handler)
    except OSError as error:
        print("cannot listen on %s:%d: %s" % (HTTP_HOST, HTTP_PORT, error),
              file=sys.stderr)
        print("Change HTTP_PORT and the hook URL if another app owns the port.",
              file=sys.stderr)
        return 1
    log("Buffy status bridge")
    log("hook: curl -s -m 2 -o /dev/null -X POST http://%s:%d%s "
        "-H 'Content-Type: application/json' --data-binary @- || true"
        % (HTTP_HOST, HTTP_PORT, HOOK_PATH))
    thread = threading.Thread(target=server.serve_forever, name="hook-server",
                              daemon=True)
    thread.start()
    try:
        bridge.run()
    except KeyboardInterrupt:
        pass
    finally:
        bridge.stop()
        server.shutdown()
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
