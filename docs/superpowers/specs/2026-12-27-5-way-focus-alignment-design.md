# 5-Way Focus Alignment Design

**Date:** 2026-12-27
**Status:** Implemented; physical verification in progress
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

- `MainForm`: Application focus is browse-like on 5-way devices: the list
  selection highlight is off and Up/Down page-scroll the list. Center enters
  object focus on `MainNoteList`, highlighting the remembered selected row
  when visible (otherwise the clamped first visible row); Up/Down move the
  highlighted row and Center opens it. Left on focused `MainNoteList` exits
  object focus back to application focus, clearing the row highlight and
  redrawing while preserving the selected note (`gMainHasSelection`/
  `gMainSelectedIndex`) and scroll position; Left on other controls remains
  unchanged. Non-5-way devices keep the previous highlighted-selection
  behavior.
- `NoteForm`: Left on focused `NoteBodyField` exits object focus to application
  focus, deactivating link-cursor mode and restoring the insertion point/caret
  without changing note text or switching the focused field; body-field focus
  and caret remain usable for continued editing. Left on other controls remains
  unchanged.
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
  `fnav` order, or modal list contents. No new cyclic/wrapping horizontal focus
  behavior on MainForm.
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
    symbols. `FrmGetNavState`/`FrmSetNavState`/`FrmNavRemoveFocusRing` trap
    selectors (`0x5`/`0x6`/`0x8` on the `FrmNav` vector) can be added
    alongside the existing selector `0xA`.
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
- Current observed behavior: Left is not app-handled on `MainForm`/`NoteForm`
  (only the shared modal handler handles Left, to focus dialog buttons). The
  declared `fnav` order/OS may move focus on some devices, but this design does
  not rely on that; the new content-object Left exit is additive and replaces
  no working MainForm/NoteForm Left function.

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

- Application focus (5-way devices): no list row is highlighted
  (`LstSetSelection(listP, -1)`); Up/Down page-scroll the list; Left/Right are
  consumed; Center enters object focus on `MainNoteList` via
  `PSEnsureMainListSelection`, using `PSListNavEntrySelection` to highlight
  the remembered selected row if it is visible, otherwise the clamped first
  visible row. `PSRefreshMain` only highlights a row in list object focus on
  5-way devices. Non-5-way devices keep the previous app-focus behavior
  (selected row remains highlighted, and page keys move selection when
  `gMainHasSelection` is set).
- Object focus on `MainNoteList`:
  - Up/Down move the list selection as today (sync with `gMainHasSelection`,
    `gMainSelectedIndex`); Center opens the selected note as today.
  - **Left exits object focus to application focus**: clear native focus
    ring/state where supported (tracked fallback otherwise), clear
    `sObjectFocus`/`sFocusedObject`, clear the visible list selection highlight
    (`LstSetSelection(listP, -1)` + `LstDrawList`) while keeping
    `gMainHasSelection`, `gMainSelectedIndex`, note selection, and scroll
    position; do not open or delete anything. The next Center re-enters
    object focus/highlights before opening; Up/Down in app focus page-scroll
    without moving the highlight.
  - Right behavior is unchanged (delegated to the platform `fnav`/OS as today).
- Object focus on other controls: Left/Right remain unchanged (delegated to
  platform `fnav`/OS as today); Center keeps activating the focused control.
  This milestone does not add cyclic/wrapping focus movement or otherwise
  change selectable-control focus navigation on MainForm.

### NoteForm

- Application focus (unchanged): Up/Down page/line scroll; Left/Right consumed;
  Center enters object focus on `NoteBodyField` and activates link-cursor mode
  (if links exist) or text editing as today.
- Object focus on `NoteBodyField`:
  - **Left exits object focus to application focus**: when link-cursor mode is
    active, deactivate link-cursor mode (clear highlight) and restore the
    field selection/caret state saved for the current note — the original
    text selection if there was one (for example a Global Find match or New
    Link wrapped selection), otherwise the original insertion-point position —
    and show the caret again. When link-cursor mode is inactive, Left still
    exits object focus and leaves the current selection/caret intact. Keep
    note text intact, clear `sObjectFocus`/`sFocusedObject`, release native
    focus ring/state per the helper contract, and leave the note form open in
    normal editing/page-scroll mode. It does not follow a link, go Back, or
    leave the note. After releasing object focus, re-establish body-field focus
    (`PSSetNoteFocus`/`FldGrabFocus` as needed) so `FrmGetFocus` is not left at
    `noFocus`, the caret remains visible, and normal editing resumes; Left exit
    must not call text-mutation APIs. This applies whether link-cursor mode was
    active or inactive.
  - Snapshot lifecycle: capture the selection/insertion-point snapshot when
    entering object focus on `NoteBodyField`, before link-cursor activation,
    and refresh it when link-cursor mode is activated without a fresh
    object-focus entry (for example after a link follow or an edit).
    Invalidate the snapshot on form open, `frmGotoEvent`, note populate or
    other in-place note reload, link follow, Done, Back, and Delete. Left
    restores only a snapshot valid for the current note and clamps/validates
    saved offsets against the current field text before restoring.
  - The Left-exit restore is a Left-only path: `PSDeactivateLinkCursor` keeps
    resetting the selection to `0,0` for its existing callers (pen tap, Link
    button, edit commands, Done/Back, focus changes, field changed), and Left
    exit uses a separate restore step/parameter so snapshot restoration does
    not change those workflows.
  - Right remains consumed/no-op in link-cursor mode (no forward navigation).
  - Center behavior is unchanged (follows link in link-cursor mode; activates
    link cursor/edit otherwise).
- Object focus on other controls (title, category trigger, bottom buttons):
  Left/Right keep normal horizontal focus movement; Up/Down keep moving focus
  vertically; Center keeps activating focused controls. Left on a focused
  `NoteBodyField` always exits object focus, whether link-cursor mode is active
  or not. No change to title/category/bottom-row access except that Left on
  the body no longer moves focus to the title.

### LinkForm and InsertLinkForm (shared `modallist.c` handler)

- `fnav` resources for both forms use
  `INITIALSTATE kFrmNavHeaderFlagsAppFocusStartState` with the list as
  `INITIALOBJECTID`; existing row/order metadata may stay, but the modal
  handler owns all nav keys so buttons never receive 5-way focus.
- On open/setup, dialog starts in **browse mode** with no row selected or
  highlighted (`LstSetSelection(listP, -1)`, top item 0); page scrolling does
  not create or move a selection.

**Browse mode:**

- Up/Down: page-scroll the list by one visible page (using the list's visible
  item count; top item clamped to `0..max(0,count-visible)`); selection is not
  moved (remains `-1` unless a stylus tap selected a row). Redraw the list.
- Center: enter selection mode on the list (focus list object/ring where
  supported). Keep current scroll position; use the existing valid selection
  if it is visible, otherwise select the clamped first visible row so the user
  does not jump back to an off-screen row.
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
- Left: exit selection mode back to browse mode, releasing focus/ring and
  clearing the row selection/highlight (`LstSetSelection(listP, -1)` plus
  redraw) while keeping scroll position. A second Left in browse mode cancels
  the dialog.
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
  scroll clamps; selection-mode Up/Down in an empty list returns without calling
  list selection/visibility APIs with an invalid index).

### Native focus helpers

- Extend the runtime-gated navigation layer (e.g. in `src/navfocus.c`) with a
  helper to exit object focus for a form/object, bounded by the detected
  backend:
  - `PS_NAV_API_FRM`: query object-focus state via `FrmGetNavState`, remove
    the focus ring via `FrmNavRemoveFocusRing` while object-focus mode is
    still active (the API returns `uilibErrObjectFocusModeOff` once object
    focus is cleared), then clear object-focus state via `FrmSetNavState`
    (selectors `0x5`/`0x8`/`0x6` on the `FrmNav` vector). This path is
    best-effort: isolate it behind the `PS_NAV_API_FRM` gate, ignore
    trap/API errors, and always fall back to clearing tracked app state plus
    synthetic `frmObjectFocusLostEvent` redraw so behavior stays correct if
    the trap calls fail.
  - `PS_NAV_API_HS` and `PS_NAV_API_EVENT`: use the non-`FrmNav` fallback —
    clear tracked app state and emit the synthetic `frmObjectFocusLostEvent`
    redraw path (moving field/object focus off only if needed) — and never
    call the `FrmNav` state/ring traps.
- `FrmNav` state/ring traps are reachable only from `PS_NAV_API_FRM`.
- The synthetic focus-lost event may clear `FrmSetFocus` to `noFocus` when the
  object currently owns focus, mirroring the existing take-event path. Callers
  that return to field editing—specifically NoteForm body Left exit—must
  re-focus the body field after calling the release helper so the caret and
  normal editing resume.
- Still call `PSNavFocusObject` when entering object focus/selection mode as
  today. No new unconditional calls on OS 3.5 or non-5-way devices.

## What is left to the builder

- Exact trap wrappers/feature-gating for `FrmGetNavState`/`FrmSetNavState` /
  `FrmNavRemoveFocusRing` (follow existing `navfocus.c` trap macro style) and
  the legacy fallback path for the Tungsten E Navigator v1 implementation.
- Exact page-scroll implementation/clamping helper (may be extracted and
  host-tested).
- Exact wording/status update for the superseded future-milestone doc and
  updates to canonical system spec/checklist/backlog/release docs when the
  implementation is prepared.
- Test structure and helper extraction choices; keep contract tests
  deliberate and behavior-pinning.

## Verification

- `make test`, `make sync-test`, `python3 tools/check_layout.py`, clean
  `make build` (native or pinned Docker per `RELEASING.md`).
- Contract/host tests covering:
  - MainForm Left exit from object focus clears the row highlight while
    preserving selected-note state/scroll and clears state; app-focus Up/Down
    pages without moving selection; Center re-enters object focus highlighting
    the visible selected/first-visible row; Left on other objects/controls is
    not hijacked; non-5-way behavior remains unchanged.
  - NoteForm Left exit deactivates link cursor and restores the pre-link-cursor
    selection/caret snapshot when link-cursor mode was active, leaves the
    current selection/caret intact when link-cursor mode was inactive,
    preserves note text (contract tests pin no text-mutation API calls in the
    exit path), preserves body-field focus/caret for continued editing,
    releases object focus, and exits object focus on `NoteBodyField` regardless
    of link-cursor state; Right remains no-op in link cursor mode. The snapshot
    is invalidated on note reload/link follow and existing
    `PSDeactivateLinkCursor` callers keep the `0,0` reset.
  - Modal dialogs start in browse mode with no selected/highlighted row;
    Up/Down page scroll without moving selection; Center enters selection mode
    selecting the first visible row (or a visible stylus selection); Up/Down
    move selection; Center and Right accept via accept-button `ctlSelectEvent`;
    Left exits selection mode and clears the highlight while keeping scroll;
    second Left cancels via cancel-button event; no button focus; stylus/non-nav
    events return false.
  - `fnav` initial-state contract updated for modal dialogs; navfocus helpers
    runtime-gated on OS 3.5/no-5-way, with `FrmNav` state/ring traps reachable
    only from `PS_NAV_API_FRM`, error-tolerant with tracked-state fallback, and
    `PS_NAV_API_HS`/`PS_NAV_API_EVENT` using the non-`FrmNav` fallback.
- The OS 5 `FrmNav` cleanup path is unverified in this release unless an OS 5
  `FrmNav` device or emulator is available for verification; contract tests
  pin selectors, gating, and ordering, and runtime cleanup is error-tolerant
  with tracked-state fallback.
- POSE64 OS 3.5 smoke test (no missing-syscall errors, normal forms work).
- Tungsten E physical verification: Left exit on MainForm list and NoteForm
  body/link cursor, insertion point/selection preserved; modal browse page
  scroll, selection, Center/Right accept, Left exit/cancel on both Link and
  Insert Link; existing Done/Link/Back/category/New behavior unchanged;
  hardware buttons unaffected.
- Verify in the same single release as About dialog polish; update known-issues
  list/backlog/release notes when shipping.
