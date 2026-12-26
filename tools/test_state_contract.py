"""Contract tests for app-state persistence and active-note flushing."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
UISTATE = ROOT / "src" / "uistate.c"
UISTATE_H = ROOT / "src" / "uistate.h"
NOTESESSION = ROOT / "src" / "notesession.c"
NOTESESSION_H = ROOT / "src" / "notesession.h"
NOTEFORM = ROOT / "src" / "noteform.c"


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


def if_conditions(body):
    conditions = []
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
        if depth == 0:
            conditions.append(body[start : index - 1])
    return conditions


class FreshNoteTrackingContractTests(unittest.TestCase):
    def test_g_note_fresh_is_declared_and_defined(self):
        header = strip_comments(UISTATE_H.read_text(encoding="utf-8"))
        source = strip_comments(UISTATE.read_text(encoding="utf-8"))
        self.assertRegex(header, r"\bextern\s+Boolean\s+gNoteFresh\s*;")
        self.assertRegex(source, r"\bBoolean\s+gNoteFresh\s*=\s*false\s*;")

    def test_load_note_clears_fresh_flag_before_success(self):
        body = function_body(NOTESESSION, "PSLoadNote")
        clear = body.find("gNoteFresh = false")
        self.assertGreater(clear, -1)
        self.assertLess(clear, body.find("return true;"))

    def test_new_note_marks_fresh_after_opening_record(self):
        body = function_body(NOTEFORM, "PSNewNote")
        open_call = body.find("PSOpenNote(")
        mark = body.find("gNoteFresh = true")
        self.assertGreater(open_call, -1)
        self.assertGreater(mark, -1)
        self.assertLess(open_call, mark)

    def test_save_current_clears_fresh_only_on_success(self):
        body = function_body(NOTESESSION, "PSSaveCurrent")
        match = re.search(
            r"if\s*\(\s*err\s*==\s*errNone\s*\)\s*\{[^}]*gNoteFresh\s*=\s*false\s*;",
            body,
            re.S,
        )
        self.assertIsNotNone(match)

    def test_delete_current_clears_fresh_after_delete(self):
        body = function_body(NOTEFORM, "PSDeleteCurrent")
        delete = body.find("PSDBDeleteNote(")
        clear = body.find("gNoteFresh = false")
        self.assertGreater(delete, -1)
        self.assertGreater(clear, delete)


class FlushActiveNoteContractTests(unittest.TestCase):
    def flush_body(self):
        return function_body(NOTESESSION, "PSFlushActiveNote")

    def test_flush_result_enum_and_signature_are_declared(self):
        header = strip_comments(NOTESESSION_H.read_text(encoding="utf-8"))
        self.assertRegex(
            header,
            r"typedef\s+enum\s+PSFlushResultTag\s*\{[^}]*"
            r"PS_FLUSH_NONE\s*=\s*0[^}]*"
            r"PS_FLUSH_SAVED\s*=\s*1[^}]*"
            r"PS_FLUSH_DRAFT\s*=\s*2[^}]*"
            r"PS_FLUSH_DELETED\s*=\s*3[^}]*"
            r"\}\s*PSFlushResult\s*;",
        )
        self.assertRegex(
            header,
            r"\bPSFlushResult\s+PSFlushActiveNote\s*\(\s*Boolean\s+allowDelete\s*,"
            r"\s*Char\s*\*\s*titleBuf\s*,\s*UInt16\s+titleCap\s*\)\s*;",
        )
        source = strip_comments(NOTESESSION.read_text(encoding="utf-8"))
        self.assertRegex(
            source,
            r"\bPSFlushResult\s+PSFlushActiveNote\s*\(\s*Boolean\s+allowDelete\s*,"
            r"\s*Char\s*\*\s*titleBuf\s*,\s*UInt16\s+titleCap\s*\)\s*\{",
        )

    def test_flush_uses_required_helpers_and_raises_no_alerts(self):
        body = self.flush_body()
        for token in (
            "PSReadField(",
            "gNoteFresh",
            "PSDBGetTitle(",
            "PSDBDeleteNote(",
            "PSDBSaveBody(",
            "PSEngValidateTitle(",
            "PSDBFindByTitle(",
            "PSDBSaveNote(",
        ):
            self.assertIn(token, body)
        for forbidden in ("PSShowError", "FrmAlert", "FrmCustomAlert"):
            self.assertNotIn(forbidden, body)

    def test_flush_without_active_note_returns_none(self):
        body = self.flush_body()
        self.assertIn("FrmGetActiveFormID()", body)
        self.assertIn("NoteForm", body)
        self.assertIn("gCurrentValid", body)
        self.assertIn("titleBuf[0] = '\\0'", body)
        prefix = body[: body.find("PSReadField(")]
        self.assertIn("PS_FLUSH_NONE", prefix)

    def test_flush_delete_branch_requires_fresh_empty_note_and_clears_state(self):
        body = self.flush_body()
        delete = body.find("PSDBDeleteNote(")
        self.assertGreater(delete, -1)
        before = body[:delete]
        for condition in (
            "allowDelete",
            "gNoteFresh",
            "gNewBody[0] == '\\0'",
            "PSDBGetTitle(",
            "gNewTitle[0] == '\\0'",
            "StrCompare(",
        ):
            self.assertIn(condition, before)
        self.assertRegex(before, r"StrCompare\s*\(\s*gNewTitle\s*,")
        after = body[delete:]
        for assignment in (
            "gCurrentValid = false",
            "gTitle[0] = '\\0'",
            "gBody[0] = '\\0'",
            "gNoteFresh = false",
            "gMainHasSelection = false",
            "gMainSelectedIndex = 0",
        ):
            self.assertIn(assignment, after)
        self.assertIn("PS_FLUSH_DELETED", after)

    def test_flush_valid_title_branch_checks_before_saving(self):
        body = self.flush_body()
        validate = body.find("PSEngValidateTitle(")
        unique = body.find("PSDBFindByTitle(")
        save = body.find("PSDBSaveNote(")
        self.assertGreater(validate, -1)
        self.assertGreater(unique, -1)
        self.assertGreater(save, -1)
        self.assertLess(validate, save)
        self.assertLess(unique, save)
        self.assertIn("PS_ERR_NOT_FOUND", body)
        self.assertRegex(
            body,
            r"PSDBSaveNote\s*\(\s*gCurrentIndex\s*,\s*gNewTitle\s*,\s*gNewBody\s*,",
        )
        after = body[save:]
        for assignment in (
            "gCurrentIndex = newIndex",
            "gMainHasSelection = true",
            "gMainSelectedIndex = newIndex",
            "gTitle",
            "gBody",
            "PS_FLUSH_SAVED",
        ):
            self.assertIn(assignment, after)

    def test_flush_draft_branch_saves_body_only(self):
        body = self.flush_body()
        save_body = body.find("PSDBSaveBody(")
        self.assertGreater(save_body, -1)
        self.assertRegex(body, r"PSDBSaveBody\s*\(\s*gCurrentIndex\s*,\s*gNewBody\s*\)")
        draft = body.find("PS_FLUSH_DRAFT", save_body)
        self.assertGreater(draft, -1)
        between = body[save_body:draft]
        self.assertIn("gBody", between)
        self.assertNotIn("gTitle", between)


if __name__ == "__main__":
    unittest.main()
