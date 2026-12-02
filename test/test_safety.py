import pathlib
import re
import unittest

FLIPPER = pathlib.Path(__file__).resolve().parents[1] / "flipper"


class SafetyTest(unittest.TestCase):
    def test_scan_mode_is_forwarded_without_automatic_connection(self):
        scan = (FLIPPER / "scan.c").read_text()
        self.assertIn("mode == BleScanActive", scan)
        self.assertIn("BleScanMode mode", scan)
        input_source = (FLIPPER / "input.c").read_text()
        self.assertIn("m->screen == BleScreenMode", input_source)
        self.assertIn("event->key == InputKeyOk", input_source)

    def test_no_mutating_routes(self):
        sources = "\n".join(p.read_text() for p in FLIPPER.glob("*.c"))
        for forbidden in (
            "ble_gatt_pair(", "ble_gatt_write(", "ble_gatt_set_notify(",
            "ble_scanner_dump_start(", "OP_WRITE_CHAR_VALUE", "OP_SEND_PAIRING_REQ",
            "OP_WRITE_CHAR_DESC", "OP_AUTHORIZE", "OP_PASS_KEY_RESP",
        ):
            with self.subTest(forbidden=forbidden):
                self.assertNotIn(forbidden, sources)

    def test_connection_requires_confirmation(self):
        source = (FLIPPER / "input.c").read_text()
        self.assertIn("BleScreenConfirm", source)
        self.assertIn("!confirm_target(app)", source)
        self.assertIn("ble_gatt_connect(app->gatt, &m->peer)", source)
        self.assertIn("m->peer.addr_type != app->selected_addr_type", source)

    def test_flipper_allocations_are_initialized(self):
        for filename, variable in (("ble_scanner.c", "app"), ("scan.c", "scan"), ("gatt.c", "gatt")):
            source = (FLIPPER / filename).read_text()
            with self.subTest(filename=filename):
                self.assertIn(f"memset({variable}, 0, sizeof(*{variable}))", source)


if __name__ == "__main__":
    unittest.main()
