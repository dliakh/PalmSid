"""Contract tests for the Global Find database handle lifetime."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DB = ROOT / "src" / "db.c"
DB_H = ROOT / "src" / "db.h"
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


def braced_block(text, open_index):
    """Return (content, end_index) for the balanced block at open_index."""
    if text[open_index] != "{":
        raise AssertionError("expected '{' at %d" % open_index)
    depth = 0
    for index in range(open_index, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[open_index + 1 : index], index + 1
    raise AssertionError("unbalanced block")


class FindDatabaseContractTests(unittest.TestCase):
    def test_db_header_declares_reuse_flag_before_visitor(self):
        header = strip_comments(DB_H.read_text(encoding="utf-8"))
        self.assertRegex(
            header,
            r"Err\s+PSDBVisitSearchRecords\s*\(\s*Boolean\s+reuseOpenDB\s*,"
            r"\s*UInt16\s+startRecord\s*,"
            r"\s*PSDBSearchRecordFn\s+visitor\s*,\s*void\s*\*\s*context\s*,"
            r"\s*Boolean\s*\*\s*stoppedP\s*\)\s*;",
            "PSDBVisitSearchRecords must accept reuseOpenDB then startRecord",
        )

    def test_visit_search_records_reuse_is_gated_on_subcall_flag(self):
        source = strip_comments(DB.read_text(encoding="utf-8"))
        self.assertRegex(
            source,
            r"Err\s+PSDBVisitSearchRecords\s*\(\s*Boolean\s+reuseOpenDB\s*,"
            r"\s*UInt16\s+startRecord\s*,",
            "PSDBVisitSearchRecords must take reuseOpenDB then startRecord",
        )
        body = function_body(DB, "PSDBVisitSearchRecords")
        branch = re.search(
            r"if\s*\(\s*reuseOpenDB\s*&&\s*gNoteDB\s*!=\s*NULL\s*\)\s*\{", body)
        self.assertIsNotNone(
            branch,
            "PSDBVisitSearchRecords must reuse gNoteDB only when reuseOpenDB "
            "is true and gNoteDB != NULL",
        )
        self.assertNotIn(
            "gNoteDB",
            body[: branch.start()],
            "the inactive-launch path must not read gNoteDB before the "
            "guarded reuse branch",
        )
        reuse, end = braced_block(body, branch.end() - 1)
        else_match = re.match(r"\s*else\s*\{", body[end:])
        self.assertIsNotNone(
            else_match,
            "PSDBVisitSearchRecords must keep an else branch for opening the "
            "database when it is not reused",
        )
        open_path, _ = braced_block(body, end + else_match.end() - 1)
        self.assertRegex(
            reuse,
            r"\bdbP\s*=\s*gNoteDB\s*;",
            "an already-open database must be reused directly",
        )
        self.assertRegex(
            reuse,
            r"\bopenedHere\s*=\s*false\s*;",
            "reusing gNoteDB must not mark the search as the opener",
        )
        self.assertNotIn(
            "PSDBOpenForSearchInternal",
            reuse,
            "reusing gNoteDB must not call DmOpenDatabaseByTypeCreator via "
            "the search opener",
        )
        self.assertIn(
            "DmOpenDatabaseInfo(",
            reuse,
            "reusing gNoteDB must obtain cardNo/dbID with DmOpenDatabaseInfo",
        )
        self.assertIn(
            "PSDBOpenForSearchInternal",
            open_path,
            "only an inactive launch or null gNoteDB may take the read-only "
            "search open path",
        )
        self.assertNotIn(
            "gNoteDB",
            open_path,
            "the inactive-launch open path must not read global gNoteDB",
        )
        self.assertRegex(
            open_path,
            r"\bopenedHere\s*=\s*true\s*;",
            "the read-only search open path must record that search opened it",
        )

    def test_visit_search_records_closes_only_a_handle_it_opened(self):
        body = function_body(DB, "PSDBVisitSearchRecords")
        guarded = re.compile(
            r"if\s*\(\s*openedHere\s*\)\s*\{\s*"
            r"PSDBCloseForSearch\s*\(\s*dbP\s*\)\s*;\s*\}"
        )
        matches = list(guarded.finditer(body))
        self.assertGreaterEqual(
            len(matches),
            2,
            "both the early-stop and normal exits must close only when "
            "openedHere is true",
        )
        remainder = guarded.sub("", body)
        self.assertNotIn(
            "PSDBCloseForSearch",
            remainder,
            "no unguarded PSDBCloseForSearch call may close an already-open "
            "application database",
        )

    def test_visit_search_records_starts_at_start_record(self):
        body = function_body(DB, "PSDBVisitSearchRecords")
        self.assertRegex(
            body,
            r"\brecordNum\s*=\s*startRecord\s*;",
            "PSDBVisitSearchRecords must initialize iteration from startRecord",
        )
        self.assertNotRegex(
            body,
            r"\brecordNum\s*=\s*0\s*;",
            "PSDBVisitSearchRecords must not restart iteration at record 0",
        )

    def test_pilot_main_computes_subcall_flag_and_passes_it_to_search(self):
        body = function_body(LIFECYCLE, "PilotMain")
        find = body[body.find("cmd == sysAppLaunchCmdFind"):
                     body.find("cmd == sysAppLaunchCmdGoTo")]
        self.assertRegex(
            find,
            r"appIsActive\s*=\s*\(\s*launchFlags\s*&\s*"
            r"sysAppLaunchFlagSubCall\s*\)\s*!=\s*0\s*;",
            "PilotMain must derive Find active/globals availability from "
            "sysAppLaunchFlagSubCall",
        )
        self.assertRegex(
            find,
            r"PSSearch\s*\(\s*appIsActive\s*,\s*\(\s*FindParamsPtr\s*\)\s*"
            r"cmdPBP\s*\)\s*;",
            "PilotMain must pass the active flag to PSSearch",
        )
        self.assertLess(
            find.find("appIsActive"),
            find.find("PSSearch("),
        )

    def test_pilot_main_find_branch_avoids_app_globals(self):
        body = function_body(LIFECYCLE, "PilotMain")
        find = body[body.find("cmd == sysAppLaunchCmdFind"):
                     body.find("cmd == sysAppLaunchCmdGoTo")]
        for forbidden in (
            "PSNavReset",
            "sysAppLaunchFlagNewGlobals",
            "sNavPersist",
            "sStartupFormID",
            "gNoteDB",
        ):
            self.assertNotIn(
                forbidden,
                find,
                "the Find branch must not touch app globals: %s" % forbidden,
            )

    def test_find_yield_helper_ignores_record_zero_and_waits_sixteen(self):
        header = strip_comments(
            (ROOT / "src" / "find.h").read_text(encoding="utf-8"))
        self.assertRegex(
            header,
            r"\bBoolean\s+PSFindShouldYield\s*\(\s*UInt16\s+recordNum\s*,"
            r"\s*Boolean\s+eventAvail\s*\)\s*;",
        )
        body = function_body(ROOT / "src" / "find.c", "PSFindShouldYield")
        self.assertIn("recordNum > 0", body)
        self.assertRegex(body, r"\(?\s*recordNum\s*&\s*0x000f\s*\)?\s*==\s*0")
        self.assertIn("eventAvail", body)
        visit = function_body(LIFECYCLE, "PSSearchVisit")
        self.assertRegex(
            visit,
            r"PSFindShouldYield\s*\(\s*recordNum\s*,\s*"
            r"EvtSysEventAvail\s*\(\s*true\s*\)\s*\)",
            "PSSearchVisit must use PSFindShouldYield for event yielding",
        )
        self.assertNotRegex(
            visit,
            r"recordNum\s*&\s*0x000f",
            "PSSearchVisit must not duplicate the yield record rule",
        )

    def test_search_handles_full_header_and_starts_at_saved_record(self):
        body = function_body(LIFECYCLE, "PSSearch")
        header = body.find("FindDrawHeader")
        self.assertGreater(header, -1)
        more = body.find("findParamsP->more = true", header)
        ret = body.find("return;", header)
        visit = body.find("PSDBVisitSearchRecords(", header)
        self.assertGreater(more, header)
        self.assertGreater(ret, header)
        self.assertLess(more, visit,
                        "FindDrawHeader full result must return before search")
        self.assertLess(ret, visit,
                        "FindDrawHeader full result must return before search")
        self.assertRegex(
            body,
            r"if\s*\(\s*(?:ctx\.done|FindDrawHeader\s*\([^;]*\))\s*\)\s*\{"
            r"\s*findParamsP->more\s*=\s*true\s*;\s*return\s*;\s*\}",
            "PSSearch must set more and return when the Find screen is full",
        )

    def test_search_parses_as_typed_string_not_preconverted_find_string(self):
        body = function_body(LIFECYCLE, "PSSearch")
        self.assertRegex(
            body,
            r"PSFindParseWords\s*\(\s*findParamsP->strAsTyped\s*,",
            "Palm OS FindParams.strToFind is preconverted with the Palm "
            "caseless-value table, not plain lowercase ASCII; PSSearch must "
            "parse strAsTyped so PSFindFold matches stored record bytes",
        )
        self.assertNotRegex(
            body,
            r"findParamsP\s*->\s*strToFind\b",
            "PSSearch must not compare preconverted strToFind bytes against "
            "plain ASCII stored record data",
        )

    def test_search_signature_and_visit_call_forward_reuse_flag(self):
        source = strip_comments(LIFECYCLE.read_text(encoding="utf-8"))
        self.assertRegex(
            source,
            r"static\s+void\s+PSSearch\s*\(\s*Boolean\s+reuseOpenDB\s*,"
            r"\s*FindParamsPtr\s+findParamsP\s*\)\s*\{",
            "PSSearch must take reuseOpenDB as its first parameter",
        )
        body = function_body(LIFECYCLE, "PSSearch")
        self.assertRegex(
            body,
            r"PSDBVisitSearchRecords\s*\(\s*reuseOpenDB\s*,\s*"
            r"findParamsP->recordNum\s*,\s*"
            r"PSSearchVisit\s*,\s*&ctx\s*,\s*&stopped\s*\)\s*;",
            "PSSearch must forward reuseOpenDB and findParamsP->recordNum to "
            "PSDBVisitSearchRecords",
        )
        self.assertNotIn("gNoteDB", body)


if __name__ == "__main__":
    unittest.main()
