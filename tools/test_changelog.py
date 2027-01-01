import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CHANGELOG = ROOT / "CHANGELOG.md"
VERSION = ROOT / "VERSION"
BASELINE_SHA = "23f21fcc18ed483238e0801d475503e9157ea1b1"


class ChangelogTests(unittest.TestCase):
    def test_version_is_planned_release(self):
        self.assertEqual(VERSION.read_text(encoding="utf-8").strip(), "0.10.0")

    def test_changelog_has_baseline_and_release_sections(self):
        text = CHANGELOG.read_text(encoding="utf-8")
        self.assertIn("## [0.10.0] - 2027-01-01", text)
        self.assertIn("## [0.9.0] - 2026-12-30", text)
        self.assertIn("## [0.8.0] - 2026-12-29", text)
        self.assertIn("## [0.7.2] - 2026-12-28", text)
        self.assertIn("## [0.7.1] - 2026-12-28", text)
        self.assertIn("## [0.7.0] - 2026-12-27", text)
        self.assertIn("## [0.6.1] - 2026-12-27", text)
        self.assertIn("## [0.6.0] - 2026-12-26", text)
        self.assertNotIn("## [Unreleased]", text)
        self.assertIn("## [0.5.0] - 2026-12-24", text)
        self.assertIn("## [0.4.0] - 2026-12-22", text)
        self.assertIn("## [0.3.0] - 2026-12-17", text)
        self.assertIn("## [0.2.4] - 2026-12-16", text)
        self.assertIn("## [0.2.3] - 2026-12-16", text)
        self.assertIn("## [0.1.0] - 2026-12-01", text)
        self.assertIn(BASELINE_SHA, text)
        for removed in ("0.2.2", "0.2.1", "0.2.0"):
            self.assertNotIn("## [%s]" % removed, text)

    def test_changelog_covers_release_and_architecture_work(self):
        text = CHANGELOG.read_text(encoding="utf-8").lower()
        for phrase in ("release workflow", "version-derived", "architecture", "sync", "security", "layout", "-wmultichar", "ast.num", "scrollbar", "palmsid-sync", "punctuation"):
            self.assertIn(phrase, text)

    def test_changelog_covers_v0_6_0_work(self):
        text = CHANGELOG.read_text(encoding="utf-8").lower()
        for phrase in (
            "app state persistence",
            "app switch",
            "fresh-session",
            "draft-title",
            "sysapplaunchcmdsavedata",
            "new link",
            "alertinvalidlink",
            "circular",
            "144 dpi",
            "tungsten e",
            "about dialog",
            "gem glyph",
            "global find",
            "navigation history",
            "command-toolbar",
            "cursor",
            "inherit",
        ):
            self.assertIn(phrase, text)

    def test_changelog_covers_v0_7_0_ui_ux_work(self):
        text = CHANGELOG.read_text(encoding="utf-8").lower()
        for phrase in (
            "about dialog",
            "product badge",
            "modal",
            "formbitmap",
            "5-way",
            "browse mode",
            "selection mode",
            "object focus",
            "left",
            "link-cursor",
            "border",
        ):
            self.assertIn(phrase, text)

    def test_changelog_covers_v0_7_2_followup_work(self):
        text = CHANGELOG.read_text(encoding="utf-8").lower()
        for phrase in (
            "follow-up to v0.7.1",
            "app-focus left",
            "back",
            "done",
            "auto-repeat",
            "object-focus",
            "non-5-way",
        ):
            self.assertIn(phrase, text)

    def test_changelog_covers_v0_8_0_help_work(self):
        text = CHANGELOG.read_text(encoding="utf-8").lower()
        for phrase in (
            "in-app help",
            "options > help",
            "native modal tips",
            "helpoverviewtext",
            "helplinktips",
            "helpinsertlinktips",
            "helpid",
            "graffiti",
            "no sync behavior changed",
        ):
            self.assertIn(phrase, text)

    def test_changelog_covers_v0_9_0_wikilink_alias_work(self):
        text = CHANGELOG.read_text(encoding="utf-8").lower()
        for phrase in (
            "wikilink alias",
            "alternative text",
            "table-escaped",
            "alerttitleunlinkable",
            "alertnolinkablenotes",
            "insert link",
            "no sync behavior changed",
            "only after editing",
            "selected category",
        ):
            self.assertIn(phrase, text)

    def test_changelog_covers_v0_10_0_insert_link_category_work(self):
        text = CHANGELOG.read_text(encoding="utf-8").lower()
        for phrase in (
            "category selector",
            "current note's category",
            "stylus-only",
            "psmodallistdialogreset",
            "right-anchored",
            "full redraw",
            "no pdb schema or sync behavior changed",
        ):
            self.assertIn(phrase, text)


if __name__ == "__main__":
    unittest.main()
