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


def keydown_section():
    body = function_body(MODALLIST, "PSModalListDialogHandleEvent")
    section = event_section(body, "keyDownEvent", ["default"])
    return section


def browse_block():
    section = keydown_section()
    for condition, block, _index in if_statements(section):
        if "!sSelectionMode" in condition:
            return block
    raise AssertionError("browse-mode branch not found")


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

    def test_setup_installs_event_handler_and_resets_selection_mode(self):
        body = function_body(MODALLIST, "PSModalListDialogSetup")
        self.assertIn("FrmSetEventHandler(formP, PSModalListDialogHandleEvent)",
                      body)
        self.assertRegex(
            body,
            r"\bsSelectionMode\s*=\s*false\s*;",
            "setup must start in browse mode",
        )
        self.assertRegex(
            body,
            r"\bsTopItem\s*=\s*-?\d+\s*;",
            "setup must reset the tracked modal list top item",
        )
        self.assertLess(body.find("sSelectionMode = false"),
                        body.find("FrmSetEventHandler("))
        self.assertLess(body.find("sTopItem ="),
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

    def test_mode_state_resets_on_open_close_and_old_focus_tracking_is_gone(self):
        body = function_body(MODALLIST, "PSModalListDialogHandleEvent")
        opened = event_section(body, "frmOpenEvent", ["frmUpdateEvent"])
        self.assertRegex(opened, r"\bsSelectionMode\s*=\s*false\s*;")
        self.assertRegex(opened, r"\bsTopItem\s*=\s*-?\d+\s*;")
        closed = event_section(body, "frmCloseEvent", ["keyDownEvent"])
        self.assertRegex(closed, r"\bsSelectionMode\s*=\s*false\s*;")
        self.assertRegex(closed, r"\bsTopItem\s*=\s*-?\d+\s*;")
        text = strip_comments(MODALLIST.read_text(encoding="utf-8"))
        for forbidden in (
            "sFocusedObject",
            "PSModalListPostListSelect",
            "lstSelectEvent",
            "frmObjectFocusTakeEvent",
            "PSModalListFocus(formP, acceptID)",
            "PSModalListFocus(formP, cancelID)",
        ):
            self.assertNotIn(forbidden, text)

    def test_top_item_is_tracked_without_palm_os_4_lst_get_top_item(self):
        text = strip_comments(MODALLIST.read_text(encoding="utf-8"))
        self.assertNotIn(
            "LstGetTopItem",
            text,
            "LstGetTopItem is a Palm OS 4.0 API absent from SDK 3.5 headers; "
            "track the modal list top item instead",
        )
        self.assertRegex(text, r"static\s+Int16\s+sTopItem\b")

    def test_browse_up_down_page_scroll_without_changing_selection(self):
        browse = browse_block()
        self.assertRegex(
            browse,
            r"case\s+PS_NAV_KEY_UP\s*:\s*"
            r"PSModalListPage\s*\(\s*formP\s*,\s*listID\s*,\s*false\s*\)\s*;",
        )
        self.assertRegex(
            browse,
            r"case\s+PS_NAV_KEY_DOWN\s*:\s*"
            r"PSModalListPage\s*\(\s*formP\s*,\s*listID\s*,\s*true\s*\)\s*;",
        )
        page = function_body(MODALLIST, "PSModalListPage")
        for token in (
            "LstGetNumberOfItems(",
            "LstGetVisibleItems(",
            "sTopItem",
            "PSListNavPageTop(",
            "LstSetTopItem(",
            "LstDrawList(",
        ):
            self.assertIn(token, page)
        self.assertNotIn("LstSetSelection(", page)
        self.assertNotIn("LstMakeItemVisible(", page)
        self.assertLess(page.find("PSListNavPageTop("),
                        page.find("LstDrawList("))
        self.assertLess(page.find("LstSetTopItem("),
                        page.find("LstDrawList("))

    def test_browse_center_enters_selection_mode_and_focuses_list(self):
        browse = browse_block()
        self.assertRegex(
            browse,
            r"case\s+PS_NAV_KEY_CENTER\s*:\s*"
            r"PSModalListEnterSelection\s*\(\s*formP\s*,\s*listID\s*\)\s*;",
        )
        enter = function_body(MODALLIST, "PSModalListEnterSelection")
        for token in (
            "PSListNavEntrySelection(",
            "sTopItem",
            "LstSetSelection(",
            "LstDrawList(",
            "sSelectionMode = true",
            "PSModalListFocus(formP, listID)",
        ):
            self.assertIn(token, enter)
        self.assertLess(enter.find("PSListNavEntrySelection("),
                        enter.find("LstSetSelection("))
        self.assertLess(enter.find("LstSetSelection("),
                        enter.find("LstDrawList("))
        self.assertLess(enter.find("LstDrawList("),
                        enter.find("sSelectionMode = true"))
        self.assertLess(enter.find("sSelectionMode = true"),
                        enter.find("PSModalListFocus(formP, listID)"))
        focus = function_body(MODALLIST, "PSModalListFocus")
        self.assertIn("PSNavFocusSupported(", focus)
        self.assertIn("PSNavFocusObject(", focus)

    def test_browse_left_repeat_gated_cancel_and_right_noop(self):
        browse = browse_block()
        self.assertRegex(
            browse,
            r"case\s+PS_NAV_KEY_LEFT\s*:\s*"
            r"if\s*\(\s*PSNavIsRepeat\s*\(\s*eventP->data\.keyDown\.modifiers"
            r"\s*\)\s*\)\s*\{\s*return\s+true\s*;\s*\}\s*"
            r"PSModalListPostControlSelect\s*\(\s*formP\s*,\s*cancelID\s*\)"
            r"\s*;\s*return\s+true\s*;",
        )
        self.assertRegex(
            browse,
            r"case\s+PS_NAV_KEY_RIGHT\s*:\s*return\s+true\s*;",
        )

    def test_selection_mode_up_down_step_selection_and_guard_empty_results(self):
        section = keydown_section()
        self.assertRegex(
            section,
            r"case\s+PS_NAV_KEY_UP\s*:\s*"
            r"PSModalListStep\s*\(\s*formP\s*,\s*listID\s*,\s*-1\s*\)\s*;",
        )
        self.assertRegex(
            section,
            r"case\s+PS_NAV_KEY_DOWN\s*:\s*"
            r"PSModalListStep\s*\(\s*formP\s*,\s*listID\s*,\s*1\s*\)\s*;",
        )
        step = function_body(MODALLIST, "PSModalListStep")
        for token in (
            "PSListNavStepSelection(",
            "LstSetSelection(",
            "LstMakeItemVisible(",
            "PSListNavTopForSelection(",
            "LstSetTopItem(",
            "LstDrawList(",
        ):
            self.assertIn(token, step)
        step_call = step.find("PSListNavStepSelection(")
        guard = step.find("if (selection < 0)")
        self.assertGreaterEqual(step_call, 0)
        self.assertGreater(guard, step_call)
        early_return = step.find("return;", guard)
        self.assertGreaterEqual(early_return, 0)
        for call in (
            "LstSetSelection(",
            "LstMakeItemVisible(",
            "PSListNavTopForSelection(",
            "LstSetTopItem(",
            "LstDrawList(",
        ):
            self.assertGreater(step.find(call), early_return,
                               "empty-list step must not call %s" % call)
        self.assertLess(step.find("LstSetSelection("),
                        step.find("LstMakeItemVisible("))
        self.assertLess(step.find("LstMakeItemVisible("),
                        step.find("PSListNavTopForSelection("))
        self.assertLess(step.find("PSListNavTopForSelection("),
                        step.find("LstSetTopItem("))
        self.assertLess(step.find("LstSetTopItem("),
                        step.find("LstDrawList("))

    def test_selection_mode_center_and_right_accept_only_valid_selection(self):
        section = keydown_section()
        self.assertTrue(
            re.search(
                r"case\s+PS_NAV_KEY_CENTER\s*:\s*case\s+PS_NAV_KEY_RIGHT\s*:"
                r"\s*if\s*\(\s*PSModalListHasValidSelection\s*\(\s*formP\s*,\s*"
                r"listID\s*\)\s*\)\s*\{\s*"
                r"PSModalListPostControlSelect\s*\(\s*formP\s*,\s*acceptID\s*\)"
                r"\s*;\s*\}",
                section,
            )
            or re.search(
                r"case\s+PS_NAV_KEY_RIGHT\s*:\s*case\s+PS_NAV_KEY_CENTER\s*:"
                r"\s*if\s*\(\s*PSModalListHasValidSelection\s*\(\s*formP\s*,\s*"
                r"listID\s*\)\s*\)\s*\{\s*"
                r"PSModalListPostControlSelect\s*\(\s*formP\s*,\s*acceptID\s*\)"
                r"\s*;\s*\}",
                section,
            ),
            "Center/Right in selection mode must gate accept on valid selection",
        )
        helper = function_body(MODALLIST, "PSModalListHasValidSelection")
        self.assertIn("LstGetSelection(", helper)
        self.assertIn("LstGetNumberOfItems(", helper)
        self.assertIn("selection >= 0", helper)
        self.assertIn("selection <", helper)
        post = function_body(MODALLIST, "PSModalListPostControlSelect")
        self.assertIn("ctlSelectEvent", post)
        self.assertIn("event.data.ctlSelect.controlID = controlID", post)
        self.assertIn("event.data.ctlSelect.pControl", post)
        self.assertIn("event.data.ctlSelect.on = true", post)
        self.assertIn("EvtAddEventToQueue(&event)", post)

    def test_selection_mode_left_repeat_gated_exit_clears_highlight_keeping_scroll(self):
        section = keydown_section()
        self.assertRegex(
            section,
            r"case\s+PS_NAV_KEY_LEFT\s*:\s*"
            r"if\s*\(\s*PSNavIsRepeat\s*\(\s*eventP->data\.keyDown\.modifiers"
            r"\s*\)\s*\)\s*\{\s*return\s+true\s*;\s*\}\s*"
            r"PSModalListExitSelection\s*\(\s*formP\s*,\s*listID\s*\)"
            r"\s*;\s*return\s+true\s*;",
        )
        exit_body = function_body(MODALLIST, "PSModalListExitSelection")
        self.assertIn("sSelectionMode = false", exit_body)
        self.assertIn("PSNavReleaseFocus(formP, listID)", exit_body)
        self.assertRegex(
            exit_body,
            r"LstSetSelection\s*\(\s*listP\s*,\s*-1\s*\)\s*;",
            "browse mode must not leave a selected/highlighted row",
        )
        self.assertIn("LstDrawList(listP)", exit_body)
        mode_clear = exit_body.find("sSelectionMode = false")
        release = exit_body.find("PSNavReleaseFocus(formP, listID)")
        selection_clear = exit_body.find("LstSetSelection(listP, -1)")
        draw = exit_body.find("LstDrawList(listP)")
        self.assertLess(mode_clear, release)
        self.assertLess(release, selection_clear)
        self.assertLess(selection_clear, draw)
        for forbidden in ("LstSetTopItem", "LstMakeItemVisible"):
            self.assertNotIn(forbidden, exit_body)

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

    def test_reset_helper_clears_selection_mode_and_top_and_releases_focus(self):
        header = strip_comments(MODALLIST_H.read_text(encoding="utf-8"))
        self.assertRegex(
            header,
            r"\bvoid\s+PSModalListDialogReset\s*\(\s*FormType\s*\*\s*formP\s*\)\s*;",
        )
        body = function_body(MODALLIST, "PSModalListDialogReset")
        for token in (
            "formP == NULL",
            "PSModalListIDs(",
            "PSNavReleaseFocus(formP, listID)",
            "sSelectionMode = false",
            "sTopItem = 0",
        ):
            self.assertIn(token, body)
        release = body.find("if (sSelectionMode)")
        clear = body.find("sSelectionMode = false")
        top = body.find("sTopItem = 0")
        self.assertGreaterEqual(release, 0)
        self.assertLess(release, clear)
        self.assertLess(clear, top)


if __name__ == "__main__":
    unittest.main()
