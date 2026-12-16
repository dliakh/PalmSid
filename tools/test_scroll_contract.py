"""Contract tests for Palm OS scrollbar event handling."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAINFORM = ROOT / "src" / "mainform.c"
NOTEFORM = ROOT / "src" / "noteform.c"
UIHELP = ROOT / "src" / "uihelp.c"
UIHELP_H = ROOT / "src" / "uihelp.h"
RCP = ROOT / "src" / "app.rcp"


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


def case_body(function_text, case_label):
    marker = "case %s:" % case_label
    start = function_text.find(marker)
    if start < 0:
        raise AssertionError("missing case %s" % case_label)
    next_case = function_text.find("case ", start + len(marker))
    default = function_text.find("default:", start + len(marker))
    end = len(function_text)
    if next_case >= 0:
        end = next_case
    if default >= 0 and default < end:
        end = default
    return function_text[start:end]


class ScrollContractTests(unittest.TestCase):
    def test_scrollbar_repeat_events_continue_palm_os_tracking(self):
        for path, name in (
            (MAINFORM, "PSMainFormHandleEvent"),
            (NOTEFORM, "PSNoteFormHandleEvent"),
        ):
            body = function_body(path, name)
            repeat = case_body(body, "sclRepeatEvent")
            self.assertIn("SclHandleEvent(", repeat)

    def test_note_scrollbar_scrolls_by_lines_not_character_offsets(self):
        handler = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        repeat = case_body(handler, "sclRepeatEvent")
        self.assertNotIn("FldSetScrollPosition(", repeat)
        helper = function_body(UIHELP, "PSScrollBodyToLine")
        self.assertIn("FldScrollField(", helper)
        self.assertNotIn("FldSetScrollPosition(", helper)

    def test_note_scrollbar_is_hidden_when_note_fits(self):
        helper = function_body(UIHELP, "PSUpdateBodyScrollBar")
        self.assertRegex(helper, r"maxValue\s*>\s*0")
        self.assertIn("PSSetBodyScrollBarVisible(", helper)
        visibility = function_body(UIHELP, "PSSetBodyScrollBarVisible")
        self.assertIn("FrmHideObject(", visibility)
        self.assertIn("FrmShowObject(", visibility)

    def test_note_form_handles_hardware_keys_and_edit_notifications(self):
        handler = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        self.assertIn("case keyDownEvent:", handler)
        self.assertIn("case fldChangedEvent:", handler)
        header = UIHELP_H.read_text(encoding="utf-8")
        self.assertIn("PSScrollBodyToLine(", header)
        self.assertIn("PSScrollBodyByLines(", header)

    def test_note_body_field_declares_scrollbar_for_fld_changed_events(self):
        rcp = strip_comments(RCP.read_text(encoding="utf-8"))
        match = re.search(r"^\s*FIELD\s+ID\s+NoteBodyField\b.*$",
                          rcp, re.MULTILINE)
        self.assertIsNotNone(match)
        self.assertIn("HASSCROLLBAR", match.group(0))


if __name__ == "__main__":
    unittest.main()
