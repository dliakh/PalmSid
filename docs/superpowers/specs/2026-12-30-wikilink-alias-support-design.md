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
- Handle Obsidian's table-escaped pipe (`[[Note\|Alias]]` resolves `Note`).
- Keep `|` and other printable characters valid in note titles; do not add
  title-character restrictions. Warn non-blockingly when a saved title contains
  characters that wikilinks cannot address (`# ^ [ ] |`), keep Insert Link from
  emitting links to pipe-containing titles, and keep New Link from emitting
  broken `# ^ [ ]` links while allowing `|` as alias syntax (`A|b` wraps to
  `[[A|b]]` and targets `A`).
- Update user-facing help/docs, host tests, contract tests, and the physical
  test checklist for the new behavior.
- Release as v0.9.0 under the existing release gate.

## Non-goals

- Rendering only the alias in the note body or hiding `|alias` in the editor.
- Supporting other Obsidian link extensions such as `#heading`, `^block`,
  folder paths, embeds `![[...]]`, or other backslash escape forms beyond the
  table-escaped pipe separator.
- Changing sync, PDB schema, title storage, filename mapping, or vault logic.
- Restricting note titles to characters that are wikilink-addressable.
- Changing the link text format inserted by `New Link` or `Insert Link` for
  wikilink-addressable targets.

## Anti-goals

- Rewriting or normalizing note bodies on device or during sync.
- Splitting a link span so the alias is no longer part of the link.
- Changing unrelated wikilink syntax (nested brackets, line breaks, whitespace
  trimming, multiple links per line, limits).
- Adding artificial restrictions on note-title characters; titles containing
  `|` remain valid and stored unchanged.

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
   when no `|` exists). If the byte immediately before that `|` is `\`, treat
   it as Obsidian's table escape and exclude that one backslash from the
   target slice; any earlier backslashes remain part of the target.
3. Apply the existing whitespace trimming and copy behavior to that target
   slice. The existing `PS_TITLE_MAX` truncation behavior applies to the
   extracted target, not to the combined `target|alias` text: an overlong
   target is truncated to `PS_TITLE_MAX` bytes as plain links are today rather
   than newly rejected, while a long alias does not affect a valid-length
   target.
4. Reject an empty target as `PS_ERR_INVALID_LINK`/bad title using the existing
   validation paths.

Every current link target extraction call site uses this helper instead of
trimming the whole inner text:

- `PSEngLinkAtPosition`
- `PSEngLinkSpanTarget`
- `PSEngCollectLinks`
- `PSEngCollectLinkSpans` (validation for span collection)
- `PSEngLinkSpanAtSelection`

The `PS_TITLE_MAX` cap and its existing truncation behavior apply to the
extracted target, not to the combined `target|alias` text, so a long alias does
not make a valid target invalid and overlong targets keep the same behavior as
plain links.

### Link semantics

- `[[link|alternative text]]` resolves the title `link`.
- `[[ link |alternative text]]` resolves `link` (target whitespace trimmed).
- `[[link|]]` resolves `link`.
- `[[link|a|b]]` resolves `link`; only the first pipe separates the target.
- `[[Note\|Alias]]` resolves `Note` (Obsidian table-escaped pipe); a plain
  `[[Note\]]` without a pipe keeps the backslash in its target.
- `[[link]]` behavior is unchanged.
- `[[|alias]]` is an invalid link (empty target).
- Existing whitespace-only, empty, line-break, nested-bracket, and
  case-insensitive matching rules are unchanged.
- Because `|` is now always a separator, a literal `|` cannot be part of a
  wikilink target; this matches Obsidian's link syntax.

### Title characters and link creation

- Note titles may contain any printable character, including `|`; title
  validation and storage rules are unchanged, and existing or synced notes with
  such titles remain valid.
- `PSEngValidateLinkSelection` rejects a selection containing any character
  that wikilinks cannot address in a target (`#`, `^`, `[`, `]`, plus an empty
  target before the first `|`) with the existing invalid-link alert. A `|` in
  the selection is accepted as alias syntax: selecting `A|b` and choosing
  `Note > New Link` wraps it as `[[A|b]]`, which targets `A`, matching the
  manually typed form.
- `Insert Link` offers only titles containing none of `#`, `^`, `[`, `]`, `|`;
  when no titles are selectable, it shows an explanatory alert rather than an
  empty picker.
- When a note is saved interactively with a title containing a character that
  wikilinks cannot address (`#`, `^`, `[`, `]`, `|`) — i.e. through
  `PSSaveCurrent` for Done/Back/Link — warn the user non-blockingly that
  wikilinks will not resolve to that title while still allowing the title to
  be saved. Background `PSFlushActiveNote` auto-saves (app switch/global Find)
  do not show the alert. The warning never rewrites or rejects the title.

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
- Update `README.md`'s wikilink bullet to mention Obsidian alias syntax,
  table-escaped `\|` links, and that titles containing `# ^ [ ] |` remain valid
  but cannot be wikilink targets.
- Update the link-syntax section of
  `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md` (or the
  current canonical spec) to document target extraction before the first `|`,
  table-escaped pipe handling, and the title-character warning/Insert Link
  behavior.
- Add a physical-test checklist item covering alias links (open/follow via
  Link, 5-way, selection; picker; missing target creation; raw text survives a
  sync round-trip), table-escaped `[[Note\|Alias]]` links, the non-blocking
  title warning for `# ^ [ ] |` (interactive saves only, not background
  auto-saves), and Insert Link excluding titles containing `# ^ [ ] |`.
- Update contract tests that pin the help copy or documented behavior
  deliberately; do not weaken unrelated assertions.

## Testing and verification

- Add host C tests in `tests/host/test_engine.c` for every link API with:
  - basic alias resolution and whitespace trimming;
  - cursor/selection positions inside target and alias, and across the whole
  span;
  - spans including alias text, and invalid `[[|alias]]` skipped;
  - table-escaped `[[Note\|Alias]]` resolving `Note`, earlier backslashes
    preserved, and plain `[[Note\]]` unchanged;
  - nested-bracket alias cases matching unchanged scanner rules (the inner
    link is found, not the outer alias token);
  - picker collection and canonical deduplication of alias variants;
  - long alias with a valid-length target, and overlong target truncation
    matching existing plain-link behavior;
  - multiple pipes and empty alias;
  - `PSEngValidateLinkSelection` rejecting selections containing any of
    `# ^ [ ]` or an empty target before `|`, while accepting alias selections
    such as `A|b`;
  - existing behavior unchanged for plain links.
- Add contract/UI tests for the title-character warning (non-blocking, title
  still saved, interactive saves only and not background auto-saves), Insert
  Link excluding titles containing `# ^ [ ] |` with an explanatory alert when
  none are selectable, and any new alert/layout resources.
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
  conventions, including the backslash cases and overlong-target truncation.
- Choose the non-blocking title-warning and Insert Link no-selectable-titles
  alert presentation within existing 160x160 resources/alert conventions.
- Finalize the help-copy wording and release-note phrasing without changing
  the behavior specified above.
