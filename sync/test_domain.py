"""Behavior tests for the note domain model and its hashing/truncation rules.

These pin externally visible behavior (state digests, truncation boundaries,
validation failures) so a structural refactor of the model cannot silently
change what gets persisted or what users see.
"""

import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import palmsid_sync as sync

# Digest of Note("Safety Net", "line one\nline two", "Work"): title, a NUL,
# newline-normalized body, a NUL, the canonical category, a NUL.
SAFETY_NET_DIGEST = (
    "dc5cf493ae89a887dcaed3a0d0d02cc6616de8c913aa019b2f4b3c2ce76e5f33"
)


class DomainModelTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.vault = self.root / "vault"
        self.pdb = self.root / "PalmSidDB.pdb"
        self.state = self.root / ".palmsid_state.json"
        self.vault.mkdir()

    def tearDown(self):
        self.temporary.cleanup()

    def write_note_file(self, name, note):
        path = self.vault / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(sync.render_note_text(note), encoding="utf-8",
                        errors="surrogateescape")
        return path

    def test_sync_records_the_expected_content_digest(self):
        note = sync.Note("Safety Net", "line one\nline two", "Work")
        self.write_note_file("safety-net.md", note)

        sync.sync(self.vault, self.pdb, self.state)

        state = json.loads(self.state.read_text(encoding="utf-8"))
        entry = state["notes"]["safety net"]
        self.assertEqual(entry["content_hash"], SAFETY_NET_DIGEST)
        self.assertEqual(entry["record_hash"], SAFETY_NET_DIGEST)

    def test_digest_is_stable_across_newline_styles(self):
        lf = sync.Note("Safety Net", "line one\nline two", "Work")
        crlf = sync.Note("Safety Net", "line one\r\nline two", "Work")

        self.assertEqual(sync.content_hash(crlf), sync.content_hash(lf))
        self.assertEqual(sync.record_hash(crlf), sync.record_hash(lf))

    def test_digest_uses_the_canonical_category(self):
        shown = sync.Note("Safety Net", "line one\nline two", "  WORK  ")
        canonical = sync.Note("Safety Net", "line one\nline two", "work")

        self.assertEqual(sync.content_hash(shown), sync.content_hash(canonical))

    def test_truncation_boundary_keeps_a_full_sized_body(self):
        vault_note = sync.Note("Long", "x" * sync.BODY_MAX)

        stored = sync.pdb_note_from_vault(vault_note)

        self.assertFalse(stored.truncated)
        self.assertEqual(len(sync.encode_text(stored.body)), sync.BODY_MAX)
        self.assertEqual(vault_note.body, "x" * sync.BODY_MAX)
        self.assertFalse(vault_note.truncated)

    def test_truncation_marks_one_byte_over_the_limit(self):
        vault_note = sync.Note("Long", "x" * (sync.BODY_MAX + 1))

        stored = sync.pdb_note_from_vault(vault_note)

        self.assertTrue(stored.truncated)
        self.assertEqual(len(sync.encode_text(stored.body)), sync.BODY_MAX)
        self.assertEqual(len(vault_note.body), sync.BODY_MAX + 1)
        self.assertFalse(vault_note.truncated)

    def test_sync_rejects_an_oversized_vault_title_before_writing(self):
        long_title = "t" * (sync.TITLE_MAX + 1)
        self.write_note_file("long.md", sync.Note(long_title, "body"))

        with self.assertRaises(sync.SyncError):
            sync.sync(self.vault, self.pdb, self.state)

        self.assertFalse(self.pdb.exists())
        self.assertFalse(self.state.exists())


if __name__ == "__main__":
    unittest.main()
