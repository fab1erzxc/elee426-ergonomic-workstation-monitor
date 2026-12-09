#!/usr/bin/env bash
set -euo pipefail

export PATH="$HOME/.local/bin:$PATH"
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
STAGING_DIR="$ROOT_DIR/build/sketch"

PINNED_ARDUINO_CLI_VERSION="1.6.0"
PINNED_PROFILE="bluepill"

if ! command -v arduino-cli >/dev/null 2>&1; then
  echo "Error: arduino-cli not found in PATH (expected v${PINNED_ARDUINO_CLI_VERSION})." >&2
  exit 1
fi

ACTUAL_CLI_VERSION="$(arduino-cli version | sed -n 's/.*Version:[[:space:]]*\([^[:space:]]*\).*/\1/p')"
if [[ -n "$ACTUAL_CLI_VERSION" && "$ACTUAL_CLI_VERSION" != "$PINNED_ARDUINO_CLI_VERSION" ]]; then
  echo "Warning: arduino-cli ${ACTUAL_CLI_VERSION} found (pinned: ${PINNED_ARDUINO_CLI_VERSION})." >&2
fi

rm -rf "$STAGING_DIR"
mkdir -p "$STAGING_DIR"

cp "$ROOT_DIR/sketch.ino" "$ROOT_DIR/sketch.yaml" "$ROOT_DIR"/*.c "$ROOT_DIR"/*.h "$STAGING_DIR/"

arduino-cli compile \
  --profile "$PINNED_PROFILE" \
  --warnings all \
  --output-dir "$ROOT_DIR/build" \
  "$STAGING_DIR"

echo "Built STM32 firmware artifacts:"
ls -lh "$ROOT_DIR/build/sketch.ino.bin" "$ROOT_DIR/build/sketch.ino.elf"
