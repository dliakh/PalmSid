"""Contract tests for the Global Find database handle lifetime."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DB = ROOT / "src" / "db.c"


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
    def test_visit_search_records_reuses_open_database_without_reopening(self):
        body = function_body(DB, "PSDBVisitSearchRecords")
        branch = re.search(
            r"if\s*\(\s*gNoteDB\s*!=\s*NULL\s*\)\s*\{", body)
        self.assertIsNotNone(
            branch,
            "PSDBVisitSearchRecords must branch on gNoteDB != NULL before "
            "opening the database for search",
        )
        reuse, end = braced_block(body, branch.end() - 1)
        else_match = re.match(r"\s*else\s*\{", body[end:])
        self.assertIsNotNone(
            else_match,
            "PSDBVisitSearchRecords must keep an else branch for opening the "
            "database when it is not open",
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
            "only a null gNoteDB may take the read-only search open path",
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


if __name__ == "__main__":
    unittest.main()
