# PalmSid v0.7.1 Release Notes

PalmSid v0.7.1 is the post-v0.6 UI/UX polish release for Palm OS 3.5+
devices. It has the same feature set as the `v0.7.0` candidate plus an
SDK 3.5 / Palm OS 3.5 build-compatibility fix: modal link-dialog top-item
tracking now uses app state instead of the Palm OS 4.0-only `LstGetTopItem`
API (the `v0.7.0` tag workflow failed before publication because that
function is not declared in SDK 3.5 headers). It resolves the deferred About
dialog and 5-way focus alignment items while keeping the existing
`PalmSidDB` schema, preferences, and sync behavior compatible.

## Highlights

- **5-way focus alignment:**
  - **Main list:** object focus highlights the selected row and Up/Down move
    it (Center opens the note); Left exits to application focus, clears the
    row highlight, and preserves the selected note and scroll position;
    Up/Down then page-scroll without a highlight; Center re-enters object
    focus highlighting the remembered selected row if visible (otherwise the
    first visible row). Holding Left does not repeat.
  - **Note form:** Left on the focused body exits object focus to
    application focus, clearing link-cursor highlight and restoring the
    original selection or insertion-point snapshot with body focus/caret
    usable for editing; Right remains a no-op in link-cursor mode. The note
    body scroll position is restored on exit. Up/Down continues to scroll the
    body when the note has no links or link-cursor mode is inactive instead of
    being swallowed after Center.
  - **Link and Insert Link dialogs:** both open in browse mode (no row
    highlighted); Up/Down page-scroll; Center enters selection mode; Up/Down
    move the highlighted row with clamping and scrolling; Center or Right
    accepts Insert/Open; Left exits selection mode and a second Left cancels
    the dialog. Dialog buttons are not part of the 5-way focus cycle.
- **Note list border removal:** the main note list no longer draws the nested
  1-pixel OS list border. List geometry, selection/highlighting, scrolling,
  5-way navigation, the external scroll bar, and the Link/Insert Link dialog
  list borders are unchanged.
- **About dialog polish:**
  - The About dialog is now a `MODAL` form, so Palm OS draws the native
    modal title bar/frame instead of a tab-like modeless title.
  - The centered 22×22 1-bit gem-in-circle product badge appears above the
    version/license/support fields; standard 156×156 geometry, title,
    centered OK button, no Cancel, and previous-form restore/redraw behavior
    are unchanged.
- **Sync package:** `palmsid-sync` and `palmsid-sync-device` remain included
  as wheel/sdist release assets. No PDB schema or sync behavior changed in
  this release.

## Known issues deliberately deferred from this release

These issues are known at release time and are intentionally not fixed in
`v0.7.1`. They are tracked in
[`docs/plans/2026-12-26-post-v0.6-backlog.md`](../plans/2026-12-26-post-v0.6-backlog.md):

1. **Sync observation — empty-note edit conflict/wipe:** observed during
   testing and needs reproduction; sync behavior is unchanged in v0.7.1.
2. **Sync observation — colon-title slug/`_2` behavior:** observed during
   testing and needs reproduction; sync behavior is unchanged in v0.7.1.

## Compatibility

- Palm OS 3.5 minimum runtime; 68k PRC for 160×160 devices.
- Existing `PalmSidDB` schema version 1 and sync state format remain
  compatible.
- Python sync tools require Python 3.7 or newer and use only the standard
  library.
