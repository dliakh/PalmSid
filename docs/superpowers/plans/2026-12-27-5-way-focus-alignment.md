# 5-Way Focus Alignment Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make Left exit object-focus/selection mode on MainForm and NoteForm and make LinkForm/InsertLinkForm two-mode browse/selection dialogs with Center/Right accept.

**Architecture:** Add small host-tested pure helpers for modal list navigation and note-body cursor snapshots, and extend the runtime-gated `navfocus` layer with a best-effort native focus-release helper (`FrmNav` selectors `0x5`/`0x6`/`0x8`, synthetic focus-lost fallback). Wire those helpers into `MainForm`, `NoteForm`, and `modallist.c`, and switch the modal `fnav` resources to app-focus start.

**Tech Stack:** C89 Palm OS 3.5-compatible 68k PRC (SDK 5r3 headers, PilRC 3.2), host C tests, Python unittest contract tests.

**Spec:** `docs/superpowers/specs/2026-12-27-5-way-focus-alignment-design.md`

## Global Constraints

- Palm OS 3.5 minimum runtime; keep 68k SDK 3.5-compatible build and PilRC fatal warnings; `FrmNav`/`HsNav` symbols and trap selectors remain runtime-gated behind `src/navfocus.c`.
- Rocker events stay `keyDownEvent` via `PSNavDecodeKey`/`PSNavIsNavEvent`; never consume `vchrHard1`..`vchrHard4`.
- No changes to DB/PDB schema, preferences, sync, `MainForm`/`NoteForm` `fnav` order, modal list contents, or `FrmDoDialog` caller acceptance contracts (`*OpenButton`/`*SelectButton`/list ID accepted, cancel IDs ignored).
- Mode-changing Left transitions ignore auto-repeat (`autoRepeatKeyMask`/decoder repeat flag); Up/Down list movement and other held navigation keys may repeat.
- Non-nav/stylus events return `false` for default handling; `frmOpenEvent`/`frmUpdateEvent` drawing stays as today; `frmGotoEvent`/form-open state resets stay.
- `FrmNav` state/ring traps are reachable only from `PS_NAV_API_FRM`; all other backends use the non-`FrmNav` synthetic fallback.
- Host C test recipes use `-std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc`; contract tests are updated deliberately, never weakened to pass.
- NoteForm Left exit re-establishes body-field focus/caret after releasing object focus so `FrmGetFocus` is not left at `noFocus`, and it never calls text-mutation APIs.
- Empty/no-valid-selection modal cases are safe no-ops; selection-mode Up/Down in an empty list must return before calling list selection/visibility APIs with an invalid index.

## Review Focus

- Holding Left must not cascade through multiple back levels (NoteForm body exit → modal selection exit → modal cancel); every mode-changing Left branch checks `PSNavIsRepeat` and consumes repeats without acting — Task 1 host tests and Tasks 4–6 contract tests.
- Stale/out-of-range cursor snapshots after text shrink or note change must restore clamped offsets or fall back cleanly without corrupting text/selection/focus — Task 2 host tests and Task 5 contract tests.
- NoteForm Left exit must preserve note text and body-field focus/caret after native focus release; releasing object focus must not leave editing without a focused field — Task 5 contract tests.
- Empty, one-item, or no-valid-selection lists must make page scroll/selection entry/step/accept safe no-ops with clamped top/selection, including `PSModalListStep` guarding `PSListNavStepSelection`'s `-1` result before touching the list — Task 1 host tests and Task 6 contract tests.
- A selection left off-screen by browse paging must become the first visible row on Center, not jump back to an off-screen row — Task 1 host tests and Task 6 contract tests.
- OS 3.5/no-5-way or `FrmNav` trap failure must never call `FrmNav` traps outside `PS_NAV_API_FRM` and must still clear tracked state/emit synthetic focus-lost redraw — Task 3 contract tests and Task 8 build/emulator smoke.

---

## File Structure

- Modify `src/navinput.h`, `src/navinput.c`, `tests/host/test_navinput.c` — repeat-flag helper.
- Create `src/listnav.h`, `src/listnav.c`, `tests/host/test_listnav.c` — pure modal list selection/paging math.
- Create `src/notecursor.h`, `src/notecursor.c`, `tests/host/test_notecursor.c` — pure note-body selection/insertion-point snapshot.
- Modify `src/navfocus.h`, `src/navfocus.c`, `tools/test_navfocus_contract.py` — native focus-release helper.
- Modify `src/mainform.c`, `src/noteform.c`, `src/modallist.c`, `src/app.rcp` — form handlers and modal `fnav` initial state.
- Create `tools/test_focus_alignment_contract.py`; modify `tools/test_modallist_contract.py`, `tools/test_fnav_contract.py`, `tools/test_rocker_contract.py`, `tools/test_link_lifecycle_contract.py`, `tools/test_docs_contract.py`.
- Modify `Makefile` — add new sources/headers and host test targets.
- Modify `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`, `docs/plans/2026-12-26-post-v0.6-backlog.md`, `docs/plans/2026-12-24-link-cursor-left-back-future-milestone.md`, `docs/releasing/physical-test-checklist.md`.

---

### Task 1: Repeat flag and pure modal-list navigation helpers

**Requirement:** Design Constraints/Shared rules for auto-repeat-gated Left transitions and browse/selection/empty-list behavior.

**Files:**
- Modify: `src/navinput.h`, `src/navinput.c`, `tests/host/test_navinput.c`
- Create: `src/listnav.h`, `src/listnav.c`, `tests/host/test_listnav.c`
- Modify: `Makefile`

**Interfaces:**
- Consumes: existing `PS_NAV_MOD_AUTOREPEAT` in `src/navinput.c`.
- Produces:
  - `Boolean PSNavIsRepeat(UInt16 modifiers);` in `navinput.h` (true when `modifiers & 0x0040`).
  - `Int16 PSListNavStepSelection(Int16 selection, Int16 delta, Int16 count);`
  - `Int16 PSListNavPageTop(Int16 top, Int16 count, Int16 visible, Boolean downward);`
  - `Int16 PSListNavEntrySelection(Int16 top, Int16 visible, Int16 count, Int16 selection);`
  - Semantics: step clamps `selection` (treat `<0` as 0) + `delta` to `0..count-1`, returns `-1` when `count <= 0`. PageTop treats `visible <= 0` as 1, clamps result to `0..max(0, count-visible)` (and returns 0 for `count <= 0`). EntrySelection returns `-1` for `count <= 0`; otherwise clamps `top` to valid range and returns `selection` if it is in `[top, top+visible)` (and `< count`), else returns clamped `top`.

#### RED
- [ ] Write a test that: adds `test_repeat_modifier` to `tests/host/test_navinput.c` and calls it from `main`:

  ```c
  static void test_repeat_modifier(void)
  {
      assert(PSNavIsRepeat(0x0040));
      assert(PSNavIsRepeat(0x0048));
      assert(!PSNavIsRepeat(0));
      assert(!PSNavIsRepeat(0x0008));
  }
  ```

- [ ] Write a test that: creates `tests/host/test_listnav.c` with assertions for step clamping/empty `-1`, page-top clamping/`visible <= 0`, and entry selection visibility/empty cases:

  ```c
  #include <assert.h>
  #include <stdio.h>
  #include "listnav.h"

  static void test_step_selection(void)
  {
      assert(PSListNavStepSelection(0, -1, 3) == 0);
      assert(PSListNavStepSelection(1, 1, 3) == 2);
      assert(PSListNavStepSelection(2, 1, 3) == 2);
      assert(PSListNavStepSelection(-1, 1, 3) == 0);
      assert(PSListNavStepSelection(5, 1, 3) == 2);
      assert(PSListNavStepSelection(0, 1, 0) == -1);
      assert(PSListNavStepSelection(0, -1, -2) == -1);
  }

  static void test_page_top(void)
  {
      assert(PSListNavPageTop(0, 20, 5, true) == 5);
      assert(PSListNavPageTop(10, 20, 5, true) == 15);
      assert(PSListNavPageTop(15, 20, 5, true) == 15);
      assert(PSListNavPageTop(15, 20, 5, false) == 10);
      assert(PSListNavPageTop(2, 20, 5, false) == 0);
      assert(PSListNavPageTop(0, 3, 5, true) == 0);
      assert(PSListNavPageTop(0, 0, 5, true) == 0);
      assert(PSListNavPageTop(0, 3, 0, true) == 1);
      assert(PSListNavPageTop(9, 20, 5, true) == 14);
  }

  static void test_entry_selection(void)
  {
      assert(PSListNavEntrySelection(5, 3, 10, 6) == 6);
      assert(PSListNavEntrySelection(5, 3, 10, 4) == 5);
      assert(PSListNavEntrySelection(5, 3, 10, 8) == 5);
      assert(PSListNavEntrySelection(5, 3, 10, -1) == 5);
      assert(PSListNavEntrySelection(0, 3, 0, 0) == -1);
      assert(PSListNavEntrySelection(9, 0, 10, 9) == 9);
      assert(PSListNavEntrySelection(99, 3, 10, 5) == 7);
  }

  int main(void)
  {
      test_step_selection();
      test_page_top();
      test_entry_selection();
      puts("list nav tests passed");
      return 0;
  }
  ```

- [ ] Run: `make out/test_navinput out/test_listnav`
- [ ] Expected failure: compile/link failure because `PSNavIsRepeat`, `listnav.h`, and `PSListNav*` do not exist.
- [ ] If it passes unexpectedly: check whether helpers already exist or the Makefile already wires them; inspect existing semantics before continuing and keep the assertions as behavior pins.

#### GREEN
- [ ] Implement `PSNavIsRepeat` in `src/navinput.c` as `return (Boolean)((modifiers & PS_NAV_MOD_AUTOREPEAT) != 0);` and declare it in `src/navinput.h`.
- [ ] Create `src/listnav.h`/`src/listnav.c` with the three pure functions and include guard `PS_LISTNAV_H` (`#include "app.h"`).
- [ ] Wire `src/listnav.c` into `SOURCES`, `src/listnav.h` into `HEADERS`, add `$(BUILD_DIR)/test_listnav` with the standard host flags (`tests/host/test_listnav.c src/listnav.c`), and run it from the `test` target.
- [ ] Constraints: keep it simple — no anticipatory abstractions; C89 declarations at block starts; no dependency on Palm OS UI globals.

#### REFACTOR
- [ ] Look for:
  - Duplicated clamp arithmetic in `listnav.c` that can be shared through a small file-static helper.
  - Hard-coded visible-item fallback (`visible <= 0` treated as 1) duplicated across helpers or callers.
  - Inconsistent naming/signature ordering with existing `navinput`/helper conventions.
  - Makefile test-target ordering/duplication; keep `test` prerequisites and executions aligned.

**Verification:** Run `make out/test_navinput out/test_listnav && ./out/test_navinput && ./out/test_listnav` — expected PASS (`nav input tests passed`, `list nav tests passed`).

**Commit:**
```bash
git add src/navinput.h src/navinput.c src/listnav.h src/listnav.c tests/host/test_navinput.c tests/host/test_listnav.c Makefile
git commit -m "feat(nav): add repeat flag and modal list navigation helpers"
```

---

### Task 2: Pure note-body cursor snapshot helper

**Requirement:** Design NoteForm snapshot lifecycle: capture/restore selection and insertion point, validate current note, clamp offsets, safe fallback.

**Files:**
- Create: `src/notecursor.h`, `src/notecursor.c`, `tests/host/test_notecursor.c`
- Modify: `Makefile`

**Interfaces:**
- Produces in `notecursor.h`:
  ```c
  typedef struct PSNoteCursorSnapshotTag {
      UInt16 noteIndex;
      UInt16 start;
      UInt16 end;
      UInt16 insPt;
      Boolean hasSelection;
      Boolean valid;
  } PSNoteCursorSnapshot;

  void PSNoteCursorSnapshotReset(PSNoteCursorSnapshot *snapP);
  void PSNoteCursorSnapshotCapture(PSNoteCursorSnapshot *snapP,
      UInt16 noteIndex, UInt16 start, UInt16 end, UInt16 insPt,
      UInt16 textLength);
  Boolean PSNoteCursorSnapshotRestore(const PSNoteCursorSnapshot *snapP,
      UInt16 noteIndex, UInt16 textLength, UInt16 *startP, UInt16 *endP,
      UInt16 *insPtP);
  ```
- Semantics: `Reset` clears/sets `valid=false` (null-safe). `Capture` null-safe, clamps `start`/`end`/`insPt` to `textLength`, swaps if `start > end`, sets `hasSelection = start < end`, `valid = true`, `noteIndex = noteIndex`. `Restore` returns `false` (outputs untouched) for null snapshot/outputs, `!valid`, or note-index mismatch; otherwise clamps saved offsets to `textLength`; if saved selection still non-empty (`start < end` after clamping) writes selection `start`/`end` and `insPt = end`; otherwise collapses to `start = end = insPt` (saved insertion point clamped). Returns `true`.

#### RED
- [ ] Write a test that: creates `tests/host/test_notecursor.c` covering reset null-safety, clamped capture/swap, note mismatch, restore selection vs collapsed insertion point, shrunk text, and invalid outputs:

  ```c
  #include <assert.h>
  #include <stdio.h>
  #include "notecursor.h"

  int main(void)
  {
      PSNoteCursorSnapshot snap;
      UInt16 start, end, insPt;

      PSNoteCursorSnapshotReset(&snap);
      assert(!snap.valid && !snap.hasSelection);
      PSNoteCursorSnapshotReset(NULL);

      PSNoteCursorSnapshotCapture(&snap, 7, 20, 10, 50, 40);
      assert(snap.valid && snap.noteIndex == 7);
      assert(snap.start == 10 && snap.end == 20 && snap.insPt == 40);
      assert(snap.hasSelection);

      insPt = 99; start = 99; end = 99;
      assert(PSNoteCursorSnapshotRestore(&snap, 8, 40, &start, &end, &insPt) == false);
      assert(start == 99 && end == 99 && insPt == 99);
      assert(PSNoteCursorSnapshotRestore(&snap, 7, 40, &start, &end, &insPt) == true);
      assert(start == 10 && end == 20 && insPt == 20);

      /* Shrunk text clamps selection and collapses to insertion point. */
      insPt = 99; start = 99; end = 99;
      assert(PSNoteCursorSnapshotRestore(&snap, 7, 15, &start, &end, &insPt) == true);
      assert(start == 10 && end == 15);
      assert(PSNoteCursorSnapshotRestore(&snap, 7, 5, &start, &end, &insPt) == true);
      assert(start == 5 && end == 5);

      PSNoteCursorSnapshotCapture(&snap, 7, 3, 3, 3, 10);
      assert(snap.valid && !snap.hasSelection && snap.insPt == 3);
      assert(PSNoteCursorSnapshotRestore(&snap, 7, 2, &start, &end, &insPt) == true);
      assert(start == 2 && end == 2 && insPt == 2);
      assert(!PSNoteCursorSnapshotRestore(&snap, 7, 10, NULL, &end, &insPt));
      PSNoteCursorSnapshotReset(&snap);
      assert(!PSNoteCursorSnapshotRestore(&snap, 7, 10, &start, &end, &insPt));

      puts("note cursor snapshot tests passed");
      return 0;
  }
  ```

- [ ] Run: `make out/test_notecursor`
- [ ] Expected failure: compile/link failure because `notecursor.h`/functions do not exist.
- [ ] If it passes unexpectedly: check whether a snapshot helper already exists; reconcile names/contract before proceeding rather than duplicating behavior.

#### GREEN
- [ ] Implement `src/notecursor.h`/`src/notecursor.c` per semantics using C89 declarations at block starts.
- [ ] Add `src/notecursor.c` to `SOURCES`, `src/notecursor.h` to `HEADERS`, add `$(BUILD_DIR)/test_notecursor` with the standard host flags, and run it from `test`.
- [ ] Constraints: pure math only; no Palm OS form/field calls; do not alter outputs on failed restore.

#### REFACTOR
- [ ] Look for:
  - Repeated offset-clamp logic between capture and restore; extract a small static clamp helper if clearer.
  - Null/output guard ordering that leaves outputs partially written on failure.
  - Naming/field ordering consistent with `PSLinkCursor`/other snapshot structs.

**Verification:** Run `make out/test_notecursor && ./out/test_notecursor` — expected PASS (`note cursor snapshot tests passed`).

**Commit:**
```bash
git add src/notecursor.h src/notecursor.c tests/host/test_notecursor.c Makefile
git commit -m "feat(nav): add pure note cursor snapshot helper"
```

---

### Task 3: Native focus-release helper

**Requirement:** Design Native focus helpers: runtime-gated object-focus release, best-effort `FrmNav` cleanup, non-`FrmNav` fallback, selectors only reachable from `PS_NAV_API_FRM`.

**Files:**
- Modify: `src/navfocus.h`, `src/navfocus.c`, `tools/test_navfocus_contract.py`

**Interfaces:**
- Consumes: existing `PS_NAV_FRM_VECTOR`/`PS_NAV_TRAP`/`PSNavDetectApi`/`PSNavFocusEvent` patterns.
- Produces: `Boolean PSNavReleaseFocus(FormType *formP, UInt16 objectID);` and internal raw selector traps:
  - `PS_NAV_SEL_FRM_GET_NAV_STATE 0x5` → `Err PSNavFrmGetNavStateRaw(const FormType *formP, UInt32 *stateFlagsP)`
  - `PS_NAV_SEL_FRM_SET_NAV_STATE 0x6` → `Err PSNavFrmSetNavStateRaw(FormType *formP, UInt32 stateFlags)`
  - `PS_NAV_SEL_FRM_REMOVE_FOCUS_RING 0x8` → `Err PSNavFrmRemoveFocusRingRaw(FormType *formP)`
  - state flag `PS_NAV_STATE_OBJECT_FOCUS 0x00000002UL`.
- Behavior: false for null form/object 0/unsupported. For `PS_NAV_API_FRM`: call get; if `== errNone` clear object-focus bit and call set; then call remove ring (all best-effort, ignore errors). For `HS`/`EVENT`: call only the synthetic lost-event path. For all supported backends, call synthetic `PSNavSendFocusLostEvent(formP, objectID)` last and return true. Synthetic event clears `FrmSetFocus` to `noFocus` only when that object currently owns focus, then dispatches `frmObjectFocusLostEvent` with formID/objectID/dispatchHint 0.
- Keep `PSNavReleaseFocus` generic: it may clear `FrmSetFocus` on the synthetic path; NoteForm Left exit re-focuses its body field after release in Task 5.

#### RED
- [ ] Write tests that extend `tools/test_navfocus_contract.py`:
  - `test_release_focus_header_declares_helper`: regex `\bBoolean\s+PSNavReleaseFocus\s*\(\s*FormType\s*\*\s*formP\s*,\s*UInt16\s+objectID\s*\)\s*;` in `navfocus.h`.
  - `test_release_focus_uses_selector_traps_and_is_best_effort`: source contains selectors `0x5`, `0x6`, `0x8`, raw functions using `PS_NAV_TRAP(... PS_NAV_TRAP_FRM_VECTOR)`, `frmObjectFocusLostEvent`, `errNone`, `PS_NAV_API_FRM`; `PSNavReleaseFocus` body has null form/object guards, raw get/set/remove calls in that order, set guarded by `== errNone`, remove after set, `PSNavSendFocusLostEvent(` after remove, `return true`.
  - `test_release_focus_never_uses_frm_traps_outside_frm_backend`: in `PSNavReleaseFocus` body, all occurrences of `PSNavFrmGetNavStateRaw(`, `PSNavFrmSetNavStateRaw(`, `PSNavFrmRemoveFocusRingRaw(` occur after `if (api == PS_NAV_API_FRM)` and before the `PSNavSendFocusLostEvent(` call; no raw call appears in any other function body in `navfocus.c` except the raw declarations.
  - `test_synthetic_focus_lost_event_mirrors_take_event`: `PSNavSendFocusLostEvent` contains `frmObjectFocusLostEvent`, `FrmGetFormId`, `FrmDispatchEvent`, `objectID`, `FrmGetFocus`, `FrmSetFocus`, `noFocus`, with `FrmSetFocus` before `FrmDispatchEvent`.
- [ ] Run: `python3 -m unittest tools.test_navfocus_contract -v`
- [ ] Expected failure: `PSNavReleaseFocus` and selectors are missing.
- [ ] If it passes unexpectedly: check for pre-existing release helper; verify selector/gating expectations still match the design before changing tests.

#### GREEN
- [ ] Add selector constants and raw trap functions in `src/navfocus.c` using the existing `PS_NAV_TRAP` macro style; implement `PSNavSendFocusLostEvent` and `PSNavReleaseFocus` as specified.
- [ ] Declare `PSNavReleaseFocus` in `src/navfocus.h`.
- [ ] Constraints: no `FrmNav`/`HsNav` symbols outside runtime-gated wrappers; raw `FrmNav` state/ring calls only in the `PS_NAV_API_FRM` branch; ignore trap errors and always emit the synthetic lost event for supported backends; no form-specific branching in the generic helper.

#### REFACTOR
- [ ] Look for:
  - Duplication between take/lost synthetic event construction; share a small helper if it keeps the take-event contract unchanged.
  - Raw trap declaration/selector naming consistency with existing `PS_NAV_SEL_FRM_OBJECT_TAKE_FOCUS`.
  - Comment clarity on error tolerance and backend gating.

**Verification:** Run `python3 -m unittest tools.test_navfocus_contract -v` — expected PASS.

**Commit:**
```bash
git add src/navfocus.h src/navfocus.c tools/test_navfocus_contract.py
git commit -m "feat(nav): add runtime-gated object focus release helper"
```

---

### Task 4: MainForm Left exits list object focus

**Requirement:** Design MainForm goal/behavior: Left on focused `MainNoteList` exits object focus, preserves note/list selection and scroll, ignores repeat, leaves other controls unchanged.

**Files:**
- Modify: `src/mainform.c`
- Create: `tools/test_focus_alignment_contract.py`

**Interfaces:**
- Consumes: `PSNavIsRepeat` (Task 1), `PSNavReleaseFocus` (Task 3).
- Produces: in `PSMainFormHandleEvent` `keyDownEvent`, before `if (sObjectFocus && navEvent) { break; }`:
  ```c
  if (sObjectFocus && sFocusedObject == MainNoteList &&
      navKey == PS_NAV_KEY_LEFT) {
      if (PSNavIsRepeat(eventP->data.keyDown.modifiers)) {
          return true;
      }
      sObjectFocus = false;
      sFocusedObject = 0;
      formP = FrmGetActiveForm();
      PSNavReleaseFocus(formP, MainNoteList);
      return true;
  }
  ```
- Behavior: preserves `gMainHasSelection`, `gMainSelectedIndex`, list selection, and scroll position; does not open/delete/re-run selection; Left on other objects falls through unchanged.

#### RED
- [ ] Write a test that: creates `tools/test_focus_alignment_contract.py` with the shared `strip_comments`/`function_body`/`if_conditions` helpers used by existing contract tests and adds:
  - `test_mainform_left_on_note_list_exits_object_focus`: in `PSMainFormHandleEvent` keyDown section, regex an `if` condition containing `sObjectFocus`, `sFocusedObject == MainNoteList`, `PS_NAV_KEY_LEFT`; its block contains `PSNavIsRepeat(`, `return true`, `sObjectFocus = false`, `sFocusedObject = 0`, `PSNavReleaseFocus(formP, MainNoteList)`; block does not contain `PSOpenNote(`, `PSDeleteListSelection(`, `PSActivateMainListRow(`, `PSSelectMainRow(`, `PSScrollMainList(`, or assignments to `gMainHasSelection`/`gMainSelectedIndex`.
  - `test_mainform_left_exit_is_before_generic_focus_fallthrough`: index of that Left condition is before `if (sObjectFocus && navEvent)` in keyDown, and its condition names `MainNoteList` so other focused controls are not hijacked.
  - `test_mainform_left_exit_consumes_repeat_before_action`: index of `PSNavIsRepeat` is before `sObjectFocus = false` and before `PSNavReleaseFocus`.
- [ ] Run: `python3 -m unittest tools.test_focus_alignment_contract -v`
- [ ] Expected failure: the Left branch is absent.
- [ ] If it passes unexpectedly: confirm repository state/branch has the change; do not loosen the behavior assertions.

#### GREEN
- [ ] Implement the MainForm branch in `src/mainform.c` after the focused-list Up/Down block and before `if (sObjectFocus && navEvent) { break; }`.
- [ ] Constraints: only `MainNoteList` object focus is handled; preserve selection/scroll and avoid any note/list mutation; repeat Left consumes without changing state.

#### REFACTOR
- [ ] Look for:
  - Duplicated Left/repeat/clear/release boilerplate later shared with NoteForm; keep it small and consistent rather than introducing premature abstractions.
  - Condition/order clarity relative to existing Center and Up/Down branches.

**Verification:** Run `python3 -m unittest tools.test_focus_alignment_contract tools.test_rocker_contract -v` — expected PASS.

**Commit:**
```bash
git add src/mainform.c tools/test_focus_alignment_contract.py
git commit -m "feat(nav): exit main list object focus on Left"
```

---

### Task 5: NoteForm Left exits body object focus and restores cursor snapshot

**Requirement:** Design NoteForm goal/behavior and snapshot lifecycle: Left on focused `NoteBodyField` exits object focus, restores pre-link-cursor selection/caret when link cursor active, keeps current selection/caret when inactive, preserves note text and body-field focus/caret, releases object focus, and keeps Right as link-cursor no-op; snapshot invalidates on reload/follow/leave.

**Files:**
- Modify: `src/noteform.c`
- Modify: `tools/test_focus_alignment_contract.py`, `tools/test_rocker_contract.py`, `tools/test_link_lifecycle_contract.py`

**Interfaces:**
- Consumes: `PSNoteCursorSnapshot*` (Task 2), `PSNavIsRepeat` (Task 1), `PSNavReleaseFocus` (Task 3).
- Produces in `noteform.c`: `static PSNoteCursorSnapshot sBodySnapshot;`, plus static helpers:
  - `static void PSCaptureBodySnapshot(FormType *formP, FieldType *bodyP)` — reads `FldGetSelection`, `FldGetInsPtPosition`, `FldGetTextLength` and captures with `gCurrentIndex`; resets snapshot if form/body null.
  - `static Boolean PSRestoreBodySnapshot(FormType *formP, FieldType *bodyP)` — calls `PSNoteCursorSnapshotRestore` with current `gCurrentIndex`/text length; on false collapses selection at clamped current insertion point; applies `FldSetSelection`, `FldSetInsPtPosition`, `InsPtEnable(true)`, `FldDrawField`.
  - `static void PSExitNoteBodyObjectFocus(FormType *formP, FieldType *bodyP)` — only when `sLinkCursor.active`, reset `sLinkCursor`/`sLinkSpanCount` and call `PSRestoreBodySnapshot` (do not call `PSDeactivateLinkCursor` or reset to `0,0`); then reset snapshot, set `sObjectFocus = false`, `sFocusedObject = 0`, call `PSNavReleaseFocus(formP, NoteBodyField)`, then re-establish body-field focus/caret after release with `PSSetNoteFocus(formP, NoteBodyField)` and, when `bodyP != NULL`, `FldDrawField(bodyP)`. This re-focus step runs whether link-cursor mode was active or inactive, and the helper must not call text-mutation APIs.
- Lifecycle: capture at start of `PSActivateLinkCursor` before reading/activating; capture in app-focus Center success path before `PSActivateNoteFocused`; capture when `frmObjectFocusTakeEvent` targets `NoteBodyField` with active-form guard; invalidate via `PSNoteResetLinkCursor` and explicitly in `PSFollowLinkCursor`, `NoteDoneCommand`, `NoteBackButton`, `PSDeleteCurrent` before their save/go-back/delete actions.
- Key handling: insert before the existing `if (sLinkCursor.active && (navKey == PS_NAV_KEY_LEFT || navKey == PS_NAV_KEY_RIGHT))` block:
  ```c
  if (sObjectFocus && sFocusedObject == NoteBodyField &&
      navKey == PS_NAV_KEY_LEFT) {
      if (PSNavIsRepeat(eventP->data.keyDown.modifiers)) {
          return true;
      }
      PSExitNoteBodyObjectFocus(formP, bodyP);
      return true;
  }
  ```
  Right remains consumed/no-op in link-cursor mode; other focused controls keep existing fallthrough. Existing `PSDeactivateLinkCursor` keeps its `FldSetSelection(bodyP, 0, 0)` behavior for all existing callers.

#### RED
- [ ] Write tests that add to `tools/test_focus_alignment_contract.py`:
  - `test_noteform_left_on_body_exits_object_focus`: keyDown condition contains `sObjectFocus`, `sFocusedObject == NoteBodyField`, `PS_NAV_KEY_LEFT`; block checks `PSNavIsRepeat` before `PSExitNoteBodyObjectFocus(formP, bodyP)` and returns true; index before link-cursor Left/Right no-op and before `if (sObjectFocus && navEvent)`.
  - `test_noteform_exit_helper_restores_only_active_link_cursor_and_releases_focus`: `PSExitNoteBodyObjectFocus` contains `if (sLinkCursor.active)`, `PSLinkCursorReset(&sLinkCursor)`, `sLinkSpanCount = 0`, `PSRestoreBodySnapshot(`, then `sObjectFocus = false`, `sFocusedObject = 0`, `PSNavReleaseFocus(formP, NoteBodyField)`, then `PSSetNoteFocus(formP, NoteBodyField)` and `FldDrawField(bodyP)` after release; does not call `PSDeactivateLinkCursor` or `FldSetSelection(bodyP, 0, 0)`; restore helper calls `PSNoteCursorSnapshotRestore` and `FldSetSelection`/`FldSetInsPtPosition`/`InsPtEnable(true)`/`FldDrawField`.
  - `test_noteform_left_exit_preserves_text_and_focus`: the body-Left branch, `PSExitNoteBodyObjectFocus`, and `PSRestoreBodySnapshot` do not call text-mutation APIs (`FldInsert(`, `FldReplaceText(`, `FldCut(`, `FldPaste(`, `FldUndo(`); `PSExitNoteBodyObjectFocus` re-establishes body-field focus via `PSSetNoteFocus(formP, NoteBodyField)` after `PSNavReleaseFocus` and redraws `FldDrawField(bodyP)`.
  - `test_noteform_captures_snapshot_on_object_focus_and_link_cursor_activation`: `PSActivateLinkCursor` contains `PSCaptureBodySnapshot(` before `PSLinkCursorActivate(`; keyDown app-focus Center path contains `PSCaptureBodySnapshot(` before `PSActivateNoteFocused`; `frmObjectFocusTakeEvent` captures for `NoteBodyField` using `PSNoteFormIfActive`.
  - `test_noteform_invalidates_snapshot_on_reload_follow_and_leave`: `PSNoteResetLinkCursor` contains `PSNoteCursorSnapshotReset(&sBodySnapshot)`; `PSFollowLinkCursor` resets before `PSFollowLink(`; `NoteDoneCommand` resets before `PSSaveCurrent(`; `NoteBackButton` resets before `PSGoBack(`; `PSDeleteCurrent` resets before `PSDBDeleteNote(`.
  - `test_deactivate_link_cursor_keeps_zero_reset_and_callers_unchanged`: `PSDeactivateLinkCursor` still contains `FldSetSelection(bodyP, 0, 0)` and existing callers (`penDownEvent`, `fldChangedEvent`, `PSApplyEditCommand`, `PSInsertLinkPlaceholder`, `PSInsertLinkMenu`, `PSHandleLinkButton`) still call it.
  - `test_other_body_left_when_link_cursor_inactive_is_inactive_exit`: ensure the Left-exit branch condition does not require `sLinkCursor.active`.
- [ ] Write test updates in `tools/test_rocker_contract.py`: in `test_keydown_routes_rocker_keys`, exclude the new body-Left exit condition (condition has `PS_NAV_KEY_LEFT`, `sFocusedObject`, `NoteBodyField`, and no `sLinkCursor.active`) from `left_right_conditions`; keep asserting the link-cursor Left/Right no-op condition includes `sLinkCursor.active`. Do not remove existing link-cursor no-op assertions.
- [ ] Write test updates in `tools/test_link_lifecycle_contract.py` if needed to keep existing `PSDeactivateLinkCursor`/link-cursor lifecycle contracts compatible with the snapshot helper additions.
- [ ] Run: `python3 -m unittest tools.test_focus_alignment_contract tools.test_rocker_contract tools.test_link_lifecycle_contract -v`
- [ ] Expected failure: new tests fail because Left exit/snapshot lifecycle is absent.
- [ ] If it passes unexpectedly: check for partially implemented snapshot/exit code; verify focus/text assertions are actually matching the new branch and not a false match.

#### GREEN
- [ ] Add `#include "notecursor.h"` and implement the static state/helpers, captures, invalidations, and keyDown branch exactly as specified.
- [ ] After `PSNavReleaseFocus(formP, NoteBodyField)`, call `PSSetNoteFocus(formP, NoteBodyField)` and redraw the body when non-null so `FrmGetFocus` is not left at `noFocus` and the caret remains usable; preserve current selection/caret when link cursor was inactive and restore snapshot when active.
- [ ] Keep `PSDeactivateLinkCursor` and all existing callers unchanged; in `PSFollowLinkCursor` keep existing order and add snapshot reset alongside the link-cursor resets.
- [ ] Constraints: no text mutations; snapshot restore only for active link cursor; snapshot invalidated on form open/goto/populate/reload/follow/Done/Back/Delete; repeat Left consumes before any state change.

#### REFACTOR
- [ ] Look for:
  - Duplicated snapshot reset/capture sequences across open/goto/populate/Done/Back/Delete; prefer the existing `PSNoteResetLinkCursor` path where callers already use it and keep explicit resets only where needed.
  - Repeated focus/redraw sequences between `PSExitNoteBodyObjectFocus`, `PSRestoreBodySnapshot`, and existing focus helpers (`PSSetNoteFocus`, `PSEnterFieldEdit`); extract a tiny helper only if it reduces duplication without changing behavior.
  - Naming/ordering consistency and clear `PSNavReleaseFocus` before re-focus ordering.

**Verification:** Run `python3 -m unittest tools.test_focus_alignment_contract tools.test_rocker_contract tools.test_link_lifecycle_contract -v` — expected PASS.

**Commit:**
```bash
git add src/noteform.c tools/test_focus_alignment_contract.py tools/test_rocker_contract.py tools/test_link_lifecycle_contract.py
git commit -m "feat(nav): exit note body object focus on Left and restore cursor snapshot"
```

---

### Task 6: Two-mode modal list dialogs and app-focus `fnav` resources

**Requirement:** Design LinkForm/InsertLinkForm behavior: app-focus start, browse page scrolling, Center enters selection, selection Up/Down/accept, Left exit/cancel, no button focus, safe empty/no-valid cases, repeat-gated Left, release/refocus helper gating.

**Files:**
- Modify: `src/modallist.c`, `src/app.rcp`
- Modify: `tools/test_modallist_contract.py`, `tools/test_fnav_contract.py`

**Interfaces:**
- Consumes: `PSListNavStepSelection`/`PSListNavPageTop`/`PSListNavEntrySelection` (Task 1), `PSNavIsRepeat` (Task 1), `PSNavReleaseFocus` (Task 3).
- Produces in `modallist.c`:
  - `static Boolean sSelectionMode = false;` replacing tracked `sFocusedObject`; resets to false in `PSModalListDialogSetup`, `frmOpenEvent`, `frmCloseEvent`.
  - `static void PSModalListPage(FormType *formP, UInt16 listID, Boolean downward)` — reads count/visible/top, `LstSetTopItem` with `PSListNavPageTop`, `LstDrawList`; never changes selection.
  - `static void PSModalListStep(...)` — calls `PSListNavStepSelection`; returns immediately without touching the list when the result is `< 0`; otherwise `LstSetSelection`, `LstMakeItemVisible`, `LstDrawList`.
  - `static void PSModalListEnterSelection(FormType *formP, UInt16 listID)` — uses `PSListNavEntrySelection(top, visible, count, LstGetSelection)`, sets selection and draws only if `>= 0`, sets `sSelectionMode = true`, calls `PSModalListFocus(formP, listID)`.
  - `static void PSModalListFocus(FormType *formP, UInt16 objectID)` — calls `PSNavFocusObject` when `PSNavFocusSupported()`; no tracked focus state.
  - `static void PSModalListExitSelection(FormType *formP, UInt16 listID)` — sets `sSelectionMode = false`, calls `PSNavReleaseFocus(formP, listID)`; preserves selection/scroll.
  - `static Boolean PSModalListHasValidSelection(FormType *formP, UInt16 listID)` — selection `>= 0` and `< LstGetNumberOfItems`.
  - Handler keyDown: browse mode Up/Down page (`downward=false/true`), Center `PSModalListEnterSelection`, Left (unless repeat) posts `ctlSelectEvent` for `cancelID`, Right consumed no-op; selection mode Up/Down step ±1, Center/Right accept via `ctlSelectEvent` for `acceptID` only when valid selection, Left (unless repeat) `PSModalListExitSelection`. Remove button-focus branches, `PSModalListPostListSelect`/`lstSelectEvent`, and `frmObjectFocusTakeEvent` tracking. Keep non-nav/stylus return false and default `frmOpenEvent`/`frmUpdateEvent` draw.
- `src/app.rcp`: `LinkForm` and `InsertLinkForm` `INITIALSTATE kFrmNavHeaderFlagsAppFocusStartState`; keep initial objects `LinkList`/`InsertLinkList` and row order unchanged.

#### RED
- [ ] Write a test update in `tools/test_fnav_contract.py`: `EXPECTED_FORMS` `LinkForm` and `InsertLinkForm` `initial_state` = `kFrmNavHeaderFlagsAppFocusStartState` (initial object/order unchanged).
- [ ] Write tests that rewrite `tools/test_modallist_contract.py` to pin new behavior (keep header/include/install/draw tests):
  - setup resets `sSelectionMode = false` before `FrmSetEventHandler`; `frmOpenEvent` resets `sSelectionMode = false`; `frmCloseEvent` resets it; no `sFocusedObject`, no `PostListSelect`, no `lstSelectEvent`, no `PSModalListFocus(formP, acceptID)`/`cancelID` button-focus branches, no `frmObjectFocusTakeEvent` requirement.
  - browse Up/Down call `PSModalListPage(formP, listID, false/true)`; page helper uses `LstGetNumberOfItems`, `LstGetVisibleItems`, `LstGetTopItem`, `PSListNavPageTop`, `LstSetTopItem`, `LstDrawList` and not `LstSetSelection`/`LstMakeItemVisible`.
  - browse Center calls `PSModalListEnterSelection(formP, listID)`; helper uses `PSListNavEntrySelection`, `LstSetSelection`, `LstDrawList`, `sSelectionMode = true`, `PSModalListFocus(formP, listID)`; focus helper calls `PSNavFocusSupported` and `PSNavFocusObject`.
  - browse Left checks `PSNavIsRepeat`, posts `PSModalListPostControlSelect(formP, cancelID)`, returns true; Right returns true without action.
  - selection mode Up/Down call `PSModalListStep(formP, listID, -1/+1)`; step uses `PSListNavStepSelection` and returns on result `< 0` before any `LstSetSelection`/`LstMakeItemVisible`/`LstDrawList`; the helper otherwise uses `LstSetSelection`, `LstMakeItemVisible`, `LstDrawList`; include an assertion that an empty-list step cannot call list mutation/visibility APIs with `-1`.
  - selection mode Center/Right check `PSModalListHasValidSelection(formP, listID)` before `PSModalListPostControlSelect(formP, acceptID)`; helper checks selection bounds against `LstGetNumberOfItems`; post helper still emits `ctlSelectEvent` with controlID/pControl/on and `EvtAddEventToQueue`.
  - selection mode Left checks `PSNavIsRepeat` before `PSModalListExitSelection(formP, listID)`; exit helper sets `sSelectionMode = false` and calls `PSNavReleaseFocus(formP, listID)` without changing selection/top.
  - stylus/other return false default unchanged; modallist still does not reference MainForm/NoteForm state.
- [ ] Run: `python3 -m unittest tools.test_modallist_contract tools.test_fnav_contract -v`
- [ ] Expected failure: tests fail against old handler/resources.
- [ ] If it passes unexpectedly: confirm the old modal handler/resources were actually replaced; check empty-step assertions match the step implementation rather than an absent helper.

#### GREEN
- [ ] Rewrite `src/modallist.c` per Interfaces, including the `PSModalListStep` `< 0` early return before list APIs, and change the two `INITIALSTATE` lines in `src/app.rcp`.
- [ ] Constraints: keep `FrmDoDialog` caller contracts (`ctlSelectEvent` for accept/cancel), stylus/default handling, and drawing behavior; never call `PSNavReleaseFocus` outside supported/selection-mode paths; no button-focus branches.

#### REFACTOR
- [ ] Look for:
  - Repeated list lookup/guard/visibility sequences in `PSModalListPage`/`Step`/`EnterSelection`/`HasValidSelection`; extract a small `PSModalListObject` helper only if it materially reduces duplication.
  - Signature/name consistency for `PSModalListStep` and helper ordering.
  - Dead code from removed focus/button branches and stale comments.

**Verification:** Run `python3 -m unittest tools.test_modallist_contract tools.test_fnav_contract -v` — expected PASS.

**Commit:**
```bash
git add src/modallist.c src/app.rcp tools/test_modallist_contract.py tools/test_fnav_contract.py
git commit -m "feat(links): two-mode browse and selection for modal link dialogs"
```

---

### Task 7: Update canonical system/backlog/checklist docs

**Requirement:** Design What-left-to-builder/Verification: update canonical system spec, backlog/future-milestone docs, physical checklist, and docs contract tests for the agreed behavior and clarifications.

**Files:**
- Modify: `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`
- Modify: `docs/plans/2026-12-26-post-v0.6-backlog.md`
- Modify: `docs/plans/2026-12-24-link-cursor-left-back-future-milestone.md`
- Modify: `docs/releasing/physical-test-checklist.md`
- Modify: `tools/test_docs_contract.py`

#### RED
- [ ] Write a test update in `tools/test_docs_contract.py`: update `test_checklist_covers_insert_link_5way_focus` to expect an unchecked line containing `insert link`, `5-way`, `browse mode`, `selection mode`, `left`, `center`, and `linkform`; add a test that the future-milestone doc contains `superseded by 2026-12-27-5-way-focus-alignment-design.md`; keep about/sync/checklist history assertions passing.
- [ ] Run: `python3 -m unittest tools.test_docs_contract -v`
- [ ] Expected failure: docs tests fail because the checklist/future-milestone docs still contain the old text.
- [ ] If it passes unexpectedly: verify the test is reading the intended files and the new phrases are genuinely present; do not remove existing assertions.

#### GREEN
- [ ] Update docs:
  - System spec: update §6.1 MainForm 5-way bullet to add Left exits `MainNoteList` object focus (repeat ignored, preserves selection/scroll, calls `PSNavReleaseFocus`); §6.2 NoteForm add snapshot capture/invalidation/restore, body-field focus/caret re-establishment after focus release, no text-mutation guarantee, and Left body exit (link cursor deactivated with snapshot restore, inactive keeps selection/caret, exits regardless of link-cursor state, Right still no-op); §6.3 replace old modal focus model with browse/selection mode, page scroll, Center/Right accept, Left exit/cancel, no button focus, safe empty-list step guard, and remove the known-issue sentence; §7 table change `LinkForm`/`InsertLinkForm` initial state to app-focus and document `PSNavReleaseFocus` selectors/gating/fallback plus NoteForm re-focus after release; §9 mark items 3 and 6 resolved by this design; §10 step 5 update verification wording.
  - Backlog: add status lines under items 3 and 6: `**Status:** implemented in the 5-way focus alignment milestone (design docs/superpowers/specs/2026-12-27-5-way-focus-alignment-design.md); see plan docs/superpowers/plans/2026-12-27-5-way-focus-alignment.md.` Keep historical "no ... changes in v0.6.0" lines intact.
  - Future-milestone doc: change `Status` to `Superseded by 2026-12-27-5-way-focus-alignment-design.md` and add a summary note that Left in object focus/link-cursor mode is focus-mode exit, not history back; any future history-back behavior needs a new design reconciling with this model.
  - Physical checklist: replace the old Insert Link/Center-limitation line with browse mode page scroll, Center selection mode, Up/Down selection, Center/Right accept, Left selection-exit then cancel; add MainForm/NoteForm Left exit preservation items (including NoteForm caret/selection and body-field focus), modal/stylus/hardware-button checks, and focus/editing verification per spec Verification.
- [ ] Constraints: keep release notes/versioning changes out of this implementation branch; release prep updates release notes per `AGENTS.md`/`RELEASING.md`.

#### REFACTOR
- [ ] Look for:
  - Duplicated/contradictory old focus-model wording left in system spec §6/§7/§9/§10.
  - Backlog/future-milestone wording that still implies Left is history-back or deferred.
  - Checklist lines that don't match the actual key sequence (Left exits selection, second Left cancels).

**Verification:** Run `python3 -m unittest tools.test_docs_contract -v` — expected PASS.

**Commit:**
```bash
git add docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md docs/plans/2026-12-26-post-v0.6-backlog.md docs/plans/2026-12-24-link-cursor-left-back-future-milestone.md docs/releasing/physical-test-checklist.md tools/test_docs_contract.py
git commit -m "docs: record 5-way focus alignment and superseded left-back proposal"
```

---

### Task 8: Full verification and handoff

**Requirement:** Design Verification and repository release gate: full suites, clean build, emulator smoke where available, and physical handoff in the same release as About dialog polish.

#### RED
- [ ] Run full host/contract/sync suite: `make test && make sync-test && python3 tools/check_layout.py`
- [ ] Expected failure: any failing host executable, Python contract/sync test, or layout check blocks handoff and must be fixed before proceeding. If everything passes unexpectedly despite earlier RED steps, verify the new tests are actually discovered and executable.
- [ ] Run clean device build: native `make clean && make build`; if native Palm OS SDK/toolchain is unavailable, build in the pinned Docker image per `RELEASING.md` and restore `out/` ownership after the root container build (see AGENTS.md).
- [ ] Expected failure: any PilRC warning/error or missing `out/PalmSid.prc` blocks handoff.

#### GREEN
- [ ] Emulator smoke (if emulator/ROM available): `make emulate ROM_IMAGE=... EMU_ARGS='...'` for POSE64 OS 3.5. Expected: no missing-syscall errors; MainForm/NoteForm open and navigate normally; no dependency on OS 5 traps.
- [ ] Handoff for physical verification: do not merge/tag yet. Run the updated physical checklist on the Tungsten E (Left exits MainForm list and NoteForm body/link cursor with caret/selection AND body-field focus preserved; modal browse scroll, selection up/down, Center/Right accept, Left selection-exit then cancel on LinkForm and InsertLinkForm; existing stylus/Done/Link/Back/category/New/hardware-button behavior unchanged). Record results and ship in the same single release as About dialog polish.

#### REFACTOR
- [ ] Review results for transient artifacts/machine-local files and ensure none are staged accidentally; keep branch/PR workflow per `AGENTS.md`.
- [ ] Re-run affected checks if any fix lands after physical testing; record the final tested commit before tagging.

**Files touched:** none beyond verification artifacts/checklist results; no commit expected for this task unless a fix is required.
