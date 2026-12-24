import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAKEFILE = ROOT / "Makefile"


class MakefileTests(unittest.TestCase):
    def test_host_test_recipes_disable_multichar_warnings(self):
        recipes = [
            line.strip()
            for line in MAKEFILE.read_text(encoding="utf-8").splitlines()
            if "$(HOST_CC)" in line
        ]
        self.assertTrue(recipes)
        for recipe in recipes:
            self.assertIn("-Wno-multichar", recipe)

    def test_device_headers_track_navigation_headers(self):
        lines = MAKEFILE.read_text(encoding="utf-8").splitlines()
        headers = [
            line for line in lines if line.startswith("HEADERS :=")
        ]
        self.assertEqual(len(headers), 1)
        self.assertIn("src/navkeys.h", headers[0].split())
        self.assertIn("src/nav_ids.h", headers[0].split())

    def test_host_test_prerequisites_track_nav_ids_header(self):
        lines = MAKEFILE.read_text(encoding="utf-8").splitlines()
        targets = [
            line for line in lines
            if line.startswith("$(BUILD_DIR)/test_")
        ]
        self.assertTrue(targets)
        for line in targets:
            self.assertIn("src/nav_ids.h", line.split())


if __name__ == "__main__":
    unittest.main()
