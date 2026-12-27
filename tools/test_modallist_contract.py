"""Contract tests for shared modal list dialog 5-way navigation."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
MODALLIST = SRC / "modallist.c"
MODALLIST_H = SRC / "modallist.h"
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


class ModalListDialogContractTests(unittest.TestCase):
    def test_header_declares_shared_setup_and_handler(self):
        self.assertTrue(MODALLIST.is_file(), "src/modallist.c must exist")
        self.assertTrue(MODALLIST_H.is_file(), "src/modallist.h must exist")
        header = strip_comments(MODALLIST_H.read_text(encoding="utf-8"))
        self.assertRegex(
            header,
            r"\bvoid\s+PSModalListDialogSetup\s*\(\s*FormType\s*\*\s*formP"
            r"\s*\)\s*;",
        )
        self.assertRegex(
            header,
            r"\bBoolean\s+PSModalListDialogHandleEvent\s*\(\s*"
            r"EventType\s*\*\s*eventP\s*\)\s*;",
        )

    def test_noteform_includes_modallist_header(self):
        text = strip_comments(NOTEFORM.read_text(encoding="utf-8"))
        self.assertRegex(text, r'#\s*include\s*["<]modallist\.h[">]')

    def test_insert_link_dialog_installs_shared_handler_after_init(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        init = body.find("FrmInitForm(InsertLinkForm)")
        setup = body.find("PSModalListDialogSetup(")
        dialog = body.find("FrmDoDialog(", setup)
        self.assertGreater(init, -1)
        self.assertGreater(setup, init,
                           "InsertLinkForm must install the handler after "
                           "FrmInitForm")
        self.assertGreater(dialog, setup,
                           "InsertLinkForm handler must be installed before "
                           "FrmDoDialog")
        self.assertIn("PSModalListDialogSetup(dialogP)", body)

    def test_link_dialog_installs_shared_handler_after_init(self):
        body = function_body(NOTEFORM, "PSHandleLinkButton")
        init = body.find("FrmInitForm(LinkForm)")
        setup = body.find("PSModalListDialogSetup(")
        dialog = body.find("FrmDoDialog(", setup)
        self.assertGreater(init, -1)
        self.assertGreater(setup, init,
                           "LinkForm must install the handler after "
                           "FrmInitForm")
        self.assertGreater(dialog, setup,
                           "LinkForm handler must be installed before "
                           "FrmDoDialog")
        self.assertIn("PSModalListDialogSetup(formP)", body)

    def test_setup_installs_event_handler_and_resets_list_focus(self):
        body = function_body(MODALLIST, "PSModalListDialogSetup")
        self.assertIn("FrmSetEventHandler(formP, PSModalListDialogHandleEvent)",
                      body)
        self.assertRegex(
            body,
            r"\bsFocusedObject\s*=\s*listID\s*;",
            "setup must start with the list as the tracked focus",
        )
        self.assertLess(body.find("sFocusedObject = listID"),
                        body.find("FrmSetEventHandler("))

    def test_shared_handler_identifies_both_dialogs(self):
        body = function_body(MODALLIST, "PSModalListIDs")
        for token in (
            "LinkForm",
            "LinkList",
            "LinkOpenButton",
            "LinkCancelButton",
            "InsertLinkForm",
            "InsertLinkList",
            "InsertLinkSelectButton",
            "InsertLinkCancelButton",
        ):
            self.assertIn(token, body,
                          "shared handler must map both dialog forms: %s"
                          % token)

    def test_handler_draws_open_and_update_events(self):
        body = function_body(MODALLIST, "PSModalListDialogHandleEvent")
        self.assertIn("frmOpenEvent", body)
        self.assertIn("frmUpdateEvent", body)
        self.assertIn("PSModalListDraw(", body)
        draw = function_body(MODALLIST, "PSModalListDraw")
        self.assertIn("FrmDrawForm(", draw)
        self.assertIn("LstDrawList(", draw)

    def test_handler_tracks_object_focus_take_events(self):
        body = function_body(MODALLIST, "PSModalListDialogHandleEvent")
        self.assertIn("frmObjectFocusTakeEvent", body)
        self.assertIn("PSNavFocusEvent(eventP)->formID", body)
        self.assertIn("sFocusedObject = PSNavFocusEvent(eventP)->objectID", body)

    def test_keydown_decodes_nav_keys_and_routes_up_down_to_list_selection(self):
        body = function_body(MODALLIST, "PSModalListDialogHandleEvent")
        key = body[body.find("case keyDownEvent"):]
        self.assertIn("PSNavDecodeKey(", key)
        self.assertIn("PSNavIsNavEvent(", key)
        for token in (
            "PS_NAV_KEY_UP",
            "PS_NAV_KEY_DOWN",
            "PS_NAV_KEY_LEFT",
            "PS_NAV_KEY_RIGHT",
            "PS_NAV_KEY_CENTER",
        ):
            self.assertIn(token, key)
        self.assertRegex(
            key,
            r"if\s*\(\s*focused\s*==\s*listID\s*\)\s*\{[\s\S]*?"
            r"case\s+PS_NAV_KEY_UP\s*:\s*PSModalListStep\s*\(\s*formP\s*,\s*"
            r"listID\s*,\s*-1\s*\)\s*;[\s\S]*?"
            r"case\s+PS_NAV_KEY_DOWN\s*:\s*PSModalListStep\s*\(\s*formP\s*,\s*"
            r"listID\s*,\s*1\s*\)\s*;",
            "Up/Down must step the list selection while the list is focused",
        )

    def test_list_step_clamps_makes_visible_and_redraws(self):
        body = function_body(MODALLIST, "PSModalListStep")
        for token in (
            "LstGetSelection(",
            "LstGetNumberOfItems(",
            "LstSetSelection(",
            "LstMakeItemVisible(",
            "LstDrawList(",
        ):
            self.assertIn(token, body)
        conditions = body
        self.assertRegex(conditions, r"if\s*\(\s*selection\s*<\s*0\s*\)")
        self.assertRegex(conditions, r"if\s*\(\s*selection\s*>=\s*count\s*\)")
        set_index = body.find("LstSetSelection(")
        visible_index = body.find("LstMakeItemVisible(")
        draw_index = body.find("LstDrawList(")
        self.assertGreater(set_index, -1)
        self.assertGreater(visible_index, set_index)
        self.assertGreater(draw_index, visible_index)

    def test_center_on_list_posts_list_select_event(self):
        body = function_body(MODALLIST, "PSModalListDialogHandleEvent")
        self.assertRegex(
            body,
            r"case\s+PS_NAV_KEY_CENTER\s*:\s*"
            r"PSModalListPostListSelect\s*\(\s*formP\s*,\s*listID\s*\)\s*;",
        )
        helper = function_body(MODALLIST, "PSModalListPostListSelect")
        self.assertIn("lstSelectEvent", helper)
        self.assertIn("event.data.lstSelect.listID = listID", helper)
        self.assertIn("event.data.lstSelect.pList = listP", helper)
        self.assertIn("event.data.lstSelect.selection = selection", helper)
        self.assertIn("EvtAddEventToQueue(&event)", helper)

    def test_left_right_moves_focus_to_accept_and_cancel_buttons(self):
        body = function_body(MODALLIST, "PSModalListDialogHandleEvent")
        self.assertRegex(
            body,
            r"case\s+PS_NAV_KEY_LEFT\s*:\s*"
            r"PSModalListFocus\s*\(\s*formP\s*,\s*acceptID\s*\)\s*;",
            "Left from the list must focus Open/Insert",
        )
        self.assertRegex(
            body,
            r"case\s+PS_NAV_KEY_RIGHT\s*:\s*"
            r"PSModalListFocus\s*\(\s*formP\s*,\s*cancelID\s*\)\s*;",
            "Right from the list must focus Cancel",
        )
        self.assertRegex(
            body,
            r"if\s*\(\s*focused\s*!=\s*acceptID\s*\)\s*\{\s*"
            r"PSModalListFocus\s*\(\s*formP\s*,\s*acceptID\s*\)\s*;",
            "Left between buttons must focus Open/Insert",
        )
        self.assertRegex(
            body,
            r"if\s*\(\s*focused\s*!=\s*cancelID\s*\)\s*\{\s*"
            r"PSModalListFocus\s*\(\s*formP\s*,\s*cancelID\s*\)\s*;",
            "Right between buttons must focus Cancel",
        )
        self.assertRegex(
            body,
            r"case\s+PS_NAV_KEY_UP\s*:\s*case\s+PS_NAV_KEY_DOWN\s*:\s*"
            r"PSModalListFocus\s*\(\s*formP\s*,\s*listID\s*\)\s*;",
            "Up/Down from a button must return focus to the list",
        )
        focus = function_body(MODALLIST, "PSModalListFocus")
        self.assertIn("sFocusedObject = objectID", focus)
        self.assertIn("PSNavFocusObject(", focus)

    def test_center_on_button_posts_control_select_event(self):
        body = function_body(MODALLIST, "PSModalListDialogHandleEvent")
        self.assertRegex(
            body,
            r"if\s*\(\s*focused\s*==\s*acceptID\s*\|\|\s*focused\s*==\s*"
            r"cancelID\s*\)\s*\{\s*"
            r"PSModalListPostControlSelect\s*\(\s*formP\s*,\s*focused\s*\)\s*;",
        )
        helper = function_body(MODALLIST, "PSModalListPostControlSelect")
        self.assertIn("ctlSelectEvent", helper)
        self.assertIn("event.data.ctlSelect.controlID = controlID", helper)
        self.assertIn("EvtAddEventToQueue(&event)", helper)

    def test_stylus_and_other_events_return_false_for_default_handling(self):
        body = function_body(MODALLIST, "PSModalListDialogHandleEvent")
        self.assertNotIn("case penDownEvent", body)
        self.assertNotIn("case penUpEvent", body)
        self.assertRegex(
            body,
            r"default\s*:\s*break\s*;\s*\}\s*return\s+false\s*;\s*\}\s*$",
        )

    def test_modallist_does_not_touch_noteform_or_mainform_five_way_state(self):
        text = strip_comments(MODALLIST.read_text(encoding="utf-8"))
        for forbidden in (
            "sObjectFocus",
            "PSMainFormHandleEvent",
            "PSNoteFormHandleEvent",
            "noteform.h",
            "mainform.h",
        ):
            self.assertNotIn(forbidden, text)


if __name__ == "__main__":
    unittest.main()
