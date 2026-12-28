"""Contract tests for 5-way rocker fallback constants and MainForm handling."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
NAVKEYS = SRC / "navkeys.h"
MAINFORM = SRC / "mainform.c"
NOTEFORM = SRC / "noteform.c"
NOTEFORM_H = SRC / "noteform.h"

ROCKER_CONSTANTS = {
    "vchrRockerUp": "0x0132",
    "vchrRockerDown": "0x0133",
    "vchrRockerLeft": "0x0134",
    "vchrRockerRight": "0x0135",
    "vchrRockerCenter": "0x0136",
}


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


def source_files():
    files = list(SRC.glob("*.c")) + list(SRC.glob("*.h"))
    return sorted(files)


class RockerConstantContractTests(unittest.TestCase):
    def test_rocker_fallback_constants_are_guarded_ndefines(self):
        self.assertTrue(NAVKEYS.is_file(), "src/navkeys.h must exist")
        lines = strip_comments(
            NAVKEYS.read_text(encoding="utf-8")).splitlines()
        defined = {}
        pending = None
        for line in lines:
            stripped = line.strip()
            ndef = re.match(r"^#\s*ifndef\s+(\w+)\s*$", stripped)
            if ndef:
                pending = ndef.group(1)
                continue
            define = re.match(r"^#\s*define\s+(\w+)\s+(.+?)\s*$", stripped)
            if define:
                name, value = define.groups()
                if name in ROCKER_CONSTANTS:
                    self.assertEqual(pending, name,
                                     "%s must be defined under matching "
                                     "#ifndef" % name)
                    defined[name] = value
                pending = None
                continue
            if stripped.startswith("#") and not stripped.startswith("#endif"):
                pending = None
        self.assertEqual(defined, ROCKER_CONSTANTS)

    def test_src_never_uses_legacy_hardware_button_tokens(self):
        pattern = re.compile(r"\bvchrHard[1-4]\b")
        for path in source_files():
            text = strip_comments(path.read_text(encoding="utf-8"))
            match = pattern.search(text)
            self.assertIsNone(match,
                              "%s uses forbidden token %s"
                              % (path.name, match.group(0) if match else ""))

    def test_src_never_uses_high_level_nav_or_raw_traps(self):
        pattern = re.compile(r"\b(?:HsNav|FrmNav|SysTrapTable)\b")
        for path in source_files():
            text = strip_comments(path.read_text(encoding="utf-8"))
            match = pattern.search(text)
            self.assertIsNone(match,
                              "%s uses forbidden token %s"
                              % (path.name, match.group(0) if match else ""))


class MainFormRockerContractTests(unittest.TestCase):
    def test_mainform_includes_navkeys(self):
        text = strip_comments(MAINFORM.read_text(encoding="utf-8"))
        self.assertRegex(text,
                         r'#\s*include\s*["<]navkeys\.h[">]')

    def test_handler_observes_object_focus_events(self):
        body = function_body(MAINFORM, "PSMainFormHandleEvent")
        self.assertIn("frmObjectFocusTakeEvent", body)
        self.assertIn("frmObjectFocusLostEvent", body)

    def test_center_is_only_consumed_in_object_focus(self):
        body = function_body(MAINFORM, "PSMainFormHandleEvent")
        conditions = if_conditions(body)
        center_conditions = [c for c in conditions if "PS_NAV_KEY_CENTER" in c]
        self.assertTrue(center_conditions,
                        "handler must check decoded Center key")
        for condition in center_conditions:
            self.assertIn("sObjectFocus", condition,
                          "Center key must be gated on object focus state")
        updown_conditions = [
            c for c in conditions
            if "PS_NAV_KEY_UP" in c or "PS_NAV_KEY_DOWN" in c
        ]
        self.assertTrue(
            any("sFocusedObject" in c and "MainNoteList" in c
                for c in updown_conditions),
            "decoded Up/Down list stepping must require MainNoteList focus")
        self.assertIn("PSNavDecodeKey", body)

    def test_activate_list_row_synthesizes_list_select_event(self):
        body = function_body(MAINFORM, "PSActivateMainListRow")
        self.assertIn("lstSelectEvent", body)

    def test_focus_take_records_object_and_lost_tracks_object_id(self):
        body = function_body(MAINFORM, "PSMainFormHandleEvent")
        take = event_section(
            body, "frmObjectFocusTakeEvent", ["frmObjectFocusLostEvent"])
        self.assertRegex(
            take,
            r"PSNavFocusEvent\(eventP\)->formID\s*==\s*MainForm",
        )
        self.assertIn("sObjectFocus = true", take)
        self.assertIn("sFocusedObject = PSNavFocusEvent(eventP)->objectID", take)
        lost = event_section(
            body, "frmObjectFocusLostEvent", ["ctlSelectEvent"])
        conditions = if_conditions(lost)
        self.assertTrue(
            any(
                "PSNavFocusEvent(eventP)->formID" in c
                and "MainForm" in c
                and "PSNavFocusEvent(eventP)->objectID" in c
                and "sFocusedObject" in c
                and "sObjectFocus" in c
                for c in conditions
            ),
            "Lost must match formID and tracked objectID before clearing",
        )
        self.assertIn("FrmGetFocus", lost)
        self.assertIn("FrmGetObjectIndex", lost)
        clear = lost.find("sObjectFocus = false")
        guard = lost.find("PSNavFocusEvent(eventP)->objectID")
        self.assertGreater(clear, guard)


def event_section(body, case_label, next_labels):
    match = re.search(r"\bcase\s+" + re.escape(case_label) + r"\s*:", body)
    if match is None:
        raise AssertionError("case %s not found" % case_label)
    start = match.end()
    end = len(body)
    for label in next_labels:
        next_match = re.search(
            r"\bcase\s+" + re.escape(label) + r"\s*:", body[start:])
        if next_match is not None:
            candidate = start + next_match.start()
            if candidate < end:
                end = candidate
    return body[start:end]


class NoteFormRockerContractTests(unittest.TestCase):
    def test_noteform_includes_navkeys(self):
        text = strip_comments(NOTEFORM.read_text(encoding="utf-8"))
        self.assertRegex(text,
                         r'#\s*include\s*["<]navkeys\.h[">]')

    def test_handler_observes_object_focus_events(self):
        body = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        self.assertIn("frmObjectFocusTakeEvent", body)
        self.assertIn("frmObjectFocusLostEvent", body)

    def test_keydown_routes_rocker_keys(self):
        body = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        section = event_section(
            body, "keyDownEvent", ["fldChangedEvent", "sclRepeatEvent"])
        self.assertIn("PSNavDecodeKey", section)
        conditions = if_conditions(section)
        center_conditions = [c for c in conditions if "PS_NAV_KEY_CENTER" in c]
        self.assertTrue(center_conditions,
                        "keyDownEvent must handle decoded Center key")
        for condition in center_conditions:
            self.assertIn("sObjectFocus", condition,
                          "Center key must be gated on sObjectFocus state")
        body_left_exit_conditions = [
            c for c in conditions
            if "PS_NAV_KEY_LEFT" in c
            and "sFocusedObject" in c
            and "NoteBodyField" in c
            and "sLinkCursor.active" not in c
        ]
        self.assertTrue(
            body_left_exit_conditions,
            "keyDownEvent must handle body Left exit outside link-cursor mode",
        )
        app_left_conditions = [
            c for c in conditions
            if "!sObjectFocus" in c and "PS_NAV_KEY_LEFT" in c
        ]
        self.assertTrue(
            app_left_conditions,
            "keyDownEvent must handle app-focus Left",
        )
        left_right_conditions = [
            c for c in conditions
            if ("PS_NAV_KEY_LEFT" in c or "PS_NAV_KEY_RIGHT" in c)
            and "navEvent" not in c
            and c not in body_left_exit_conditions
            and c not in app_left_conditions
        ]
        self.assertTrue(left_right_conditions,
                        "keyDownEvent must handle decoded Left/Right keys")
        for condition in left_right_conditions:
            self.assertIn("sLinkCursor.active", condition,
                          "Left/Right must require link-cursor mode")
        up_down_conditions = [
            c for c in conditions
            if ("PS_NAV_KEY_UP" in c or "PS_NAV_KEY_DOWN" in c)
            and "navEvent" not in c
        ]
        self.assertTrue(up_down_conditions,
                        "keyDownEvent must handle decoded Up/Down keys")
        for condition in up_down_conditions:
            self.assertIn("sLinkCursor.active", condition,
                          "Up/Down in link mode must require link-cursor mode")
        up_index = section.find("PS_NAV_KEY_UP")
        left_index = section.find("PS_NAV_KEY_LEFT")
        step_index = section.find("PSLinkCursorStep")
        self.assertGreater(step_index, up_index,
                           "Up/Down must step the link cursor")
        self.assertLess(step_index, left_index,
                        "Left/Right must not step the link cursor")
        self.assertIn("PSScrollToLinkCursor", section)
        self.assertIn("PSScrollBodyByLines", section)

    def app_focus_left(self):
        body = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        section = event_section(
            body, "keyDownEvent", ["fldChangedEvent", "sclRepeatEvent"]
        )
        for condition, block, index in if_statements(section):
            if "!sObjectFocus" in condition and "PS_NAV_KEY_LEFT" in condition:
                return section, condition, block, index
        self.fail("NoteForm app-focus Left branch not found")

    def test_app_focus_left_ignores_repeat_before_checking_history(self):
        _section, _condition, block, _index = self.app_focus_left()
        repeat = block.find("PSNavIsRepeat(")
        history = block.find("PSNavCanGoBack(")
        self.assertGreaterEqual(repeat, 0)
        self.assertGreaterEqual(history, 0)
        self.assertLess(repeat, history)
        self.assertIn("return true", block[repeat:history])

    def test_app_focus_left_routes_to_back_or_done_control_action(self):
        _section, _condition, block, _index = self.app_focus_left()
        check = block.find("PSNavCanGoBack(")
        back = block.find("PSActivateNoteControl(NoteBackButton)")
        done = block.find("PSActivateNoteControl(NoteDoneCommand)")
        self.assertGreaterEqual(check, 0)
        self.assertGreater(back, check)
        self.assertGreater(done, back)
        self.assertEqual(block.count("PSActivateNoteControl("), 2)
        self.assertIn("return true", block)

    def test_control_activation_helper_is_shared_by_center_and_left(self):
        helper = function_body(NOTEFORM, "PSActivateNoteControl")
        self.assertIn("ctlSelectEvent", helper)
        self.assertIn("event.data.ctlSelect.controlID = controlID", helper)
        self.assertIn("PSNoteFormHandleEvent(&event)", helper)
        focused = function_body(NOTEFORM, "PSActivateNoteFocused")
        self.assertRegex(
            focused,
            r"PSActivateNoteControl\s*\(\s*sFocusedObject\s*\)",
        )
        self.assertNotIn(
            "event.data.ctlSelect.controlID = sFocusedObject", focused
        )
        _section, _condition, block, _index = self.app_focus_left()
        self.assertRegex(
            block, r"PSActivateNoteControl\s*\(\s*NoteBackButton\s*\)"
        )
        self.assertRegex(
            block, r"PSActivateNoteControl\s*\(\s*NoteDoneCommand\s*\)"
        )

    def test_activate_link_cursor_collects_spans_and_edits_without_links(self):
        body = function_body(NOTEFORM, "PSActivateLinkCursor")
        self.assertIn("PSEngCollectLinkSpans", body)
        self.assertIn("PSEnterFieldEdit", body)
        self.assertIn("PSScrollToLinkCursor", body)
        edit = function_body(NOTEFORM, "PSEnterFieldEdit")
        self.assertIn("InsPtEnable(true)", edit)
        highlight = function_body(NOTEFORM, "PSDrawLinkHighlight")
        self.assertIn("FldSetSelection", highlight)
        self.assertIn("FldDrawField", highlight)

    def test_follow_link_cursor_uses_span_target_and_follow(self):
        body = function_body(NOTEFORM, "PSFollowLinkCursor")
        self.assertIn("PSEngLinkSpanTarget", body)
        self.assertNotIn("PSEngLinkAtPosition", body)
        self.assertIn("PSFollowLink", body)

    def test_noteform_header_declares_link_cursor_reset(self):
        text = strip_comments(NOTEFORM_H.read_text(encoding="utf-8"))
        self.assertRegex(text,
                         r"\bvoid\s+PSNoteResetLinkCursor\s*\(\s*void\s*\)\s*;")

    def test_note_focus_events_track_object_ids_and_use_active_form_guard(self):
        helper = function_body(NOTEFORM, "PSNoteFormIfActive")
        self.assertIn("FrmGetFormPtr(NoteForm)", helper)
        self.assertIn("FrmGetActiveFormID() != NoteForm", helper)
        body = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        take = event_section(
            body, "frmObjectFocusTakeEvent", ["frmObjectFocusLostEvent"])
        self.assertRegex(
            take,
            r"PSNavFocusEvent\(eventP\)->formID\s*==\s*NoteForm",
        )
        self.assertIn("sObjectFocus = true", take)
        self.assertIn("sFocusedObject = PSNavFocusEvent(eventP)->objectID", take)
        self.assertIn("PSNoteFormIfActive", take)
        self.assertNotIn("FrmGetActiveForm()", take)
        lost = event_section(
            body, "frmObjectFocusLostEvent", ["ctlSelectEvent"])
        conditions = if_conditions(lost)
        self.assertTrue(
            any(
                "PSNavFocusEvent(eventP)->formID" in c
                and "NoteForm" in c
                and "PSNavFocusEvent(eventP)->objectID" in c
                and "sFocusedObject" in c
                and "sObjectFocus" in c
                for c in conditions
            ),
            "Lost must match formID and tracked objectID before clearing",
        )
        self.assertIn("FrmGetFocus", lost)
        self.assertIn("PSNoteFormIfActive", lost)
        self.assertNotIn("FrmGetActiveForm()", lost)
        clear = lost.find("sObjectFocus = false")
        guard = lost.find("PSNavFocusEvent(eventP)->objectID")
        self.assertGreater(clear, guard)


if __name__ == "__main__":
    unittest.main()
