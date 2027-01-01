#!/usr/bin/env bash
# One-command build for Wall-E AI firmware (mochan-v2, Xiaozhi v2.8.1).
# Prerequisite: ESP-IDF release/v6.1, environment sourced:
#   source /path/to/esp-idf/export.sh
# Outputs in dist/: wall-e-v2.8.1-full.bin   (USB flash @ 0x0)
#                   wall-e-v2.8.1-ota.bin    (local OTA "flash program")
#                   assets-bundlefs-v3.bin   (local OTA "flash assets" / flash @ 0x600000)
set -euo pipefail
cd "$(dirname "$0")"
if ! command -v idf.py >/dev/null 2>&1; then
  echo "ESP-IDF not found. Install ESP-IDF release/v6.1, then:" >&2
  echo "  source /path/to/esp-idf/export.sh" >&2
  echo "  ./build.sh" >&2
  exit 1
fi
python3 scripts/build.py mochan-v2 --name mochan-v2
python3 scripts/pack_bundlefs_assets.py
mkdir -p dist
cp build/xiaozhi.bin dist/wall-e-v2.8.1-ota.bin
cp assets/assets-bundlefs-v3.bin dist/assets-bundlefs-v3.bin
python3 -m esptool --chip esp32s3 merge-bin \
  -o dist/wall-e-v2.8.1-full.bin \
  --flash-mode dio --flash-size 8MB --flash-freq 80m \
  0x0 build/bootloader/bootloader.bin \
  0x8000 build/partition_table/partition-table.bin \
  0xd000 build/ota_data_initial.bin \
  0x20000 build/xiaozhi.bin \
  0x600000 assets/assets-bundlefs-v3.bin
echo "Done:"
ls -lh dist/
