# PalmSid v0.7.2 Release Notes

PalmSid v0.7.2 is a follow-up release to v0.7.1 for Palm OS 3.5+ devices. It
adds the NoteForm app-focus Left Back/Done shortcut while keeping the existing
`PalmSidDB` schema, preferences, and sync behavior compatible.

## Highlights

- **NoteForm app-focus Left — Back or Done:** in normal app focus (no object
  focus ring), the 5-way Left button now acts like the Back button when a
  navigation-history entry resolves to an existing note (stale/missing entries
  are skipped, and the current note is saved before loading the previous note).
  If there is no resolvable history entry, Left acts like tapping Done: it
  saves the current note, clears navigation history, and returns to the main
  note list. Following a link with Center returns the newly loaded note to app
  focus, so a single Left press goes Back immediately. Holding Left does not
  repeat. Object-focus/link-cursor Left, Right, the Back button, and non-5-way
  input are unchanged.
- **Inherited from v0.7.1:** the post-v0.6 UI/UX polish and 5-way focus
  alignment feature set (including the native modal About dialog and note list
  without its 1-pixel border) remains available.
- No PDB schema or sync behavior changed in this release.

## Known issues deliberately deferred from this release

These issues are known at release time and are intentionally not fixed in
`v0.7.2`. They are tracked in
[`docs/plans/2026-12-26-post-v0.6-backlog.md`](../plans/2026-12-26-post-v0.6-backlog.md):

1. **Sync observation — empty-note edit conflict/wipe:** observed during
   testing and needs reproduction; sync behavior is unchanged in v0.7.2.
2. **Sync observation — colon-title slug/`_2` behavior:** observed during
   testing and needs reproduction; sync behavior is unchanged in v0.7.2.

## Compatibility

- Palm OS 3.5 minimum runtime; 68k PRC for 160×160 devices.
- Existing `PalmSidDB` schema version 1 and sync state format remain
  compatible.
- Python sync tools require Python 3.7 or newer and use only the standard
  library.
