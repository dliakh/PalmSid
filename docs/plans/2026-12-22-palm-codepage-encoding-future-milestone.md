# Future Milestone: Palm Code Page (CP1252) Text Encoding Conversion

**Date:** 2026-12-22  
**Status:** Future / proposed, not scheduled  
**Target:** Separate branch and MR after `feat/relax-vault-title-slug`; candidate next minor release (user-visible sync behavior change)  
**Affected Systems:** Desktop sync tool (`sync/`), sync tests and documentation. The Palm OS app stores raw single-byte text in its active ROM code page and is not expected to change.

> **Process note:** This plan is unrelated to `feat/relax-vault-title-slug`, but it was added on that branch. Out-of-scope plan changes should normally go into a separate branch/MR; however, details worth recording in a plan sometimes emerge while working on another change (especially during testing), so this one is kept here for now. Next time an out-of-scope plan change appears, flag it and evaluate splitting it into its own branch/MR.

## Summary

Add an explicit text-encoding boundary between the UTF-8 Obsidian vault and the single-byte character set used by Palm OS. In phase 1, target **CP1252 (Windows-1252)** only: it matches the default English/Latin Palm OS code page and covers the majority of users. CP1251 (Cyrillic) and other code pages are deferred.

No automatic charset detection or per-note encoding switching is planned. The device has one active code page at a time (changing it requires a reboot), and raw PDB bytes cannot reliably identify which code page produced them. Keep the codec isolated behind named helpers so a later explicit CP1251 setting can be added without redesigning sync.

## Motivation

During manual testing with an accidental Greek `μ` in a note title, characters outside the Palm code page displayed incorrectly in Obsidian and as mojibake in `palmsid_title`. More generally, non-ASCII text does not round-trip cleanly today:

- Obsidian stores UTF-8; the sync tool encodes UTF-8 bytes into the PDB.
- Palm OS interprets those bytes using its active single-byte code page, producing mojibake and incorrect byte-length accounting.
- Bytes typed on the Palm in its code page are not valid UTF-8; `surrogateescape` turns them into lone surrogates, which appear as replacement/mojibake in Obsidian frontmatter and are dropped from filenames by `slugify_title`.

## CP1252 Mapping Properties

CP1252 is an unambiguous single-byte encoding for its defined values:

- 251 byte values have defined Unicode mappings; every one maps to a distinct Unicode code point and encodes back to the same byte.
- Five byte values are undefined: `0x81`, `0x8D`, `0x8F`, `0x90`, `0x9D`. Python's `cp1252` codec rejects them; existing PDB bytes need an explicit fallback policy.
- Example round-trips:
  - micro sign `µ` (U+00B5) ↔ `0xB5`
  - `é` (U+00E9) ↔ `0xE9`
  - `€` (U+20AC) ↔ `0x80`
- Characters outside CP1252 are not representable, including Greek `μ` (U+03BC), Cyrillic characters, and standalone combining marks.
- Do not apply NFKD before encoding: NFKD maps micro sign `µ` (U+00B5) to Greek `μ` (U+03BC), which is not in CP1252. Vault filename slugification may still normalize independently.

## Current Implementation Snapshot

- `sync/palmsid_pdb.py` defines `encode_text`/`decode_text` as UTF-8 with `surrogateescape`; these cover titles, bodies, category labels, hashing, byte limits, packed records, and ordering.
- `TITLE_MAX` (80) and `BODY_MAX` (4096) are PDB byte limits. With UTF-8 input, non-ASCII characters consume multiple bytes; with CP1252 they consume one byte.
- `canonicalize_title` works on encoded bytes to match the device's ASCII-only case folding/whitespace/control handling.
- Vault files and frontmatter are UTF-8; `scan_vault`/`render_note_text` use UTF-8 with `surrogateescape`.
- Sync state stores content/record hashes computed over `encode_text(...)`; a codec change can change those hashes for non-ASCII notes.
- Device code in `src/` treats text as NUL-terminated `Char` byte strings and does no encoding conversion.

## Goals

- Round-trip all CP1252-representable text cleanly between UTF-8 vault files and PDB byte strings, including titles, bodies, category labels, filenames and conflict titles.
- Keep `TITLE_MAX`/`BODY_MAX` accounting based on the Palm-encoded byte length.
- Preserve exact title identity in frontmatter and canonical title rules matching the device.
- Keep sync moving when vault text cannot be represented in CP1252: replace unmapped characters with `?` on the Palm side and emit a clear warning, rather than failing the whole sync and requiring manual cleanup first.
- Keep existing ASCII-only notes completely unchanged.

## Non-goals / anti-goals

- No CP1251, KOI8-R, or other code pages in phase 1 (future phase/option).
- No automatic code-page detection or language heuristics.
- No per-note code-page switching.
- No Palm OS UI/font changes or on-device Unicode support.
- No PDB record-format or AppState schema change solely for encoding conversion.
- No automatic lossy transliteration without an explicit user decision.

## Decisions

- **Unrepresentable characters:** do not fail the sync. Replace characters not representable in CP1252 (for example Greek `μ` or Cyrillic) with `?` on the Palm side, emit a warning identifying the affected note/field, and finish the sync. Preserve the original Unicode in the vault while the Palm side remains unchanged; if the user later edits the Palm side and pushes it to the vault, the vault loses those characters as expected for a Palm edit. Canonical title keys and content hashes must use the same CP1252-with-replacement encoding so these notes do not appear as conflicts on every subsequent sync.

## Open Questions to Settle Before Implementation

- **Existing non-ASCII notes and state migration:** existing PDBs may contain UTF-8 bytes from previous syncs, and state hashes were computed from UTF-8/surrogateescape. Decide whether to detect/convert legacy bytes, bump state metadata, require a fresh state/re-sync, or document a one-time migration.
- **Undefined CP1252 bytes:** five byte values are undefined in CP1252. Recommend decoding them as `?` with a warning under the same non-blocking policy rather than rejecting or leaving invalid UTF-8 in vault files.
- **Title collisions after replacement:** two distinct vault titles that differ only in unrepresentable characters (for example `aμ` and `a?`) would map to the same Palm title. Decide how to detect and report that collision without losing data.
- **Unicode normalization:** decide whether to normalize vault text to NFC before CP1252 encoding (so `e` + combining acute maps to `é`), and how that interacts with canonical title identity.
- **Configuration surface:** phase 1 can use a single CP1252 codec constant; decide later whether to expose an explicit `--palm-encoding`/wrapper environment option for CP1251 when that phase starts.
- **Device verification:** confirm the Palm OS ROM maps the CP1252 0x80–0x9F extension range and symbols such as `€`, `œ`, `š`, `ž`, `Ÿ` the same way as Python's `cp1252` codec and that the device font renders the tested characters.

## Phased Implementation Plan

### Phase 0 — Decisions and migration policy

- [ ] Confirm warning wording for `?` replacement and title-collision handling.
- [ ] Decide legacy PDB/state migration behavior for existing non-ASCII notes.
- [ ] Decide undefined-byte handling and NFC normalization.
- [ ] Add a short design spec before implementation if the decisions expand beyond this plan.

### Phase 1 — CP1252 codec boundary

- [ ] Introduce a single named Palm encoding policy and CP1252 encode/decode helpers in `sync/palmsid_pdb.py` (or a small dedicated module).
- [ ] Update `encode_text`/`decode_text` call sites so PDB titles, bodies and category labels use CP1252 while vault I/O remains UTF-8.
- [ ] Ensure `validate_title`, `validate_body`, `truncate_body`, `fit_to_storage`, conflict-title sizing and packed records use CP1252 byte lengths.
- [ ] Keep ASCII-only bytes/behavior identical to today.
- [ ] Add unit tests for the full defined CP1252 map, micro sign, accented Latin characters, undefined bytes, `?` replacement of unrepresentable characters, and byte boundaries.

### Phase 2 — Sync, state and vault integration

- [ ] Make `scan_vault`, filename generation, conflict artifacts, tombstones and trash artifacts handle decoded CP1252 Unicode titles correctly.
- [ ] Update state hash/migration policy so existing non-ASCII notes are handled deliberately rather than appearing as spurious conflicts.
- [ ] Replace unrepresentable text with `?` on the Palm side, emit warnings once per affected note/field, and preserve original vault text while the Palm side is unchanged.
- [ ] Add sync round-trip tests for French/Latin-1 text in titles and bodies, filenames, categories, and conflict filenames.
- [ ] Verify canonical title matching against the device contract fixture still passes.

### Phase 3 — Documentation and release

- [ ] Document supported CP1252 behavior and any migration steps in `README.md`/`CHANGELOG.md`.
- [ ] Treat the behavior change as a minor release per `RELEASING.md` unless the final migration policy requires otherwise.
- [ ] Bump `VERSION`, update `CHANGELOG.md` and `tools/test_changelog.py`, and tag after manual validation.

### Phase 4 — Hardware verification

- [ ] Sync a vault containing French/Latin-1 punctuation and `µ` to a device running CP1252; confirm title/body display on device and round-trip edits.
- [ ] Confirm characters from the CP1252 0x80–0x9F range display as expected, or document device/font limitations.
- [ ] Confirm an unrepresentable character is shown as `?` on the device, produces a warning, and does not break the sync or corrupt the vault copy.
- [ ] Confirm a 80-byte title and 4096-byte body with CP1252 non-ASCII text enforce the device limits correctly.

## Files Expected to Change

| Area | Likely files |
| --- | --- |
| Codec and PDB domain rules | `sync/palmsid_pdb.py` (possibly a new small codec module) |
| Sync policy and CLI/config | `sync/palmsid_sync.py`, `sync/palmsid_wrapper.py`, `sync/sync.sh` if configurable |
| State migration/metadata | `sync/palmsid_state.py` |
| Vault integration | `sync/palmsid_vault.py` |
| Tests | `sync/test_sync.py`, `sync/test_vault.py`, `sync/test_domain.py`, `sync/test_pdb.py` (if present) |
| Documentation/release | `README.md`, `CHANGELOG.md`, `VERSION`, `tools/test_changelog.py` |

## Cost / Difficulty Assessment

Overall: **medium**.

| Work item | Difficulty | Notes |
| --- | --- | --- |
| CP1252 encode/decode helpers and mapping tests | Low | Standard library `cp1252`; main risk is fallback/error policy. |
| Byte-limit and canonicalization integration | Medium | Many call sites assume UTF-8 byte counts. |
| State/hash migration for existing notes | Medium-High | Must avoid spurious conflicts or silent rewrites. |
| Unrepresentable-character warning and `?` replacement | Medium | Needs per-note context and consistent hashing/keys to avoid repeated conflicts. |
| Hardware validation | Low-Medium | Depends on Palm ROM/font coverage of extended characters. |

## Main Risks

- Unwarned data loss when characters that cannot be represented in CP1252 become `?` on the Palm side.
- Distinct vault titles collapsing to the same CP1252-with-replacement key.
- Spurious both-sides-changed conflicts for existing non-ASCII notes after changing the default encoding.
- Length-limit mismatches between UTF-8 vault text and CP1252 PDB bytes (titles, bodies, categories, conflict suffixes).
- Palm OS code-page or font variations in the 0x80–0x9F range.
- Filename collisions or malformed names when decoded titles contain newly representable characters.

## Acceptance Criteria

- All CP1252-representable text round-trips byte-for-byte and character-for-character through PDB sync and vault files.
- ASCII-only notes and fixtures behave identically to before.
- Unrepresentable text is replaced with `?` on the Palm side with a warning, sync completes, and the original vault copy is preserved while the Palm side is unchanged.
- Byte limits and canonical title rules match the device for CP1252 input.
- `make test` and `make sync-test` pass, and manual device/vault validation succeeds before the minor release.
