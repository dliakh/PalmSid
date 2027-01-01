# Changelog

Versions follow SemVer. `v0.1.0` is the pre-architecture-fix baseline at `23f21fcc18ed483238e0801d475503e9157ea1b1`.

## [0.10.0] - 2027-01-01

### Added
- Insert Link category selector: the Insert Link dialog now shows a stylus-only category pop-up below the note list, right-aligned and flush with the right screen edge. It defaults to the current note's category (`PSDBCategoryOrUnfiled(gNoteCategory)`), filters linkable notes immediately when changed (including `All` and Edit Categories through the system picker), and keeps the dialog open with an empty list when the selected category has no linkable notes. Existing pre-dialog `AlertNoNotes` and `AlertNoLinkableNotes` alerts and 5-way browse/selection behavior are unchanged.
- Layout check exemption for a `POPUPTRIGGER` overlapping the hidden `NONUSABLE` list named in its `POPUPLIST` pairing; `PSModalListDialogReset` helper and category-selector contract tests.
- Updated help overview/tips copy, canonical system specification, guidelines checklist, and physical test checklist for the category selector.

### Fixed
- Insert Link spacing and category alignment: the list is now 10 rows tall (110 px at the 11-px row pitch) and the category trigger/list are right-anchored flush right, removing the large gap below the list and keeping the trigger right-aligned after its label auto-sizes.
- Closing the Link and Insert Link modal dialogs now restores the note form and requests a full redraw (`FrmUpdateForm(..., frmRedrawUpdateCode)`), so dialog text no longer remains on the note form and the note layout is no longer distorted.

### Changed
- Version bumped to 0.10.0. No PDB schema or sync behavior changed, and note categories, wikilink syntax, and LinkForm behavior are unchanged.

### Known issues
- Two deferred sync observations remain tracked in `docs/plans/2026-12-26-post-v0.6-backlog.md` and `docs/releasing/RELEASE_NOTES.md`: empty-note edit conflict/wipe and colon-title slug/`_2` behavior. No sync behavior changed in v0.10.0.

## [0.9.0] - 2026-12-30

### Added
- Wikilink alias support: `[[Target|alternative text]]` links resolve to `Target` in every link path (Link button cursor/selection, 5-way link-cursor mode, Link picker/deduplication, and missing-note creation) while preserving the full raw `[[Target|alternative text]]` body text and link span unchanged for Obsidian round-trips; table-escaped `[[Note\|Alias]]` resolves to `Note`, and earlier backslashes remain in targets.
- Non-blocking title warning and Insert Link filtering: saving an edited note whose title contains `# ^ [ ] |` via Done/Back/Link shows `AlertTitleUnlinkable` (the title is still saved unchanged and remains valid/loadable); the warning appears only after editing, so opening a note and pressing Done/Back/Link without edits does not warn, and background `PSFlushActiveNote` auto-saves stay alert-free; Note → Insert Link skips titles containing `# ^ [ ] |` and shows `AlertNoLinkableNotes` instead of an empty picker when no linkable titles remain.
- New notes created from the main list inherit the currently selected category (falling back to Unfiled when the list filter is All); a category-assignment failure deletes the new record and shows the existing error alert.
- Host tests and contract/docs/help/physical-checklist coverage for alias resolution, spans/selections/escapes/limits, title warning and Insert Link filtering.

### Fixed
- Wikilink following no longer searches for `Target|alternative text` or offers to create a note with the alias text; spans and selections covering the alias follow the extracted target.
- New Link validation rejects unaddressable title characters `# ^ [ ]` and empty alias targets before `|`, while accepting `A|b` selections as Obsidian alias syntax (`[[A|b]]` targets `A`).

### Changed
- Help overview LINKS copy, README, canonical system specification, and physical test checklist document wikilink aliases, table-escaped pipes, title warning, and Insert Link filtering.
- Version bumped to 0.9.0. No PDB schema or sync behavior changed, and no note bodies or titles are rewritten on device or during sync.

### Known issues
- Two deferred sync observations remain tracked in `docs/plans/2026-12-26-post-v0.6-backlog.md` and `docs/releasing/RELEASE_NOTES.md`: empty-note edit conflict/wipe and colon-title slug/`_2` behavior. No sync behavior changed in v0.9.0.

## [0.8.0] - 2026-12-29

### Added
- In-app help overview: **Options > Help** (shortcut Command-H) opens a native scrollable Help dialog (`HelpOverviewText` via `FrmHelp`) covering the main list, note screen, menus, link creation/following, Link and Insert Link dialogs, and 5-way controls; closing Help preserves open note edits, focus, scroll, selection, and navigation history.
- Native modal Tips on the Link and Insert Link dialogs: `LinkForm` and `InsertLinkForm` are now `MODAL` forms with `HELPID` string resources (`HelpLinkTips`, `HelpInsertLinkTips`), giving them the system title-bar **i** and Tips dialog for stylus and 5-way instructions. Insert Link's unnecessary Graffiti state indicator was removed.
- Layout/contract coverage: `tools/check_layout.py` validates modal-only `HELPID` references and top-level `STRING ID` resources; `tools/test_help_contract.py`, docs contract tests, canonical spec, guidelines checklist, and physical checklist cover the help feature.

### Changed
- `LinkForm` and `InsertLinkForm` use native modal title bars/frames (list/button coordinates and 5-way navigation resources unchanged); version bumped to 0.8.0.
- Clarified the help copy after physical testing: removed the redundant "with the stylus" wording, dropped the unclear control-focus instruction, renamed the Main list to the Note List screen, described Center/Left on the note screen in terms of link navigation vs normal scrolling and Back/Done, moved the list-selection Left hint to a conditional remark, and removed the redundant menu-item lists that duplicate the visible menus.

### Known issues
- Two deferred sync observations remain tracked in `docs/plans/2026-12-26-post-v0.6-backlog.md` and `docs/releasing/RELEASE_NOTES.md`: empty-note edit conflict/wipe and colon-title slug/`_2` behavior. No sync behavior changed in v0.8.0.

## [0.7.2] - 2026-12-28

### Added
- NoteForm app-focus Left Back/Done: in normal app focus (no object focus/link-cursor mode), pressing 5-way Left behaves like the Back button when a navigation-history entry resolves to an existing note (stale/missing entries are skipped and the previous note loads), or like tapping Done (saves, clears navigation history, returns to the main note list) when the history is empty or all-stale. Following a link with Center now returns the newly loaded note to app focus, so one Left press goes Back immediately; auto-repeat is consumed without action so holding Left does not cascade; object-focus/link-cursor Left, Right, the Back button, and non-5-way input are unchanged. Released as a follow-up to v0.7.1; no PDB schema or sync behavior changed.

### Changed
- Version bumped to 0.7.2 as a follow-up to v0.7.1.

## [0.7.1] - 2026-12-28

### Fixed
- SDK 3.5 / Palm OS 3.5 build compatibility: modal link-dialog top-item tracking no longer calls `LstGetTopItem`, which is a Palm OS 4.0 API absent from SDK 3.5 headers (and unavailable at runtime on OS 3.5). `modallist.c` now tracks the top item in app state (`sTopItem`, reset on setup/open/close), updates it with `PSListNavPageTop` for browse paging, and syncs it via the new pure `PSListNavTopForSelection` helper plus `LstSetTopItem` when selection moves. The v0.7.0 tag workflow failed before publication on this SDK 3.5 implicit-declaration error; the feature set is the same as the v0.7.0 candidate.
- Known issues deliberately deferred from this release remain listed in `docs/releasing/RELEASE_NOTES.md`.

## [0.7.0] - 2026-12-27

### Added
- About dialog product badge: the 22×22 1-bit gem-in-circle artwork (`AboutBadgeBitmap`) is centered inside the standard 156×156 About dialog above the version/license/support fields, with the fields repositioned to fit.
- Two-mode 5-way navigation for the `LinkForm` and `InsertLinkForm` link pickers: dialogs start in browse mode with no row highlighted; Up/Down page-scroll the list; Center enters selection mode; Up/Down move the highlighted row with clamping and scrolling; Center or Right accepts the selected row (Open/Insert); Left exits selection mode and a second Left cancels the dialog. Dialog buttons are not part of the 5-way focus cycle.
- `tools/check_layout.py` validates `MODAL`/`SAVEBEHIND` form attributes and `FORMBITMAP` resources, resolving bitmap dimensions and checking form-bitmap bounds/overlaps.

### Changed
- The About dialog is now a `MODAL` form, so Palm OS draws the native modal title bar/frame instead of the tab-like modeless title, while keeping the standard 156×156 geometry, title, centered OK button, no Cancel, and previous-form restore/redraw behavior.
- MainForm 5-way navigation now has clear app-focus and object-focus modes: object focus highlights the selected list row and Up/Down move it (Center opens the note); Left exits object focus to app focus, clears the row highlight, and preserves the selected note and scroll position; Up/Down then page-scroll without a highlight; Center re-enters object focus highlighting the remembered selected row if visible (otherwise the first visible row). Holding Left does not repeat the exit.
- NoteForm Left on the focused body field exits object focus to app focus (clearing link-cursor highlight and restoring the pre-link-cursor selection/insertion-point snapshot, including body focus and caret), while Right remains a no-op in link-cursor mode; link history and Back workflows are unchanged.
- Runtime-gated focus release uses native `FrmGetNavState`/`FrmSetNavState` and focus-ring removal where available and falls back to a synthetic focus-lost event on legacy Navigator v1 devices; the left-back link-cursor proposal is marked superseded by the focus-alignment design.
- Main note list draws without its OS 1-pixel list border: `PSDrawMainList` erases the pre-drawn outer frame (expanded 1 px and clamped to the display extent), clips list drawing to the list bounds, calls `LstDrawList`, and restores the clip on every refresh/scroll/selection/Left-exit path; list geometry, selection/highlighting, scrolling, 5-way behavior, external scrollbar, and modal dialog list borders are unchanged.

### Fixed
- Left button no longer leaves selection/object-focus mode stuck on the main note list or note body; pressing Left backs out one level without changing note text, the selected note, or the insertion point.
- Insert Link and Link dialogs no longer lose browse-mode Up/Down page scrolling and Center on the focused list now activates Insert/Open instead of leaving the dialog open.
- Held/auto-repeated Left no longer cascades through multiple focus-exit or modal cancel transitions.
- The note body scroll position and selection/caret snapshot are restored when Left exits link-cursor mode.
- Note body Up/Down scrolling continues to work after pressing Center on a note with zero links, or whenever body object focus has no active link cursor, instead of being swallowed until Left is pressed.

### Known issues

- Two deferred sync observations remain tracked in `docs/plans/2026-12-26-post-v0.6-backlog.md` and `docs/releasing/RELEASE_NOTES.md`: empty-note edit conflict/wipe and colon-title slug/`_2` behavior. No sync behavior changed in v0.7.0.

Changes in this section are between `v0.6.1` and `v0.7.0`.

## [0.6.1] - 2026-12-27

### Fixed
- SDK 3.5 toolchain compatibility: cast the const app-preference structs when calling `PrefSetAppPreferences`, whose SDK 3.5 prototype takes a non-const pointer. This fixes the tag-triggered Docker build failure before publication; the feature set is the same as the v0.6.0 candidate.
- Known issues deliberately deferred from the v0.6 series remain listed in `docs/releasing/RELEASE_NOTES.md`.

## [0.6.0] - 2026-12-26

### Added
- App state persistence: pending note edits are flushed on app switch and restored when PalmSid returns, returning to the note form and same note when the user left editing, and otherwise restoring the main form with the selected category, list selection, and scroll position.
- Fresh-session notes whose body stays empty and whose title is empty or still the generated `Untitled` are discarded on app switch, so no empty note is left behind.
- Draft-title preservation: an empty, over-length, or duplicate draft title is kept in preferences and restored into the title field on return, while the database record keeps its last valid stored title; validation is deferred on the app-switch path and still runs on Done or in-app navigation (Link/Back/Find).
- `sysAppLaunchCmdSaveData` handling flushes the active edit so global Find sees just-typed text.
- New Link wraps a text selection in `[[...]]` and keeps the selected target selected; with no selection it still inserts `[[]]` with the cursor between the brackets.
- The Link button follows a selection inside a wikilink (including a freshly wrapped selection), prompting to create the target note when missing, and falls back to insertion-point lookup and the link picker otherwise.
- Note cursor and field-focus persistence: the title/body insertion points and focused note field survive an app switch; normally opened notes still start at body cursor 0.
- Link-created notes inherit the parent note's category instead of always using Unfiled.
- Navigation history persists across app switches when returning to an edited note; missing/deleted history targets are skipped safely, and Find/GoTo launches start with a clean stack.
- Delete Note command-toolbar button on the main list and note form (rightmost shortcut-bar button, to the right of the field manager's cut/copy/paste/undo buttons), using the existing confirmation.
- Launcher icon family: circular 1-bit large icon (`tAIB` ID 1000, 22×22) and matching small icon (`tAIB` ID 1001, 15×9, Launcher list mode) with the gem glyph inside the badge, plus optional Tungsten E 144 dpi colour variants (44×44 and 30×18), generated by `tools/generate_palmsid_icons.py`.
- Standard Palm OS About dialog: 156×156 form at (2,2), title "About PalmSid", version/licence/support lines, single centred OK button, reached from a new **Options** menu. The version line is read from the same `tver` ID 1000 resource the Launcher uses.

### Changed
- About moved from the **Note** menu to the **Options** menu; the one-line `AlertAbout` alert is gone.
- About returns to the form the user came from (note form as well as the main list) and fully redraws it after closing.
- New Link rejects selections containing a line break with `AlertInvalidLink` and leaves the field unchanged.

### Fixed
- Graffiti auto-shift (`AUTOSHIFT`) now enabled on both editable note fields.
- Version resource uses the Launcher's `tver` ID 1000 instead of ID 1.
- About dialog no longer corrupts the heap: the `tver` resource handle is released with `DmReleaseResource` instead of `MemHandleFree`, which crashed with `SysFatalAlert "Invalid handle"` on the next app switch.
- Global Find now works both in the active launch context (PalmSid already open, reusing the open database instead of failing a second open) and in the inactive launch context (from the Launcher or another application without globals, opening the database read-only and closing it on all exits), including early-stop and missing-database paths; Global Find sees just-typed text via `sysAppLaunchCmdSaveData`. The search now parses `FindParams.strAsTyped` because Palm OS delivers `strToFind` in its caseless-value encoding rather than lowercase ASCII, which had broken matching since Find was first added in v0.3.0.
- Close/redraw fix prevents About dialog text from remaining overlaid on the previous screen.
- New Link's newly wrapped selection is focused when pressing 5-way Center (insertion point kept at the wrapped target).
- Entering link-cursor mode with a highlighted selection (including a global Find result) focuses the link containing that selection rather than always the first link in the note; pressing Center again follows it.
- Insert Link form starts with the first note selected so 5-way object-focus navigation works like `LinkForm`.

### Known issues

- Deliberately deferred v0.6.0 issues are listed in `docs/releasing/RELEASE_NOTES.md`: About dialog icon/title polish, Left-button exit from selection/object-focus mode, two sync observations needing reproduction, and Center activation of Insert/Open in the Link/Insert Link modal dialogs (tapping Insert/Open and Up/Down selection work). See `docs/plans/2026-12-26-post-v0.6-backlog.md` for tracking.

Changes in this section are between `v0.5.0` and `v0.6.0`.

## [0.5.0] - 2026-12-24

### Added
- 5-way rocker navigation support across `MainForm`, `NoteForm`, `LinkForm`, and `InsertLinkForm`, with explicit `fnav` resources and standard navigation order.
- Note-body link-cursor mode: Up/Down selects the previous/next `[[link]]` occurrence with auto-scroll, Center follows the selected link, and the text insertion cursor is hidden while links are highlighted.
- Host-tested pure link-occurrence scanner, link-cursor state machine, and palmOne/Handspring navigation event decoder.
- Runtime-gated focus handoff for palmOne Navigator v1 devices (including Tungsten E) using a synthetic focus-take event when focus API traps are unavailable; HsNav/FrmNav selector traps are used only when feature-detected.
- Future milestone plan for Left-button link-history back navigation (`docs/plans/2026-12-24-link-cursor-left-back-future-milestone.md`).

### Changed
- Note-screen focus/activation flow now avoids an extra Center press when opening a note from the note list, after following a link, or after returning to the note list with a selection.
- Link selection uses Up/Down reading order; Left/Right are currently consumed no-ops in link-cursor mode, reserved for future back navigation.
- Updated 5-way navigation spec and implementation plan documentation.

### Fixed
- Legacy palmOne Navigator v1 devices no longer fail with `Sys 0505` when Center is pressed; unsupported selector traps are not called.
- Opening a note after a link navigation restores editing focus/cursor state consistently and preserves focused link-selection behavior.
- Selecting a link at the end of a long note scrolls the body so the selected link is visible immediately.

Changes in this section are between `v0.4.0` and `v0.5.0`.

## [0.4.0] - 2026-12-22

### Changed
- Vault filenames keep printable punctuation from Palm note titles instead of rewriting it as `_`; `\`, `/`, `:`, and non-printable Unicode are still removed.
- Sync applies vault operations before committing state and PDB, so a vault write failure leaves state and PDB at their pre-sync baseline.

### Fixed
- Slug truncation re-strips trailing dots and spaces, caps UTF-8 byte length for generated conflict/trash names, and consistently drops non-printable Unicode.
- Atomic writes for vault notes, PDB files, and sync state use unique exclusive no-follow temporary files, ignore stale `.palmsid-tmp` leftovers, and clean up on interruption; trash artifacts no longer follow symlinks.

Changes in this section are between `v0.3.0` and `v0.4.0`.

## [0.3.0] - 2026-12-17

### Added
- Installable dependency-free `palmsid-sync` Python package with `palmsid-sync` and `palmsid-sync-device` console scripts.
- Python device/backup wrapper preserving `sync/sync.sh` behavior, environment overrides, logging, and `--backup-dir`; `sync/sync.sh` remains as a compatibility shim.
- Release workflow builds, smoke-tests, and attaches `palmsid_sync` wheel and sdist assets alongside `PalmSid.prc`.

### Changed
- README and release docs now lead with installed command usage and document the `pilot-xfer` prerequisite and `--backup-dir`.

Changes in this section are between `v0.2.4` and `v0.3.0`.

## [0.2.4] - 2026-12-16

### Fixed
- Note-list and note-body scrollbars now continue tracking the stylus during thumb drags by re-entering Palm OS `SclHandleEvent` on repeat events.
- Note-body scrolling now scrolls by line positions instead of character offsets, so the scrollbar arrows and track work on long notes.
- The note scrollbar is hidden when the note fits on one screen, updates while editing, and hardware Up/Down and Page Up/Page Down keys scroll the note view.

Changes in this section are between `v0.2.3` and `v0.2.4`.

## [0.2.3] - 2026-12-16

### Added
- GitHub Actions release workflow that builds and publishes `PalmSid.prc` and `PalmSid.prc.sha256` on version tags.
- VERSION-derived Palm OS `tver` generation and a release policy in `RELEASING.md`.
- Host/sync safety-net coverage and sync wrapper tests added before and during the architecture work.

### Changed
- Architecture modularization across DB access, desktop sync, navigation history, main UI, and app headers.
- Link navigation and note behavior now go through domain-level helpers.
- Palm OS SDK discovery now uses `palmdev-prep` where available.

### Fixed
- Security hardening for AppInfo consistency, YAML quoting, body terminators, and Find/DB boundary checks.
- Sync and PDB handling now preserve state on failures, refuse stale databases, skip unchanged rewrites, and report rename failures.
- Layout validation rejects unrecognized lines, hardens integer constant parsing, and no longer references the removed `ast.Num` attribute on Python 3.14 while retaining the Python 3.5 fallback.
- Conflict artifacts and untitled names use distinct canonical titles; failed link navigation stays out of history.
- Python 3.5 compatibility fallbacks allow the pinned Palm toolchain image to run repository tooling.
- Host test builds suppress GCC's `-Wmultichar` warning, and sync safety-net tests assert the actual title-case vault filenames so they pass on case-sensitive Linux filesystems.

Changes in this section are between `23f21fcc18ed483238e0801d475503e9157ea1b1` (`v0.1.0`) and `f8babe9748bb7b9d9f734c8cd5d6b53db78f25e3` (`v0.2.3`).

## [0.1.0] - 2026-12-01

Baseline: the working PalmSid app at `23f21fcc18ed483238e0801d475503e9157ea1b1`, before the architecture-fix series began.
