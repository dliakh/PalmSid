# 5-Way Navigation Design

Date: 2026-12-24
Status: approved for planning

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
  the note contains links: Left/Right cycle through links, Center follows the
  selected link, and Up/Down continue to page or scroll the note text while
  keeping the highlighted link visible.
- Keep Palm OS 3.5 as the minimum runtime version and keep the existing
  68k SDK 3.5-compatible build working.

## Non-goals and anti-goals

- No actions bound to the four hardware application buttons (`vchrHard1`..
  `vchrHard4`, commonly Calendar/Contacts/Tasks/Memos). Those buttons belong
  to the OS and the user's Button Preferences. Consuming them is what causes
  the erratic behavior seen in other apps: pressing a button sometimes
  triggers an app action and sometimes launches the assigned application.
- No overloading of Left/Right for link-history back/forward navigation.
  PalmSid has a 16-level back stack and no forward stack; overloading
  Left/Right would also collide with horizontal focus movement in object
  focus mode.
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

- Starts in application focus mode. Up/Down keep the current body paging /
  line scrolling.
- Center enters object focus mode, with initial focus on `NoteBodyField`
  specified by the form's `fnav` resource.
- `fnav` order covers `NoteCategoryTrigger`, `NoteTitleField`,
  `NoteBodyField`, `NoteDoneCommand`, `NoteLinkButton`, `NoteBackButton`.
  Left/Right on the bottom row cycle Done, Link, Back; Up from the bottom
  row returns to the content area.
- Center on a button or trigger simulates a tap via the existing
  `ctlSelectEvent` handlers (Done, Link, Back, category).
- Center on `NoteTitleField` enters normal text editing (insertion point).
- Center on `NoteBodyField` enters the link-cursor interaction mode if the
  note has links, or normal text editing if it has none.

### Note body link cursor

- The cursor steps through **every `[[...]]` occurrence in body text order**,
  including repeated targets, so the highlight always matches the exact
  link span on screen. This needs a new offset-returning link scanner that
  reuses the existing parsing rules (`PSEngFindClosing`, `PSEngTrimCopy`,
  `PSEngValidateTitle`) and has host unit tests. The `Link` button keeps
  using the existing deduplicating `PSEngCollectLinks` into `gLinkTargets` /
  `gLinkCount` unchanged.
- On entering link-cursor mode, select the link nearest the current insert
  point / scroll position (first link as a simple default). Draw a visible
  highlight or focus frame around that link's text bounds.
- Left/Right cycle through the occurrences (non-wrapping, consistent with
  guideline horizontal focus behavior); redraw the highlight and scroll the
  body if needed so the selected link stays in view.
- Center follows the selected link using the existing `PSFollowLink` path,
  which saves the current note and pushes history before loading the target.
- Up/Down keep paging/scrolling the body while link-cursor mode is active,
  updating the highlight position with the scrolled text.
- Tapping the body with the stylus exits link-cursor mode and gives the
  normal text insertion point; no menu command is added for switching modes.
- Link-cursor state is cleared on form open/goto, after following a link,
  on Done/Back, on delete, and when leaving link-cursor mode (e.g. moving
  focus to another control or tapping to edit).
- If the body is edited while link-cursor mode is active, leave link-cursor
  mode so the highlight cannot point at stale text offsets.

### `LinkForm` and `InsertLinkForm`

- Modal dialogs start in object focus mode by system default; `fnav`
  resources give an explicit order over the list and the Open/Cancel (or
  Insert/Cancel) buttons, plus explicit initial focus on the list.
- No custom key handler is needed: the OS draws focus rings and moves focus
  with Left/Right/Up/Down, and Center activates the focused button or
  toggles the list's interaction mode. Selecting a row in the list and
  activating Open/Insert follows the existing `FrmDoDialog` result path.
- If verification shows that Center on a focused list row dismisses
  `FrmDoDialog` with the list ID (as a stylus tap might), accept that ID as
  confirmation or add a small handler to keep the dialog open until
  Open/Insert is pressed.

### Up/Down routing rule

To avoid conflicts between paging and vertical focus movement:

- With object focus mode off (application focus mode), Up/Down keep their
  current paging / row-selection behavior on MainForm and NoteForm.
- With object focus mode on, Up/Down move focus along the `fnav` vertical
  order, except when the focused object is in a content interaction mode:
  `MainNoteList` moves its row highlight in sync with `gMainHasSelection`,
  and `NoteBodyField` in link-cursor mode pages/scrolls the body.
- On buttons and triggers, Up/Down always move focus vertically via `fnav`.

### Visual treatment

- Standard UI objects use the OS focus rings enabled by `fnav`.
- The link cursor uses a similar frame/highlight drawn around the `[[link]]`
  span in `NoteBodyField`, erased and redrawn on scroll, field change, and
  `frmUpdateEvent` so no stale highlight remains.

## Compatibility mechanism

- Local fallback definitions for `vchrRocker*` under `#ifndef` allow
  compilation against SDK 3.5; no new calls are made unconditionally that
  would fail to link or crash on 3.5.
- `fnav` resources are inert on OS 3.5.
- Runtime feature detection distinguishes palmOne Navigator v1
  (`HsNavObjectTakeFocus`) from ACCESS Navigation API v1/v2
  (`FrmNavObjectTakeFocus`) and from devices without 5-way support; the
  no-support branch does nothing. Follow the fallback in Approaches if the
  syscall declarations are not reliable.

## Verification

- `make check` (device build plus host and sync tests) must remain green on
  the existing toolchain.
- New contract tests in `tools/` covering the `fnav` resources and rocker
  key handling; host unit tests for the extracted pure link-occurrence
  scanner and link-cursor logic.
- Emulator smoke test in POSE64 with a Tungsten E or other 5-way ROM, and
  on a Palm OS 3.5 ROM to confirm no regressions or missing-syscall errors.
- On-device verification on a Tungsten E for focus ring appearance, link
  cursor drawing and redraw, and Center button behavior (including held
  Center if applicable).

## Left to the builder

- Verify exact PilRC 3.2 `NAVIGATION` syntax and compile all four `fnav`
  resources with zero PILRC warnings (warnings are fatal in the Makefile).
- Confirm feature constants and syscall trap numbers for
  `HsNavObjectTakeFocus` / `FrmNavObjectTakeFocus` against available SDK or
  device documentation; if unavailable, apply the `fnav`-only fallback.
- Choose the concrete link highlight drawing/redraw technique using
  OS 3.5-safe drawing calls and field metrics.
- Decide how to enter object focus mode on Center when the OS default
  handler already provides a transition, so Center is not processed twice.
- Verify whether Center on a focused list row in `LinkForm` /
  `InsertLinkForm` dismisses `FrmDoDialog` with the list ID, and handle it
  as specified above.
- Ensure all focus and link-cursor state resets across form load, goto,
  dialog return, and note navigation.
