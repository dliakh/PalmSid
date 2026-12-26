"""Contract tests for navigation and GoTo save ordering."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NOTESESSION = ROOT / "src" / "notesession.c"
LIFECYCLE = ROOT / "src" / "lifecycle.c"

SAVE_CALL = re.compile(r"\b(?:PSSaveCurrent|PSCommitCurrentNote)\s*\(")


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


class NavigationOrderContractTests(unittest.TestCase):
    def test_follow_link_commits_before_navigating(self):
        body = function_body(NOTESESSION, "PSFollowLink")
        save = SAVE_CALL.search(body)
        nav = body.find("PSNavFollowLink(")
        self.assertIsNotNone(save)
        self.assertGreater(nav, -1)
        self.assertLess(save.start(), nav)

    def test_go_back_commits_before_popping_history(self):
        body = function_body(NOTESESSION, "PSGoBack")
        save = SAVE_CALL.search(body)
        pop = body.find("PSNavPop(")
        self.assertIsNotNone(save)
        self.assertGreater(pop, -1)
        self.assertLess(save.start(), pop)

    def test_history_title_is_the_committed_title(self):
        body = function_body(NOTESESSION, "PSFollowLink")
        save = SAVE_CALL.search(body)
        nav = body.find("PSNavFollowLink(")
        self.assertIsNotNone(save)
        self.assertGreater(nav, -1)
        end = body.find(";", nav)
        self.assertIn("gTitle", body[nav:end])
        self.assertLess(save.start(), nav)

    def test_goto_commits_before_record_lookup(self):
        body = function_body(LIFECYCLE, "PSGoToRecord")
        save = SAVE_CALL.search(body)
        lookup = body.find("PSDBFindRecordByID(")
        self.assertIsNotNone(save)
        self.assertGreater(lookup, -1)
        self.assertLess(save.start(), lookup)

    def test_non_new_globals_goto_checks_database_state(self):
        body = function_body(LIFECYCLE, "PilotMain")
        branch = body[body.find("cmd == sysAppLaunchCmdGoTo") :]
        self.assertIn("PSDBIsOpen()", branch)

    def test_goto_reopens_a_closed_database(self):
        body = function_body(LIFECYCLE, "PilotMain")
        branch = body[body.find("cmd == sysAppLaunchCmdGoTo") :]
        open_call = branch.find("PSDBOpen()")
        self.assertGreater(open_call, -1)
        goto_call = branch.find("PSGoToRecord(", open_call + 1)
        self.assertGreater(goto_call, -1)

    def test_navigation_paths_share_the_commit_gate(self):
        header = (ROOT / "src" / "notesession.h").read_text(encoding="utf-8")
        self.assertIn("PSCommitCurrentNote(", header)
        for path, name in (
            (NOTESESSION, "PSFollowLink"),
            (NOTESESSION, "PSGoBack"),
            (LIFECYCLE, "PSGoToRecord"),
        ):
            body = function_body(path, name)
            self.assertIn("PSCommitCurrentNote(", body)
            self.assertNotIn("PSSaveCurrent(", body)

    def test_link_created_note_inherits_parent_category(self):
        body = function_body(NOTESESSION, "PSCreateNoteForNavigation")
        create = body.find("PSDBCreateNote(")
        set_category = body.find("PSDBSetCategory(")
        delete = body.find("PSDBDeleteNote(")
        self.assertGreater(create, -1)
        self.assertGreater(set_category, create)
        self.assertGreater(delete, set_category)
        self.assertRegex(
            body,
            r'PSDBCreateNote\s*\(\s*target\s*,\s*""\s*,\s*&\s*index\s*\)',
        )
        self.assertRegex(
            body,
            r"PSDBSetCategory\s*\(\s*index\s*,\s*"
            r"PSDBCategoryOrUnfiled\s*\(\s*gNoteCategory\s*\)\s*\)",
        )
        self.assertRegex(body, r"PSDBDeleteNote\s*\(\s*index\s*\)")
        failure = body[set_category:delete]
        self.assertIn("err != errNone", failure)

    def test_link_created_note_category_failure_rolls_back(self):
        body = function_body(NOTESESSION, "PSCreateNoteForNavigation")
        set_category = body.find("PSDBSetCategory(")
        delete = body.find("PSDBDeleteNote(")
        self.assertGreater(set_category, -1)
        self.assertGreater(delete, set_category)
        after_delete = body[delete:]
        self.assertRegex(after_delete, r"return\s+err\s*;")
        self.assertLess(delete, body.find("return errNone"))
        self.assertGreater(body.find("*indexP = index"), delete)

    def test_commit_gate_guards_valid_note_and_active_form(self):
        body = function_body(NOTESESSION, "PSCommitCurrentNote")
        self.assertIn("gCurrentValid", body)
        self.assertIn("NoteForm", body)
        self.assertIn("PSSaveCurrent(", body)


if __name__ == "__main__":
    unittest.main()
