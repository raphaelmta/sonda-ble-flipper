import importlib.util
import unittest
from pathlib import Path

path = Path(__file__).resolve().parents[1] / 'tools/marauder_usb_import.py'
spec = importlib.util.spec_from_file_location('marauder_usb_import', path)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class MarauderImportTest(unittest.TestCase):
    def test_extended_frame_filter(self):
        payload = bytes.fromhex('020102150953656E736F722064652062616E63616461203031')
        body = 'SB1,02,C0FFEE123456,01,02,01,01,7F,B0,00,0019,0019,' + payload.hex().upper()
        line = body + f'*{module.crc16(body):04X}'
        parsed = module.parse_frame(line)
        self.assertIsNotNone(parsed)
        self.assertEqual(parsed[0], 'C0FFEE123456')
        self.assertEqual(parsed[2] & 1, 0)
        self.assertEqual(module.ad_name(parsed[3]), 'Sensor de bancada 01')
        self.assertIsNone(module.parse_frame(line[:-1] + '0'))


if __name__ == '__main__':
    unittest.main()
