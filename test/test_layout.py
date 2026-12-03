import pathlib
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
CHECK = ROOT / 'firmware' / 'check_layout.py'

class LayoutTest(unittest.TestCase):
    def run_check(self, size):
        with tempfile.TemporaryDirectory() as tmp:
            image = pathlib.Path(tmp) / 'firmware.bin'
            image.write_bytes(b'X' * size)
            return subprocess.run([sys.executable, str(CHECK), str(image), '0xC5000'], capture_output=True, text=True)

    def test_rejects_overlap_with_radio(self):
        result = self.run_check(0xC5001)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('overlap', result.stderr.lower())

    def test_accepts_image_ending_before_radio(self):
        result = self.run_check(0xC5000)
        self.assertEqual(result.returncode, 0, result.stderr)
