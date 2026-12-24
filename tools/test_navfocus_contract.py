"""Contract tests for runtime-gated 5-way object focus handoff."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
NAVFOCUS = SRC / "navfocus.c"
NAVFOCUS_H = SRC / "navfocus.h"
MAINFORM = SRC / "mainform.c"
NOTEFORM = SRC / "noteform.c"


def strip_comments(text):
    return re.sub(r"/\*.*?\*/", "", text, flags=re.S)


def function_body(path, name):
    text = strip_comments(path.read_text(encoding="utf-8"))
    pattern = (
        r"(?:^|\n)\s*(?:static\s+)?[A-Za-z_][A-Za-z0-9_ \t*]*\b"
        + re.escape(name)
        + r"\s*\([^;{]*\)\s*\{"
    )
    match = re.search(pattern, text)
    if match is None:
        raise AssertionError("function %s not found in %s" % (name, path.name))
    start = match.end() - 1
    depth = 0
    for index in range(start, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[start : index + 1]
    raise AssertionError("unterminated function %s in %s" % (name, path.name))


class NavFocusContractTests(unittest.TestCase):
    def test_navfocus_header_declares_supported_and_take_focus(self):
        text = NAVFOCUS_H.read_text(encoding="utf-8")
        self.assertRegex(text, r"\bBoolean\s+PSNavFocusSupported\s*\(\s*void\s*\)\s*;")
        self.assertRegex(
            text,
            r"\bBoolean\s+PSNavFocusObject\s*\(\s*FormType\s*\*\s*formP\s*,"
            r"\s*UInt16\s+objectID\s*\)\s*;",
        )

    def test_navfocus_uses_selector_trap_and_feature_gating(self):
        text = strip_comments(NAVFOCUS.read_text(encoding="utf-8"))
        self.assertIn("0xA46F", text)
        self.assertIn("0xA", text)
        self.assertIn("'fway'", text)
        self.assertIn("32", text)
        self.assertIn("FtrGet(", text)
        supported = function_body(NAVFOCUS, "PSNavFocusSupported")
        self.assertGreaterEqual(supported.count("FtrGet("), 2)
        self.assertIn("errNone", supported)

    def test_take_focus_calls_trap_only_when_supported(self):
        body = function_body(NAVFOCUS, "PSNavFocusObject")
        self.assertIn("PSNavFocusSupported()", body)
        guard = body.find("PSNavFocusSupported()")
        trap = body.find("PSNavObjectTakeFocusRaw(")
        self.assertGreater(trap, guard)
        self.assertIn("formP == NULL", body)
        self.assertIn("objectID == 0", body)

    def test_forms_hand_off_object_focus_on_center_in_app_focus(self):
        for path, object_id in (
            (MAINFORM, "MainNoteList"),
            (NOTEFORM, "NoteBodyField"),
        ):
            text = strip_comments(path.read_text(encoding="utf-8"))
            self.assertRegex(text, r'#\s*include\s*["<]navfocus\.h[">]')
            body = function_body(
                path,
                "PSMainFormHandleEvent" if path == MAINFORM else "PSNoteFormHandleEvent",
            )
            self.assertRegex(
                body,
                r"!\s*sObjectFocus[^;]*PS_NAV_KEY_CENTER|"
                r"PS_NAV_KEY_CENTER[^;]*!\s*sObjectFocus",
            )
            self.assertIn("PSNavFocusObject(", body)
            self.assertIn(object_id, body)


if __name__ == "__main__":
    unittest.main()
