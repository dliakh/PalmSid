"""Contract tests for Insert Link category filtering and event wrapper."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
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


class InsertLinkCategoryContractTests(unittest.TestCase):
    def test_wrapper_installed_after_shared_setup_and_before_dialog(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        init = body.find("FrmInitForm(InsertLinkForm)")
        setup = body.find("PSModalListDialogSetup(dialogP)")
        wrapper = body.find(
            "FrmSetEventHandler(dialogP, PSInsertLinkDialogHandleEvent)")
        dialog = body.find("FrmDoDialog(", init)
        self.assertGreaterEqual(init, 0)
        self.assertLess(init, setup)
        self.assertLess(setup, wrapper)
        self.assertLess(wrapper, dialog)

    def test_open_defaults_to_note_category_and_populates_trigger_and_list(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        for token in (
            "PSDBCategoryOrUnfiled(gNoteCategory)",
            "PSSetCategoryTriggerLabel(dialogP, InsertLinkCategoryTrigger",
            "PSInsertLinkRefresh(dialogP)",
        ):
            self.assertIn(token, body)
        init = body.find("FrmInitForm(InsertLinkForm)")
        default_cat = body.find("PSDBCategoryOrUnfiled(gNoteCategory)")
        label = body.find("PSSetCategoryTriggerLabel(dialogP, InsertLinkCategoryTrigger")
        refresh = body.find("PSInsertLinkRefresh(dialogP)")
        dialog = body.find("FrmDoDialog(", init)
        self.assertLess(init, default_cat)
        self.assertLess(default_cat, label)
        self.assertLess(label, refresh)
        self.assertLess(refresh, dialog)

    def test_open_resets_static_state_before_allocating_and_filling(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        free = body.find("PSFreeInsertLinkChoices()")
        alloc = body.find("MemPtrNew(")
        init = body.find("FrmInitForm(InsertLinkForm)")
        self.assertGreaterEqual(free, 0)
        self.assertLess(free, alloc)
        self.assertLess(free, init)

    def test_global_alerts_preserved_before_dialog(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        no_notes = body.find("FrmAlert(AlertNoNotes)")
        global_fill = body.find("PSFillInsertLinkChoices(dmAllCategories)")
        no_linkable = body.find("FrmAlert(AlertNoLinkableNotes)")
        init = body.find("FrmInitForm(InsertLinkForm)")
        self.assertGreaterEqual(no_notes, 0)
        self.assertLess(no_notes, global_fill)
        self.assertLess(global_fill, no_linkable)
        self.assertLess(no_linkable, init)
        self.assertEqual(body.count("FrmAlert(AlertNoLinkableNotes)"), 1)

    def test_empty_category_keeps_dialog_open_without_alert(self):
        for name in (
            "PSFillInsertLinkChoices",
            "PSInsertLinkRefresh",
            "PSInsertLinkDialogHandleEvent",
        ):
            body = function_body(NOTEFORM, name)
            self.assertNotIn("FrmAlert(", body,
                             "%s must not alert on an empty category" % name)

    def test_filter_helper_uses_category_aware_collection_and_skips_unsafe(self):
        body = function_body(NOTEFORM, "PSFillInsertLinkChoices")
        for token in (
            "PSDBCollectTitles(category",
            "PSWikilinkUnsafeTitle(title)",
            "continue;",
            "sInsertLinkChoices[count]",
        ):
            self.assertIn(token, body)
        self.assertLess(body.find("PSDBCollectTitles("),
                        body.find("PSWikilinkUnsafeTitle(title)"))

    def test_refresh_resets_list_state_and_redraws(self):
        body = function_body(NOTEFORM, "PSInsertLinkRefresh")
        for token in (
            "PSFillInsertLinkChoices(sInsertLinkCategory)",
            "LstSetListChoices(listP, sInsertLinkChoices",
            "LstSetSelection(listP, -1)",
            "LstSetTopItem(listP, 0)",
            "LstDrawList(listP)",
        ):
            self.assertIn(token, body)
        self.assertLess(body.find("PSFillInsertLinkChoices("),
                        body.find("LstSetListChoices("))
        self.assertLess(body.find("LstSetSelection("),
                        body.find("LstSetTopItem("))
        self.assertLess(body.find("LstSetTopItem("),
                        body.find("LstDrawList("))

    def test_category_handler_uses_system_picker_and_normalizes_invalid(self):
        body = function_body(NOTEFORM, "PSInsertLinkDialogHandleEvent")
        for token in (
            "ctlSelectEvent",
            "InsertLinkCategoryTrigger",
            "PSDBSelectCategory(formP, InsertLinkCategoryTrigger",
            "InsertLinkCategoryList, true",
            "categoryDefaultEditCategoryString",
            "category != dmAllCategories && !PSDBCategoryIsValid(category)",
            "category = dmAllCategories;",
            "sInsertLinkCategory = category;",
            "PSModalListDialogReset(formP)",
            "PSSetCategoryTriggerLabel(formP, InsertLinkCategoryTrigger",
            "PSInsertLinkRefresh(formP)",
            "return PSModalListDialogHandleEvent(eventP);",
        ):
            self.assertIn(token, body)
        picker = body.find("PSDBSelectCategory(")
        normalize = body.find("category = dmAllCategories;")
        store = body.find("sInsertLinkCategory = category;")
        reset = body.find("PSModalListDialogReset(formP)")
        label = body.find("PSSetCategoryTriggerLabel(formP")
        refresh = body.find("PSInsertLinkRefresh(formP)")
        self.assertLess(picker, normalize)
        self.assertLess(normalize, store)
        self.assertLess(store, reset)
        self.assertLess(reset, label)
        self.assertLess(label, refresh)

    def test_acceptance_uses_current_filtered_count_and_choices(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        self.assertIn("selection >= (Int16)sInsertLinkCount", body)
        self.assertIn("sInsertLinkChoices[selection]", body)


if __name__ == "__main__":
    unittest.main()
