import pathlib
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]


class SourceTest(unittest.TestCase):
    def test_provenance_and_license(self):
        source = (ROOT / "SOURCE.md").read_text()
        license_text = (ROOT / "LICENSE").read_text()
        self.assertIn("1d2564a20b09ae26bd4d435304de55bf24fab3f1", source)
        self.assertIn("GNU GENERAL PUBLIC LICENSE", license_text)
        self.assertIn("Version 3", license_text)

    def test_default_build_has_no_flash(self):
        build = (ROOT / "firmware/build.sh").read_text()
        self.assertIn('case "${1:-build}"', build)
        self.assertNotIn("flash_usb_full", build)
        self.assertNotIn("dfu-util", build)


if __name__ == "__main__":
    unittest.main()
