"""Drive the Buffy bridge state machine without a board or a Freebuff app.

Run from any directory: python3 firmware/bridge/test_state.py
"""
import importlib.util
import json
import os
import tempfile
import time
from pathlib import Path

os.environ["BUFFY_TURN_QUIET"] = "1.2"
os.environ["BUFFY_DONE_HOLD"] = "0.8"
os.environ["BUFFY_TOOL_STALE"] = "4"

spec = importlib.util.spec_from_file_location(
    "buffy_bridge", Path(__file__).with_name("buffy_bridge.py"))
bb = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bb)

tmp = Path(tempfile.mkdtemp(prefix="buffy-test-"))
bb.BUFFY_HOME = tmp
bb.STATE_FILE = tmp / "buffy_state.json"

app = bb.App()
ok = 0
bad = 0


def check(name, got, want):
    global ok, bad
    if got == want:
        ok += 1
        print("ok   %-46s %r" % (name, got))
    else:
        bad += 1
        print("FAIL %-46s got %r want %r" % (name, got, want))


def hook(payload):
    return app.hook(json.dumps(payload).encode("utf-8"), "")


# 1. A tool that runs for a long time must not go done or idle.
hook({"hook_event_name": "PreToolUse", "tool_name": "Bash"})
check("pre tool", app.agent.state(), "thinking")
time.sleep(1.5)
check("long tool stays thinking", app.agent.state(), "thinking")
check("long tool settle does nothing", app.agent.settle(), "")

# 2. A post tool ends the tool, but the reply may still be coming. No checks.
hook({"hook_event_name": "PostToolUse", "tool_name": "Bash"})
check("post tool keeps thinking", app.agent.state(), "thinking")
time.sleep(1.5)
check("quiet turn goes idle, not done", app.agent.state(), "idle")
check("settle writes idle", app.agent.settle(), "idle")
check("state file says idle", json.loads(bb.STATE_FILE.read_text())["state"], "idle")

# 3. The question tool gives the asking face until the answer arrives.
read = hook({"hook_event_name": "PreToolUse", "tool_name": "ask_questions"})
check("ask pre reply", read["state"], "waiting")
check("ask pre face", app.agent.state(), "waiting")
time.sleep(1.5)
check("waiting does not go idle", app.agent.state(), "waiting")
hook({"hook_event_name": "PostToolUse", "tool_name": "ask_questions"})
check("ask post returns to thinking", app.agent.state(), "thinking")

# 4. Waiting from the state file holds, and the file mtime is the signal.
bb.STATE_FILE.write_text('{"state":"waiting"}\n', encoding="utf-8")
time.sleep(0.05)
time.sleep(1.5)
check("waiting in the file holds", app.agent.state(), "waiting")
check("waiting beats a running hint", app.agent.state("running"), "waiting")

# 5. Same bytes, new write time: the agent is still alive.
bb.STATE_FILE.write_text('{"state":"thinking"}\n', encoding="utf-8")
time.sleep(0.1)
check("thinking wakes", app.agent.state(), "thinking")
app.agent.state()
last = app.agent._last_event
time.sleep(0.05)
bb.STATE_FILE.write_text('{"state":"thinking"}\n', encoding="utf-8")
time.sleep(0.05)
app.agent.state()
check("rewritten thinking is activity", app.agent._last_event > last, True)

# 6. A half-written file must not change the face.
bb.STATE_FILE.write_text("{", encoding="utf-8")
time.sleep(0.05)
check("partial file keeps the face", app.agent.state(), "thinking")

# 7. Explicit done holds, then returns to idle.
hook({"state": "done"})
check("explicit done", app.agent.state(), "done")
check("done beats a running hint", app.agent.state("running"), "done")
time.sleep(1.0)
check("done hold ends", app.agent.state(), "idle")

# 8. A post hook from the tool that wrote a fresh state keeps it.
bb.STATE_FILE.write_text('{"state":"done"}\n', encoding="utf-8")
time.sleep(0.1)
hook({"hook_event_name": "PostToolUse", "tool_name": "Bash"})
check("post keeps fresh done", app.agent.state(), "done")
time.sleep(1.0)
check("kept done still holds", app.agent.state(), "idle")

bb.STATE_FILE.write_text('{"state":"waiting"}\n', encoding="utf-8")
time.sleep(0.1)
hook({"hook_event_name": "PostToolUse", "tool_name": "Bash"})
check("post keeps fresh waiting", app.agent.state(), "waiting")
hook({"hook_event_name": "PreToolUse", "tool_name": "Bash"})
check("new pre tool wins", app.agent.state(), "thinking")

# 9. A stale Freebuff "done" turn state must not pin the checks.
bb.STATE_FILE.write_text('{"state":"idle"}\n', encoding="utf-8")
time.sleep(0.05)
check("stale remote done is ignored", app.agent.state("done"), "idle")
check("running hint wakes the face", app.agent.state("running"), "thinking")

print("\n%d ok, %d failed" % (ok, bad))
raise SystemExit(1 if bad else 0)
