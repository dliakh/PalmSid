"""Contract tests for post-v0.6 backlog and physical-test checklist docs."""

import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
README = ROOT / "README.md"
BACKLOG = ROOT / "docs" / "plans" / "2026-12-26-post-v0.6-backlog.md"
CHECKLIST = ROOT / "docs" / "releasing" / "physical-test-checklist.md"
GUIDELINES = ROOT / "docs" / "reviews" / "palmos-guidelines-checklist.md"
RELEASE_NOTES = ROOT / "docs" / "releasing" / "RELEASE_NOTES.md"
SYSTEM_SPEC = (
    ROOT / "docs" / "superpowers" / "specs"
    / "2026-12-27-v0.6.0-system-specification.md"
)
FUTURE_LEFT_BACK = (
    ROOT / "docs" / "plans"
    / "2026-12-24-link-cursor-left-back-future-milestone.md"
)


class ReadmeWikilinkDocsContractTests(unittest.TestCase):
    def test_readme_documents_alias_escape_and_title_chars(self):
        text = README.read_text(encoding="utf-8").lower()
        for phrase in (
            "[[note title|alternative text]]",
            "table-escaped",
            "\\|",
            "remain valid",
            "cannot be wikilink targets",
        ):
            self.assertIn(phrase, text)


class BacklogDocsContractTests(unittest.TestCase):
    def setUp(self):
        self.text = BACKLOG.read_text(encoding="utf-8").lower()

    def test_backlog_keeps_about_icon_and_records_title_styling_polish(self):
        self.assertIn("about dialog icon", self.text)
        self.assertIn("about dialog title styling", self.text)
        self.assertIn("window title", self.text)
        self.assertIn("tab", self.text)
        self.assertIn("resource layout", self.text)
        self.assertIn("implemented in the post-v0.6 ui/ux batch", self.text)

    def test_backlog_records_left_button_exit_and_native_look_goal(self):
        for phrase in (
            "left-button",
            "selection/object-focus",
            "note screen",
            "note list",
            "native look-and-feel",
            "release goal",
        ):
            self.assertIn(phrase, self.text)
        self.assertIn("no left-button navigation changes in v0.6.0", self.text)

    def test_future_left_back_proposal_is_marked_superseded(self):
        text = FUTURE_LEFT_BACK.read_text(encoding="utf-8").lower()
        self.assertIn(
            "superseded by 2026-12-27-5-way-focus-alignment-design.md",
            text,
        )
        self.assertIn("2026-12-28-note-left-back-done-design.md", text)

    def test_backlog_keeps_sync_observations(self):
        self.assertIn("sync observation: empty-note", self.text)
        self.assertIn("sync observation: colon-title", self.text)


class ReleaseNotesDocsContractTests(unittest.TestCase):
    def test_release_notes_describe_v0_9_0_wikilink_alias_release(self):
        notes = RELEASE_NOTES.read_text(encoding="utf-8").lower()
        self.assertIn("# palmsid v0.9.0 release notes", notes)
        for phrase in (
            "wikilink alias",
            "alternative text",
            "table-escaped",
            "alerttitleunlinkable",
            "alertnolinkablenotes",
            "insert link",
            "no pdb schema or sync behavior changed",
            "only after editing",
            "selected category",
        ):
            self.assertIn(phrase, notes)

    def test_release_notes_list_deferred_known_issues_from_backlog(self):
        notes = RELEASE_NOTES.read_text(encoding="utf-8").lower()
        self.assertIn("known issues deliberately deferred", notes)
        for phrase in (
            "empty-note edit conflict/wipe",
            "colon-title slug/`_2` behavior",
        ):
            self.assertIn(phrase, notes)
        self.assertIn("2026-12-26-post-v0.6-backlog.md", notes)
        for resolved in (
            "about dialog icon",
            "about dialog title styling",
            "left button focus exit",
            "insert link / link dialog center activation",
        ):
            self.assertNotIn(resolved, notes)


class SystemSpecContractTests(unittest.TestCase):
    def test_as_built_system_spec_covers_shipped_behaviour(self):
        self.assertTrue(SYSTEM_SPEC.is_file(),
                        "canonical v0.6.0 system specification must exist")
        text = SYSTEM_SPEC.read_text(encoding="utf-8").lower()
        for phrase in (
            "as-built system specification",
            "global find",
            "strastyped",
            "command toolbar",
            "preventfieldbuttons",
            "link-cursor",
            "preferences",
            "known limitations",
            "palmsid-sync-device",
            "reproducibility checklist",
        ):
            self.assertIn(phrase, text)

    def test_system_spec_records_about_modal_badge_polish(self):
        text = SYSTEM_SPEC.read_text(encoding="utf-8").lower()
        for phrase in ("aboutbadgebitmap", "formbitmap", "modal", "67 18"):
            self.assertIn(phrase, text)

    def test_system_spec_documents_noteform_app_focus_left(self):
        text = SYSTEM_SPEC.read_text(encoding="utf-8").lower()
        for phrase in (
            "psnavstatepeek",
            "psnavcangoback",
            "psactivatenotecontrol",
            "app-focus left",
        ):
            self.assertIn(phrase, text)

    def test_system_spec_documents_in_app_help_and_modal_tips(self):
        text = SYSTEM_SPEC.read_text(encoding="utf-8").lower()
        for phrase in ("helpoverviewtext", "frmhelp", "helplinktips",
                       "helpinsertlinktips", "helpid"):
            self.assertIn(phrase, text)

    def test_system_spec_documents_wikilink_alias_support(self):
        text = SYSTEM_SPEC.read_text(encoding="utf-8").lower()
        for phrase in (
            "alias",
            "first `|`",
            "table-escaped",
            "alerttitleunlinkable",
            "alertnolinkablenotes",
            "insert link",
            "no unaddressable title characters (`# ^ [ ]`)",
            "skipping titles containing `# ^ [ ] |`",
            "auto-saves do not alert",
        ):
            self.assertIn(phrase, text)

    def test_system_spec_documents_insert_link_category_selector(self):
        text = SYSTEM_SPEC.read_text(encoding="utf-8").lower()
        for phrase in (
            "insertlinkcategorytrigger",
            "insertlinkcategorylist",
            "psmodallistdialogreset",
            "this note's category",
            "empty list",
            "stylus-only",
        ):
            self.assertIn(phrase, text)


class ChecklistDocsContractTests(unittest.TestCase):
    def setUp(self):
        self.lines = CHECKLIST.read_text(encoding="utf-8").splitlines()
        self.unchecked = [
            line.lower() for line in self.lines if line.strip().startswith("- [ ]")
        ]

    def test_checklist_covers_about_modal_title_and_badge(self):
        text = "\n".join(
            line for line in self.unchecked
            if "options → about" in line or "about dialog" in line)
        self.assertTrue(text)
        for phrase in ("native modal title", "product badge", "legible",
                       "redrawn", "note form"):
            self.assertIn(phrase, text)

    def test_checklist_covers_active_and_inactive_global_find(self):
        find_lines = "\n".join(
            line for line in self.unchecked if "global find" in line
        )
        for phrase in (
            "active launch context",
            "inactive launch context",
            "reuses the open database",
            "opens the database read-only",
            "early stop",
            "missing-database",
        ):
            self.assertIn(phrase, find_lines)

    def test_checklist_requires_rightmost_delete_button_on_both_forms(self):
        delete_lines = [
            line for line in self.unchecked if "delete note button" in line
        ]
        self.assertGreaterEqual(len(delete_lines), 2)
        for line in delete_lines:
            self.assertIn("rightmost position", line)
            self.assertIn("not leftmost", line)
        self.assertTrue(any("main list" in line for line in delete_lines))
        self.assertTrue(any("note form" in line for line in delete_lines))

    def test_checklist_covers_insert_link_5way_focus(self):
        matching = [
            line
            for line in self.unchecked
            if "insert link" in line and "5-way" in line
        ]
        self.assertTrue(matching)
        self.assertTrue(
            any(
                "browse mode" in line
                and "selection mode" in line
                and "left" in line
                and "center" in line
                and "linkform" in line
                for line in matching
            )
        )

    def test_checklist_keeps_body_cursor_retest_item_unchecked(self):
        matching = [
            line
            for line in self.unchecked
            if "insertion point partway through a note body" in line
        ]
        self.assertTrue(matching)
        self.assertTrue(
            any(
                "body still focused" in line
                and "insertion point at the same position" in line
                for line in matching
            )
        )

    def test_checklist_covers_help_overview_and_modal_tips(self):
        text = "\n".join(self.unchecked).lower()
        for phrase in (
            "options → help", "native scrollable help dialog", "unsaved edits",
            "navigation history", "back still returns",
            "linkform and insertlinkform", "native modal title bar",
            "system **i**", "tips dialog", "about still has no tips",
            "hardware controls",
        ):
            self.assertIn(phrase, text)

    def test_checklist_covers_wikilink_aliases(self):
        text = "\n".join(self.unchecked).lower()
        for phrase in (
            "alias links",
            "5-way",
            "selection",
            "picker",
            "when the target note is missing",
            "raw `[[target|alternative text]]`",
            "sync round-trip",
            "table-escaped",
            "non-blocking warning",
            "still saves the title unchanged",
            "app-switch auto-save",
            "titles containing `#`, `^`, `[`, `]`, or `|`",
        ):
            self.assertIn(phrase, text)

    def test_checklist_covers_insert_link_category_selector(self):
        matching = [
            line.lower()
            for line in self.unchecked
            if "insert link" in line.lower() and "category" in line.lower()
        ]
        text = "\n".join(matching)
        for phrase in (
            "current note's category",
            "category pop-up below the list",
            "empty category",
            "all",
            "stylus-only",
        ):
            self.assertIn(phrase, text)


class GuidelinesChecklistDocsContractTests(unittest.TestCase):
    def test_guidelines_checklist_records_help_and_affected_rows(self):
        text = GUIDELINES.read_text(encoding="utf-8").lower()
        for phrase in ("helpid", "frmhelp", "helpoverviewtext",
                       "tips dialog", "insertlinkform", "graffiti",
                       "menuhelp"):
            self.assertIn(phrase, text)

    def test_guidelines_checklist_records_insert_link_category_popup(self):
        text = GUIDELINES.read_text(encoding="utf-8").lower()
        for phrase in (
            "insertlinkcategorytrigger",
            "stylus-only",
            "category pop-up",
            "title bar",
        ):
            self.assertIn(phrase, text)


if __name__ == "__main__":
    unittest.main()
