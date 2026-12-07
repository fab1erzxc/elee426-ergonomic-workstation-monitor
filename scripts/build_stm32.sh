#!/usr/bin/env bash
set -euo pipefail

export PATH="$HOME/.local/bin:$PATH"
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
STAGING_DIR="$ROOT_DIR/build/sketch"

rm -rf "$STAGING_DIR"
mkdir -p "$STAGING_DIR"

cp "$ROOT_DIR/sketch.ino" "$ROOT_DIR"/*.c "$ROOT_DIR"/*.h "$STAGING_DIR/"

arduino-cli compile \
  --fqbn STMicroelectronics:stm32:GenF1:pnum=BLUEPILL_F103C8 \
  --warnings all \
  --output-dir "$ROOT_DIR/build" \
  "$STAGING_DIR"

echo "Built STM32 firmware artifacts:"
ls -lh "$ROOT_DIR/build/sketch.ino.bin" "$ROOT_DIR/build/sketch.ino.elf"
