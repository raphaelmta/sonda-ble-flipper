import importlib.util
import pathlib
import unittest

PATH = pathlib.Path(__file__).resolve().parents[1] / "tools" / "classic_bridge.py"
spec = importlib.util.spec_from_file_location("classic_bridge", PATH)
bridge = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bridge)


class ClassicBridgeTest(unittest.TestCase):
    def test_only_allowed_classic_addresses_are_reported(self):
        allowed = {"AA:BB:CC:DD:EE:FF"}
        calls = []

        def runner(argv, timeout):
            calls.append(argv)
            if argv[-1] == "info" and argv[0] == "btmgmt":
                return "supported settings: powered br/edr le\n"
            if argv[-2:] == ["find", "-b"]:
                return "dev_found: AA:BB:CC:DD:EE:FF type BR/EDR\nDevice 11:22:33:44:55:66 nearby\n"
            return "Device AA:BB:CC:DD:EE:FF\nName: Test Target\nClass: 0x240404\nUUID: Audio Sink\nPaired: no\n"

        rows = bridge.collect(allowed, 0, 2, runner)
        self.assertEqual(len(rows), 2)
        self.assertEqual(rows[1]["address"], "AA:BB:CC:DD:EE:FF")
        self.assertEqual(rows[1]["class_of_device"], "0x240404")
        self.assertEqual(rows[1]["service_uuids"], ["Audio Sink"])
        self.assertEqual(sum(1 for cmd in calls if cmd[0] == "bluetoothctl"), 1)

    def test_rejects_non_classic_adapter(self):
        with self.assertRaises(bridge.ClassicError):
            bridge.collect({"AA:BB:CC:DD:EE:FF"}, 0, 2, lambda a, t: "le only")

    def test_rejects_untrusted_address_as_argument(self):
        with self.assertRaises(Exception):
            bridge.allowed_mac("AA:BB:CC:DD:EE:FF;echo bad")


if __name__ == "__main__":
    unittest.main()
