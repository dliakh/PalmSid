"""Build-contract tests: keep UI code off undocumented Palm OS internals."""

import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAKEFILE = ROOT / "Makefile"
SOURCE_DIR = ROOT / "src"


class BuildContractTests(unittest.TestCase):
    def test_makefile_does_not_enable_list_internals(self):
        text = MAKEFILE.read_text(encoding="utf-8")
        self.assertNotIn("ALLOW_ACCESS_TO_INTERNALS_OF_LISTS", text)

    def test_sources_do_not_touch_list_internals(self):
        offenders = []
        for path in sorted(SOURCE_DIR.glob("*.[ch]")):
            text = path.read_text(encoding="utf-8")
            if "hasScrollBar" in text:
                offenders.append(str(path.relative_to(ROOT)))
        self.assertEqual(offenders, [])

    def test_core_interfaces_do_not_include_palm_os_sdk_header(self):
        offenders = []
        for path in sorted(SOURCE_DIR.glob("*.h")):
            text = path.read_text(encoding="utf-8")
            if "#include <PalmOS.h>" in text or '#include "PalmOS.h"' in text:
                offenders.append(str(path.relative_to(ROOT)))
        self.assertEqual(offenders, [])


if __name__ == "__main__":
    unittest.main()
