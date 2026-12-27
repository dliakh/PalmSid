# 5-Way Focus Alignment Design

**Date:** 2026-12-27
**Status:** Draft for pushback
**Target:** Post-v0.6 UI/UX batch; ships in one release together with
`2026-12-27-about-dialog-polish-design.md`
**Backlog items:** 3 (Left-button exit from selection/object-focus mode) and 6
(Insert Link / Link dialog Center activation and modal focus-model alignment)
in `docs/plans/2026-12-26-post-v0.6-backlog.md`.
**Affected Systems:** Palm OS UI event handlers (`src/mainform.c`,
`src/noteform.c`, `src/modallist.c`, `src/navfocus.c`, `src/navfocus.h`),
`fnav` navigation resources (`src/app.rcp`), contract/host tests, canonical
system spec, backlog/future-milestone docs. No DB/PDB schema, preferences, or
sync changes.

## Intent

Align PalmSid's 5-way navigation with native Palm OS focus-model behavior and
fix the modal link-picker focus gap:

- Pressing **Left** in selection/object-focus mode on the note screen and note
  list backs out of selection/object-focus mode instead of being a no-op or
  moving focus away. Normal editing/list navigation resumes without disturbing
  the current insertion point or selected note.
- **LinkForm** and **InsertLinkForm** keep page scrolling in a browse mode,
  enter row-selection mode with **Center**, accept with **Center** or
  **Right**, and back out one level at a time with **Left** (first Left exits
  selection mode, a second Left cancels/closes the dialog).
- Dialog buttons in the modal link pickers are not part of the 5-way focus
  cycle; stylus taps keep working as before.

## Goals

- `MainForm`: Left on focused `MainNoteList` exits object focus to application
  focus, preserving the selected note, list selection, and scroll position.
  Other focused objects keep normal horizontal focus movement. Keep all
  existing MainForm controls reachable by 5-way navigation.
- `NoteForm`: Left on focused `NoteBodyField` exits object focus to application
  focus, deactivating link-cursor mode and restoring the insertion point/caret
  without changing note text or the focus field. Left on other controls keeps
  normal horizontal focus movement.
- `LinkForm` / `InsertLinkForm`:
  - Open in browse mode (`kFrmNavHeaderFlagsAppFocusStartState`): Up/Down page
    scroll the list without moving the selection; Center enters selection mode;
    Left cancels/closes the dialog.
  - Selection mode: Up/Down move the row selection (clamped, made visible,
    redrawn); Center or Right accepts the selected row (same result as tapping
    Open/Insert); Left returns to browse mode keeping selection and scroll
    position.
  - No 5-way movement to the Open/Insert/Cancel buttons; stylus taps remain
    default-handled.
- Keep Palm OS 3.5 minimum runtime and SDK 3.5-compatible build; all 5-way
  behavior stays runtime-gated/inert on devices without 5-way support.
- Keep existing non-5-way workflows unchanged.

## Non-goals and anti-goals

- No 5-way focus movement between dialog buttons on `LinkForm`/`InsertLinkForm`
  (no focus rings on Open/Insert/Cancel via rocker); buttons are stylus-tapped.
- No link-history or back-navigation on Left in this milestone. This design
  supersedes the Left-back proposal in
  `docs/plans/2026-12-24-link-cursor-left-back-future-milestone.md`: Left in
  object focus/link-cursor mode is now focus-mode exit, not history back.
  Any future history-back behavior needs a new design that reconciles with this
  model (and the future-milestone doc must be updated/marked superseded).
- No hardware application button (`vchrHard1`..`vchrHard4`) capture.
- No hand-rolled focus rings; use system focus rings where available and the
  existing tracked-focus fallback on legacy Navigator/OS 3.5 devices.
- No changes to database schema, preferences, desktop sync, MainForm/NoteForm
  5-way order beyond what is required for reachability, or modal list contents.
- No change to `FrmDoDialog` caller contracts: callers still accept the accept
  button ID or list ID and ignore cancel IDs.

## Constraints

- PalmSid targets Palm OS 3.5 (`-palmos-none`, 68k PRC, 160x160), built with
  SDK 5r3 headers and PilRC 3.2. `FrmNav*`/`HsNav*`/`FrmSetNavState` symbols are
  not in SDK 3.5 headers and must remain runtime-gated behind the existing
  `src/navfocus.c` detection/trap wrappers.
- Rocker events arrive as `keyDownEvent` via `PSNavDecodeKey`/`PSNavIsNavEvent`
  (Handspring/ACCESS `vchrRocker*`, legacy palmOne `vchrNavChange` + page
  keys). Existing `vchrHard*` exclusion and fallback token contract stay.
- Palm OS API Reference (One-Handed Navigation Feature Set):
  - `FrmGetNavState`/`FrmSetNavState` describe/set interaction mode and
    application-vs-object focus mode.
  - `FrmNavRemoveFocusRing`/`FrmNavGetFocusRingInfo`/`FrmNavObjectTakeFocus`
    manage system focus rings and focus-take events.
  - `FrmNavHeaderType` initial state flags choose app-focus vs object-focus
    start; navigation order lives in `fnav` resources; `FrmSetNavOrder` is only
    for dynamic changes.
  - Prefer the Palm OS Glue (`FrmGlueNav*`) equivalents for compatibility;
    PalmSid's runtime-gated wrappers play that role because SDK 3.5 lacks the
    symbols. `FrmGetNavState`/`FrmSetNavState` trap selectors (`0x5`/`0x6` on
    the `FrmNav` vector) can be added alongside the existing selector `0xA`.
- The API docs define Left/Right as navigation-order movement and do not
  prescribe Left-exit or modal cancel semantics; the behavior above is this
  project's product decision, anchored in observed native look-and-feel.
- `FrmDoDialog` returns only on a dialog button `ctlSelectEvent` (not
  `lstSelectEvent`), which is the root cause of backlog item 6.
- Stylus/other non-nav events must still return `false` for default handling;
  `frmOpenEvent`/`frmUpdateEvent` draw form/list as today.
- Contract tests pin the old modal handler (Center posts `lstSelectEvent`,
  Left/Right focus buttons, object-focus initial state); they must be updated
  deliberately to pin the new behavior.

## Approaches considered

1. **Native focus-state transitions + app modal state machine (chosen).**
   Use runtime-gated `FrmGetNavState`/`FrmSetNavState` (and
   `FrmNavRemoveFocusRing` / synthetic focus-lost event on legacy paths) when
   leaving object focus, plus explicit form-handler state for MainForm,
   NoteForm and the shared two-mode modal handler. Set `LinkForm`/`InsertLinkForm`
   `fnav` initial state to application-focus start. Uses the native model,
   removes focus rings cleanly on OS 5 devices, and keeps a working fallback on
   Tungsten E/OS 3.5.
2. **App-only tracked focus state (fallback).** Keep `sObjectFocus` booleans and
   only synthesize events without changing native nav state. Simpler, but on
   OS 5 devices that draw system focus rings the ring would remain around the
   object after exiting object focus; rejected unless native state calls prove
   unreliable on hardware.
3. **Keep single-mode modal dialogs and only fix Center accept (status quo +
   fix).** Minimal diff, but Up/Down remain selection-only (loses list page
   scrolling) and Left cannot back out one level at a time; rejected by the
   UX decision.

## Behavior

### MainForm

- Application focus (unchanged): Up/Down move the selected row when
  `gMainHasSelection` is set, otherwise page-scroll; Left/Right are consumed;
  Center enters object focus on `MainNoteList`.
- Object focus on `MainNoteList`:
  - Up/Down move the list selection as today (sync with `gMainHasSelection`,
    `gMainSelectedIndex`); Center opens the selected note as today.
  - **Left exits object focus to application focus**: clear native focus
    ring/state where supported (tracked fallback otherwise), clear
    `sObjectFocus`/`sFocusedObject`, keep `gMainHasSelection`,
    `gMainSelectedIndex`, note selection, and scroll position; do not open or
    delete anything.
  - Right keeps existing horizontal focus movement to `MainNewButton`.
- Reachability: because Left on `MainNoteList` no longer moves focus to
  `MainCategoryTrigger`, MainForm horizontal focus order is made cyclic for
  the non-exit direction (Right from `MainNewButton` reaches
  `MainCategoryTrigger`; Left from `MainCategoryTrigger` reaches
  `MainNewButton`; Left on `MainNoteList` always exits object focus). This
  preserves 5-way access to all existing MainForm controls.
- Object focus on other controls: Left/Right keep normal horizontal focus
  movement; Center keeps activating the focused control.

### NoteForm

- Application focus (unchanged): Up/Down page/line scroll; Left/Right consumed;
  Center enters object focus on `NoteBodyField` and activates link-cursor mode
  (if links exist) or text editing as today.
- Object focus on `NoteBodyField`:
  - **Left exits object focus to application focus**: deactivate link-cursor
    mode (clear highlight), restore the field selection/caret state that was
    present immediately before entering link-cursor/object-focus mode — the
    original text selection if there was one (for example a Global Find match
    or New Link wrapped selection), otherwise the original insertion-point
    position — and show the caret again. Keep note text intact, clear
    `sObjectFocus`/`sFocusedObject`, release native focus ring/state where
    supported, and leave the note form open in normal editing/page-scroll
    mode. It does not follow a link, go Back, or leave the note.
  - This requires saving the pre-link-cursor selection and insertion-point
    snapshot when entering object focus/link-cursor mode; the existing
    deactivation path that resets the selection to `0,0` is not sufficient for
    the Left exit.
  - Right remains consumed/no-op in link-cursor mode (no forward navigation).
  - Center behavior is unchanged (follows link in link-cursor mode; activates
    link cursor/edit otherwise).
- Object focus on other controls/link-cursor inactive: Left/Right keep normal
  horizontal focus movement; Up/Down keep moving focus vertically; Center
  keeps activating focused controls. No change to title/category/bottom-row
  access except that Left on the body no longer moves focus to the title.

### LinkForm and InsertLinkForm (shared `modallist.c` handler)

- `fnav` resources for both forms use
  `INITIALSTATE kFrmNavHeaderFlagsAppFocusStartState` with the list as
  `INITIALOBJECTID`; existing row/order metadata may stay, but the modal
  handler owns all nav keys so buttons never receive 5-way focus.
- On open/setup, dialog starts in **browse mode**. The list keeps its normal
  selection highlight (initial row 0) in browse mode, preserving the old
  appearance; page scrolling does not move that selection even if it scrolls
  off-screen.

**Browse mode:**

- Up/Down: page-scroll the list by one visible page (using the list's visible
  item count; top item clamped to `0..max(0,count-visible)`); selection is not
  moved. Redraw the list.
- Center: enter selection mode on the list (focus list object/ring where
  supported). Keep current scroll position; if the existing selection is not
  visible, select the first visible row when entering selection mode so the
  user does not jump back to an off-screen row.
- Left: cancel/close the dialog, equivalent to tapping Cancel (post synthetic
  `ctlSelectEvent` for `LinkCancelButton`/`InsertLinkCancelButton`).
- Right: ignored/consumed (no action).
- Stylus taps/other events: unchanged default handling. A stylus tap does not
  change the modal mode; if the default tap selects a row and the dialog stays
  open, that row becomes the current list selection (and is where a subsequent
  Center enters selection mode).

**Selection mode:**

- Up/Down: move row selection by one (clamped at 0/count-1, made visible,
  redrawn), as current behavior.
- Center or Right: accept selected row, equivalent to tapping Open/Insert
  (post synthetic `ctlSelectEvent` for `LinkOpenButton`/
  `InsertLinkSelectButton`); no-op if there is no valid selection.
- Left: exit selection mode back to browse mode, releasing focus/ring, keeping
  selection (still highlighted) and scroll position. A second Left in browse
  mode cancels the dialog.
- Stylus taps/other events: unchanged default handling; taps do not change the
  modal mode.

**Shared rules:**

- No 5-way focus transitions to dialog buttons; remove button-focus branches
  from the handler. Keep accept/cancel synthetic control events so
  `FrmDoDialog` returns the standard button IDs and callers stay unchanged.
- Mode-changing Left transitions (NoteForm object-focus exit, modal
  selection-mode exit, modal browse-mode cancel, MainForm object-focus exit)
  process only the initial key press and ignore auto-repeat events
  (`autoRepeatKeyMask`/decoder repeat flag), so holding Left does not cascade
  through multiple back levels. Up/Down list scrolling/selection movement and
  other held navigation keys may continue to repeat as before. Center already
  ignores auto-repeat.
- State resets on setup/form open and form close; `FrmInitForm`/`FrmDoDialog`
  ordering and form drawing stay as today.
- Empty/no-valid-selection cases are safe no-ops (accept does nothing; page
  scroll clamps).

### Native focus helpers

- Extend the runtime-gated navigation layer (e.g. in `src/navfocus.c`) with a
  helper to exit object focus for a form/object: query/clear object-focus state
  via `FrmGetNavState`/`FrmSetNavState` and/or remove the focus ring where the
  detected API supports it; synthesize the legacy `frmObjectFocusLostEvent`
  and clear tracked state where only the event-based Navigator v1 path exists.
- Still call `PSNavFocusObject` when entering object focus/selection mode as
  today. No new unconditional calls on OS 3.5 or non-5-way devices.

## What is left to the builder

- Exact trap wrappers/feature-gating for `FrmGetNavState`/`FrmSetNavState` /
  `FrmNavRemoveFocusRing` (follow existing `navfocus.c` trap macro style) and
  the legacy fallback path for the Tungsten E Navigator v1 implementation.
- Exact page-scroll implementation/clamping helper (may be extracted and
  host-tested), and how MainForm cyclic horizontal focus is implemented
  (explicit handler transitions vs `fnav` order adjustments) while keeping
  existing `fnav` contract invariants honest.
- Exact wording/status update for the superseded future-milestone doc and
  updates to canonical system spec/checklist/backlog/release docs when the
  implementation is prepared.
- Test structure and helper extraction choices; keep contract tests
  deliberate and behavior-pinning.

## Verification

- `make test`, `make sync-test`, `python3 tools/check_layout.py`, clean
  `make build` (native or pinned Docker per `RELEASING.md`).
- Contract/host tests covering:
  - MainForm Left exit from object focus preserves selection/scroll and
    clears state; MainForm cyclic reachability of all controls.
  - NoteForm Left exit deactivates link cursor, preserves insertion point/text,
    releases object focus; Right remains no-op in link cursor mode.
  - Modal dialogs start in browse mode; Up/Down page scroll without moving
    selection; Center enters selection mode; Up/Down move selection; Center
    and Right accept via accept-button `ctlSelectEvent`; Left exits selection
    mode; second Left cancels via cancel-button event; no button focus;
    stylus/non-nav events return false.
  - `fnav` initial-state contract updated for modal dialogs; navfocus helpers
    runtime-gated on OS 3.5/no-5-way.
- POSE64 OS 3.5 smoke test (no missing-syscall errors, normal forms work).
- Tungsten E physical verification: Left exit on MainForm list and NoteForm
  body/link cursor, insertion point/selection preserved; modal browse page
  scroll, selection, Center/Right accept, Left exit/cancel on both Link and
  Insert Link; existing Done/Link/Back/category/New reachability; hardware
  buttons unaffected.
- Verify in the same single release as About dialog polish; update known-issues
  list/backlog/release notes when shipping.
