# 5-Way Navigation Design

Date: 2026-12-24
Status: implemented in v0.5.0; as-built updated for v0.6.0 (canonical details in `2026-12-27-v0.6.0-system-specification.md`)

## Intent

Make PalmSid navigable with the 5-way button on Palm OS devices such as the
Tungsten E, following the official Palm OS navigation model as closely as
possible. On the note screen, add a link-selection cursor so `[[wikilinks]]`
can be chosen and followed without a stylus, while keeping the existing
page-scrolling behavior for reading notes.

The main principle is conformance with the official Palm OS interface
guidelines (Palm Developer Guide, "5-Way Navigator and Keyboard API"):
two focus modes, a visible focus indicator on the focused UI object, Center
entering object focus mode or activating the focused object, and no
hijacking of user-assigned hardware application buttons.

## Goals

- Standard 5-way navigation order and system focus rings for all UI controls
  on all four forms (`MainForm`, `NoteForm`, `LinkForm`, `InsertLinkForm`).
- Center enters object focus mode on the main forms and activates the focused
  control, list row, or field.
- In the note body field, Center enters a link-cursor interaction mode when
  the note contains links: Up/Down cycle through links in reading order
  (auto-scrolling the selected link into view) and Center follows the
  selected link. Left/Right are reserved/unassigned in link-cursor mode for
  future back navigation.
- Keep Palm OS 3.5 as the minimum runtime version and keep the existing
  68k SDK 3.5-compatible build working.

## Non-goals and anti-goals

- No actions bound to the four hardware application buttons (`vchrHard1`..
  `vchrHard4`, commonly Calendar/Contacts/Tasks/Memos). Those buttons belong
  to the OS and the user's Button Preferences. Consuming them is what causes
  the erratic behavior seen in other apps: pressing a button sometimes
  triggers an app action and sometimes launches the assigned application.
- No link-history back/forward navigation in this milestone. Left/Right are
  unassigned no-ops in link-cursor mode; a future milestone may use Left to
  move back through the 16-level link-follow history and then to the note
  list (see `docs/plans/2026-12-24-link-cursor-left-back-future-milestone.md`).
  No forward stack is planned.
- No new minimum OS requirement, no change to the database schema or desktop
  sync, and no replacement of the existing stylus/tap workflows.
- No 5-way-only text editing of a body that contains links: entering text on
  Tungsten E-class devices requires Graffiti/stylus, so tapping the body to
  edit is the intended workflow. No extra menu command or mode toggle is
  added for that purpose.
- No hand-rolled focus rings for standard UI objects where the OS can draw
  them.

## Constraints

- PalmSid targets Palm OS 3.5 (`-palmos-none`, 68k PRC, 160x160 layout) and
  builds with the available Palm OS SDK headers (5r3) plus PilRC 3.2, which
  supports `NAVIGATION` (`fnav`) version 1 resources.
- Rocker presses arrive as ordinary `keyDownEvent` virtual characters:
  `vchrRockerUp` (`0x0132`), `vchrRockerDown` (`0x0133`),
  `vchrRockerLeft` (`0x0134`), `vchrRockerRight` (`0x0135`),
  `vchrRockerCenter` (`0x0136`). These were added in Palm OS 5.0R2; local
  fallback `#define`s guarded by `#ifndef` keep SDK 3.5 builds compiling,
  and the code is inert on OS 3.5 because no such events are generated.
- On devices with object focus mode off, Up/Down arrive as `vchrPageUp` and
  `vchrPageDown`; PalmSid already handles those. Left/Right and Center
  arrive as `vchrRockerLeft`, `vchrRockerRight`, and `vchrRockerCenter`.
  When object focus mode is on, all five arrive as `vchrRocker*`.
- `fnav` resources are ignored by OS 3.5 and honored by 5-way devices.
  `HsNav*` (palmOne Navigator v1, Tungsten/Zire/Treo 600 class devices) and
  `FrmNav*` (ACCESS Navigation API v1/v2, T5/Treo 650+ and later) are not
  present in SDK 3.5 or SDK 5r3 headers and do not exist on OS 3.5, so any
  use must be runtime-gated behind a feature check.
- `FrmDispatchEvent` calls the form's custom event handler before system
  handling, so returning `true` from a custom handler suppresses the
  standard navigation behavior for that event.

## Approaches considered

1. **`fnav` resources + `vchrRocker*` handling + runtime-gated focus API
   (chosen).** Declare explicit navigation resources for all forms; let the
   OS handle standard focus movement and focus rings; handle only the custom
   parts (Center entering object focus mode, body-field link cursor) in the
   form handlers; call `HsNavObjectTakeFocus` or `FrmNavObjectTakeFocus`
   behind a runtime feature check when explicit focus handoff is needed.
   Most guideline-conformant; small amount of handwritten syscall
   declarations for the runtime-gated calls.
2. **`fnav` resources + `vchrRocker*` handling, no focus API calls
   (fallback).** If the syscall declarations for `HsNav*`/`FrmNav*` prove
   unreliable against available headers or fail on target ROMs, omit them
   and rely on `fnav` `INITIALSTATE`/`INITIALOBJECTID` plus the OS default
   focus transition. Gives up some control over which object gets focus but
   keeps the resource-driven standard focus order.
3. **Hand-rolled focus state and rings (rejected).** Managing a focus index
   and drawing selection frames entirely in app code avoids 5.x APIs but
   duplicates OS navigation machinery; the Palm Developer Guide warns that
   focus-ring save/restore and redraw are error-prone, and native 5.x rings
   would not be used.

## Behavior

### `MainForm`

- Starts in application focus mode. Up/Down keep the current behavior:
  move the selected row by one when `gMainHasSelection` is set, otherwise
  scroll the list by a page.
- Center enters object focus mode, with initial focus on `MainNoteList`
  specified by the form's `fnav` resource.
- In object focus mode, Up/Down move the list highlight while the list is
  focused, staying in sync with `gMainHasSelection` and
  `gMainSelectedIndex` (used by view and delete paths); Center opens the
  selected note through the existing `lstSelectEvent` path. General
  Up/Down routing is defined below.
- Left/Right move along the `fnav` order to `MainCategoryTrigger` and
  `MainNewButton`. Center on a control simulates a tap, producing the
  existing `ctlSelectEvent` path for category selection and new note.

### `NoteForm`

- Starts in application focus mode. Up/Down before entering object focus keep
  the current body paging / line scrolling.
- Center enters object focus mode with initial focus on `NoteBodyField`; on
  devices such as the Tungsten E where legacy palmOne Navigator has no
  system focus API, the first Center on a freshly opened note also activates
  the body in the same press (link cursor if links exist, otherwise text
  editing) so the user does not need an extra Center press.
- `fnav` order covers `NoteCategoryTrigger`, `NoteTitleField`,
  `NoteBodyField`, `NoteDoneCommand`, `NoteLinkButton`, `NoteBackButton`.
  Left/Right on the bottom row cycle Done, Link, Back; Up from the bottom
  row returns to the content area.
- Center on a button or trigger simulates a tap via the existing
  `ctlSelectEvent` handlers (Done, Link, Back, category).
- Center on `NoteTitleField` enters normal text editing (insertion point).
- Center on `NoteBodyField` enters the link-cursor interaction mode if the
  note has links, or normal text editing if it has none.
- After following a link, link-cursor mode is cleared but object focus is
  retained on `NoteBodyField` for the newly loaded note, so the next Center
  immediately enters link-cursor mode/edit mode rather than requiring an
  extra focus-establishing press.
- When returning to `MainForm` with an existing note selection, focus is
  restored on `MainNoteList` so Center opens the selected note immediately.

### Note body link cursor

- The cursor steps through **every `[[...]]` occurrence in body text order**,
  including repeated targets, so the highlight always matches the exact
  link span on screen. This needs a new offset-returning link scanner that
  reuses the existing parsing rules (`PSEngFindClosing`, `PSEngTrimCopy`,
  `PSEngValidateTitle`) and has host unit tests. The `Link` button keeps
  using the existing deduplicating `PSEngCollectLinks` into `gLinkTargets` /
  `gLinkCount` unchanged.
- On entering link-cursor mode, collect every valid link span; if the body
  field has a non-empty selection (for example a Global Find match or a
  freshly wrapped New Link selection), use the selection start as the anchor;
  otherwise use the insertion point. Select the link containing the anchor
  (`PSLinkCursorNearest`: first span whose end is after the anchor, else the
  last span), scroll the body so that link is visible, and draw the link
  selection highlight. This ensures highlighted text inside a wikilink
  focuses that link rather than always the first link in the note.
- Up/Down cycle through the occurrences in body reading order (non-wrapping:
  Up at the first link and Down at the last link consume the key without
  moving); redraw the highlight and scroll the body so the selected link
  stays in view.
- Left/Right are unassigned no-ops in link-cursor mode (consumed without
  moving focus or changing selection) and are reserved for future
  link-history/back navigation.
- Center follows the selected link using the existing `PSFollowLink` path,
  which saves the current note and pushes history before loading the target.
- While link-cursor mode is active, Up/Down no longer page/scroll the body;
  dedicated page keys (where available) still scroll the body and update the
  highlight. Tapping the body with the stylus exits link-cursor mode and
  restores normal text editing/page-scrolling; no menu command is added for
  switching modes.
- Link-cursor state is cleared on form open/goto, after following a link,
  on Done/Back, on delete, and when leaving link-cursor mode (e.g. moving
  focus to another control or tapping to edit).
- If the body is edited while link-cursor mode is active, leave link-cursor
  mode so the highlight cannot point at stale text offsets.

### `LinkForm` and `InsertLinkForm`

- Modal dialogs start in object-focus mode (`kFrmNavHeaderFlagsObjectFocusStartState`);
  `fnav` resources give explicit initial focus and order over the list and
  Open/Cancel or Insert/Cancel buttons. Both lists are initialized with
  selection 0 and top item 0 before `FrmDoDialog`.
- Both dialogs install the shared handler in `src/modallist.c`
  (`PSModalListDialogSetup`/`PSModalListDialogHandleEvent`):
  - `frmOpenEvent`/`frmUpdateEvent` draw the form and list.
  - With the list focused: Up/Down move the selection (clamped, made visible,
    redrawn); Left focuses Open/Insert; Right focuses Cancel; Center posts a
    synthetic `lstSelectEvent` for the selected row.
  - With a button focused: Left/Right move focus between Open/Insert and
    Cancel; Up/Down return focus to the list; Center posts a synthetic
    `ctlSelectEvent` for the focused button; `PSNavFocusObject` is used when
    supported, with tracked focus fallback.
  - Stylus and other non-nav events return false so default dialog handling
    still works. The existing `FrmDoDialog` result check accepts either the
    accept-button ID or the list ID (`LinkOpenButton`/`LinkList`,
    `InsertLinkSelectButton`/`InsertLinkList`).
- **Known limitation in v0.6.0 (backlog item 6):** Center on the focused list
  posts `lstSelectEvent`, but `FrmDoDialog` does not return on a list-select
  event; Center therefore does not activate Insert/Open yet. Tapping
  Insert/Open works, and Up/Down/Left/Right/button-Center work. Fixing this
  and aligning modal Left-exit semantics with the native focus model is
  deferred to the post-v0.6 backlog.

### Up/Down routing rule

To avoid conflicts between paging and vertical focus movement:

- With object focus mode off (application focus mode), Up/Down keep their
  current paging / row-selection behavior on MainForm and NoteForm.
- With object focus mode on, Up/Down move focus along the `fnav` vertical
  order, except when the focused object is in a content interaction mode:
  `MainNoteList` moves its row highlight in sync with `gMainHasSelection`,
  and `NoteBodyField` in link-cursor mode moves the link selection to the
  previous/next occurrence (auto-scrolling the highlighted link into view).
- On buttons and triggers, Up/Down always move focus vertically via `fnav`.

### Visual treatment

- Standard UI objects use the OS focus rings enabled by `fnav` on OS
  versions that expose the navigation focus API. On legacy palmOne Navigator
  v1 devices without that API (Tungsten E), the app tracks object focus and
  uses the existing list selection/highlight indicators.
- The link cursor uses a similar frame/highlight drawn around the `[[link]]`
  span in `NoteBodyField`, erased and redrawn on scroll, field change, and
  `frmUpdateEvent` so no stale highlight remains.

## Compatibility mechanism

- Local fallback definitions for `vchrRocker*` under `#ifndef` allow
  compilation against SDK 3.5; no new calls are made unconditionally that
  would fail to link or crash on 3.5.
- `fnav` resources are inert on OS 3.5.
- Runtime feature detection selects the navigation backend: `hsEx` feature
  14 version 1 uses the HsNav trap (`0xA349` selector `0xB7`), `hsEx` version
  >= 2 or `sysFtrNumFiveWayNavVersion` (`32`) uses the FrmNav trap (`0xA46F`
  selector `0xA`), and legacy palmOne Navigator v1 (`'fway'` feature,
  Tungsten E class) uses a synthesized `frmObjectFocusTakeEvent` because
  neither trap module is present and calling them raises `Sys 0505`. Devices
  without 5-way support do nothing.
- Legacy palmOne events are decoded in `src/navinput.c`: Center/Left/Right
  arrive as `vchrNavChange` (`0x0503`) with button press/repeat/release state
  in `keyCode` bits, and Up/Down use `vchrPageUp`/`vchrPageDown` with
  navigation bits in application focus mode. Handspring/ACCESS `vchrRocker*`
  events remain supported.

## Verification

- `make check` (device build plus host and sync tests) must remain green on
  the existing toolchain.
- New contract tests in `tools/` covering the `fnav` resources and rocker
  key handling; host unit tests for the extracted pure link-occurrence
  scanner, link-cursor logic, and palmOne/Handspring event decoder.
- Emulator smoke test in POSE64 on a Palm OS 3.5 ROM to confirm no
  regressions or missing-syscall errors (POSE64 does not emulate ARM
  Tungsten E hardware/ROMs).
- On-device verification on a Tungsten E for navigation focus/selection,
  link cursor drawing and redraw, and Center/Up/Down behavior.

## Resolved implementation notes

- All four `fnav` resources compile with PilRC 3.2 with zero warnings and are
  pinned by `tools/test_fnav_contract.py`; `AboutForm` also has ID 1119.
- Focus backend detection and trap selectors are implemented in
  `src/navfocus.c` (`hsEx` v1 → HsNav `0xA349:0xB7`; `hsEx` v2+/sys feature 32
  → FrmNav `0xA46F:0xA`; `fway` → synthetic focus-take event).
- Link highlighting uses the field selection over the exact link span
  (`FldSetSelection` + `FldDrawField`) with the insertion point hidden while
  link-cursor mode is active.
- First Center on a newly opened note focuses the body and immediately
  enters link-cursor mode (if links exist) or text editing, avoiding an extra
  press on legacy Navigator devices.
- Modal list Center behavior was verified on the Tungsten E and found not to
  dismiss `FrmDoDialog`; recorded as backlog item 6 (see above).
- Focus and link-cursor state resets are handled on form open/goto, Done,
  Back, Delete, focus transitions, and link navigation.
