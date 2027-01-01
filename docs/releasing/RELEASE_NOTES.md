# PalmSid v0.10.0 Release Notes

PalmSid v0.10.0 adds a category selector to the Insert Link dialog and fixes
two physical-testing issues found in the link picker dialogs while keeping the
existing `PalmSidDB` schema, preferences, and sync behavior compatible.

## Highlights

- **Insert Link category selector:** `InsertLinkForm` now has a category
  pop-up below the note list, right-aligned and flush with the right screen
  edge. It defaults to the current note's category and filters the list to
  linkable notes in that category; choosing another category (including `All`
  or Edit Categories through the system picker) updates the list immediately.
  An empty category keeps the dialog open with an empty list so the user can
  choose another category. The pre-dialog `AlertNoNotes` and
  `AlertNoLinkableNotes` checks, unlinkable-title filtering, and 5-way
  browse/selection behavior are unchanged; the category control is
  stylus-only, like the dialog buttons.
- **Link dialog close redraw:** closing the Link or Insert Link modal dialog
  now restores the note form and requests a full redraw, so dialog text no
  longer remains on the note form and the note layout no longer looks
  distorted.
- **Insert Link layout polish:** the note list is 10 rows tall (110 px),
  removing the large gap below the list; the category trigger uses the
  standard right-anchor behavior and the paired popup list is aligned flush
  right.
- **Docs, help, and tests:** help overview/tips copy, canonical system
  specification, guidelines checklist, physical test checklist, layout checks,
  and new/updated contract tests cover the category selector and redraw fixes.
- No PDB schema or sync behavior changed in this release.

## Compatibility

- Palm OS 3.5 minimum runtime; 68k PRC for 160×160 devices.
- Existing `PalmSidDB` schema version 1 and sync state format remain
  compatible.
- Python sync tools require Python 3.7 or newer and use only the standard
  library.

## Known issues deliberately deferred from this release

These issues are known at release time and are intentionally not fixed in
`v0.10.0`. They are tracked in
[`docs/plans/2026-12-26-post-v0.6-backlog.md`](../plans/2026-12-26-post-v0.6-backlog.md):

1. **Sync observation — empty-note edit conflict/wipe:** observed during
   testing and needs reproduction; sync behavior is unchanged in v0.10.0.
2. **Sync observation — colon-title slug/`_2` behavior:** observed during
   testing and needs reproduction; sync behavior is unchanged in v0.10.0.
