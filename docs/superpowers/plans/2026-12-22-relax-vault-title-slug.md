# Relax Vault Filename Normalisation Implementation Plan

**Implementation status:** Implemented on `feat/relax-vault-title-slug` (pending merge and release); security review added non-printable Unicode filtering and vault containment fixes, and follow-up review added the UTF-8 byte cap, shared exclusive atomic writes, and vault-before-state/PDB commit ordering. This plan is kept as the historical execution record.

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make generated Obsidian vault filenames preserve printable punctuation from Palm note titles instead of rewriting it as `_`, while keeping path containment and the `palmsid_title` frontmatter unchanged.

**Architecture:** Replace the allowlist-plus-`_` substitution in `slugify_title` (`sync/palmsid_vault.py`) with a small denylist of desktop-unsafe characters, then verify with unit tests in `sync/test_vault.py` and end-to-end sync tests in `sync/test_sync.py`. No C, PDB, state, frontmatter, or `sync()` changes are needed because title identity already comes from `palmsid_title`.

**Tech Stack:** Python >= 3.7 standard library only, `unittest`, `make sync-test` / `make test`.

**Spec:** `docs/superpowers/specs/2026-12-22-relax-vault-title-slug-design.md`

## Global Constraints

- Desktop filename safety is the only reason for character restriction.
- Obsidian/OS forbidden on macOS/Linux: `\`, `/`, `:` (Windows additionally forbids `*?"<>|`).
- Obsidian link-syntax characters `[]#^|` are discouraged in filenames but are not filesystem-illegal.
- Path safety (`safe_vault_path` in `sync/palmsid_vault.py:113`): drop `/` and `\` so a title cannot escape the vault; strip leading/trailing `.` and spaces so no filename is hidden, empty, `..`, or ends in a dot/space.
- Drop control chars (`< 0x20`, `0x7F`).
- Keep the 80-character filename cap (with `.md` appended), capped to 217 UTF-8 bytes so generated names with the longest conflict/trash/temporary suffix stay within the 255-byte filesystem name limit and preserve current collision behaviour.
- Keep Python standard-library-only compatibility (project requires Python >= 3.7).
- `choose_filename`, `choose_conflict_filename`, and `safe_vault_path` continue to guarantee uniqueness and containment.
- No changes to the C app (`src/`), `canonicalize_title`, `validate_title`, `scan_vault`, or `sync()` key/tombstone/conflict policy.
- No automatic migration of existing vault filenames.

## Review Focus

- A Palm title containing `\` or `/` or `:` must still be accepted without `SyncError`, JSON-quoted in `palmsid_title`, and round-trip to the PDB exactly while only those characters are stripped from the filename — pinned by `SyncTests.test_backslash_slash_and_colon_are_accepted_as_titles` in Task 1 Step 2.
- Non-ASCII titles must still go through NFKD normalisation with combining marks preserved verbatim rather than dropped or rewritten — pinned by `VaultFilenameTests.test_slugify_keeps_nfkd_normalization_and_combining_marks` in Task 1 Step 1.
- Leading/trailing dots on otherwise valid titles must be stripped so no hidden file or `.`/`..` name is generated, while interior dots survive — pinned by `VaultFilenameTests.test_slugify_strips_leading_and_trailing_dots_and_caps_length` in Task 1 Step 1.
- Obsidian link-syntax and Windows-illegal punctuation (`[]#^|*?"<>`) and user-authored underscore runs must appear verbatim in the generated filename on macOS/Linux — pinned by `VaultFilenameTests.test_slugify_preserves_dots_and_printable_punctuation` in Task 1 Step 1.
- Titles that normalise to the same slug (e.g. `A: B` and `A / B`) must still get distinct numbered filenames, and user-authored `_` must not be conflated with substituted punctuation — pinned by `VaultFilenameTests.test_denylist_collisions_and_user_underscores_stay_distinct` in Task 1 Step 1.

---

### Task 1: Replace `slugify_title` allowlist with a desktop-unsafe denylist

**Files:**
- Modify: `sync/palmsid_vault.py:29-30`, `sync/palmsid_vault.py:126-144`
- Add: `sync/test_vault.py` (new test module; add methods to `VaultFilenameTests` after `test_empty_and_punctuation_only_titles_fall_back_to_note`)
- Modify: `sync/test_sync.py` (add methods to `SyncTests` after `test_new_palm_note_keeps_spaces_in_vault_filename`, around line 380)

**Interfaces:**
- Consumes: `SLUG_WS_RE` (`sync/palmsid_vault.py:29`); `unicodedata.normalize`; existing `SyncTests` helpers `note`, `write_pdb`, `active_markdown`, `read_markdown`, `pdb_notes`, `load_state` (`sync/test_sync.py:32-72`).
- Produces: `slugify_title(title: str) -> str` with unchanged signature, now preserving every printable character except `\`, `/`, `:`; `choose_filename(vault, title, used, suffix=None) -> str`, `choose_conflict_filename(vault, title, used) -> str`, `safe_vault_path(vault, relative) -> Path`, `render_note_text`, `scan_vault`, and `sync()` keep their existing signatures and behaviour.

- [x] **Step 1: Write the failing unit tests in `sync/test_vault.py`**

Insert these methods into `VaultFilenameTests`:

```python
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

    def test_slugify_strips_leading_and_trailing_dots_and_caps_length(self):
        self.assertEqual(vault.slugify_title(".v1.0."), "v1.0")
        self.assertEqual(vault.slugify_title("..Draft"), "Draft")
        self.assertEqual(vault.slugify_title("A" * 100), "A" * 80)
        self.assertEqual(
            vault.choose_filename(self.vault, "A" * 100, set()),
            "A" * 80 + ".md",
        )

    def test_slugify_keeps_nfkd_normalization_and_combining_marks(self):
        self.assertEqual(vault.slugify_title("\uff21.1"), "A.1")
        self.assertEqual(vault.slugify_title("Caf\u00e9.1"), "Cafe\u0301.1")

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
```

- [x] **Step 2: Write the failing sync tests in `sync/test_sync.py`**

Insert these methods into `SyncTests`:

```python
    def test_palm_note_with_punctuation_round_trips_through_vault(self):
        title = "Note.1: Draft?"
        note = self.note(title, "body")
        self.write_pdb([note])

        result = sync.sync(self.vault, self.pdb, self.state)

        self.assertEqual(result.conflicts, 0)
        path = self.vault / "Note.1 Draft?.md"
        self.assertTrue(path.is_file())
        self.assertIn("palmsid_title: " + json.dumps(title),
                      path.read_text(encoding="utf-8"))
        self.assertEqual(self.read_markdown(path).title, title)
        _, stored = self.pdb_notes()
        self.assertEqual(stored[note.key].title, title)

    def test_backslash_slash_and_colon_are_accepted_as_titles(self):
        title = "A/B: C\\D"
        note = self.note(title, "body")
        self.write_pdb([note])

        result = sync.sync(self.vault, self.pdb, self.state)

        self.assertEqual(result.conflicts, 0)
        path = self.vault / "AB CD.md"
        self.assertTrue(path.is_file())
        self.assertIn("palmsid_title: " + json.dumps(title),
                      path.read_text(encoding="utf-8"))
        self.assertEqual(self.read_markdown(path).title, title)
        _, stored = self.pdb_notes()
        self.assertEqual(stored[note.key].title, title)

    def test_filename_only_obsidian_rename_with_punctuation_creates_no_duplicate(self):
        title = "Note.1: Draft?"
        note = self.note(title, "body")
        self.write_pdb([note])
        sync.sync(self.vault, self.pdb, self.state)
        original = self.vault / "Note.1 Draft?.md"
        renamed = self.vault / "Renamed Draft?.md"
        original.rename(renamed)

        result = sync.sync(self.vault, self.pdb, self.state)

        self.assertEqual(result.conflicts, 0)
        self.assertEqual(result.trash_writes, 0)
        self.assertEqual(self.active_markdown(), [renamed])
        self.assertEqual(self.read_markdown(renamed).title, title)
        self.assertEqual(
            self.load_state()["notes"][note.key]["filename"],
            "Renamed Draft?.md",
        )
```

- [x] **Step 3: Run tests to verify they fail**

Run: `make sync-test`

Expected: FAIL in the new tests (e.g. `My Note?` → `My Note_`, `my__note` → `my_note`, `Note.1 Draft?.md` missing, `FileNotFoundError` on `original.rename(renamed)`).

- [x] **Step 4: Implement `slugify_title(title)` in `sync/palmsid_vault.py`**

Replace the body at `sync/palmsid_vault.py:126-144` with the NFKD + denylist algorithm:

- Normalise with `unicodedata.normalize("NFKD", title)` as today.
- Drop code points `< 0x20`, `== 0x7F`, `char in "\\/:"`, and any character where `not char.isprintable()` (C1 controls, bidi/format controls, lone surrogates); append `" "` for printable `char.isspace()` and every other character verbatim.
- Collapse whitespace with `SLUG_WS_RE.sub(" ", ...)` before `.strip(" .")` so leading/trailing tabs and newlines become spaces that get stripped.
- Truncate to 80 characters, re-strip leading/trailing spaces and dots, cap to 217 UTF-8 bytes (reserving room for the longest generated suffix), and re-strip again.
- Fall back to `"note"` when the result is empty or `.`/`..`.
- Remove the now-unused `SLUG_UNDERSCORE_RE` definition (`sync/palmsid_vault.py:30`) and its call.
- Add a comment inside `slugify_title` recording the spec's builder note: `*?"<>|` are legal on macOS/Linux and kept; they would only be dropped if cross-platform Windows vaults become a requirement.

Leave `safe_vault_path`, `choose_filename`, `choose_conflict_filename`, `render_note_text`, `scan_vault`, and `sync()` untouched.

- [x] **Step 5: Run unit and sync tests to verify they pass**

Run: `make sync-test`

Expected: PASS — 124 tests OK.

- [x] **Step 6: Verify the full test suite and the spec's manual example**

Run: `make test`

Expected: host C tests pass, 48 tool tests OK, layout check passes.

Then run:

```bash
python3 -c 'import sys; sys.path.insert(0, "sync"); import palmsid_vault as v; print(v.slugify_title("v1.0: Draft?"))'
```

Expected: `v1.0 Draft?`.

- [x] **Step 7: Commit**

```bash
git add sync/palmsid_vault.py sync/test_vault.py sync/test_sync.py
git commit -m "feat(sync): keep printable punctuation in vault filenames"
```
