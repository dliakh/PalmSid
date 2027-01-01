"""Contract tests for wikilink alias title warning and Insert Link filtering."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NOTESESSION = ROOT / "src" / "notesession.c"
NOTEFORM = ROOT / "src" / "noteform.c"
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


def alert_body(name):
    text = strip_comments(RCP.read_text(encoding="utf-8"))
    match = re.search(
        r"ALERT\s+ID\s+%s\s*\n\s*(\w+)\s*\n\s*BEGIN(.*?)\nEND" % re.escape(name),
        text,
        re.S,
    )
    if match is None:
        raise AssertionError("alert %s not found" % name)
    return match.group(1), match.group(2)


class WikilinkAliasContractTests(unittest.TestCase):
    def test_title_warning_checks_all_unaddressable_characters(self):
        body = function_body(NOTESESSION, "PSWikilinkUnsafeTitle")
        for char in ("'#'", "'^'", "'['", "']'", "'|'"):
            self.assertIn(char, body)

    def test_save_current_warns_after_successful_save(self):
        body = function_body(NOTESESSION, "PSSaveCurrent")
        self.assertIn("PSWikilinkUnsafeTitle(", body)
        self.assertIn("FrmAlert(AlertTitleUnlinkable)", body)
        save = body.find("PSDBSaveNote(")
        alert = body.find("FrmAlert(AlertTitleUnlinkable)")
        self.assertGreaterEqual(save, 0)
        self.assertGreater(alert, save, "warning must follow successful save")
        self.assertIn("return err;", body)

    def test_save_current_warns_only_when_note_edited(self):
        body = function_body(NOTESESSION, "PSSaveCurrent")
        title_cmp = body.find("StrCompare(gNewTitle, gTitle)")
        body_cmp = body.find("StrCompare(gNewBody, gBody)")
        alert = body.find("FrmAlert(AlertTitleUnlinkable)")
        title_copy = body.find("StrCopy(gTitle, gNewTitle)")
        body_copy = body.find("StrCopy(gBody, gNewBody)")
        self.assertGreaterEqual(title_cmp, 0)
        self.assertGreaterEqual(body_cmp, 0)
        self.assertGreaterEqual(alert, 0)
        self.assertLess(max(title_cmp, body_cmp), min(title_copy, body_copy))
        self.assertLess(max(title_cmp, body_cmp), alert)
        self.assertRegex(
            body,
            r"if\s*\(\s*edited\s*&&\s*PSWikilinkUnsafeTitle\s*\(\s*gNewTitle\s*\)\s*\)",
        )

    def test_background_flush_does_not_show_title_warning(self):
        body = function_body(NOTESESSION, "PSFlushActiveNote")
        self.assertNotIn("AlertTitleUnlinkable", body)
        self.assertNotIn("PSWikilinkUnsafeTitle(", body)

    def test_title_warning_alert_is_warning_with_ok_button(self):
        style, body = alert_body("AlertTitleUnlinkable")
        self.assertEqual(style, "WARNING")
        self.assertIn("# ^ [ ] |", body)
        self.assertIn('BUTTONS "OK"', body)

    def test_insert_link_skips_unaddressable_titles(self):
        menu = function_body(NOTEFORM, "PSInsertLinkMenu")
        helper = function_body(NOTEFORM, "PSFillInsertLinkChoices")
        self.assertIn("PSWikilinkUnsafeTitle(title)", helper)
        self.assertIn("continue;", helper)
        self.assertIn("FrmAlert(AlertNoNotes)", menu)
        self.assertIn("FrmAlert(AlertNoLinkableNotes)", menu)
        no_notes = menu.find("FrmAlert(AlertNoNotes)")
        no_linkable = menu.find("FrmAlert(AlertNoLinkableNotes)")
        form_pos = menu.find("FrmInitForm(InsertLinkForm)")
        self.assertGreaterEqual(no_notes, 0)
        self.assertGreaterEqual(no_linkable, 0)
        self.assertLess(no_notes, form_pos)
        self.assertLess(no_linkable, form_pos)

    def test_no_linkable_notes_alert_explains_unaddressable_filter(self):
        style, body = alert_body("AlertNoLinkableNotes")
        self.assertEqual(style, "INFORMATION")
        self.assertIn("titles containing # ^ [ ] |", body)
        self.assertIn('BUTTONS "OK"', body)


if __name__ == "__main__":
    unittest.main()
