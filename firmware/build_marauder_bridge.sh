#!/usr/bin/env bash
# Build-only BLE5 bridge firmware for the Marauder Mini v3's ESP32-C5.
set -euo pipefail
cd "$(dirname "$0")/.."
CLI=${ARDUINO_CLI:-arduino-cli}
command -v "$CLI" >/dev/null || { echo 'arduino-cli is required' >&2; exit 2; }
LIB=firmware/vendor/marauder-libs/NimBLE-Arduino
mkdir -p firmware/vendor/marauder-libs
[ -d "$LIB" ] || git clone --depth 1 --branch 2.3.8 https://github.com/h2zero/NimBLE-Arduino.git "$LIB"
mkdir -p dist/marauder-bridge
"$CLI" compile --fqbn 'esp32:esp32:esp32c5:FlashSize=8M,PartitionScheme=default_8MB,PSRAM=enabled' \
  --libraries firmware/vendor/marauder-libs \
  --build-property 'compiler.cpp.extra_flags=-DCONFIG_BT_NIMBLE_EXT_ADV=1' \
  --build-property 'compiler.c.extra_flags=-DCONFIG_BT_NIMBLE_EXT_ADV=1' \
  --output-dir dist/marauder-bridge \
  firmware/sonda_marauder_bridge
