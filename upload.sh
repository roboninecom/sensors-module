#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"
TOOLS_DIR="$SCRIPT_DIR/tools"
ACLI="$TOOLS_DIR/arduino-cli"
ACLI_CONFIG="$SCRIPT_DIR/arduino-cli.yaml"

PORT=""
SKIP_BUILD=0

# ---------------------------------------------------------------------------
# Parse flags
# ---------------------------------------------------------------------------
for arg in "$@"; do
  case "$arg" in
    --no-build)  SKIP_BUILD=1 ;;
    --port=*)    PORT="${arg#--port=}" ;;
    *)           echo "Unknown argument: $arg"; exit 1 ;;
  esac
done

# ---------------------------------------------------------------------------
# Build
# ---------------------------------------------------------------------------
if [ "$SKIP_BUILD" = "0" ]; then
  bash "$SCRIPT_DIR/build.sh"
fi

# Read FQBN from build.sh (re-source the board selection block)
# Inline the same board logic so upload uses the same FQBN as build.
# BOARD="nano_esp32" # keep in sync with build.sh
BOARD="xiao_c6"

if [ "$BOARD" = "nano_esp32" ]; then
  FQBN="arduino:esp32:nano_nora"
elif [ "$BOARD" = "xiao_c6" ]; then
  FQBN="esp32:esp32:XIAO_ESP32C6"
else
  echo "[upload] Unknown BOARD: $BOARD"; exit 1
fi

# ---------------------------------------------------------------------------
# Upload via arduino-cli
# ---------------------------------------------------------------------------
if [ -z "$PORT" ]; then
  PORT=$(ls /dev/ttyACM* /dev/ttyUSB* 2>/dev/null | head -1 || true)
  [ -z "$PORT" ] && { echo "[upload] No serial port found. Connect the board and try again."; exit 1; }
  echo "[upload] Auto-detected port: $PORT"
fi

echo "[upload] Port: $PORT"
echo "[upload] FQBN: $FQBN"
echo "[upload] Uploading..."

"$ACLI" upload \
  --config-file "$ACLI_CONFIG" \
  --fqbn "$FQBN" \
  --port "$PORT" \
  --input-dir "$BUILD_DIR"

echo "$PORT" > "$SCRIPT_DIR/latest.port"
echo "[upload] Done."
