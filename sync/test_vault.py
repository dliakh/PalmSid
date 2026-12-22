"""Tests for vault frontmatter, paths, filenames and trash artifacts."""

import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import palmsid_sync as sync
import palmsid_vault as vault


class FrontMatterTests(unittest.TestCase):
    def test_unterminated_front_matter_is_treated_as_body(self):
        text = (
            "---\n"
            "palmsid_title: Hidden\n"
            "palmsid_category: Work\n"
            "body line\n"
        )

        front = vault.parse_front_matter(text)

        self.assertEqual(front.values, {})
        self.assertEqual(front.lines, [])
        self.assertEqual(front.body, text)
        self.assertEqual(front.newline, "\n")

    def test_unterminated_crlf_front_matter_keeps_crlf_marker(self):
        text = "---\r\npalmsid_title: Hidden\r\nbody line\r\n"

        front = vault.parse_front_matter(text)

        self.assertEqual(front.values, {})
        self.assertEqual(front.lines, [])
        self.assertEqual(
            front.body, "---\npalmsid_title: Hidden\nbody line\n"
        )
        self.assertEqual(front.newline, "\r\n")

    def test_delimited_front_matter_extracts_values_and_body(self):
        text = (
            "---\n"
            'palmsid_title: "Quoted: Title"\n'
            "palmsid_category: Work\n"
            "palmsid_truncated: true\n"
            "---\n"
            "first line\n"
            "second line"
        )

        front = vault.parse_front_matter(text)

        self.assertEqual(
            front.values,
            {
                "palmsid_title": "Quoted: Title",
                "palmsid_category": "Work",
                "palmsid_truncated": "true",
            },
        )
        self.assertEqual(
            front.lines,
            [
                'palmsid_title: "Quoted: Title"',
                "palmsid_category: Work",
                "palmsid_truncated: true",
            ],
        )
        self.assertEqual(front.body, "first line\nsecond line")
        self.assertEqual(front.newline, "\n")

    def test_single_quoted_values_unescape_doubled_quotes(self):
        text = (
            "---\n"
            "palmsid_title: 'It''s Work'\n"
            "palmsid_category: 'Single'\n"
            "---\n"
            "body"
        )

        front = vault.parse_front_matter(text)

        self.assertEqual(front.values["palmsid_title"], "It's Work")
        self.assertEqual(front.values["palmsid_category"], "Single")

    def test_malformed_double_quoted_value_has_outer_quotes_removed(self):
        text = '---\npalmsid_title: "Bad \\q"\n---\nbody'

        front = vault.parse_front_matter(text)

        self.assertEqual(front.values["palmsid_title"], "Bad \\q")
        self.assertEqual(front.lines, ['palmsid_title: "Bad \\q"'])

    def test_render_preserves_unrelated_front_matter_lines(self):
        existing = (
            "---\n"
            "palmsid_title: Old\n"
            "palmsid_category: Work\n"
            "palmsid_truncated: false\n"
            "aliases: [Old]\n"
            "tags: foo\n"
            "# keep this comment\n"
            'custom_key: "keep: this"\n'
            "---\n"
            "old body\n"
        )
        note = sync.Note("New Title", "new body\nline two", "Personal")

        rendered = vault.render_note_text(note, existing)

        self.assertEqual(
            rendered,
            "---\n"
            "palmsid_title: New Title\n"
            "palmsid_category: Personal\n"
            "palmsid_truncated: false\n"
            "aliases: [Old]\n"
            "tags: foo\n"
            "# keep this comment\n"
            'custom_key: "keep: this"\n'
            "---\n"
            "new body\n"
            "line two",
        )

    def test_render_preserves_existing_crlf_newlines(self):
        existing = (
            "---\r\n"
            "palmsid_title: Old\r\n"
            "custom: keep\r\n"
            "---\r\n"
            "old body\r\n"
        )
        note = sync.Note("New", "new body", "Work")

        rendered = vault.render_note_text(note, existing)

        self.assertEqual(
            rendered,
            "---\r\n"
            "palmsid_title: New\r\n"
            "palmsid_category: Work\r\n"
            "palmsid_truncated: false\r\n"
            "custom: keep\r\n"
            "---\r\n"
            "new body",
        )


class VaultPathTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.vault = self.root / "vault"
        self.outside = self.root / "outside"
        self.vault.mkdir()
        self.outside.mkdir()

    def tearDown(self):
        self.temporary.cleanup()

    def test_safe_vault_path_rejects_file_symlink_escaping_vault(self):
        target = self.outside / "note.md"
        target.write_text("outside content", encoding="utf-8")
        (self.vault / "escape.md").symlink_to(target)

        with self.assertRaises(sync.SyncError) as raised:
            vault.safe_vault_path(self.vault, "escape.md")

        self.assertEqual(
            "vault path escapes the vault root: 'escape.md'",
            str(raised.exception),
        )
        self.assertEqual(target.read_text(encoding="utf-8"), "outside content")

    def test_safe_vault_path_rejects_directory_symlink_escaping_vault(self):
        (self.vault / "linked").symlink_to(self.outside, target_is_directory=True)

        with self.assertRaises(sync.SyncError) as raised:
            vault.safe_vault_path(self.vault, "linked/note.md")

        self.assertEqual(
            "vault path escapes the vault root: 'linked/note.md'",
            str(raised.exception),
        )

    def test_safe_vault_path_allows_symlink_inside_vault(self):
        target = self.vault / "real.md"
        target.write_text("inside", encoding="utf-8")
        (self.vault / "alias.md").symlink_to(target)

        resolved = vault.safe_vault_path(self.vault, "alias.md")

        self.assertEqual(resolved, target.resolve())

    def test_write_vault_note_refuses_escaping_symlink(self):
        target = self.outside / "note.md"
        target.write_text("outside content", encoding="utf-8")
        (self.vault / "escape.md").symlink_to(target)
        result = sync.SyncResult()

        with self.assertRaises(sync.SyncError) as raised:
            sync.write_vault_note(
                self.vault, "escape.md", sync.Note("Escape", "new body"), result
            )

        self.assertEqual(
            "vault path escapes the vault root: 'escape.md'",
            str(raised.exception),
        )
        self.assertEqual(target.read_text(encoding="utf-8"), "outside content")
        self.assertEqual(result.vault_writes, 0)
        self.assertEqual(sorted(p.name for p in self.vault.iterdir()), ["escape.md"])

    def test_write_note_ignores_pre_existing_temporary_symlink(self):
        target = self.outside / "target.txt"
        target.write_text("original", encoding="utf-8")
        (self.vault / "Note.md.palmsid-tmp").symlink_to(target)
        result = sync.SyncResult()
        note = sync.Note("Note", "body")

        sync.write_vault_note(self.vault, "Note.md", note, result)

        self.assertEqual(target.read_text(encoding="utf-8"), "original")
        self.assertTrue((self.vault / "Note.md").is_file())
        self.assertEqual(
            vault.parse_front_matter(
                (self.vault / "Note.md").read_text(encoding="utf-8")
            ).body,
            "body",
        )
        self.assertTrue((self.vault / "Note.md.palmsid-tmp").is_symlink())
        self.assertEqual(result.vault_writes, 1)

    def test_write_note_ignores_stale_temporary_file(self):
        stale = self.vault / "Note.md.palmsid-tmp"
        stale.write_text("stale residue", encoding="utf-8")
        result = sync.SyncResult()
        note = sync.Note("Note", "body")

        sync.write_vault_note(self.vault, "Note.md", note, result)

        self.assertEqual(stale.read_text(encoding="utf-8"), "stale residue")
        self.assertTrue((self.vault / "Note.md").is_file())
        self.assertEqual(result.vault_writes, 1)
        self.assertEqual(
            [p for p in self.vault.iterdir() if p.name.endswith(".palmsid-tmp")],
            [stale],
        )

    def test_write_note_cleans_temporary_file_on_keyboard_interrupt(self):
        result = sync.SyncResult()
        note = sync.Note("Note", "body")

        with mock.patch.object(vault.os, "replace", side_effect=KeyboardInterrupt):
            with self.assertRaises(KeyboardInterrupt):
                sync.write_vault_note(self.vault, "Note.md", note, result)

        self.assertFalse((self.vault / "Note.md").exists())
        self.assertEqual(list(self.vault.iterdir()), [])
        self.assertEqual(result.vault_writes, 0)

    def test_write_note_closes_fd_when_fdopen_fails(self):
        result = sync.SyncResult()
        note = sync.Note("Note", "body")
        real_open = os.open
        opened = []

        def tracking_open(*args, **kwargs):
            fd = real_open(*args, **kwargs)
            opened.append(fd)
            return fd

        with mock.patch.object(vault.os, "open", side_effect=tracking_open), \
                mock.patch.object(vault.os, "fdopen", side_effect=OSError("boom")):
            with self.assertRaises(OSError):
                sync.write_vault_note(self.vault, "Note.md", note, result)

        self.assertEqual(len(opened), 1)
        with self.assertRaises(OSError):
            os.fstat(opened[0])
        self.assertEqual(list(self.vault.iterdir()), [])
        self.assertEqual(result.vault_writes, 0)


class VaultFilenameTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.vault = self.root / "vault"
        self.vault.mkdir()

    def tearDown(self):
        self.temporary.cleanup()

    def test_empty_and_punctuation_only_titles_fall_back_to_note(self):
        for title in ("", "   ", "...", " . . "):
            with self.subTest(title=title):
                self.assertEqual(vault.slugify_title(title), "note")

        self.assertEqual(
            vault.choose_filename(self.vault, "...", set()), "note.md"
        )
        self.assertEqual(
            vault.choose_filename(self.vault, "...", {"note.md"}),
            "note_2.md",
        )

    def test_slugify_preserves_dots_and_printable_punctuation(self):
        cases = {
            "Note.1": "Note.1",
            "v1.0": "v1.0",
            "My Note?": "My Note?",
            "A & B": "A & B",
            "Q: R": "Q R",
            "my__note": "my__note",
            "v1.0: Draft? (A/B\\C)": "v1.0 Draft? (ABC)",
            'A.?!()&#[]|*"<>_Z': 'A.?!()&#[]|*"<>_Z',
            "A\x01B\x7fC": "ABC",
            "A  \t  B": "A B",
            "  \tNote.1 \n": "Note.1",
        }
        for title, expected in cases.items():
            with self.subTest(title=title):
                self.assertEqual(vault.slugify_title(title), expected)

    def test_slugify_drops_non_printable_unicode(self):
        surrogateescape_title = b"A\x80B".decode("utf-8", "surrogateescape")
        cases = {
            "A\x80B": "AB",
            "A\x9fB": "AB",
            "A\u202eB": "AB",
            "A\u200bB": "AB",
            "A\ue000B": "AB",
            "A\ud800B": "AB",
            surrogateescape_title: "AB",
            "A\u0085B": "AB",
            "A\u2028B": "AB",
            "A\u2029B": "AB",
        }
        for title, expected in cases.items():
            with self.subTest(title=title):
                self.assertEqual(vault.slugify_title(title), expected)
        self.assertEqual(
            vault.choose_filename(self.vault, "A\x80\u202eB", set()), "AB.md"
        )

    def test_slugify_strips_leading_and_trailing_dots_and_caps_length(self):
        self.assertEqual(vault.slugify_title(".v1.0."), "v1.0")
        self.assertEqual(vault.slugify_title("..Draft"), "Draft")
        self.assertEqual(vault.slugify_title("A" * 100), "A" * 80)
        self.assertEqual(
            vault.choose_filename(self.vault, "A" * 100, set()),
            "A" * 80 + ".md",
        )
        self.assertEqual(vault.slugify_title("A" * 79 + " B"), "A" * 79)
        self.assertEqual(vault.slugify_title("A" * 79 + ".B"), "A" * 79)

    def test_slugify_keeps_nfkd_normalization_and_combining_marks(self):
        self.assertEqual(vault.slugify_title("\uff21.1"), "A.1")
        self.assertEqual(vault.slugify_title("Caf\u00e9.1"), "Cafe\u0301.1")

    def test_slugify_caps_utf8_bytes_to_fit_generated_suffixes(self):
        title = "\u337f" * 26
        sync.validate_title(title)
        slug = vault.slugify_title(title)

        self.assertLessEqual(len(slug.encode("utf-8")), 217)
        conflict = vault.choose_conflict_filename(self.vault, title, set())
        self.assertLessEqual(len(conflict.encode("utf-8")), 255)

        result = sync.SyncResult()
        sync.write_vault_note(
            self.vault, slug + ".md", sync.Note(title, "body"), result
        )
        sync.write_trash_artifact(
            self.vault, slug + ".md", "body", "vault-deleted", result
        )
        self.assertTrue((self.vault / (slug + ".md")).is_file())
        self.assertEqual(result.vault_writes, 1)
        self.assertEqual(result.trash_writes, 1)

    def test_denylist_collisions_and_user_underscores_stay_distinct(self):
        self.assertEqual(vault.slugify_title("A: B"), "A B")
        self.assertEqual(vault.slugify_title("A / B"), "A B")
        self.assertEqual(
            vault.choose_filename(self.vault, "A / B", {"A B.md": "first"}),
            "A B_2.md",
        )
        self.assertEqual(vault.slugify_title("Note?"), "Note?")
        self.assertEqual(vault.slugify_title("Note_"), "Note_")
        self.assertEqual(
            vault.choose_filename(self.vault, "Note?", {"Note_.md": "first"}),
            "Note?.md",
        )

    def test_choose_filename_numbers_existing_file_collisions(self):
        first = self.vault / "My Note.md"
        first.write_text("existing note", encoding="utf-8")

        self.assertEqual(
            vault.choose_filename(self.vault, "My Note", {}), "My Note_2.md"
        )

        second = self.vault / "My Note_2.md"
        second.write_text("existing second note", encoding="utf-8")

        self.assertEqual(
            vault.choose_filename(self.vault, "My Note", {}), "My Note_3.md"
        )
        self.assertEqual(first.read_text(encoding="utf-8"), "existing note")
        self.assertEqual(
            second.read_text(encoding="utf-8"), "existing second note"
        )

    def test_choose_filename_numbers_used_name_collisions(self):
        used = {"My Note.md": "first", "My Note_2.md": "second"}

        self.assertEqual(
            vault.choose_filename(self.vault, "My Note", used), "My Note_3.md"
        )

    def test_choose_filename_appends_suffix_and_numbers_collisions(self):
        self.assertEqual(
            vault.choose_filename(self.vault, "My Note", {}, suffix="Palm"),
            "My Note_Palm.md",
        )
        used = {"My Note_Palm.md": "first"}
        self.assertEqual(
            vault.choose_filename(self.vault, "My Note", used, suffix="Palm"),
            "My Note_Palm_2.md",
        )

    def test_choose_conflict_filename_numbers_existing_file_collisions(self):
        first = self.vault / "My Note (Palm Conflict).md"
        first.write_text("existing conflict", encoding="utf-8")

        self.assertEqual(
            vault.choose_conflict_filename(self.vault, "My Note", {}),
            "My Note (Palm Conflict) 2.md",
        )

        second = self.vault / "My Note (Palm Conflict) 2.md"
        second.write_text("existing second conflict", encoding="utf-8")

        self.assertEqual(
            vault.choose_conflict_filename(self.vault, "My Note", {}),
            "My Note (Palm Conflict) 3.md",
        )
        self.assertEqual(first.read_text(encoding="utf-8"), "existing conflict")
        self.assertEqual(
            second.read_text(encoding="utf-8"), "existing second conflict"
        )

    def test_choose_conflict_filename_numbers_used_name_collisions(self):
        self.assertEqual(
            vault.choose_conflict_filename(self.vault, "My Note", set()),
            "My Note (Palm Conflict).md",
        )
        used = {
            "My Note (Palm Conflict).md": "first",
            "My Note (Palm Conflict) 2.md": "second",
        }
        self.assertEqual(
            vault.choose_conflict_filename(self.vault, "My Note", used),
            "My Note (Palm Conflict) 3.md",
        )

    def test_conflict_note_records_filename_and_key_for_next_conflict(self):
        note = sync.Note("My Note", "body")
        used_filenames = {}
        used_keys = {note.key}

        first_name, first = vault.conflict_note(
            self.vault, note, used_filenames, used_keys
        )
        second_name, second = vault.conflict_note(
            self.vault, note, used_filenames, used_keys
        )

        self.assertEqual(first_name, "My Note (Palm Conflict).md")
        self.assertEqual(first.title, "My Note (Palm Conflict)")
        self.assertEqual(second_name, "My Note (Palm Conflict) 2.md")
        self.assertEqual(second.title, "My Note (Palm Conflict) 2")
        self.assertEqual(
            used_filenames,
            {
                "My Note (Palm Conflict).md": first.key,
                "My Note (Palm Conflict) 2.md": second.key,
            },
        )
        self.assertEqual(
            used_keys,
            {
                "my note",
                "my note (palm conflict)",
                "my note (palm conflict) 2",
            },
        )


class TrashArtifactTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.vault = self.root / "vault"
        self.vault.mkdir()
        self.result = sync.SyncResult()
        patcher = mock.patch.object(
            vault.time, "strftime", return_value="20261221-120000"
        )
        self.strftime = patcher.start()
        self.addCleanup(patcher.stop)

    def tearDown(self):
        self.temporary.cleanup()

    def trash_dir(self):
        return self.vault / ".trash" / "PalmSid"

    def test_trash_artifact_uses_stem_stamp_and_label(self):
        sync.write_trash_artifact(
            self.vault,
            "notes/My Note.md",
            "original text",
            "palm-deleted",
            self.result,
        )

        expected = (
            self.trash_dir()
            / "My Note.20261221-120000.palm-deleted.md"
        )
        self.assertEqual(expected.read_text(encoding="utf-8"), "original text")
        self.assertEqual(
            sorted(p.name for p in self.trash_dir().iterdir()),
            ["My Note.20261221-120000.palm-deleted.md"],
        )
        self.assertEqual(self.result.trash_writes, 1)
        self.strftime.assert_called_once_with("%Y%m%d-%H%M%S")

    def test_trash_artifact_collisions_preserve_existing_files(self):
        existing = (
            self.trash_dir()
            / "My Note.20261221-120000.palm-deleted.md"
        )
        existing.parent.mkdir(parents=True)
        existing.write_text("existing artifact", encoding="utf-8")

        sync.write_trash_artifact(
            self.vault,
            "notes/My Note.md",
            "second text",
            "palm-deleted",
            self.result,
        )
        sync.write_trash_artifact(
            self.vault,
            "notes/My Note.md",
            "third text",
            "palm-deleted",
            self.result,
        )

        contents = {
            path.name: path.read_text(encoding="utf-8")
            for path in sorted(self.trash_dir().iterdir())
        }
        self.assertEqual(
            contents,
            {
                "My Note.20261221-120000.palm-deleted.md": "existing artifact",
                "My Note.20261221-120000.palm-deleted_2.md": "second text",
                "My Note.20261221-120000.palm-deleted_3.md": "third text",
            },
        )
        self.assertEqual(self.result.trash_writes, 2)

    def test_trash_artifact_uses_note_stem_when_relative_has_none(self):
        sync.write_trash_artifact(
            self.vault, "", "empty relative", "vault-deleted", self.result
        )

        expected = (
            self.trash_dir()
            / "note.20261221-120000.vault-deleted.md"
        )
        self.assertEqual(expected.read_text(encoding="utf-8"), "empty relative")
        self.assertEqual(self.result.trash_writes, 1)

    def test_trash_artifact_refuses_escaping_trash_symlink_without_creating_directories(self):
        outside = self.root / "outside"
        outside.mkdir()
        (self.vault / ".trash").symlink_to(outside, target_is_directory=True)

        with self.assertRaises(sync.SyncError) as raised:
            sync.write_trash_artifact(
                self.vault,
                "My Note.md",
                "text",
                "palm-deleted",
                self.result,
            )

        self.assertEqual(
            "vault path escapes the vault root: '.trash/PalmSid'",
            str(raised.exception),
        )
        self.assertFalse((outside / "PalmSid").exists())
        self.assertEqual(list(outside.iterdir()), [])
        self.assertEqual(self.result.trash_writes, 0)

    def test_trash_artifact_does_not_write_through_dangling_symlink(self):
        self.trash_dir().mkdir(parents=True)
        candidate = (
            self.trash_dir() / "My Note.20261221-120000.palm-deleted.md"
        )
        missing_target = self.vault / "important.md"
        candidate.symlink_to(missing_target)

        sync.write_trash_artifact(
            self.vault,
            "My Note.md",
            "text",
            "palm-deleted",
            self.result,
        )

        self.assertFalse(missing_target.exists())
        self.assertEqual(candidate.readlink(), missing_target)
        expected = (
            self.trash_dir() / "My Note.20261221-120000.palm-deleted_2.md"
        )
        self.assertEqual(expected.read_text(encoding="utf-8"), "text")
        self.assertEqual(self.result.trash_writes, 1)

    def test_trash_artifact_refuses_escaping_candidate_symlink(self):
        outside_target = self.root / "outside.md"
        outside_target.write_text("outside", encoding="utf-8")
        self.trash_dir().mkdir(parents=True)
        candidate = (
            self.trash_dir() / "My Note.20261221-120000.palm-deleted.md"
        )
        candidate.symlink_to(outside_target)

        with self.assertRaises(sync.SyncError) as raised:
            sync.write_trash_artifact(
                self.vault,
                "My Note.md",
                "text",
                "palm-deleted",
                self.result,
            )

        self.assertEqual(
            "vault path escapes the vault root: "
            "'.trash/PalmSid/My Note.20261221-120000.palm-deleted.md'",
            str(raised.exception),
        )
        self.assertEqual(outside_target.read_text(encoding="utf-8"), "outside")
        self.assertEqual(
            [path.name for path in self.trash_dir().iterdir()],
            ["My Note.20261221-120000.palm-deleted.md"],
        )
        self.assertEqual(self.result.trash_writes, 0)


if __name__ == "__main__":
    unittest.main()
