#!/usr/bin/env bash
set -euo pipefail

PORT="/dev/ttyACM0"
BAUD="115200"

for arg in "$@"; do
  case "$arg" in
    --port=*) PORT="${arg#--port=}" ;;
    --baud=*) BAUD="${arg#--baud=}" ;;
    *) echo "Unknown argument: $arg"; exit 1 ;;
  esac
done

if python3 -c "import serial" &>/dev/null 2>&1; then
  echo "[monitor] Port: $PORT @ ${BAUD} baud (Ctrl+C to exit)"
  python3 - "$PORT" "$BAUD" <<'EOF'
import serial, sys
port, baud = sys.argv[1], int(sys.argv[2])
with serial.Serial(port, baud) as s:
    try:
        while True:
            sys.stdout.buffer.write(s.read(s.in_waiting or 1))
            sys.stdout.flush()
    except KeyboardInterrupt:
        pass
EOF
elif command -v picocom &>/dev/null; then
  echo "[monitor] Port: $PORT @ ${BAUD} baud (Ctrl+A Ctrl+X to exit)"
  picocom -b "$BAUD" "$PORT"
elif command -v screen &>/dev/null; then
  echo "[monitor] Port: $PORT @ ${BAUD} baud (Ctrl+A K to exit)"
  sudo screen "$PORT" "$BAUD"
elif command -v minicom &>/dev/null; then
  echo "[monitor] Port: $PORT @ ${BAUD} baud (Ctrl+A X to exit)"
  sudo minicom -D "$PORT" -b "$BAUD"
else
  echo "[monitor] No serial monitor found. Install one: sudo apt install python3-serial"
  exit 1
fi
