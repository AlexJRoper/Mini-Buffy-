#!/bin/bash
# Install the Buffy USB bridge on this Mac.
# Run it from the project folder:   ./firmware/bridge/install.sh
# Or straight from GitHub:          curl -fsSL <raw install.sh> | bash
# It copies the bridge, starts it at login, and checks that it answers.

set -euo pipefail

if [[ "$(uname -s)" != "Darwin" ]]; then
  echo "This installer is for macOS only."
  exit 1
fi

if [[ -z "${HOME:-}" ]]; then
  echo "HOME is not set."
  exit 1
fi

RAW_BASE="https://raw.githubusercontent.com/AlexJRoper/Mini-Buffy-/main/firmware/bridge"

# When the script comes from a pipe, BASH_SOURCE is empty and there is no
# folder to read the bridge from. Download it from GitHub in that case.
SCRIPT_DIR=""
if [[ -n "${BASH_SOURCE[0]:-}" && -f "${BASH_SOURCE[0]}" ]]; then
  SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
fi
SOURCE="${SCRIPT_DIR:+$SCRIPT_DIR/}buffy_bridge.py"

TMP_DIR=""
cleanup() {
  if [[ -n "$TMP_DIR" ]]; then
    rm -rf "$TMP_DIR"
  fi
}
trap cleanup EXIT

if [[ ! -f "$SOURCE" ]]; then
  echo "Downloading the bridge from GitHub..."
  TMP_DIR="$(mktemp -d)"
  if ! curl -fsSL "$RAW_BASE/buffy_bridge.py" -o "$TMP_DIR/buffy_bridge.py"; then
    echo "Could not download buffy_bridge.py from GitHub."
    echo "Check the internet connection, then run the line again."
    exit 1
  fi
  SOURCE="$TMP_DIR/buffy_bridge.py"
fi

find_python() {
  local candidate
  for candidate in /usr/bin/python3 "$(command -v python3 2>/dev/null || true)"; do
    [[ -n "$candidate" && -x "$candidate" ]] || continue
    if "$candidate" -c 'import sys; raise SystemExit(0 if sys.version_info >= (3, 9) else 1)' 2>/dev/null; then
      printf '%s\n' "$candidate"
      return 0
    fi
  done
  return 1
}

PYTHON="$(find_python || true)"
if [[ -z "$PYTHON" ]]; then
  echo "Python 3.9 or newer is needed. Install it, then run this again."
  exit 1
fi

APP_DIR="$HOME/Library/Application Support/Buffy"
APP="$APP_DIR/buffy_bridge.py"
LOG_DIR="$HOME/Library/Logs"
LOG="$LOG_DIR/buffy-bridge.log"
AGENT_DIR="$HOME/Library/LaunchAgents"
PLIST="$AGENT_DIR/com.buffy.bridge.plist"
LABEL="com.buffy.bridge"
DOMAIN="gui/$(id -u)"

mkdir -p "$APP_DIR" "$LOG_DIR" "$AGENT_DIR"
touch "$LOG"
cp -f "$SOURCE" "$APP"
chmod 644 "$APP"

"$PYTHON" - "$PLIST" "$PYTHON" "$APP" "$LOG" <<'PY'
import plistlib
import sys

plist_path, python_path, app_path, log_path = sys.argv[1:5]
data = {
    "Label": "com.buffy.bridge",
    "ProgramArguments": [python_path, app_path],
    "RunAtLoad": True,
    "KeepAlive": True,
    "ProcessType": "Background",
    "StandardOutPath": log_path,
    "StandardErrorPath": log_path,
}
with open(plist_path, "wb") as handle:
    plistlib.dump(data, handle)
PY
chmod 644 "$PLIST"

# launchd removes a booted-out job a moment later. Loading the new job too
# early fails while the old one is still being removed.
launchctl bootout "$DOMAIN/$LABEL" >/dev/null 2>&1 || true
for _ in $(seq 1 25); do
  launchctl print "$DOMAIN/$LABEL" >/dev/null 2>&1 || break
  sleep 0.2
done

for attempt in 1 2; do
  if BOOTSTRAP_ERROR="$(launchctl bootstrap "$DOMAIN" "$PLIST" 2>&1)"; then
    break
  fi
  case "$BOOTSTRAP_ERROR" in
    *"already bootstrapped"*|*"service already loaded"*) break ;;
  esac
  if [[ $attempt -eq 2 ]]; then
    echo "launchctl bootstrap failed: $BOOTSTRAP_ERROR"
  fi
  sleep 1
done
launchctl kickstart -k "$DOMAIN/$LABEL" >/dev/null 2>&1 || true
sleep 2

HEALTH="$(curl -fsS -m 3 http://127.0.0.1:8791/health 2>/dev/null || true)"
if [[ "$HEALTH" != "ok" ]]; then
  echo "The bridge did not start."
  echo "Last log lines:"
  tail -n 20 "$LOG" 2>/dev/null || true
  exit 1
fi

echo
echo "Buffy bridge is installed and running."
echo "Dashboard: http://127.0.0.1:8791"
LAN_URL="$(grep -E 'buffy bridge \| http://' "$LOG" 2>/dev/null | tail -n 1 | sed 's/^.*| //' || true)"
if [[ -n "$LAN_URL" ]]; then
  echo "On this network: $LAN_URL"
fi
echo "Log: $LOG"
echo
echo "Next: add the Freebuff hooks."
echo "1. Open Freebuff > Settings > Hooks."
echo "2. Add this command to PreToolUse and PostToolUse:"
echo "   curl -s -m 2 -o /dev/null -X POST http://127.0.0.1:8791/hook -H 'Content-Type: application/json' --data-binary @-"
echo "3. Plug the board in with a USB cable."
