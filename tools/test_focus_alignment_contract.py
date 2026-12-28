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


def case_section(body, label):
    match = re.search(r"\bcase\s+" + re.escape(label) + r"\s*:", body)
    if match is None:
        raise AssertionError("case %s not found" % label)
    next_case = re.search(
        r"\b(?:case\s+\w+|default)\s*:", body[match.end():]
    )
    end = len(body)
    if next_case is not None:
        end = match.end() + next_case.start()
    return body[match.end():end]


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

    def test_mainform_left_exit_clears_list_highlight_keeping_scroll(self):
        _section, _condition, block, _index = self.keydown_left_exit()
        self.assertRegex(
            block,
            r"LstSetSelection\s*\(\s*listP\s*,\s*-1\s*\)\s*;",
            "app focus must not leave the selected row highlighted",
        )
        self.assertIn("PSDrawMainList(formP, listP)", block)
        self.assertNotIn("LstDrawList(", block)
        release = block.find("PSNavReleaseFocus(formP, MainNoteList)")
        clear = block.find("LstSetSelection(listP, -1)")
        draw = block.find("PSDrawMainList(formP, listP)")
        self.assertLess(release, clear)
        self.assertLess(clear, draw)
        self.assertNotIn("LstSetTopItem", block)
        self.assertNotIn("PSSelectMainRow", block)

    def test_mainform_refresh_highlights_only_in_list_object_focus(self):
        helper = function_body(MAINFORM, "PSMainListHighlighted")
        self.assertIn("PSNavFocusSupported(", helper)
        self.assertIn("sObjectFocus", helper)
        self.assertIn("sFocusedObject == MainNoteList", helper)
        refresh = function_body(MAINFORM, "PSRefreshMain")
        self.assertIn("PSMainListHighlighted()", refresh)
        self.assertIn("LstSetSelection(listP,", refresh)

    def test_mainform_entering_object_focus_highlights_visible_selection(self):
        ensure = function_body(MAINFORM, "PSEnsureMainListSelection")
        self.assertIn("PSListNavEntrySelection(", ensure)
        self.assertIn("PSSelectMainRow(", ensure)
        handler = function_body(MAINFORM, "PSMainFormHandleEvent")
        key = event_section(handler, "keyDownEvent", ["sclRepeatEvent"])
        app_center = None
        for condition, block, _index in if_statements(key):
            if "!sObjectFocus" in condition and "PS_NAV_KEY_CENTER" in condition:
                app_center = block
                break
        self.assertIsNotNone(app_center)
        self.assertIn("PSEnsureMainListSelection(formP)", app_center)
        opened = event_section(handler, "frmOpenEvent", ["frmUpdateEvent"])
        self.assertIn("PSEnsureMainListSelection(formP)", opened)
        take = event_section(
            handler, "frmObjectFocusTakeEvent",
            ["frmObjectFocusLostEvent", "ctlSelectEvent"],
        )
        self.assertIn("PSEnsureMainListSelection(formP)", take)

    def test_mainform_app_focus_up_down_pages_without_moving_selection(self):
        handler = function_body(MAINFORM, "PSMainFormHandleEvent")
        key = event_section(handler, "keyDownEvent", ["sclRepeatEvent"])
        app_updown = None
        for condition, block, _index in if_statements(key):
            if (
                "!sObjectFocus" in condition
                and "PS_NAV_KEY_UP" in condition
                and "PS_NAV_KEY_DOWN" in condition
            ):
                app_updown = block
                break
        self.assertIsNotNone(app_updown)
        self.assertIn("PSScrollMainList(", app_updown)
        self.assertIn("return true", app_updown)
        for forbidden in (
            "PSSelectMainRow(",
            "PSMoveMainSelection(",
            "gMainHasSelection",
        ):
            self.assertNotIn(forbidden, app_updown)
        legacy_guard = re.search(
            r"if\s*\(\s*!\s*PSNavFocusSupported\s*\(\s*\)\s*&&\s*"
            r"gMainHasSelection\s*\)\s*\{([\s\S]*?)\}",
            key,
        )
        self.assertIsNotNone(
            legacy_guard,
            "non-5-way page-key selection movement must remain gated",
        )
        self.assertIn("PSSelectMainRow(", legacy_guard.group(1))


class NoteFormFocusAlignmentContractTests(unittest.TestCase):
    def keydown_body_left_exit(self):
        body = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        section = event_section(
            body, "keyDownEvent", ["fldChangedEvent", "sclRepeatEvent"]
        )
        for condition, block, index in if_statements(section):
            if (
                "sObjectFocus" in condition
                and "sFocusedObject == NoteBodyField" in condition
                and "PS_NAV_KEY_LEFT" in condition
            ):
                return section, condition, block, index
        self.fail("NoteForm body Left exit condition not found")

    def test_noteform_body_object_focus_without_link_cursor_scrolls_on_up_down(self):
        body = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        section = event_section(
            body, "keyDownEvent", ["fldChangedEvent", "sclRepeatEvent"]
        )
        found = None
        for condition, block, index in if_statements(section):
            if (
                "sObjectFocus" in condition
                and "sFocusedObject == NoteBodyField" in condition
                and "!sLinkCursor.active" in condition
                and "PS_NAV_KEY_UP" in condition
                and "PS_NAV_KEY_DOWN" in condition
            ):
                found = (condition, block, index)
                break
        self.assertIsNotNone(
            found,
            "object-focus body without an active link cursor must route "
            "Up/Down to body scrolling even with zero links",
        )
        condition, block, index = found
        self.assertIn("PS_NAV_KEY_UP", condition)
        self.assertIn("PS_NAV_KEY_DOWN", condition)
        self.assertIn("PSScrollBodyByLines(", block)
        self.assertIn("return true", block)
        fallthrough = section.find("if (sObjectFocus && navEvent)")
        self.assertGreaterEqual(fallthrough, 0)
        self.assertLess(index, fallthrough)

    def test_noteform_left_on_body_exits_object_focus(self):
        section, _condition, block, index = self.keydown_body_left_exit()
        repeat = block.find("PSNavIsRepeat(")
        exit_call = block.find("PSExitNoteBodyObjectFocus(formP, bodyP)")
        self.assertGreaterEqual(repeat, 0)
        self.assertGreaterEqual(exit_call, 0)
        self.assertLess(repeat, exit_call)
        self.assertIn("return true", block[exit_call:])
        link_left_right = section.find(
            "if (sLinkCursor.active &&\n            "
            "(navKey == PS_NAV_KEY_LEFT || navKey == PS_NAV_KEY_RIGHT))"
        )
        if link_left_right < 0:
            link_left_right = re.search(
                r"if\s*\(\s*sLinkCursor\.active\s*&&[^)]*"
                r"PS_NAV_KEY_LEFT[^)]*PS_NAV_KEY_RIGHT[^)]*\)",
                section,
            ).start()
        fallthrough = section.find("if (sObjectFocus && navEvent)")
        self.assertLess(index, link_left_right)
        self.assertLess(index, fallthrough)

    def test_noteform_exit_helper_restores_only_active_link_cursor_and_releases_focus(self):
        body = function_body(NOTEFORM, "PSExitNoteBodyObjectFocus")
        active = body.find("if (sLinkCursor.active)")
        link_reset = body.find("PSLinkCursorReset(&sLinkCursor)")
        span_count = body.find("sLinkSpanCount = 0")
        restore = body.find("PSRestoreBodySnapshot(")
        snap_reset = body.find("PSNoteCursorSnapshotReset(&sBodySnapshot)")
        focus_clear = body.find("sObjectFocus = false")
        object_clear = body.find("sFocusedObject = 0")
        release = body.find("PSNavReleaseFocus(formP, NoteBodyField)")
        refocus = body.find("PSSetNoteFocus(formP, NoteBodyField)")
        draw = body.find("FldDrawField(bodyP)")
        for value in (
            active,
            link_reset,
            span_count,
            restore,
            snap_reset,
            focus_clear,
            object_clear,
            release,
            refocus,
            draw,
        ):
            self.assertGreaterEqual(value, 0)
        self.assertLess(active, link_reset)
        self.assertLess(link_reset, span_count)
        self.assertLess(span_count, restore)
        self.assertLess(restore, focus_clear)
        self.assertLess(focus_clear, object_clear)
        self.assertLess(object_clear, release)
        self.assertLess(release, refocus)
        self.assertLess(refocus, draw)
        self.assertNotIn("PSDeactivateLinkCursor(", body)
        self.assertNotIn("FldSetSelection(bodyP, 0, 0)", body)

        restore_body = function_body(NOTEFORM, "PSRestoreBodySnapshot")
        for token in (
            "PSNoteCursorSnapshotRestore(",
            "FldSetSelection(",
            "FldSetInsPtPosition(",
            "InsPtEnable(true)",
            "FldDrawField(",
        ):
            self.assertIn(token, restore_body)

    def test_noteform_restore_snapshot_restores_body_scroll_and_scrollbar(self):
        restore = function_body(NOTEFORM, "PSRestoreBodySnapshot")
        self.assertIn("NoteBodyScrollBar", restore)
        self.assertIn("FldSetScrollPosition(", restore)
        self.assertIn("PSUpdateBodyScrollBar(", restore)
        self.assertIn("SclDrawScrollBar(", restore)
        select = restore.find("FldSetSelection(")
        scroll = restore.find("FldSetScrollPosition(")
        ins_pt = restore.find("FldSetInsPtPosition(")
        update = restore.find("PSUpdateBodyScrollBar(")
        draw_bar = restore.find("SclDrawScrollBar(")
        draw = restore.find("FldDrawField(")
        for value in (select, scroll, ins_pt, update, draw_bar, draw):
            self.assertGreaterEqual(value, 0)
        self.assertLess(select, scroll)
        self.assertLess(scroll, ins_pt)
        self.assertLess(ins_pt, update)
        self.assertLess(update, draw_bar)
        self.assertLess(draw_bar, draw)

    def test_noteform_left_exit_preserves_text_and_focus(self):
        _section, _condition, block, _index = self.keydown_body_left_exit()
        body = function_body(NOTEFORM, "PSExitNoteBodyObjectFocus")
        restore = function_body(NOTEFORM, "PSRestoreBodySnapshot")
        for part in (block, body, restore):
            for forbidden in (
                "FldInsert(",
                "FldReplaceText(",
                "FldCut(",
                "FldPaste(",
                "FldUndo(",
            ):
                self.assertNotIn(forbidden, part)
        release = body.find("PSNavReleaseFocus(formP, NoteBodyField)")
        refocus = body.find("PSSetNoteFocus(formP, NoteBodyField)")
        draw = body.find("FldDrawField(bodyP)")
        self.assertGreaterEqual(release, 0)
        self.assertGreater(refocus, release)
        self.assertGreater(draw, release)

    def test_noteform_captures_snapshot_on_object_focus_and_link_cursor_activation(self):
        activate_cursor = function_body(NOTEFORM, "PSActivateLinkCursor")
        capture = activate_cursor.find("PSCaptureBodySnapshot(")
        link_activate = activate_cursor.find("PSLinkCursorActivate(")
        self.assertGreaterEqual(capture, 0)
        self.assertGreater(link_activate, capture)

        handler = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        section = event_section(
            handler, "keyDownEvent", ["fldChangedEvent", "sclRepeatEvent"]
        )
        app_center = None
        for condition, block, _index in if_statements(section):
            if "!sObjectFocus" in condition and "PS_NAV_KEY_CENTER" in condition:
                app_center = block
                break
        self.assertIsNotNone(app_center)
        capture = app_center.find("PSCaptureBodySnapshot(")
        activate = app_center.find("PSActivateNoteFocused(")
        self.assertGreaterEqual(capture, 0)
        self.assertGreater(activate, capture)

        take = event_section(
            handler, "frmObjectFocusTakeEvent", ["frmObjectFocusLostEvent"]
        )
        self.assertIn("NoteBodyField", take)
        self.assertIn("PSNoteFormIfActive", take)
        self.assertIn("PSCaptureBodySnapshot(", take)

    def test_noteform_invalidates_snapshot_on_reload_follow_and_leave(self):
        reset = function_body(NOTEFORM, "PSNoteResetLinkCursor")
        self.assertIn(
            "PSNoteCursorSnapshotReset(&sBodySnapshot)", reset
        )

        follow = function_body(NOTEFORM, "PSFollowLinkCursor")
        snap_reset = follow.find("PSNoteCursorSnapshotReset(&sBodySnapshot)")
        action = follow.find("PSFollowLink(")
        self.assertGreaterEqual(snap_reset, 0)
        self.assertGreater(action, snap_reset)

        handler = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        done = case_section(handler, "NoteDoneCommand")
        snap_reset = done.find("PSNoteCursorSnapshotReset(&sBodySnapshot)")
        action = done.find("PSSaveCurrent(")
        self.assertGreaterEqual(snap_reset, 0)
        self.assertGreater(action, snap_reset)

        back = case_section(handler, "NoteBackButton")
        snap_reset = back.find("PSNoteCursorSnapshotReset(&sBodySnapshot)")
        action = back.find("PSGoBack(")
        self.assertGreaterEqual(snap_reset, 0)
        self.assertGreater(action, snap_reset)

        delete = function_body(NOTEFORM, "PSDeleteCurrent")
        snap_reset = delete.find("PSNoteCursorSnapshotReset(&sBodySnapshot)")
        action = delete.find("PSDBDeleteNote(")
        self.assertGreaterEqual(snap_reset, 0)
        self.assertGreater(action, snap_reset)

    def test_deactivate_link_cursor_keeps_zero_reset_and_callers_unchanged(self):
        deactivate = function_body(NOTEFORM, "PSDeactivateLinkCursor")
        self.assertIn("FldSetSelection(bodyP, 0, 0)", deactivate)
        handler = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        for label in ("penDownEvent", "fldChangedEvent"):
            section = case_section(handler, label)
            self.assertIn("PSDeactivateLinkCursor(", section, label)
        for name in (
            "PSApplyEditCommand",
            "PSInsertLinkPlaceholder",
            "PSInsertLinkMenu",
            "PSHandleLinkButton",
        ):
            body = function_body(NOTEFORM, name)
            self.assertIn("PSDeactivateLinkCursor(", body, name)

    def test_other_body_left_when_link_cursor_inactive_is_inactive_exit(self):
        _section, condition, _block, _index = self.keydown_body_left_exit()
        self.assertNotIn("sLinkCursor.active", condition)


if __name__ == "__main__":
    unittest.main()
