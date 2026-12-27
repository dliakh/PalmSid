"""Contract tests for 5-way focus alignment on MainForm, NoteForm, and modals."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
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


def if_statements(body):
    statements = []
    for match in re.finditer(r"\bif\s*\(", body):
        start = match.end()
        depth = 1
        index = start
        while index < len(body) and depth > 0:
            if body[index] == "(":
                depth += 1
            elif body[index] == ")":
                depth -= 1
            index += 1
        if depth != 0:
            continue
        condition = body[start : index - 1]
        remainder = body[index:]
        block_start = remainder.find("{")
        if block_start < 0:
            statements.append((condition, "", match.start()))
            continue
        block_start += index
        depth = 0
        block_end = block_start
        for block_index in range(block_start, len(body)):
            if body[block_index] == "{":
                depth += 1
            elif body[block_index] == "}":
                depth -= 1
                if depth == 0:
                    block_end = block_index + 1
                    break
        statements.append(
            (condition, body[block_start:block_end], match.start())
        )
    return statements


def if_conditions(body):
    return [condition for condition, _block, _index in if_statements(body)]


def event_section(body, case_label, next_labels):
    match = re.search(r"\bcase\s+" + re.escape(case_label) + r"\s*:", body)
    if match is None:
        raise AssertionError("case %s not found" % case_label)
    start = match.end()
    end = len(body)
    for label in next_labels:
        next_match = re.search(
            r"\bcase\s+" + re.escape(label) + r"\s*:", body[start:]
        )
        if next_match is not None:
            candidate = start + next_match.start()
            if candidate < end:
                end = candidate
    return body[start:end]


class MainFormFocusAlignmentContractTests(unittest.TestCase):
    def keydown_left_exit(self):
        body = function_body(MAINFORM, "PSMainFormHandleEvent")
        section = event_section(body, "keyDownEvent", ["sclRepeatEvent"])
        for condition, block, index in if_statements(section):
            if (
                "sObjectFocus" in condition
                and "sFocusedObject == MainNoteList" in condition
                and "PS_NAV_KEY_LEFT" in condition
            ):
                return section, condition, block, index
        self.fail("MainForm Left exit condition not found")

    def test_mainform_left_on_note_list_exits_object_focus(self):
        _section, _condition, block, _index = self.keydown_left_exit()
        self.assertIn("PSNavIsRepeat(", block)
        self.assertIn("return true", block)
        self.assertIn("sObjectFocus = false", block)
        self.assertIn("sFocusedObject = 0", block)
        self.assertRegex(
            block,
            r"PSNavReleaseFocus\s*\(\s*formP\s*,\s*MainNoteList\s*\)",
        )
        for forbidden in (
            "PSOpenNote(",
            "PSDeleteListSelection(",
            "PSActivateMainListRow(",
            "PSSelectMainRow(",
            "PSScrollMainList(",
        ):
            self.assertNotIn(forbidden, block)
        self.assertNotIn("gMainHasSelection", block)
        self.assertNotIn("gMainSelectedIndex", block)

    def test_mainform_left_exit_is_before_generic_focus_fallthrough(self):
        section, condition, _block, index = self.keydown_left_exit()
        self.assertIn("MainNoteList", condition)
        fallthrough = section.find("if (sObjectFocus && navEvent)")
        self.assertGreaterEqual(fallthrough, 0)
        self.assertLess(index, fallthrough)

    def test_mainform_left_exit_consumes_repeat_before_action(self):
        _section, _condition, block, _index = self.keydown_left_exit()
        repeat = block.find("PSNavIsRepeat(")
        clear = block.find("sObjectFocus = false")
        release = block.find("PSNavReleaseFocus(")
        self.assertGreaterEqual(repeat, 0)
        self.assertGreater(clear, repeat)
        self.assertGreater(release, repeat)


if __name__ == "__main__":
    unittest.main()
