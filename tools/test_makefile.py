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


if __name__ == "__main__":
    unittest.main()
