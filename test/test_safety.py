import pathlib
import re
import unittest

FLIPPER = pathlib.Path(__file__).resolve().parents[1] / "flipper"


class SafetyTest(unittest.TestCase):
    def test_scan_mode_is_forwarded(self):
        scan = (FLIPPER / "scan.c").read_text()
        self.assertIn("mode == BleScanActive", scan)
        self.assertIn("BleScanMode mode", scan)
        input_source = (FLIPPER / "input.c").read_text()
        self.assertIn("m->screen == BleScreenMode", input_source)
        self.assertIn("event->key == InputKeyOk", input_source)

    def test_write_requires_local_review_and_ready_link(self):
        source = (FLIPPER / "input.c").read_text()
        self.assertIn("BleScreenWriteEdit", source)
        self.assertIn("BleScreenWriteConfirm", source)
        self.assertIn("event->type == InputTypeLong", source)
        self.assertIn("m->screen == BleScreenWriteConfirm", source)
        self.assertIn("m->gatt.state == BleGattStateReady", source)
        self.assertIn("ble_gatt_write(app->gatt, m->write_bytes", source)
        self.assertIn("ble_gatt_write_descriptor(app->gatt, m->write_handle", source)
        self.assertIn("clear_write(m); m->screen = BleScreenValue", source)
        procedures = (FLIPPER / "gatt_proc.c").read_text()
        self.assertIn("info->state != BleGattStateReady", procedures)
        self.assertIn("len > BLE_GATT_WRITE_MAX", procedures)

    def test_connection_requires_confirmation(self):
        source = (FLIPPER / "input.c").read_text()
        self.assertIn("BleScreenConfirm", source)
        self.assertIn("!confirm_target(app)", source)
        self.assertIn("ble_gatt_connect(app->gatt, &m->peer)", source)
        self.assertIn("m->peer.addr_type != app->selected_addr_type", source)

    def test_auto_connection_requires_saved_exact_profile(self):
        source = (FLIPPER / "input.c").read_text()
        self.assertIn("BleScreenAutoConfirm", source)
        self.assertIn("ble_target_profile_set(&app->auto_target", source)
        scanner = (FLIPPER / "ble_scanner.c").read_text()
        self.assertIn("ble_target_profile_matches(&app->auto_target", scanner)
        self.assertIn("ble_scan_stop(app->scan)", scanner)
        self.assertIn("app->profile_save_requested", scanner)

    def test_bulk_read_requires_confirmation_and_has_stop_paths(self):
        source = (FLIPPER / "input.c").read_text()
        self.assertIn("BleScreenDumpConfirm", source)
        self.assertIn("BleScreenDumpProgress", source)
        self.assertIn("m->dump_active = false", source)
        scanner = (FLIPPER / "ble_scanner.c").read_text()
        self.assertIn("DUMP_MAX_OBSERVATIONS 128", scanner)
        self.assertIn("DUMP_ITEM_TIMEOUT_MS", scanner)
        self.assertIn("m->gatt.chars[app->dump_char].props & BLE_GATT_PROP_READ", scanner)
        self.assertIn("dump_abort(app)", scanner)

    def test_flipper_allocations_are_initialized(self):
        for filename, variable in (("ble_scanner.c", "app"), ("scan.c", "scan"), ("gatt.c", "gatt")):
            source = (FLIPPER / filename).read_text()
            with self.subTest(filename=filename):
                self.assertIn(f"memset({variable}, 0, sizeof(*{variable}))", source)


if __name__ == "__main__":
    unittest.main()
