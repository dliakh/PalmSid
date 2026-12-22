# Relax Vault Filename Normalisation — Design

**Date:** 2026-12-22
**Status:** Implemented on `feat/relax-vault-title-slug` (pending merge and release); security review added non-printable Unicode filtering and vault containment fixes

## Intent

Note titles on the Palm should survive sync into an Obsidian vault without printable punctuation being rewritten as `_`, so the `.md` filename matches the title the user typed. The user reported seeing `_` where a dot was expected and then a duplicate note after "fixing" the name in Obsidian. Relaxing filename normalisation removes the mismatch that invites manual edits; duplicate-note handling beyond that mismatch is a separate concern (see Non-goals).

## What we found

- **Title identity is already identical on both sides.** `PSEngCanonicalize` / `PSEngValidateTitle` (`src/engine.c`) and `canonicalize_title` / `validate_title` (`sync/palmsid_pdb.py`) both collapse ASCII whitespace, lowercase ASCII `A-Z`, drop control bytes, preserve high bytes, and reject NUL, empty/control-only titles, and >80-byte titles. Neither rejects `\`, `/`, `:`, `.`, or any other printable character. PDB records are NUL-terminated byte strings, so any non-NUL byte is storable.
- **Frontmatter preserves the exact title.** `render_note_text` (`sync/palmsid_vault.py`) writes `palmsid_title`, JSON-quoting values containing `:` or `\`; `scan_vault` reads it back and uses `path.stem` only when frontmatter is absent. Canonical note keys come from `palmsid_title`, not from the filename.
- **All character substitution happens in `slugify_title` (`sync/palmsid_vault.py:126`)**, which derives the vault *filename* only. It keeps alphanumerics, `-_.` and whitespace, drops `/`, `\` and control chars, replaces every other printable character with `_`, strips leading/trailing spaces and dots, collapses whitespace and `_` runs, falls back to `"note"`, and truncates to 80 characters.
- **In the current version (0.3.0), `.` is *not* mapped to `_`** (`Note.1` → `Note.1.md`). Trailing dots are stripped (`Note.` → `Note.md`), and adjacent punctuation such as `:` or `?` becomes `_` (`Note: 1.2` → `Note_ 1.2.md`). Before `f645757`, spaces were also replaced by `_`, which could make a dot-containing title look like the dot was rewritten.
- **Renaming only the `.md` file in Obsidian does not create a duplicate** while `palmsid_title` is unchanged: the sync key is unchanged and `sync()` keeps `vault_note.filename`. Duplicates require two distinct canonical keys (e.g. an edited `palmsid_title`, a newly created note without frontmatter, or a conflict artifact) interacting with the state tombstone/revival and `(Palm Conflict)` logic in `sync/palmsid_sync.py`.

## Goals

- Generated vault filenames keep all printable characters except those that are genuinely unsafe in an Obsidian filename on macOS/Linux.
- No change to Palm title acceptance, canonical title identity, PDB layout, or sync state format.
- Existing vault files remain valid; `palmsid_title` remains the authoritative title.

## Non-goals / anti-goals

- No changes to the C app (`src/`), `canonicalize_title`, `validate_title`, `scan_vault`, or `sync()` key/tombstone/conflict policy.
- No attempt to make Obsidian resolve wikilinks containing `\`, `/`, `:`, or `[]#^|` (Obsidian resolves links against filenames, not `palmsid_title`, and treats `[]#^|` as link syntax).
- No Windows-specific filename policy beyond what already exists (see Constraints); no automatic migration of existing vault filenames.
- Not a fix for duplicate notes caused by title edits or stale-PDB resurrection — that needs a concrete reproduction with the exact title before any policy change.

## Constraints

- Desktop filename safety is the only reason for character restriction:
  - Obsidian/OS forbidden on macOS/Linux: `\`, `/`, `:` (Windows additionally forbids `*?"<>|`).
  - Obsidian link-syntax characters `[]#^|` are discouraged in filenames but are not filesystem-illegal.
  - Path safety (`safe_vault_path` in `sync/palmsid_vault.py:113`): drop `/` and `\` so a title cannot escape the vault; strip leading/trailing `.` and spaces so no filename is hidden, empty, `..`, or ends in a dot/space.
  - Drop control chars (`< 0x20`, `0x7F`) and other non-printable Unicode (C1 controls, bidi/format controls, lone surrogates), while preserving combining marks.
- Keep the 80-character filename cap (with `.md` appended) to stay well under filesystem name limits and preserve current collision behaviour.
- Keep Python standard-library-only compatibility (project requires Python >= 3.7).
- `choose_filename`, `choose_conflict_filename`, and `safe_vault_path` continue to guarantee uniqueness and containment.

## Approaches considered

1. **Widen the `slugify_title` alphabet to a denylist of desktop-unsafe characters (chosen).** Small, local change in `sync/palmsid_vault.py`; keeps exact titles on Palm and in frontmatter; no C, PDB, or state changes. Directly fixes the punctuation→`_` mismatch without weakening path containment.
2. **Widen the alphabet and rework Obsidian renames / tombstone revival in `sync()` (deferred).** Would also address duplicate notes after title edits in Obsidian, but changes sync state/conflict policy and needs a confirmed reproduction of the user's exact sequence before design.
3. **Reject `\`, `/`, `:` in Palm titles on both sides (rejected).** Stricter, not more relaxed; would break existing PDB titles that contain those characters and buys nothing on the device, where they are harmless.

## Design

Change `slugify_title` in `sync/palmsid_vault.py` from an allowlist-plus-`_` substitution to a denylist that removes only unsafe characters:

- Normalise with `unicodedata.normalize("NFKD", title)` as today.
- Drop code points `< 0x20`, `== 0x7F`, `\`, `/`, `:`, and non-printable Unicode characters.
- Keep every other character verbatim — including `.`, `?`, `!`, `(`, `)`, `&`, `#`, `[`, `]`, `|`, `*`, `"`, `<`, `>`, and user-authored `_`.
- Collapse runs of whitespace to a single space (existing `SLUG_WS_RE`). Remove the `SLUG_UNDERSCORE_RE` collapse: underscores are no longer synthetic, so `my__note` should stay `my__note`.
- Strip leading/trailing spaces and dots; if the result is empty or `.`/`..`, use `"note"`; truncate to 80 characters.
- Leave `safe_vault_path`, `choose_filename`, `choose_conflict_filename`, `render_note_text`, `scan_vault`, and `sync()` unchanged. Frontmatter already quotes `:` and `\` safely.
- Record in the implementation (as a builder call, not a new decision) that `*?"<>|` are only dropped if cross-platform Windows vaults become a requirement; on macOS/Linux they are legal and useful to preserve.

### Tests to add

- `sync/test_vault.py`: `slugify_title` preserves dots and other punctuation (`Note.1`, `v1.0`, `My Note?`, `A & B`, `Q: R` → `Q R`, `my__note`), still drops `\`, `/`, `:`, control chars, strips leading/trailing dots/spaces, falls back to `"note"` for `"..."`/empty, and caps length at 80.
- `sync/test_sync.py`: round-trip a Palm note with punctuation (e.g. `Note.1: Draft?`) through `sync()` and assert both `palmsid_title` frontmatter and the vault filename preserve expected characters; assert a filename-only rename in Obsidian still produces no duplicate.

## Verification

- `make sync-test` and `make test` pass.
- `python3 -c` / unit tests confirm no `SyncError` on titles with `\`, `/`, `:` — they are accepted as titles and only stripped from filenames.
- Manual: sync a Palm note titled `v1.0: Draft?` and confirm the vault file is `v1.0 Draft?.md` with `palmsid_title: "v1.0: Draft?"`.

## Out of scope / follow-up

- If the user can provide the exact original Palm title and what was edited in Obsidian, investigate whether a separate duplicate/resurrection bug exists in `sync()` tombstone handling and design a fix separately.
- Obsidian wikilink resolution for titles containing `[]#^|` or `:` remains a separate cross-platform concern; frontmatter `palmsid_title` keeps the exact title available for future link mapping if wanted.
