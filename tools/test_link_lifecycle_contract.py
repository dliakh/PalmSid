"""Contract tests for link-cursor lifecycle resets and dialog confirmation."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NOTEFORM = ROOT / "src" / "noteform.c"
NOTEFORM_H = ROOT / "src" / "noteform.h"
NOTESESSION = ROOT / "src" / "notesession.c"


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


def calls_when(body, condition, call):
    pattern = (
        r"\bif\s*\([^)]*"
        + re.escape(condition)
        + r"[^)]*\)\s*\{[^}]*"
        + re.escape(call)
        + r"\s*\("
    )
    return re.search(pattern, body, flags=re.S) is not None


class LinkLifecycleContractTests(unittest.TestCase):
    def test_populate_note_form_resets_link_cursor(self):
        text = strip_comments(NOTESESSION.read_text(encoding="utf-8"))
        self.assertRegex(text, r'#\s*include\s*["<]noteform\.h[">]')
        body = function_body(NOTESESSION, "PSPopulateNoteForm")
        self.assertIn("PSNoteResetLinkCursor(", body)
        self.assertIn("FrmSetFocus(", body)
        self.assertLess(body.find("FrmSetFocus("),
                        body.find("FldDrawField(bodyP)"))

    def test_note_reset_clears_cursor_selection_and_focus(self):
        body = function_body(NOTEFORM, "PSNoteResetLinkCursor")
        self.assertIn("PSLinkCursorReset(&sLinkCursor)", body)
        self.assertIn("sLinkSpanCount = 0", body)
        self.assertIn("FrmGetFormPtr(NoteForm)", body)
        self.assertIn("FldSetSelection(", body)
        self.assertIn("sObjectFocus", body)
        self.assertIn("sFocusedObject = NoteBodyField", body)
        header = strip_comments(NOTEFORM_H.read_text(encoding="utf-8"))
        self.assertRegex(
            header, r"\bvoid\s+PSNoteResetLinkCursor\s*\(\s*void\s*\)\s*;"
        )

    def test_pen_down_exits_link_cursor_and_passes_tap_through(self):
        body = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        section = case_section(body, "penDownEvent")
        self.assertTrue(
            calls_when(section, "sLinkCursor.active", "PSDeactivateLinkCursor"),
            "penDownEvent must deactivate an active link cursor",
        )
        self.assertRegex(section, r"\breturn\s+false\s*;")

    def test_fld_changed_deactivates_link_cursor_for_body(self):
        body = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        section = case_section(body, "fldChangedEvent")
        self.assertIn("NoteBodyField", section)
        self.assertTrue(
            calls_when(section, "sLinkCursor.active", "PSDeactivateLinkCursor"),
            "fldChangedEvent for NoteBodyField must deactivate link cursor",
        )

    def test_edit_and_link_actions_deactivate_cursor_before_acting(self):
        cases = (
            ("PSApplyEditCommand", "FldGetSelection("),
            ("PSInsertLinkPlaceholder", "FldInsert("),
            ("PSInsertLinkMenu", "FrmInitForm(InsertLinkForm)"),
            ("PSHandleLinkButton", "PSReadField("),
        )
        for name, action in cases:
            body = function_body(NOTEFORM, name)
            self.assertTrue(
                calls_when(body, "sLinkCursor.active", "PSDeactivateLinkCursor"),
                "%s must deactivate an active link cursor" % name,
            )
            deactivate = body.find("PSDeactivateLinkCursor(")
            act = body.find(action)
            self.assertGreater(act, -1, "%s missing %s" % (name, action))
            self.assertLess(
                deactivate,
                act,
                "%s must deactivate link cursor before %s" % (name, action),
            )

    def test_leaving_or_deleting_note_resets_link_cursor_state(self):
        handler = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        checks = (
            (
                "NoteDoneCommand",
                case_section(handler, "NoteDoneCommand"),
                "PSSaveCurrent(",
            ),
            (
                "NoteBackButton",
                case_section(handler, "NoteBackButton"),
                "PSGoBack(",
            ),
            (
                "PSDeleteCurrent",
                function_body(NOTEFORM, "PSDeleteCurrent"),
                "PSDBDeleteNote(",
            ),
        )
        for label, body, action in checks:
            reset = body.find("PSLinkCursorReset(&sLinkCursor)")
            self.assertGreater(reset, -1, "%s missing link cursor reset" % label)
            self.assertIn("sLinkSpanCount = 0", body, label)
            focus = body.find("sObjectFocus = false")
            focused = body.find("sFocusedObject = 0")
            self.assertGreater(focus, -1, "%s missing focus clear" % label)
            self.assertGreater(focused, -1, "%s missing focused object clear" % label)
            act = body.find(action)
            self.assertGreater(act, -1, "%s missing %s" % (label, action))
            self.assertLess(reset, act, "%s must reset before %s" % (label, action))
            self.assertLess(focus, act, "%s must clear focus before %s" % (label, action))
            self.assertLess(
                focused, act, "%s must clear focused object before %s" % (label, action)
            )

    def test_delete_deactivates_link_cursor_before_resetting_state(self):
        body = function_body(NOTEFORM, "PSDeleteCurrent")
        self.assertIn("FrmGetFormPtr(NoteForm)", body)
        conditions = if_conditions(body)
        self.assertTrue(
            any(
                "formP != NULL" in condition and "sLinkCursor.active" in condition
                for condition in conditions
            ),
            "delete must only deactivate when NoteForm and link cursor exist",
        )
        deactivate = body.find("PSDeactivateLinkCursor(formP, true)")
        reset = body.find("PSLinkCursorReset(&sLinkCursor)")
        delete = body.find("PSDBDeleteNote(")
        self.assertGreater(deactivate, -1)
        self.assertGreater(reset, -1)
        self.assertGreater(delete, -1)
        self.assertLess(deactivate, reset)
        self.assertLess(reset, delete)

    def test_link_dialog_accepts_list_confirmation(self):
        body = function_body(NOTEFORM, "PSHandleLinkButton")
        self.assertRegex(body, r"button\s*==\s*LinkOpenButton")
        self.assertRegex(body, r"button\s*==\s*LinkList")
        conditions = if_conditions(body)
        self.assertTrue(
            any("LinkOpenButton" in c and "LinkList" in c for c in conditions),
            "LinkList must be accepted with LinkOpenButton",
        )

    def test_insert_link_dialog_accepts_list_confirmation(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        self.assertRegex(body, r"button\s*==\s*InsertLinkSelectButton")
        self.assertRegex(body, r"button\s*==\s*InsertLinkList")
        conditions = if_conditions(body)
        self.assertTrue(
            any(
                "InsertLinkSelectButton" in c and "InsertLinkList" in c
                for c in conditions
            ),
            "InsertLinkList must be accepted with InsertLinkSelectButton",
        )

    def test_modal_link_dialogs_start_browse_without_row_selection(self):
        menu = function_body(NOTEFORM, "PSInsertLinkMenu")
        self.assertIn("PSInsertLinkRefresh(dialogP)", menu,
                      "Insert Link must initialize its list through "
                      "PSInsertLinkRefresh")
        for name, form in (
            ("PSInsertLinkRefresh", "InsertLinkForm"),
            ("PSHandleLinkButton", "LinkForm"),
        ):
            body = function_body(NOTEFORM, name)
            self.assertRegex(
                body,
                r"LstSetSelection\s*\(\s*listP\s*,\s*-1\s*\)\s*;",
                "%s must start browse mode with no highlighted row" % form,
            )
            self.assertNotRegex(
                body,
                r"LstSetSelection\s*\(\s*listP\s*,\s*0\s*\)",
                "%s must not highlight row 0 in browse mode" % form,
            )
            self.assertRegex(
                body,
                r"LstSetTopItem\s*\(\s*listP\s*,\s*0\s*\)\s*;",
                "%s must keep its top item reset to 0" % form,
            )

    def test_modal_link_dialogs_restore_and_redraw_note_form_after_close(self):
        cases = (
            ("PSInsertLinkMenu", "FrmDeleteForm(dialogP)"),
            ("PSHandleLinkButton", "FrmDeleteForm(formP)"),
        )
        for name, delete_call in cases:
            body = function_body(NOTEFORM, name)
            delete = body.find(delete_call)
            restore = body.find("FrmGetFormPtr(NoteForm)", delete)
            set_active = body.find("FrmSetActiveForm(", restore)
            update = body.find("FrmUpdateForm(FrmGetFormId(", set_active)
            self.assertGreaterEqual(delete, 0,
                                    name + " must delete its dialog")
            self.assertGreater(restore, delete,
                               name + " must look up NoteForm after deleting")
            self.assertGreater(set_active, restore,
                               name + " must restore NoteForm active")
            self.assertGreater(update, set_active,
                               name + " must redraw NoteForm after closing")
            self.assertIn("frmRedrawUpdateCode", body[update:update + 120])

    def test_follow_link_cursor_clears_and_redraws_even_when_cancelled(self):
        body = function_body(NOTEFORM, "PSFollowLinkCursor")
        self.assertIn("PSLinkCursorReset(&sLinkCursor)", body)
        self.assertIn("sLinkSpanCount = 0", body)
        self.assertIn("FldSetSelection(bodyP, 0, 0)", body)
        self.assertIn("FldDrawField(bodyP)", body)
        reset = body.find("PSLinkCursorReset(&sLinkCursor)")
        select = body.find("FldSetSelection(bodyP, 0, 0)")
        draw = body.find("FldDrawField(bodyP)")
        follow = body.find("PSFollowLink(")
        err_branch = body.find("if (err == errNone)")
        self.assertGreater(follow, -1)
        self.assertGreater(err_branch, -1)
        self.assertLess(reset, err_branch)
        self.assertLess(select, draw)
        self.assertLess(draw, err_branch)
        self.assertLess(draw, follow)
        self.assertIn("wasObjectFocus", body)
        exit_focus = body.find("PSExitNoteBodyObjectFocus(formP, bodyP)")
        self.assertGreater(exit_focus, err_branch)
        self.assertLess(exit_focus, follow)
        self.assertNotIn("sObjectFocus = true", body)
        self.assertNotIn("sFocusedObject = NoteBodyField", body)

    def test_entering_link_cursor_scrolls_first_link_into_view(self):
        body = function_body(NOTEFORM, "PSActivateLinkCursor")
        self.assertIn("PSScrollToLinkCursor(", body)
        scroll = body.find("PSScrollToLinkCursor(")
        activate = body.find("PSLinkCursorActivate(")
        self.assertGreater(scroll, activate)

    def test_entering_link_cursor_anchors_on_selection_before_insertion_point(self):
        body = function_body(NOTEFORM, "PSActivateLinkCursor")
        selection = body.find("FldGetSelection(")
        insertion = body.find("FldGetInsPtPosition(")
        activate = body.find("PSLinkCursorActivate(")
        self.assertGreater(selection, -1,
                           "link-cursor activation must inspect the current "
                           "selection")
        self.assertGreater(insertion, selection,
                           "the insertion-point fallback must come after "
                           "checking the selection")
        self.assertLess(insertion, activate,
                        "the link-cursor anchor must be computed before "
                        "activation")
        self.assertRegex(
            body,
            r"FldGetSelection\s*\(\s*bodyP\s*,\s*&selStart\s*,\s*&selEnd\s*\)"
            r"\s*;[\s\S]*?"
            r"if\s*\(\s*selStart\s*<\s*selEnd\s*\)\s*\{\s*"
            r"anchor\s*=\s*selStart\s*;\s*\}\s*else\s*\{\s*"
            r"anchor\s*=\s*FldGetInsPtPosition\s*\(\s*bodyP\s*\)\s*;\s*\}"
            r"[\s\S]*?"
            r"PSLinkCursorActivate\s*\(\s*&sLinkCursor\s*,\s*sLinkSpans\s*,"
            r"\s*sLinkSpanCount\s*,\s*anchor\s*\)",
            "an active selection (such as a global Find match) must choose "
            "the link containing it instead of falling back to insertion "
            "point zero",
        )

    def test_first_center_on_note_activates_body_immediately(self):
        handler = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        section = case_section(handler, "keyDownEvent")
        center_conditions = [
            condition for condition in if_conditions(section)
            if "!sObjectFocus" in condition
            and "PS_NAV_KEY_CENTER" in condition
        ]
        self.assertTrue(center_conditions)
        first = section.find("!sObjectFocus")
        focus_call = section.find("PSNavFocusObject(")
        activate = section.find("PSActivateNoteFocused(")
        self.assertGreater(focus_call, first)
        self.assertGreater(activate, focus_call)

    def test_link_highlight_hides_insertion_point_after_redraw(self):
        body = function_body(NOTEFORM, "PSDrawLinkHighlight")
        draw = body.find("FldDrawField(bodyP)")
        hide = body.find("InsPtEnable(false)")
        self.assertGreaterEqual(draw, 0)
        self.assertGreater(hide, draw)


if __name__ == "__main__":
    unittest.main()
