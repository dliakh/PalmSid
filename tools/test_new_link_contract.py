"""Contract tests for New Link selection wrapping and selection-aware Link button."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NOTEFORM = ROOT / "src" / "noteform.c"
LIFECYCLE = ROOT / "src" / "lifecycle.c"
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


def case_section(body, label):
    match = re.search(r"\bcase\s+" + re.escape(label) + r"\s*:", body)
    if match is None:
        raise AssertionError("case %s not found" % label)
    next_case = re.search(r"\b(?:case\s+\w+|default)\s*:", body[match.end() :])
    end = len(body)
    if next_case is not None:
        end = match.end() + next_case.start()
    return body[match.end() : end]


def assign_pattern(name):
    return (
        r"\b"
        + re.escape(name)
        + r"\s*(?:\.\s*\w+\s*)?(?:=(?!=)|\+\+|--|\+=|-=)"
    )


class NewLinkContractTests(unittest.TestCase):
    def test_insert_link_placeholder_wraps_and_selects(self):
        body = function_body(NOTEFORM, "PSInsertLinkPlaceholder")
        for call in (
            "FldGetSelection(",
            "PSReadField(",
            "PSEngValidateLinkSelection(",
            "PSEngNewLinkText(",
            "FldInsert(",
            "PSFocusFieldSelection(",
        ):
            self.assertIn(call, body, "PSInsertLinkPlaceholder missing %s" % call)
        read = body.find("PSReadField(")
        selection = body.find("FldGetSelection(")
        validate = body.find("PSEngValidateLinkSelection(")
        build = body.find("PSEngNewLinkText(")
        insert = body.find("FldInsert(")
        self.assertLess(read, validate, "read field before validating selection")
        self.assertLess(selection, validate, "read selection before validating it")
        self.assertLess(validate, build, "validate selection before building text")
        self.assertLess(build, insert, "build wrapped text before inserting it")
        self.assertGreater(body.find("PSFocusFieldSelection("), insert)

    def test_insert_link_placeholder_invalid_selection_alerts(self):
        body = function_body(NOTEFORM, "PSInsertLinkPlaceholder")
        self.assertIn("FrmAlert(AlertInvalidLink)", body)
        validate = body.find("PSEngValidateLinkSelection(")
        alert = body.find("FrmAlert(AlertInvalidLink)")
        insert = body.find("FldInsert(")
        self.assertGreater(validate, -1)
        self.assertGreater(alert, validate, "invalid selection must alert")
        self.assertLess(alert, insert, "invalid selection must return before insert")
        self.assertTrue(
            re.search(
                r"if\s*\(\s*PSEngValidateLinkSelection\s*\([^)]*\)\s*!=\s*errNone\s*\)",
                body,
            ),
            "PSEngValidateLinkSelection failure must guard AlertInvalidLink",
        )

    def test_insert_link_placeholder_keeps_max_chars_guard(self):
        body = function_body(NOTEFORM, "PSInsertLinkPlaceholder")
        self.assertIn("FldGetMaxChars(", body)
        self.assertIn("FrmAlert(AlertInsertFailed)", body)
        self.assertGreater(
            body.find("FrmAlert(AlertInsertFailed)"),
            body.find("FldGetMaxChars("),
            "max-character guard must raise AlertInsertFailed",
        )
        self.assertIn("FldInsert(", body)

    def test_insert_link_placeholder_does_not_touch_five_way_state(self):
        body = function_body(NOTEFORM, "PSInsertLinkPlaceholder")
        for name in ("sLinkCursor", "sObjectFocus", "sFocusedObject"):
            self.assertIsNone(
                re.search(assign_pattern(name), body),
                "PSInsertLinkPlaceholder must not assign %s" % name,
            )
        self.assertNotIn("PSLinkCursorReset(", body)
        self.assertIn("PSFocusFieldAt(", body, "empty selection keeps insertion-point focus")

    def test_focus_field_selection_exists_and_draws(self):
        body = function_body(NOTEFORM, "PSFocusFieldSelection")
        self.assertIn("FldSetSelection(", body)
        self.assertIn("FldDrawField(", body)
        for name in ("sLinkCursor", "sObjectFocus", "sFocusedObject"):
            self.assertIsNone(
                re.search(assign_pattern(name), body),
                "PSFocusFieldSelection must not assign %s" % name,
            )
        text = strip_comments(NOTEFORM.read_text(encoding="utf-8"))
        self.assertRegex(
            text,
            r"\bvoid\s+PSFocusFieldSelection\s*\(\s*FieldType\s*\*\s*fieldP\s*,"
            r"\s*UInt16\s+fieldID\s*,\s*UInt16\s+start\s*,\s*UInt16\s+end\s*\)",
        )

    def test_focus_field_selection_sets_insertion_point_to_selection_end(self):
        body = function_body(NOTEFORM, "PSFocusFieldSelection")
        select = re.search(
            r"\bFldSetSelection\s*\(\s*fieldP\s*,\s*start\s*,\s*end\s*\)\s*;",
            body,
        )
        self.assertIsNotNone(
            select,
            "PSFocusFieldSelection must select the wrapped inner text",
        )
        ins = re.search(
            r"\bFldSetInsPtPosition\s*\(\s*fieldP\s*,\s*end\s*\)\s*;",
            body,
        )
        self.assertIsNotNone(
            ins,
            "PSFocusFieldSelection must set the insertion point to the "
            "selection end so Center focuses the newly wrapped link",
        )
        self.assertGreater(
            ins.start(),
            select.end(),
            "the insertion point must be set after FldSetSelection",
        )
        draw = re.search(r"\bFldDrawField\s*\(\s*fieldP\s*\)\s*;", body)
        self.assertIsNotNone(draw)
        self.assertLess(
            ins.start(),
            draw.start(),
            "the selection/insertion-point state must be set before redraw",
        )

    def test_handle_link_button_prefers_selection_span(self):
        body = function_body(NOTEFORM, "PSHandleLinkButton")
        for call in (
            "PSReadField(",
            "FldGetSelection(",
            "PSEngLinkSpanAtSelection(",
            "PSEngLinkAtPosition(",
            "PSFollowLink(target)",
            "LinkOpenButton",
            "LinkList",
        ):
            self.assertIn(call, body, "PSHandleLinkButton missing %s" % call)
        read = body.find("PSReadField(")
        selection = body.find("FldGetSelection(")
        span = body.find("PSEngLinkSpanAtSelection(")
        at_position = body.find("PSEngLinkAtPosition(")
        self.assertLess(read, selection, "read field before selection")
        self.assertLess(
            selection, span, "selection lookup must follow FldGetSelection"
        )
        self.assertLess(
            span,
            at_position,
            "selection link lookup must precede insertion-point lookup",
        )
        self.assertTrue(
            re.search(
                r"PSEngLinkSpanAtSelection\s*\((?:[^()]|\([^()]*\))*\)"
                r"\s*==\s*errNone\s*\)\s*\{[^}]*PSFollowLink\s*\(\s*target\s*\)",
                body,
                flags=re.S,
            ),
            "selection link span must follow the resolved target",
        )

    def test_menu_path_dispatches_to_insert_link_placeholder(self):
        body = function_body(LIFECYCLE, "PSAppHandleEvent")
        section = case_section(body, "MenuNewLinkPlaceholder")
        self.assertRegex(section, r"FrmGetActiveFormID\(\)\s*==\s*NoteForm")
        self.assertIn("PSInsertLinkPlaceholder()", section)

    def test_menu_resource_unchanged(self):
        rcp = RCP.read_text(encoding="utf-8")
        self.assertRegex(
            rcp,
            r'MENUITEM\s+"New Link \[\[\]\]"\s+ID\s+MenuNewLinkPlaceholder\s+"P"',
        )


if __name__ == "__main__":
    unittest.main()
