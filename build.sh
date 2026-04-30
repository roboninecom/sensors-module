#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SKETCH="$SCRIPT_DIR/main"
BUILD_DIR="$SCRIPT_DIR/build"
TOOLS_DIR="$SCRIPT_DIR/tools"
ACLI="$TOOLS_DIR/arduino-cli"
ACLI_CONFIG="$SCRIPT_DIR/arduino-cli.yaml"

# ---------------------------------------------------------------------------
# Board selection
# Uncomment the board you want to build for.
# ---------------------------------------------------------------------------

# BOARD="nano_esp32" # Arduino Nano ESP32 (ESP32-S3)
BOARD="xiao_c6"      # Seeed XIAO ESP32-C6

# ---------------------------------------------------------------------------
if [ "$BOARD" = "nano_esp32" ]; then
  FQBN="arduino:esp32:nano_nora"
  PLATFORM="arduino:esp32"
  PLATFORM_URL=""
  BUILD_FLAGS=()
elif [ "$BOARD" = "xiao_c6" ]; then
  FQBN="esp32:esp32:XIAO_ESP32C6"
  PLATFORM="esp32:esp32"
  PLATFORM_URL="https://espressif.github.io/arduino-esp32/package_esp32_index.json"
  BUILD_FLAGS=()
else
  echo "[build] Unknown BOARD: $BOARD"; exit 1
fi

ARDUINO_DATA="${ARDUINO_DATA:-$HOME/.arduino15}"

# ---------------------------------------------------------------------------
# Bootstrap: download arduino-cli if missing
# ---------------------------------------------------------------------------
if [ ! -x "$ACLI" ]; then
  echo "[build] Downloading arduino-cli..."
  mkdir -p "$TOOLS_DIR"
  curl -fsSL https://downloads.arduino.cc/arduino-cli/arduino-cli_latest_Linux_64bit.tar.gz \
    | tar -xz -C "$TOOLS_DIR" arduino-cli
fi

# ---------------------------------------------------------------------------
# Write a config that points arduino-cli at the existing Arduino data dir
# ---------------------------------------------------------------------------
cat > "$ACLI_CONFIG" << EOF
directories:
  data: $ARDUINO_DATA
  downloads: $ARDUINO_DATA/staging
  user: $HOME/Arduino
EOF

# ---------------------------------------------------------------------------
# Ensure the platform is installed
# ---------------------------------------------------------------------------
if ! "$ACLI" --config-file "$ACLI_CONFIG" core list 2>/dev/null | grep -q "$PLATFORM"; then
  echo "[build] Installing $PLATFORM platform..."
  if [ -n "$PLATFORM_URL" ]; then
    "$ACLI" --config-file "$ACLI_CONFIG" core update-index \
      --additional-urls "$PLATFORM_URL"
    "$ACLI" --config-file "$ACLI_CONFIG" core install "$PLATFORM" \
      --additional-urls "$PLATFORM_URL"
  else
    "$ACLI" --config-file "$ACLI_CONFIG" core update-index
    "$ACLI" --config-file "$ACLI_CONFIG" core install "$PLATFORM"
  fi
fi

# ---------------------------------------------------------------------------
# Parse flags
# ---------------------------------------------------------------------------
OPTIMIZE=0
PASSTHROUGH_ARGS=()
for arg in "$@"; do
  if [ "$arg" = "--optimize" ]; then
    OPTIMIZE=1
  else
    PASSTHROUGH_ARGS+=("$arg")
  fi
done

# ---------------------------------------------------------------------------
# Compile
# ---------------------------------------------------------------------------
mkdir -p "$BUILD_DIR"

OPTIMIZE_FLAGS=()
if [ "$OPTIMIZE" = "1" ]; then
  echo "[build] Optimizations enabled: LTO + NDEBUG"
  OPTIMIZE_FLAGS=(
    --build-property "compiler.c.extra_flags=-flto -DNDEBUG"
    --build-property "compiler.cpp.extra_flags=-flto -DNDEBUG"
    --build-property "compiler.c.elf.extra_flags=-flto"
  )
fi

echo "[build] Compiling $FQBN..."
"$ACLI" compile \
  --config-file "$ACLI_CONFIG" \
  --fqbn "$FQBN" \
  --build-path "$BUILD_DIR" \
  "${BUILD_FLAGS[@]}" \
  "${OPTIMIZE_FLAGS[@]}" \
  "$SKETCH" \
  "${PASSTHROUGH_ARGS[@]}"

echo "[build] Done. Binaries in $BUILD_DIR/"
