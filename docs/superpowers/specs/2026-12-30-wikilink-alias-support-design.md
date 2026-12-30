# Wikilink Alias Support Design

**Date:** 2026-12-30  
**Branch:** `fix/wikilink-alias`  
**Target release:** v0.9.0 (minor)

## Intent and why

Obsidian supports `[[target|alternative text]]`: the text before the first
pipe is the note title to resolve, and the text after it is the label displayed
by Obsidian. PalmSid syncs note bodies verbatim with Obsidian, so these links
already arrive on the device, but PalmSid currently treats the entire text
between `[[` and `]]` as the target title. Following `[[link|alternative text]]`
therefore searches for a note titled `link|alternative text` (and may offer to
create one) instead of opening the note titled `link`.

The fix must make PalmSid resolve only the target part while preserving the
raw link text unchanged for Obsidian round-trips.

## Goals

- Resolve `[[target|alias]]` to `target` everywhere PalmSid interprets a
  wikilink: Link button (cursor or selection), 5-way link-cursor mode, the
  Link picker and its deduplication, and missing-note creation.
- Keep the full raw syntax `[[target|alias]]` stored in the note body so sync
  never loses or rewrites the alias.
- Keep the whole `[[target|alias]]` token as one link span for highlighting,
  link-cursor navigation, and selection-based following.
- Treat the first `|` as the separator, trim target whitespace, and apply the
  existing title validation/canonicalization rules to the extracted target.
- Update user-facing help/docs, host tests, contract tests, and the physical
  test checklist for the new behavior.
- Release as v0.9.0 under the existing release gate.

## Non-goals

- Rendering only the alias in the note body or hiding `|alias` in the editor.
- Supporting other Obsidian link extensions such as `#heading`, `^block`,
  folder paths, embeds `![[...]]`, or escaped-pipe (`\|`) table semantics.
- Changing sync, PDB schema, title storage, filename mapping, or vault logic.
- Changing how `New Link` or `Insert Link` formats inserted links.

## Anti-goals

- Rewriting or normalizing note bodies on device or during sync.
- Splitting a link span so the alias is no longer part of the link.
- Changing unrelated wikilink syntax (nested brackets, line breaks, whitespace
  trimming, multiple links per line, limits).

## Constraints

- Palm OS 3.5, 68K, C89, 160x160 UI, 4,096-byte note body, 80-character title
  limit (`PS_TITLE_MAX`).
- No database/PDB schema or sync-format change.
- All existing link-parsing entry points in `src/engine.c` must agree on the
  same target-extraction rule.
- The change touches user-visible behavior, help resources, and the version
  resource, so it follows the full design/plan pipeline and the release gate in
  `RELEASING.md` (physical testing on the Tungsten E before merge/tag).

## Approaches considered

1. **Keep raw syntax; extract the target before the first `|` in the engine
   (chosen).** All existing link APIs return the resolved target title from
   `[[target|alias]]`; spans still cover the whole token. This is a small
   parser change, preserves Obsidian compatibility, and leaves sync untouched.
2. **Render only the alias on the Palm.** This would require display-only text
   transformation, cursor/selection offset mapping, scroll calculations, and
   careful edit round-tripping, with high risk of corrupting text or sync.
   Rejected as far outside the scope of a compatibility fix.
3. **Rewrite alias links to plain links during sync.** This would modify the
   user's Obsidian vault and silently drop aliases. Rejected as destructive.

## Detailed design

### Shared target extraction

Add one internal helper in `src/engine.c` (no new public API is required) that
takes the raw slice between `[[` and `]]` and extracts the link target:

1. Locate the first `|` in the raw slice.
2. Take only the bytes before that `|` as the target slice (or the whole slice
   when no `|` exists).
3. Apply the existing whitespace trimming and copy behavior to that target
   slice.
4. Reject an empty target as `PS_ERR_INVALID_LINK`/bad title using the existing
   validation paths.

Every current link target extraction call site uses this helper instead of
trimming the whole inner text:

- `PSEngLinkAtPosition`
- `PSEngLinkSpanTarget`
- `PSEngCollectLinks`
- `PSEngCollectLinkSpans` (validation for span collection)
- `PSEngLinkSpanAtSelection`

The title length limit applies to the extracted target, not to the combined
`target|alias` text, so a long alias does not make a valid target invalid.

### Link semantics

- `[[link|alternative text]]` resolves the title `link`.
- `[[ link |alternative text]]` resolves `link` (target whitespace trimmed).
- `[[link|]]` resolves `link`.
- `[[link|a|b]]` resolves `link`; only the first pipe separates the target.
- `[[link]]` behavior is unchanged.
- `[[|alias]]` is an invalid link (empty target).
- Existing whitespace-only, empty, line-break, nested-bracket, and
  case-insensitive matching rules are unchanged.
- Because `|` is now always a separator, a literal `|` cannot be part of a
  wikilink target; this matches Obsidian's link syntax.

### Span and navigation behavior

- `PSLinkSpan.start/end` still delimit the entire `[[...]]` token, including
  the pipe and alias.
- A cursor or selection anywhere in the token (target or alias, or on the
  brackets/closing brackets per existing rules) identifies the same link and
  follows the extracted target.
- 5-way link-cursor mode selects the whole token and opens the extracted
  target.
- `PSEngCollectLinks` returns resolved target titles only, in first-occurrence
  order, deduplicated by canonical title. For example,
  `[[Alice|Al]] [[Alice|A.]] [[Bob|B]]` yields `Alice`, `Bob`.
- The Link picker displays the resolved target title, and the sole-link fast
  path and picker selection both pass the resolved target to `PSFollowLink`.
- If the target note is missing, PalmSid prompts to create a note named after
  the target (`link`), not the full `link|alternative text`.
- Navigation history stores/uses the resolved target title as it does today.

### Preservation and sync

No `sync/` code changes. Note bodies are synced and stored as-is; editing and
saving keep the raw `[[target|alias]]` text. No normalization or migration of
existing notes is performed.

### Documentation and help copy

- Update the `LINKS` section of `HelpOverviewText` in `src/app.rcp` to mention
  that `[[Note Title|alternative text]]` links to `Note Title` and keeps the
  alternative text. Keep the copy terse enough for the 160x160 help dialog.
- Update `README.md`'s wikilink bullet to mention Obsidian alias syntax.
- Update the link-syntax section of
  `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md` (or the
  current canonical spec) to document target extraction before the first `|`.
- Add a physical-test checklist item covering alias links (open/follow via
  Link, 5-way, selection; picker; missing target creation; raw text survives a
  sync round-trip).
- Update contract tests that pin the help copy or documented behavior
  deliberately; do not weaken unrelated assertions.

## Testing and verification

- Add host C tests in `tests/host/test_engine.c` for every link API with:
  - basic alias resolution and whitespace trimming;
  - cursor/selection positions inside target and alias, and across the whole
  span;
  - spans including alias text, and invalid `[[|alias]]` skipped;
  - picker collection and canonical deduplication of alias variants;
  - long alias with a valid-length target;
  - multiple pipes and empty alias;
  - existing behavior unchanged for plain links.
- Run `make test`, `make sync-test`, `python3 tools/check_layout.py`, and the
  device build (`make build`, natively or via the pinned Docker image).
- Perform the Tungsten E physical test checklist, including the alias-link
  items, before merging the release PR or pushing any tag.

## Release plan

This is a user-visible sync/behavior change, so per `RELEASING.md` it is a
minor release: **v0.9.0**.

1. Merge the implementation PR from `fix/wikilink-alias` into `master` through
   GitHub after review and checks.
2. Create `release/v0.9.0` from up-to-date `master`, publish it, and update
   `VERSION`, `CHANGELOG.md`, `docs/releasing/RELEASE_NOTES.md`, and
   `tools/test_changelog.py` (keeping Makefile/workflow/contract version pins
   in sync as required).
3. Build the untagged candidate, run full verification, and physically test on
   the Tungsten E.
4. After explicit developer approval, merge the release PR, verify the tested
   tree, tag the tested commit `v0.9.0`, push the tag, and verify release
   artifacts.

## Left to the builder

- Choose the helper name/signature and exact C89 implementation details;
  ensure no new public engine API unless contract tests require it.
- Set the exact test vectors and expected error codes matching existing engine
  conventions.
- Finalize the help-copy wording and release-note phrasing without changing
  the behavior specified above.
