#!/bin/sh
# host tests: compile the app's logic against the mocks in tools/screenshots/mock
set -e
cd "$(dirname "$0")/.."
CC=${CC:-cc}
FLAGS="-O1 -Wall -Wextra -Wno-unused-parameter -I tools/screenshots/mock -I flipper"
OUT=${TMPDIR:-/tmp}

$CC $FLAGS tools/adv_test.c flipper/adv.c flipper/vendor.c -o "$OUT/adv_test"
$CC $FLAGS tools/input_test.c flipper/input.c flipper/target_profile.c -o "$OUT/input_test"
$CC $FLAGS tools/gatt_event_test.c flipper/gatt_event.c -o "$OUT/gatt_event_test"
"$OUT/adv_test"
"$OUT/input_test"
"$OUT/gatt_event_test"
$CC $FLAGS tools/gatt_write_test.c flipper/gatt_proc.c -o "$OUT/gatt_write_test"
"$OUT/gatt_write_test"
$CC $FLAGS tools/gatt_pairing_test.c flipper/gatt_pairing.c -o "$OUT/gatt_pairing_test"
"$OUT/gatt_pairing_test"
$CC $FLAGS tools/target_profile_test.c flipper/target_profile.c -o "$OUT/target_profile_test"
"$OUT/target_profile_test"
$CC $FLAGS tools/scan_queue_test.c flipper/scan_queue.c -o "$OUT/scan_queue_test"
$CC $FLAGS tools/scan_core_test.c flipper/scan_core.c flipper/adv.c -o "$OUT/scan_core_test"
$CC $FLAGS tools/scan_radio_test.c flipper/scan.c flipper/scan_queue.c flipper/scan_core.c flipper/adv.c flipper/marauder_wire.c -o "$OUT/scan_radio_test"
"$OUT/scan_queue_test"
"$OUT/scan_core_test"
"$OUT/scan_radio_test"
$CC $FLAGS tools/assessment_test.c flipper/assessment.c -o "$OUT/assessment_test"
$CC $FLAGS tools/digest_test.c flipper/digest.c -o "$OUT/digest_test"
"$OUT/assessment_test"
"$OUT/digest_test"
$CC $FLAGS tools/report_test.c flipper/report.c -o "$OUT/report_test"
"$OUT/report_test"
$CC $FLAGS tools/marauder_wire_test.c flipper/marauder_wire.c -o "$OUT/marauder_wire_test"
"$OUT/marauder_wire_test"
