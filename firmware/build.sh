#!/usr/bin/env bash
# Build only. No flashing, DFU or USB commands live in this script.
set -euo pipefail
# Some GitHub submodules stall over HTTP/2 on this host; keep transfer local
# to this build process rather than changing the user's global Git config.
export GIT_CONFIG_COUNT=1
export GIT_CONFIG_KEY_0=http.version
export GIT_CONFIG_VALUE_0=HTTP/1.1
cd "$(dirname "$0")/.."
ROOT=$PWD
FW="$ROOT/firmware/vendor/momentum"
COMMIT=d3f89dfe2ef6b01839201598e9be1590cba80322
case "${1:-build}" in
  build|firmware|ble-app|nfc-app) ;;
  *) echo "usage: $0 [build|firmware|ble-app|nfc-app]" >&2; exit 2 ;;
esac
if [ ! -d "$FW/.git" ]; then
  git init -q "$FW"
  git -C "$FW" remote add origin https://github.com/Next-Flip/Momentum-Firmware.git
fi
if ! git -C "$FW" cat-file -e "$COMMIT^{commit}" 2>/dev/null; then
  git -C "$FW" fetch -q --depth 1 origin "$COMMIT"
fi
git -C "$FW" checkout -q "$COMMIT"
git -C "$FW" submodule update -q --init --recursive --depth 1
git -C "$FW" apply --reverse --check "$ROOT/firmware/patches/momentum-ble-scan.patch" 2>/dev/null || git -C "$FW" apply "$ROOT/firmware/patches/momentum-ble-scan.patch"
mkdir -p "$FW/applications_user"
ln -sfn "$ROOT/flipper" "$FW/applications_user/ble_scanner"
# Optional companion app: built only when its sources sit next to this repository.
NFC_SRC="$ROOT/../sonda-nfc/flipper"
nfc=()
if [ -d "$NFC_SRC" ]; then
  ln -sfn "$NFC_SRC" "$FW/applications_user/sonda_nfc"
  nfc=(fap_sonda_nfc)
elif [ "${1:-build}" = nfc-app ]; then
  echo "nfc-app: $NFC_SRC not found" >&2; exit 2
fi
cd "$FW"
opts=(COMPACT=1 DEBUG=0 COPRO_STACK_TYPE=ble_full COPRO_STACK_BIN=stm32wb5x_BLE_Stack_full_fw.bin COPRO_OB_DATA=../../ob_full.data)
if [ "${SONDA_EXTENDED:-0}" = 1 ]; then
  opts=(COMPACT=1 DEBUG=0 COPRO_STACK_TYPE=ble_full_ext_adv COPRO_STACK_BIN=stm32wb5x_BLE_Stack_full_extended_fw.bin COPRO_OB_DATA=../../ob_full_extended.data COPRO_DISCLAIMER=--I-understand-what-I-am-doing=yes)
  # Build the CM4 image before packaging. The pinned Momentum image currently
  # overlaps the extended radio image; never emit an installable bad package.
  nice -n 10 ./fbt "${opts[@]}" firmware_all
  python3 "$ROOT/firmware/check_layout.py" build/f7-firmware-C/firmware.bin 0xC5000
fi
case "${1:-build}" in
  build) nice -n 10 ./fbt "${opts[@]}" updater_package fap_ble_scanner ${nfc[@]+"${nfc[@]}"} ;;
  firmware) nice -n 10 ./fbt "${opts[@]}" updater_package ;;
  ble-app) nice -n 10 ./fbt "${opts[@]}" fap_ble_scanner ;;
  nfc-app) nice -n 10 ./fbt "${opts[@]}" fap_sonda_nfc ;;
esac
