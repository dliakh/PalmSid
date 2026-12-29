# PalmSid v0.8.0 Release Notes

PalmSid v0.8.0 adds in-app help for Palm OS 3.5+ devices while keeping the
existing `PalmSidDB` schema, preferences, and sync behavior compatible.

## Highlights

- **Options > Help overview:** Options > Help opens a native scrollable Help
  dialog (`HelpOverviewText`, shown with `FrmHelp`) covering the main list,
  note screen, menus, creating and following links, the Links and Insert Link
  dialogs, and 5-way navigation. Done returns to the previous screen without
  committing or losing an open note. Shortcut: Command-H.
- **Native modal Tips on the link dialogs:** `LinkForm` and `InsertLinkForm`
  are now `MODAL` forms with native `HELPID` tips (`HelpLinkTips`,
  `HelpInsertLinkTips`), so the system draws the title-bar **i** and a Tips
  dialog describing stylus and 5-way use. The picker list/button geometry,
  browse/selection 5-way behavior, and navigation resources are unchanged;
  the unnecessary Graffiti indicator was removed from Insert Link.
- **Help validation and tests:** `tools/check_layout.py` validates modal-only
  `HELPID` references and top-level `STRING ID` resources; new contract and
  docs tests cover the menu, resources, copy rules, and checklist updates.
- No PDB schema or sync behavior changed in this release.

## Known issues deliberately deferred from this release

These issues are known at release time and are intentionally not fixed in
`v0.8.0`. They are tracked in
[`docs/plans/2026-12-26-post-v0.6-backlog.md`](../plans/2026-12-26-post-v0.6-backlog.md):

1. **Sync observation — empty-note edit conflict/wipe:** observed during
   testing and needs reproduction; sync behavior is unchanged in v0.8.0.
2. **Sync observation — colon-title slug/`_2` behavior:** observed during
   testing and needs reproduction; sync behavior is unchanged in v0.8.0.

## Compatibility

- Palm OS 3.5 minimum runtime; 68k PRC for 160×160 devices.
- Existing `PalmSidDB` schema version 1 and sync state format remain
  compatible.
- Python sync tools require Python 3.7 or newer and use only the standard
  library.
