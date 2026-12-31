"""Contract tests for app-state persistence and active-note flushing."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
UISTATE = ROOT / "src" / "uistate.c"
UISTATE_H = ROOT / "src" / "uistate.h"
APPSTATE_H = ROOT / "src" / "appstate.h"
APPSTATE = ROOT / "src" / "appstate.c"
NAVSTATE_H = ROOT / "src" / "navstate.h"
NAVSTATE = ROOT / "src" / "navstate.c"
NOTESESSION = ROOT / "src" / "notesession.c"
NOTESESSION_H = ROOT / "src" / "notesession.h"
NOTEFORM = ROOT / "src" / "noteform.c"
LIFECYCLE = ROOT / "src" / "lifecycle.c"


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

    def test_g_note_fresh_title_is_declared_and_defined(self):
        header = strip_comments(UISTATE_H.read_text(encoding="utf-8"))
        source = strip_comments(UISTATE.read_text(encoding="utf-8"))
        self.assertRegex(
            header,
            r"\bextern\s+Char\s+gNoteFreshTitle\s*\[\s*PS_TITLE_MAX\s*\+\s*2\s*\]\s*;",
        )
        self.assertRegex(
            source,
            r"\bChar\s+gNoteFreshTitle\s*\[\s*PS_TITLE_MAX\s*\+\s*2\s*\]\s*;",
        )

    def test_load_note_clears_fresh_flag_before_success(self):
        body = function_body(NOTESESSION, "PSLoadNote")
        clear = body.find("gNoteFresh = false")
        self.assertGreater(clear, -1)
        self.assertLess(clear, body.find("return true;"))
        self.assertIn("gNoteFreshTitle[0] = '\\0'", body)

    def test_new_note_marks_fresh_after_opening_record(self):
        body = function_body(NOTEFORM, "PSNewNote")
        open_call = body.find("PSOpenNote(")
        mark = body.find("gNoteFresh = true")
        self.assertGreater(open_call, -1)
        self.assertGreater(mark, -1)
        self.assertLess(open_call, mark)
        self.assertRegex(body, r"StrCopy\s*\(\s*gNoteFreshTitle\s*,\s*candidate\s*\)")
        self.assertLess(body.find("gNoteFreshTitle"), mark)

    def test_new_note_inherits_main_list_category(self):
        body = function_body(NOTEFORM, "PSNewNote")
        create = body.find("PSDBCreateNote(")
        set_category = body.find("PSDBSetCategory(")
        open_call = body.find("PSOpenNote(")
        self.assertGreater(create, -1)
        self.assertGreater(set_category, create)
        self.assertGreater(open_call, set_category)
        self.assertIn("PSDBCategoryOrUnfiled(gMainCategory)", body)
        failure = body[set_category:open_call]
        self.assertIn("err != errNone", failure)
        self.assertIn("PSDBDeleteNote(", failure)
        self.assertIn("PSShowError(err)", failure)
        self.assertIn("return;", failure)

    def test_save_current_clears_fresh_only_on_success(self):
        body = function_body(NOTESESSION, "PSSaveCurrent")
        match = re.search(
            r"if\s*\(\s*err\s*==\s*errNone\s*\)\s*\{[^}]*gNoteFresh\s*=\s*false\s*;",
            body,
            re.S,
        )
        self.assertIsNotNone(match)
        self.assertIn("gNoteFreshTitle[0] = '\\0'", body)

    def test_delete_current_clears_fresh_after_delete(self):
        body = function_body(NOTEFORM, "PSDeleteCurrent")
        delete = body.find("PSDBDeleteNote(")
        clear = body.find("gNoteFresh = false")
        self.assertGreater(delete, -1)
        self.assertGreater(clear, delete)
        title_clear = body.find("gNoteFreshTitle[0] = '\\0'")
        self.assertGreater(title_clear, delete)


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
            "gNoteFreshTitle",
            "PSAppStateShouldDeleteFresh(",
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
            "PSAppStateShouldDeleteFresh(",
        ):
            self.assertIn(condition, before)
        self.assertRegex(
            before,
            r"PSAppStateShouldDeleteFresh\s*\(\s*gNewTitle\s*,\s*"
            r"gNoteFreshTitle\s*,\s*gNewBody\s*\)",
        )
        self.assertNotIn("PSDBGetTitle(", body)
        self.assertNotIn("StrCompare(", body)
        after = body[delete:]
        for assignment in (
            "gCurrentValid = false",
            "gTitle[0] = '\\0'",
            "gBody[0] = '\\0'",
            "gNoteFresh = false",
            "gNoteFreshTitle[0] = '\\0'",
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
        saved_branch = body[save : body.find("PS_FLUSH_SAVED", save)]
        self.assertNotIn("gNoteFresh", saved_branch)
        self.assertNotIn("gNoteFreshTitle", saved_branch)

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



class NavPersistenceContractTests(unittest.TestCase):
    def test_nav_preference_constants_and_types_are_declared(self):
        header = strip_comments(APPSTATE_H.read_text(encoding="utf-8"))
        self.assertRegex(header, r"#\s*define\s+PS_PERSIST_NAV_PREF_ID\s+0x5054\b")
        self.assertRegex(header, r"#\s*define\s+PS_NAV_PERSIST_VERSION\s+1\b")
        self.assertRegex(
            header,
            r"typedef\s+struct\s+PSNavPersistStateTag\s*\{[^}]*"
            r"UInt16\s+version\s*;[^}]*UInt16\s+count\s*;[^}]*"
            r"Char\s+titles\s*\[\s*PS_HISTORY_DEPTH\s*\]\s*\[\s*"
            r"PS_TITLE_MAX\s*\+\s*1\s*\]\s*;[^}]*\}\s*PSNavPersistState\s*;",
            re.S,
        )
        for name in ("PSNavPersistDefaults", "PSNavPersistValid",
                     "PSNavPersistLoad", "PSNavPersistSave"):
            self.assertRegex(
                header,
                r"\b(?:void|Boolean)\s+" + name + r"\s*\(\s*"
                r"(?:const\s+)?PSNavPersistState\s*\*\s*stateP\s*\)\s*;",
            )

    def test_nav_persist_validation_checks_bounds_and_canonical_titles(self):
        body = function_body(APPSTATE, "PSNavPersistValid")
        for token in (
            "PS_NAV_PERSIST_VERSION",
            "PS_HISTORY_DEPTH",
            "count",
            "titles",
            "PSNavPersistCanonical",
        ):
            self.assertIn(token, body)
        canonical = function_body(APPSTATE, "PSNavPersistCanonical")
        for token in ("PS_TITLE_MAX", "'\\0'", "' '", "0x20", "0x7f"):
            self.assertIn(token, canonical)

    def test_nav_persist_load_and_save_use_separate_preference_block(self):
        load = function_body(APPSTATE, "PSNavPersistLoad")
        save = function_body(APPSTATE, "PSNavPersistSave")
        self.assertIn("PrefGetAppPreferences(", load)
        self.assertIn("PS_PERSIST_NAV_PREF_ID", load)
        self.assertIn("PS_NAV_PERSIST_VERSION", load)
        self.assertIn("PSNavPersistDefaults(", load)
        self.assertIn("PSNavPersistValid(", load)
        self.assertIn("PrefSetAppPreferences(", save)
        self.assertIn("PS_PERSIST_NAV_PREF_ID", save)
        self.assertIn("PSNavPersistValid(", save)

    def test_navstate_exports_and_imports_fixed_stride_titles(self):
        header = strip_comments(NAVSTATE_H.read_text(encoding="utf-8"))
        self.assertRegex(
            header,
            r"\bUInt16\s+PSNavStateGet\s*\(\s*Char\s*\*\s*buf\s*,"
            r"\s*UInt16\s+maxEntries\s*\)\s*;",
        )
        self.assertRegex(
            header,
            r"\bBoolean\s+PSNavStateSet\s*\(\s*const\s+Char\s*\*\s*buf\s*,"
            r"\s*UInt16\s+count\s*\)\s*;",
        )
        get_body = function_body(NAVSTATE, "PSNavStateGet")
        set_body = function_body(NAVSTATE, "PSNavStateSet")
        self.assertIn("PS_HISTORY_DEPTH", get_body)
        self.assertIn("PS_TITLE_MAX + 1", get_body)
        self.assertIn("PS_HISTORY_DEPTH", set_body)
        self.assertIn("PS_TITLE_MAX + 1", set_body)
        self.assertIn("PSNavReset(", set_body)

    def test_stop_application_saves_navigation_history_from_note_form(self):
        body = function_body(LIFECYCLE, "PSStopApplication")
        for token in (
            "PSNavPersistDefaults(",
            "PSNavStateGet(",
            "PSNavPersistSave(",
            "PS_HISTORY_DEPTH",
            "PS_FLUSH_SAVED",
            "PS_FLUSH_DRAFT",
        ):
            self.assertIn(token, body)
        defaults = body.find("PSNavPersistDefaults(")
        get = body.find("PSNavStateGet(")
        save = body.find("PSNavPersistSave(")
        close = body.find("FrmSaveAllForms()")
        self.assertGreater(defaults, -1)
        self.assertGreater(get, defaults)
        self.assertGreater(save, get)
        self.assertLess(save, close)
        self.assertRegex(
            body,
            r"PSNavStateGet\s*\(\s*[^,]+,\s*PS_HISTORY_DEPTH\s*\)",
        )

    def test_start_application_restores_and_filters_nav_history(self):
        start = function_body(LIFECYCLE, "PSStartApplication")
        self.assertIn("PSRestoreNavigationState(", start)
        self.assertLess(
            start.find("PSAppStateLoad(&state)"),
            start.find("PSRestoreNavigationState("),
        )
        self.assertRegex(
            start,
            r"if\s*\(\s*restoreSession\s*&&\s*"
            r"sStartupFormID\s*==\s*NoteForm\s*\)\s*\{\s*"
            r"PSRestoreNavigationState\s*\(\s*\)\s*;\s*\}",
            "navigation history restore must be gated to normal launch "
            "(restoreSession) and a restored NoteForm",
        )
        restore = function_body(LIFECYCLE, "PSRestoreNavigationState")
        for token in (
            "PSNavPersistLoad(",
            "PSDBFindByTitle(",
            "PSNavStateSet(",
            "titles",
        ):
            self.assertIn(token, restore)
        self.assertGreaterEqual(restore.count("PSDBFindByTitle("), 1)
        self.assertRegex(
            restore,
            r"PSDBFindByTitle\s*\([^)]*\).*errNone",
        )

    def test_goto_new_globals_resets_navigation_history_and_find_does_not(self):
        body = function_body(LIFECYCLE, "PilotMain")
        goto = body[body.find("cmd == sysAppLaunchCmdGoTo"):]
        find = body[body.find("cmd == sysAppLaunchCmdFind"):
                    body.find("cmd == sysAppLaunchCmdGoTo")]
        self.assertIn("PSNavReset()", goto)
        self.assertIn("sysAppLaunchFlagNewGlobals", goto)
        self.assertIn("PSStartApplication(false)", goto)
        self.assertNotIn("PSStartApplication(true)", goto)
        self.assertLess(
            goto.find("PSStartApplication(false)"),
            goto.find("PSNavReset()"),
        )
        self.assertLess(
            goto.find("PSNavReset()"),
            goto.find("PSGoToRecord("),
        )
        self.assertNotIn("PSNavReset()", find)
        self.assertNotIn("sysAppLaunchFlagNewGlobals", find)

    def test_find_uses_subcall_flag_to_gate_global_db_reuse(self):
        body = function_body(LIFECYCLE, "PilotMain")
        find = body[body.find("cmd == sysAppLaunchCmdFind"):
                    body.find("cmd == sysAppLaunchCmdGoTo")]
        self.assertRegex(
            find,
            r"appIsActive\s*=\s*\(\s*launchFlags\s*&\s*"
            r"sysAppLaunchFlagSubCall\s*\)\s*!=\s*0\s*;",
        )
        self.assertRegex(find, r"PSSearch\s*\(\s*appIsActive\s*,")
        self.assertNotIn("gNoteDB", find)
        source = strip_comments(LIFECYCLE.read_text(encoding="utf-8"))
        self.assertRegex(
            source,
            r"static\s+void\s+PSSearch\s*\(\s*Boolean\s+reuseOpenDB\s*,",
        )

    def test_goto_new_globals_does_not_arm_cursor_or_nav_restore(self):
        body = function_body(LIFECYCLE, "PilotMain")
        normal = body[body.find("sysAppLaunchCmdNormalLaunch"):
                      body.find("sysAppLaunchCmdSaveData")]
        goto = body[body.find("cmd == sysAppLaunchCmdGoTo"):]
        self.assertIn("PSStartApplication(true)", normal)
        self.assertIn("PSStartApplication(false)", goto)
        start = goto.find("PSStartApplication(false)")
        reset = goto.find("PSNavReset()", start)
        record = goto.find("PSGoToRecord(", reset)
        self.assertGreaterEqual(start, 0)
        self.assertGreater(reset, start)
        self.assertGreater(record, reset)
        source = strip_comments(LIFECYCLE.read_text(encoding="utf-8"))
        self.assertRegex(
            source,
            r"static\s+Err\s+PSStartApplication\s*\(\s*"
            r"Boolean\s+restoreSession\s*\)\s*\{",
        )

    def test_go_back_skips_missing_history_entries(self):
        body = function_body(NOTESESSION, "PSGoBack")
        pop = body.find("PSNavPop(")
        resolve = body.find("PSEngResolveLink(")
        load = body.find("PSLoadNote(")
        self.assertGreater(pop, -1)
        self.assertGreater(resolve, pop)
        self.assertGreater(load, resolve)
        self.assertRegex(
            body,
            r"while\s*\(\s*PSNavPop\s*\([^{]*\{[^}]*"
            r"PSEngResolveLink\s*\([^)]*\)\s*;[^}]*"
            r"if\s*\(\s*err\s*==\s*errNone\s*\)\s*\{[^}]*"
            r"PSLoadNote\s*\(",
            re.S,
        )



class LifecycleContractTests(unittest.TestCase):
    def test_stop_application_flushes_saves_and_closes_in_order(self):
        body = function_body(LIFECYCLE, "PSStopApplication")
        order = (
            "PSFlushActiveNote(true",
            "PSAppStateSave(&state)",
            "FrmSaveAllForms()",
            "FrmCloseAllForms()",
            "PSFreeList()",
            "PSDBClose()",
        )
        positions = []
        for token in order:
            index = body.find(token)
            self.assertGreater(index, -1, "missing %s in PSStopApplication" % token)
            positions.append(index)
        self.assertEqual(positions, sorted(positions))
        for forbidden in ("PSShowError", "FrmAlert", "FrmCustomAlert"):
            self.assertNotIn(forbidden, body)

    def test_stop_application_persists_note_and_draft_state(self):
        body = function_body(LIFECYCLE, "PSStopApplication")
        for token in (
            "PSDBGetRecordInfo",
            "PS_FLUSH_DRAFT",
            "hasDraftTitle",
            "draftTitle",
            "gCurrentValid",
            "NoteForm",
        ):
            self.assertIn(token, body)
        self.assertRegex(body, r"PSDBGetRecordInfo\s*\(\s*gCurrentIndex\s*,")
        flush = body.find("PSFlushActiveNote(true")
        record_info = body.find("PSDBGetRecordInfo(")
        self.assertLess(flush, record_info)
        self.assertEqual(len(re.findall(r"\bhasDraftTitle\s*=\s*1\b", body)), 1)
        self.assertRegex(
            body,
            r"if\s*\(\s*flushed\s*==\s*PS_FLUSH_DRAFT\s*\)\s*\{[^}]*"
            r"hasDraftTitle\s*=\s*1\s*;",
        )
        conditions = if_conditions(body)
        self.assertTrue(
            any(
                "FrmGetActiveFormID() == NoteForm" in condition
                and "gCurrentValid" in condition
                for condition in conditions
            ),
            "stop must only flush when NoteForm is active with a loaded note",
        )

    def test_start_application_restores_persisted_state(self):
        body = function_body(LIFECYCLE, "PSStartApplication")
        for token in (
            "PSAppStateLoad(&state)",
            "dmAllCategories",
            "PSDBCategoryIsValid",
            "PSDBFindRecordByID",
            "PSLoadNote(",
            "hasDraftTitle",
            "draftTitle",
            "sStartupFormID = MainForm",
            "sStartupFormID = NoteForm",
            "state.lastNoteID",
            "gNoteFresh = false",
            "gNoteFreshTitle[0] = '\\0'",
        ):
            self.assertIn(token, body)
        self.assertLess(body.find("sStartupFormID = MainForm"),
                        body.find("sStartupFormID = NoteForm"))


    def test_stop_application_captures_note_cursor_state(self):
        body = function_body(LIFECYCLE, "PSStopApplication")
        capture = body.find("PSCaptureNoteCursor(")
        flush = body.find("PSFlushActiveNote(true")
        self.assertGreater(flush, -1)
        self.assertGreater(capture, -1)
        self.assertLess(flush, capture)
        self.assertRegex(
            body,
            r"PSCaptureNoteCursor\s*\(\s*&\s*state\.titleCursor\s*,\s*"
            r"&\s*state\.bodyCursor\s*,\s*&\s*state\.focusField\s*\)\s*;",
        )

    def test_capture_note_cursor_reads_fields_and_focus(self):
        body = function_body(NOTESESSION, "PSCaptureNoteCursor")
        for token in (
            "FrmGetFormPtr(NoteForm)",
            "NoteTitleField",
            "NoteBodyField",
            "FldGetInsPtPosition(",
            "FrmGetFocus(",
            "PS_TITLE_MAX",
            "PS_BODY_MAX",
        ):
            self.assertIn(token, body)
        self.assertGreaterEqual(body.count("FldGetInsPtPosition("), 2)
        self.assertRegex(body, r"focusField\s*=\s*1|\*focusFieldP\s*=\s*1")

    def test_start_application_restores_cursor_state(self):
        body = function_body(LIFECYCLE, "PSStartApplication")
        for token in (
            "gRestoreTitleCursor = state.titleCursor",
            "gRestoreBodyCursor = state.bodyCursor",
            "gRestoreFocusField = state.focusField",
            "gRestoreCursor = true",
        ):
            self.assertIn(token, body)
        reset = body.find("gRestoreCursor = false")
        load = body.find("PSAppStateLoad(&state)")
        self.assertGreater(reset, -1)
        self.assertGreater(load, -1)
        self.assertLess(reset, load)
        self.assertRegex(
            body,
            r"if\s*\(\s*restoreSession\s*\)\s*\{[^}]*"
            r"gRestoreTitleCursor\s*=\s*state\.titleCursor\s*;[^}]*"
            r"gRestoreBodyCursor\s*=\s*state\.bodyCursor\s*;[^}]*"
            r"gRestoreFocusField\s*=\s*state\.focusField\s*;[^}]*"
            r"gRestoreCursor\s*=\s*true\s*;\s*\}",
            "cursor/focus restore must only be armed for normal launch",
        )

    def test_populate_note_form_applies_restored_cursor_and_focus(self):
        body = function_body(NOTESESSION, "PSPopulateNoteForm")
        for token in (
            "gRestoreCursor",
            "gRestoreTitleCursor",
            "gRestoreBodyCursor",
            "gRestoreFocusField",
            "FldSetInsPtPosition(titleP",
            "FldSetInsPtPosition(bodyP",
            "FrmSetFocus(",
        ):
            self.assertIn(token, body)
        self.assertRegex(body, r"gRestoreCursor\s*=\s*false")
        title_pos = body.find("FldSetInsPtPosition(titleP")
        body_pos = body.find("FldSetInsPtPosition(bodyP")
        self.assertGreater(title_pos, -1)
        self.assertGreater(body_pos, -1)
        self.assertIn("NoteTitleField", body)
        self.assertIn("NoteBodyField", body)
        self.assertLess(body.find("PSSetField("), title_pos)
        self.assertLess(body.find("PSSetField("), body_pos)
        self.assertLess(title_pos, body.find("FldDrawField(bodyP)"))
        self.assertLess(body_pos, body.find("FldDrawField(bodyP)"))

    def test_pilot_main_normal_launch_uses_startup_form(self):
        body = function_body(LIFECYCLE, "PilotMain")
        start = body.find("sysAppLaunchCmdNormalLaunch")
        save_data = body.find("sysAppLaunchCmdSaveData")
        self.assertGreater(start, -1)
        self.assertGreater(save_data, start)
        normal = body[start:save_data]
        self.assertIn("FrmGotoForm(sStartupFormID)", normal)
        self.assertNotIn("FrmGotoForm(MainForm)", normal)
        self.assertIn("PSStartApplication(true)", normal)
        self.assertLess(normal.find("PSStartApplication(true)"),
                        normal.find("FrmGotoForm(sStartupFormID)"))

    def test_pilot_main_save_data_flushes_active_note_without_delete(self):
        body = function_body(LIFECYCLE, "PilotMain")
        start = body.find("sysAppLaunchCmdSaveData")
        self.assertGreater(start, -1)
        find = body.find("sysAppLaunchCmdFind", start)
        branch = body[start:] if find < 0 else body[start:find]
        conditions = if_conditions(branch)
        self.assertTrue(
            any(
                "FrmGetActiveFormID() == NoteForm" in condition
                and "gCurrentValid" in condition
                for condition in conditions
            ),
            "SaveData must be guarded by active NoteForm and loaded note",
        )
        self.assertRegex(branch, r"PSFlushActiveNote\s*\(\s*false\s*,")
        for forbidden in ("PSShowError", "FrmAlert", "FrmCustomAlert"):
            self.assertNotIn(forbidden, branch)

    def test_pilot_main_keeps_find_and_goto_branches(self):
        body = function_body(LIFECYCLE, "PilotMain")
        find = body.find("sysAppLaunchCmdFind")
        goto = body.find("sysAppLaunchCmdGoTo")
        self.assertGreater(find, -1)
        self.assertGreater(goto, -1)
        self.assertLess(find, goto)
        self.assertIn("PSSearch(", body[find:goto])
        self.assertIn("PSGoToRecord(", body[goto:])

    def test_goto_override_still_queues_note_form_load_and_goto(self):
        body = function_body(LIFECYCLE, "PSGoToRecord")
        close = body.find("FrmCloseAllForms()")
        load = body.find("frmLoadEvent")
        goto = body.find("frmGotoEvent")
        self.assertGreater(close, -1)
        self.assertGreater(load, close)
        self.assertGreater(goto, load)
        self.assertIn("NoteForm", body[load:goto])
        self.assertIn("NoteForm", body[goto:])
        self.assertGreaterEqual(len(re.findall(r"\bEvtAddEventToQueue\s*\(", body)), 2)


if __name__ == "__main__":
    unittest.main()
