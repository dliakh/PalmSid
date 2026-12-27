# PalmSid v0.6.1 Release Notes

PalmSid v0.6.1 is the published v0.6-series release for Palm OS 3.5+
devices. It includes the completed Palm OS guidelines audit work, app-state
persistence across app switches, New Link selection wrapping, Launcher icon
refresh, Global Find fixes, link-cursor improvements, and command-toolbar
navigation, plus an SDK 3.5 toolchain build fix required by the release
pipeline. (The v0.6.0 tag workflow failed before publication because the
SDK 3.5 `PrefSetAppPreferences` prototype takes a non-const pointer.)

## Highlights

- **App-state persistence:** leaving PalmSid and returning restores the note
  form or main list, draft edits and titles, category/list/scroll state,
  cursor position and focused field, and link navigation history.
- **Better links:** Note → New Link wraps selected text in `[[...]]`; Link
  follows a selection inside a wikilink; Insert Link starts with the first
  note selected and supports Up/Down selection; Global Find result selections
  inside a wikilink focus that link in link-cursor mode.
- **Global Find:** works while PalmSid is open and from the Launcher/other
  apps, sees just-typed text, and handles continuation/full results correctly.
- **Navigation and UI:** Delete Note is on the right of the command toolbar
  (to the right of the field's edit buttons); the About dialog follows the
  standard Palm OS layout and redraws the previous form on close; Launcher
  icons use the circular gem-in-badge artwork, including 144-dpi colour
  variants.
- **Sync package:** `palmsid-sync` and `palmsid-sync-device` remain included
  as wheel/sdist release assets. No PDB schema or sync behavior changed in
  this release.

## Known issues deliberately deferred from the v0.6 series

These issues are known at release time and are intentionally not fixed in
`v0.6.1`. They are tracked in
[`docs/plans/2026-12-26-post-v0.6-backlog.md`](../plans/2026-12-26-post-v0.6-backlog.md):

1. **About dialog icon:** the standard About dialog has no product icon.
2. **About dialog title styling:** the About window title can look tab-like
   compared with some native dialogs.
3. **Left button focus exit:** Left does not yet exit selection/object-focus
   mode on the note screen and note list; native look-and-feel alignment is
   planned for a future milestone.
4. **Sync observation — empty-note edit conflict/wipe:** observed during
   testing and needs reproduction; sync behavior is unchanged in v0.6.1.
5. **Sync observation — colon-title slug/`_2` behavior:** observed during
   testing and needs reproduction; sync behavior is unchanged in v0.6.1.
6. **Insert Link / Link dialog Center activation:** Up/Down selection and
   tapping Insert/Open work, but pressing Center on the focused list does not
   yet activate Insert/Open (the modal focus model will be aligned with the
   native focus model in a follow-up).

## Compatibility

- Palm OS 3.5 minimum runtime; 68k PRC for 160×160 devices.
- Existing `PalmSidDB` schema version 1 and sync state format remain
  compatible.
- Python sync tools require Python 3.7 or newer and use only the standard
  library.
