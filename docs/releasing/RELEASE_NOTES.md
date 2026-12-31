# PalmSid v0.9.0 Release Notes

PalmSid v0.9.0 adds Obsidian-style wikilink alias support for Palm OS 3.5+
devices while keeping the existing `PalmSidDB` schema, preferences, and sync
behavior compatible.

## Highlights

- **Wikilink alias support:** `[[Target|alternative text]]` links now resolve
  to `Target` everywhere PalmSid interprets a wikilink — the Link button with
  the cursor or a selection, 5-way link-cursor mode, the Link picker and its
  deduplication, and missing-note creation — while preserving the raw
  `[[Target|alternative text]]` body text and full link span unchanged for
  Obsidian round-trips. Table-escaped `[[Note\|Alias]]` links resolve to
  `Note`, and earlier backslashes remain part of the target. The first `|`
  always separates target from alias; whitespace is trimmed from the target,
  empty targets are invalid, and `PS_TITLE_MAX` truncation applies to the
  extracted target.
- **Non-blocking title warning:** saving an edited note whose title contains
  `# ^ [ ] |` through Done/Back/Link shows `AlertTitleUnlinkable` with an
  explanation that wikilinks cannot open it, while the title is still saved
  unchanged and remains valid/loadable. The warning appears only after editing,
  so opening such a note and pressing Done/Back/Link without edits does not
  warn. Background `PSFlushActiveNote` auto-saves stay alert-free.
- **New note category inheritance:** tapping New from the main list creates the
  note in the currently selected category (All falls back to Unfiled), and the
  note form's category trigger shows that category; a category-assignment
  failure deletes the new record and shows the existing error alert.
- **Insert Link and New Link safety:** Note → Insert Link skips titles
  containing `# ^ [ ] |` and shows `AlertNoLinkableNotes` when no linkable
  titles remain instead of an empty picker (an empty database still shows
  `AlertNoNotes`). New Link rejects `# ^ [ ]` and empty alias targets before
  `|`, while selections such as `A|b` wrap to `[[A|b]]` targeting `A` as
  Obsidian alias syntax.
- **Docs, help, and tests:** help overview LINKS copy, README, canonical
  system specification, physical test checklist, host C tests, and Python
  contract tests cover alias resolution, table-escaped pipes, title warning,
  and Insert Link filtering.
- No PDB schema or sync behavior changed in this release.

## Known issues deliberately deferred from this release

These issues are known at release time and are intentionally not fixed in
`v0.9.0`. They are tracked in
[`docs/plans/2026-12-26-post-v0.6-backlog.md`](../plans/2026-12-26-post-v0.6-backlog.md):

1. **Sync observation — empty-note edit conflict/wipe:** observed during
   testing and needs reproduction; sync behavior is unchanged in v0.9.0.
2. **Sync observation — colon-title slug/`_2` behavior:** observed during
   testing and needs reproduction; sync behavior is unchanged in v0.9.0.

## Compatibility

- Palm OS 3.5 minimum runtime; 68k PRC for 160×160 devices.
- Existing `PalmSidDB` schema version 1 and sync state format remain
  compatible.
- Python sync tools require Python 3.7 or newer and use only the standard
  library.
