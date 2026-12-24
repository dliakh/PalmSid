# 5-Way Navigation Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make all four PalmSid forms navigable with the Palm OS 5-way rocker, including an object-focus ring on standard controls and a link-selection cursor inside the note body.

**Architecture:** Declare explicit `fnav` resources for every form and let the OS draw focus rings and perform standard focus movement; track object-focus mode from `frmObjectFocusTakeEvent`/`frmObjectFocusLostEvent` and handle only custom Center/body-field behavior in form handlers. Add an offset-returning pure link scanner and a pure link-cursor state module (both host-tested). Use the OS 5r3 SDK without `HsNav*`/`FrmNav*` syscalls (not present in the available SDK; spec fallback applies).

**Tech Stack:** C89 (68k Palm OS 3.5-compatible, SDK 5r3 headers), PilRC 3.2, GNU make, host C tests, Python unittest contract tests.

**Spec:** `docs/superpowers/specs/2026-12-24-5-way-navigation-design.md`

## Global Constraints

- Palm OS 3.5 remains the minimum runtime; keep the existing 68k SDK 3.5-compatible build working.
- Rocker virtual chars: `vchrRockerUp 0x0132`, `vchrRockerDown 0x0133`, `vchrRockerLeft 0x0134`, `vchrRockerRight 0x0135`, `vchrRockerCenter 0x0136`; fallback `#define`s guarded by `#ifndef` in `src/navkeys.h`.
- Never consume or bind `vchrHard1`..`vchrHard4`.
- No new minimum OS requirement, no database/schema/desktop-sync change, no new menu command, no replacement of stylus/tap workflows.
- `fnav` resources are inert on OS 3.5; do not add unguarded OS 5-only calls, and do not add `HsNav*`/`FrmNav*` syscall declarations (use the spec's `fnav`-only fallback).
- PilRC warnings remain fatal; all four `fnav` resources compile with zero warnings.
- `make check` (device build plus host and sync tests) must stay green.
- Host test recipes in `Makefile` use `$(HOST_CC)` with `-std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc`.

## Review Focus

- Non-link bracket runs (`[[]]`, `[[  ]]`, `[[a\nb]]`, nested/unclosed `[[`) are skipped by the scanner and never become cursor stops — Task 2 tests.
- Repeated identical targets (`[[Alice]] [[alice]] [[Bob]]`) are separate cursor stops in body order; `PSEngCollectLinks` still deduplicates for the Link button — Tasks 2 and 3 tests.
- Left/Right at the first/last occurrence do not wrap and are consumed in link-cursor mode — Tasks 3 and 5 tests.
- Any edit, tap, focus departure, note navigation, or delete while link-cursor mode is active clears the mode/highlight so stale offsets never remain — Task 6 tests.
- OS 3.5/no-5-way devices and hardware app buttons: fallback rocker constants compile, no `vchrHard1`..`vchrHard4` handling, no `HsNav*`/`FrmNav*` syscalls — Task 4 tests plus `make check`.

---

## File Structure

- Create: `src/nav_ids.h` — explicit form/object resource IDs used by `fnav` resources, plus `fnav` initial-state flag constants.
- Modify: `src/app.rcp` — include `src/nav_ids.h`; add four `NAVIGATION` resources.
- Modify: `src/app.h` — include `nav_ids.h`; add `PS_MAX_LINK_SPANS`.
- Modify: `Makefile` — PilRC `-I src` and `nav_ids.h` dependency; add `linkcursor` to device build and new `test_linkcursor` target.
- Create: `src/navkeys.h` — `#ifndef` fallback `vchrRocker*` constants.
- Modify: `src/engine.c`, `src/engine.h` — `PSLinkSpan` and `PSEngCollectLinkSpans`.
- Modify: `tests/host/test_engine.c` — scanner unit tests.
- Create: `src/linkcursor.c`, `src/linkcursor.h`, `tests/host/test_linkcursor.c` — pure cursor state/logic and tests.
- Modify: `src/mainform.c` — object-focus tracking, Center activation, rocker list selection.
- Modify: `src/noteform.c`, `src/noteform.h` — object-focus tracking, note control activation, link-cursor mode, highlight/scroll/tap/edit/lifecycle resets.
- Modify: `src/notesession.c` — clear link-cursor state when populating the note form.
- Create: `tools/test_fnav_contract.py` — `fnav` resource and explicit-ID contract tests.
- Create: `tools/test_rocker_contract.py` — fallback constants, hardware-button exclusion, MainForm/NoteForm rocker handling contract tests.
- Create: `tools/test_link_lifecycle_contract.py` — link-cursor lifecycle/highlight/dialog-result contract tests.

---

### Task 1: Explicit `fnav` resources for all four forms

**Files:**
- Create: `src/nav_ids.h`
- Modify: `src/app.rcp`
- Modify: `src/app.h`
- Modify: `Makefile`
- Test: `tools/test_fnav_contract.py`

**Interfaces:**
- Consumes: existing form/object names in `src/app.rcp`.
- Produces: `src/nav_ids.h` macros: `MainForm`=1100, `MainNoteList`=1101, `MainCategoryTrigger`=1102, `MainNewButton`=1103, `NoteForm`=1104, `NoteCategoryTrigger`=1105, `NoteTitleField`=1106, `NoteBodyField`=1107, `NoteDoneCommand`=1108, `NoteLinkButton`=1109, `NoteBackButton`=1110, `LinkForm`=1111, `LinkList`=1112, `LinkOpenButton`=1113, `LinkCancelButton`=1114, `InsertLinkForm`=1115, `InsertLinkList`=1116, `InsertLinkSelectButton`=1117, `InsertLinkCancelButton`=1118, `kFrmNavHeaderFlagsObjectFocusStartState 0x00000001`, `kFrmNavHeaderFlagsAppFocusStartState 0x00000002`. PilRC requires numeric/defined IDs in `NAVIGATION` resources; remaining non-nav objects keep auto IDs from `out/resource_ids.h`.

- [ ] **Step 1: Create `src/nav_ids.h`**

Write the header with include guard `PS_NAV_IDS_H` and the 19 ID macros and 2 flag macros from Interfaces verbatim. Add a comment that these IDs are explicit because PilRC `NAVIGATION` resources only accept constants, and that C modules receive them through `src/app.h`.

- [ ] **Step 2: Wire IDs into `src/app.h` and PilRC build**

In `src/app.h`, after the existing includes, add `#include "nav_ids.h"`.

In `Makefile`:
- Add `src/nav_ids.h` to the `$(RESOURCE_STAMP)` prerequisites.
- Change the `pilrc` invocation to include `-I src` before `-o $(BUILD_DIR)` (keep `-H $(RESOURCE_IDS)` and fatal-warning logic unchanged).

Run: `make resources`
Expected: exit 0, no PilRC warnings; `out/resource_ids.h` contains only auto-ID symbols (no `MainForm`, `NoteBodyField`, etc. duplicates).

- [ ] **Step 3: Add nav IDs and `NAVIGATION` resources to `src/app.rcp`**

At the top of `src/app.rcp` add `#include "nav_ids.h"`. Leave all existing `FORM`/`ALERT`/`MENU` resources otherwise unchanged (their symbolic names stay; PilRC now resolves the explicit ones from `nav_ids.h`). Append after `AlertAbout`:

```text
NAVIGATION ID MainForm
  INITIALSTATE kFrmNavHeaderFlagsAppFocusStartState
  INITIALOBJECTID MainNoteList
  NAVIGATIONMAP
    ROW MainCategoryTrigger
    ROW MainNoteList
    ROW MainNewButton
  END

NAVIGATION ID NoteForm
  INITIALSTATE kFrmNavHeaderFlagsAppFocusStartState
  INITIALOBJECTID NoteBodyField
  NAVIGATIONMAP
    ROW NoteCategoryTrigger
    ROW NoteTitleField
    ROW NoteBodyField
    ROW NoteDoneCommand NoteLinkButton NoteBackButton
  END

NAVIGATION ID LinkForm
  INITIALSTATE kFrmNavHeaderFlagsObjectFocusStartState
  INITIALOBJECTID LinkList
  NAVIGATIONMAP
    ROW LinkList
    ROW LinkOpenButton LinkCancelButton
  END

NAVIGATION ID InsertLinkForm
  INITIALSTATE kFrmNavHeaderFlagsObjectFocusStartState
  INITIALOBJECTID InsertLinkList
  NAVIGATIONMAP
    ROW InsertLinkList
    ROW InsertLinkSelectButton InsertLinkCancelButton
  END
```

Note: PilRC 3.2 syntax puts `INITIALSTATE`/`INITIALOBJECTID` before `BEGIN` or `NAVIGATIONMAP`, and row entries are flat tab order with `ABOVE`/`BELOW` derived from rows.

- [ ] **Step 4: Add `tools/test_fnav_contract.py`**

Parse `src/nav_ids.h` `#define NAME VALUE` lines and `src/app.rcp` `NAVIGATION` blocks. Assert:
- Every expected form has one `NAVIGATION ID <formSymbol>` resource whose resolved numeric ID equals the form's `FORM ID <formSymbol>` resolved ID.
- `INITIALSTATE` is `kFrmNavHeaderFlagsAppFocusStartState` for `MainForm`, `NoteForm` and `kFrmNavHeaderFlagsObjectFocusStartState` for `LinkForm`, `InsertLinkForm`.
- `INITIALOBJECTID` and flattened row order exactly equal:
  - `MainForm`: init `MainNoteList`, order `[MainCategoryTrigger, MainNoteList, MainNewButton]`
  - `NoteForm`: init `NoteBodyField`, order `[NoteCategoryTrigger, NoteTitleField, NoteBodyField, NoteDoneCommand, NoteLinkButton, NoteBackButton]`
  - `LinkForm`: init `LinkList`, order `[LinkList, LinkOpenButton, LinkCancelButton]`
  - `InsertLinkForm`: init `InsertLinkList`, order `[InsertLinkList, InsertLinkSelectButton, InsertLinkCancelButton]`
- All nav IDs in `nav_ids.h` are unique and no object ID equals another form's ID.

Run: `python3 -m unittest tools.test_fnav_contract -v`
Expected: PASS.

- [ ] **Step 5: Build and run all checks**

Run: `make check`
Expected: PASS (PilRC compiles all four `fnav` resources without warnings, device link succeeds, existing host/sync tests pass).

- [ ] **Step 6: Commit**

```bash
git add src/nav_ids.h src/app.h src/app.rcp Makefile tools/test_fnav_contract.py
git commit -m "feat(nav): add explicit fnav resources for all forms"
```

---

### Task 2: Offset-returning link occurrence scanner

**Files:**
- Modify: `src/app.h`
- Modify: `src/engine.h`
- Modify: `src/engine.c`
- Test: `tests/host/test_engine.c`

**Interfaces:**
- Consumes: existing static `PSEngFindClosing`, `PSEngTrimCopy`, public `PSEngValidateTitle` in `src/engine.c`.
- Produces: `#define PS_MAX_LINK_SPANS (PS_BODY_MAX / 5)` in `src/app.h`; in `src/engine.h`:
  ```c
  typedef struct PSLinkSpanTag {
      UInt16 start;  /* offset of first '[' */
      UInt16 end;    /* offset one past second ']' */
  } PSLinkSpan;
  UInt16 PSEngCollectLinkSpans(const Char *body, PSLinkSpan *spansP, UInt16 maxSpans);
  ```
  `PSEngCollectLinkSpans` returns the number of stored valid occurrences in text order, including repeats, capped at `maxSpans` (clamped to `PS_MAX_LINK_SPANS`); invalid/empty/unclosed/multiline/nested forms are skipped. `PSEngCollectLinks` remains unchanged (deduplicating).

- [ ] **Step 1: Write failing scanner tests in `tests/host/test_engine.c`**

Add `test_link_spans` and call it from `main`. Assertions:
```c
PSLinkSpan spans[4];
Char body[] = "See [[Alice]] and [[bob]]";
assert(PSEngCollectLinkSpans(body, spans, 4) == 2);
assert(spans[0].start == 4 && spans[0].end == 13);
assert(spans[1].start == 18 && spans[1].end == 25);

/* repeats included, in text order */
assert(PSEngCollectLinkSpans("[[Alice]] [[alice]] [[Bob]]", spans, 4) == 3);
assert(spans[0].start == 0 && spans[1].start == 10 && spans[2].start == 20);

/* invalid forms skipped; nested inner link found */
assert(PSEngCollectLinkSpans("[[]] [[  ]] [[a\nb]]", spans, 4) == 0);
assert(PSEngCollectLinkSpans("[[a[[b]]", spans, 4) == 1);
assert(spans[0].start == 3 && spans[0].end == 8);
assert(PSEngCollectLinkSpans("[[  Alice  ]]", spans, 4) == 1);
assert(PSEngCollectLinkSpans(body, spans, 1) == 1); /* cap */
```
Also assert `PSEngCollectLinks("[[Alice]] [[alice]] [[Bob]]", ...) == 2` still (existing test covers).

- [ ] **Step 2: Run test to verify it fails**

Run: `make out/test_engine && ./out/test_engine tests/contract/canonical_cases.tsv`
Expected: compile/link failure because `PSEngCollectLinkSpans`/`PSLinkSpan` do not exist.

- [ ] **Step 3: Implement `PSLinkSpan` and `PSEngCollectLinkSpans`**

Add `PS_MAX_LINK_SPANS (PS_BODY_MAX / 5)` to `src/app.h`; add the struct/prototype to `src/engine.h`. In `src/engine.c`, scan with `index = 0`; on `[[` use `PSEngFindClosing`; trim into `Char target[PS_TITLE_MAX + 1]`; accept when `PSEngTrimCopy(...) != 0 && PSEngValidateTitle(target) == errNone`; record `{index, end + 2}`; advance `index = end + 2`; if reopening not closed advance `index++` so nested `[[` candidates are not skipped; stop at `maxSpans` (clamped). Keep `PSEngCollectLinks` untouched.

- [ ] **Step 4: Run test to verify it passes**

Run: `make out/test_engine && ./out/test_engine tests/contract/canonical_cases.tsv`
Expected: PASS (prints `engine tests passed`).

- [ ] **Step 5: Commit**

```bash
git add src/app.h src/engine.h src/engine.c tests/host/test_engine.c
git commit -m "feat(engine): add offset-returning link occurrence scanner"
```

---

### Task 3: Pure link-cursor state module

**Files:**
- Create: `src/linkcursor.h`
- Create: `src/linkcursor.c`
- Create: `tests/host/test_linkcursor.c`
- Modify: `Makefile`

**Interfaces:**
- Consumes: `PSLinkSpan` from `src/engine.h`; `app.h` types.
- Produces in `src/linkcursor.h` (pure C, no Palm OS calls):
  ```c
  typedef struct PSLinkCursorTag {
      UInt16 index;
      UInt16 count;
      Boolean active;
  } PSLinkCursor;

  void PSLinkCursorReset(PSLinkCursor *cursorP);
  UInt16 PSLinkCursorNearest(const PSLinkSpan *spansP, UInt16 count, UInt16 position);
  Boolean PSLinkCursorActivate(PSLinkCursor *cursorP, const PSLinkSpan *spansP,
      UInt16 count, UInt16 position);
  Boolean PSLinkCursorStep(PSLinkCursor *cursorP, Int16 delta);
  ```
  `PSLinkCursorNearest` selects the containing span; position before first selects 0; between spans selects the next span; at/after last end selects `count - 1`; count 0 returns 0. `PSLinkCursorActivate` resets and returns false when count is 0, otherwise sets active/count/index from nearest and returns true. `PSLinkCursorStep` moves by `delta`, leaves index unchanged and returns false when inactive, delta 0, or result outside `0..count-1` (non-wrapping).

- [ ] **Step 1: Write failing host test `tests/host/test_linkcursor.c`**

Assertions:
```c
PSLinkSpan spans[3] = {{4, 13}, {18, 25}, {30, 37}};
PSLinkCursor cursor;

PSLinkCursorReset(&cursor);
assert(!cursor.active && cursor.count == 0 && cursor.index == 0);

assert(PSLinkCursorNearest(spans, 3, 0) == 0);
assert(PSLinkCursorNearest(spans, 3, 4) == 0);
assert(PSLinkCursorNearest(spans, 3, 12) == 0);
assert(PSLinkCursorNearest(spans, 3, 13) == 1);
assert(PSLinkCursorNearest(spans, 3, 15) == 1);
assert(PSLinkCursorNearest(spans, 3, 20) == 1);
assert(PSLinkCursorNearest(spans, 3, 25) == 2);
assert(PSLinkCursorNearest(spans, 3, 999) == 2);
assert(PSLinkCursorNearest(spans, 0, 0) == 0);

assert(PSLinkCursorActivate(&cursor, spans, 3, 20));
assert(cursor.active && cursor.count == 3 && cursor.index == 1);
assert(!PSLinkCursorStep(&cursor, 0) && cursor.index == 1);
assert(PSLinkCursorStep(&cursor, 1) && cursor.index == 2);
assert(!PSLinkCursorStep(&cursor, 1) && cursor.index == 2); /* non-wrapping right */
assert(PSLinkCursorStep(&cursor, -1) && cursor.index == 1);
assert(PSLinkCursorStep(&cursor, -1) && cursor.index == 0);
assert(!PSLinkCursorStep(&cursor, -1) && cursor.index == 0); /* non-wrapping left */
assert(!PSLinkCursorActivate(&cursor, spans, 0, 0));
assert(!cursor.active);
```
Print `link cursor tests passed`.

- [ ] **Step 2: Add Makefile target and run to verify it fails**

In `Makefile`:
- Add `src/linkcursor.c` to `SOURCES` and `src/linkcursor.h` to `HEADERS`.
- Add `$(BUILD_DIR)/test_linkcursor` to `test:` prerequisites and run `./$(BUILD_DIR)/test_linkcursor` in `test:`.
- Add rule:
  ```make
  $(BUILD_DIR)/test_linkcursor: tests/host/test_linkcursor.c src/linkcursor.c src/linkcursor.h src/engine.h src/app.h src/ps_types.h | $(BUILD_DIR)
  	$(HOST_CC) -std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc $< src/linkcursor.c -o $@
  ```
  Keep the recipe one line or include `-Wno-multichar` on every `$(HOST_CC)` line (`tools/test_makefile.py` checks this).

Run: `make out/test_linkcursor`
Expected: fail because `src/linkcursor.h`/`src/linkcursor.c` are missing.

- [ ] **Step 3: Implement `src/linkcursor.h` and `src/linkcursor.c`**

Implement the four functions exactly per Interfaces in C89 (`linkcursor.c` includes `app.h`, `engine.h`, `linkcursor.h`). No Palm OS calls or string functions.

- [ ] **Step 4: Run test to verify it passes**

Run: `make out/test_linkcursor && ./out/test_linkcursor`
Expected: PASS (prints `link cursor tests passed`).

- [ ] **Step 5: Commit**

```bash
git add src/linkcursor.h src/linkcursor.c tests/host/test_linkcursor.c Makefile
git commit -m "feat(nav): add host-tested link cursor state module"
```

---

### Task 4: Rocker fallback constants and MainForm 5-way handling

**Files:**
- Create: `src/navkeys.h`
- Modify: `src/mainform.c`
- Test: `tools/test_rocker_contract.py`

**Interfaces:**
- Consumes: `MainForm` object IDs from `nav_ids.h`, `gMainHasSelection`, `gMainSelectedIndex`, `PSSelectMainRow`, `PSSelectMainCategory`, `PSNewNote`.
- Produces: `src/navkeys.h` with `#ifndef vchrRockerUp`...`#endif` definitions for `0x0132..0x0136`; MainForm static state `sObjectFocus`/`sFocusedObject` updated on `frmObjectFocusTakeEvent`/`frmObjectFocusLostEvent`; static helpers `PSActivateMainControl(UInt16 controlID)` (synthesizes `ctlSelectEvent` and calls `PSMainFormHandleEvent`) and `PSActivateMainListRow(Int16 selection)` (synthesizes `lstSelectEvent` and calls `PSMainFormHandleEvent`).

- [ ] **Step 1: Create `tools/test_rocker_contract.py` with failing assertions**

Tests:
- Parse `src/navkeys.h`: each of `vchrRockerUp`, `vchrRockerDown`, `vchrRockerLeft`, `vchrRockerRight`, `vchrRockerCenter` is defined under a preceding `#ifndef` with exact hex values `0x0132`..`0x0136`.
- Scan all `src/*.[ch]`: no token `vchrHard1`, `vchrHard2`, `vchrHard3`, or `vchrHard4`.
- Scan all `src/*.[ch]`: no `HsNav`, `FrmNav`, or `SysTrapTable` usage (fnav-only fallback; no hand-rolled syscalls).
- `src/mainform.c` includes `navkeys.h`; `PSMainFormHandleEvent` contains `frmObjectFocusTakeEvent`, `frmObjectFocusLostEvent`, checks `vchrRockerCenter` only when `sObjectFocus` is true, handles `vchrRockerUp`/`vchrRockerDown` when `sFocusedObject == MainNoteList`, and `PSActivateMainListRow` references `lstSelectEvent`.
- `tools/test_rocker_contract.py` also later extended by Tasks 5/6; start with these MainForm assertions.

Run: `python3 -m unittest tools.test_rocker_contract -v`
Expected: FAIL (missing `src/navkeys.h` / handler cases).

- [ ] **Step 2: Create `src/navkeys.h` and include it in `src/mainform.c`**

Add the five guarded fallback definitions exactly. Include it after `<PalmOS.h>` in `src/mainform.c`.

- [ ] **Step 3: Implement MainForm object-focus and rocker handling**

In `src/mainform.c` add file-static `Boolean sObjectFocus;` and `UInt16 sFocusedObject;` reset to false/0 in `frmOpenEvent`. Add helper `PSMoveMainSelection(formP, listP, barP, upward)` for object-focus list stepping: if `gListCount == 0` return; if `!gMainHasSelection` choose row `0` for Down or `gListCount - 1` for Up; otherwise find current row with `PSFindMainRow` and pass `row + (upward ? -1 : 1)` to `PSSelectMainRow`. Keep existing application-focus `vchrPageUp`/`vchrPageDown`/`chrUpArrow`/`chrDownArrow` behavior (selection moves one if selected, otherwise page scrolls).

Add cases:
- `frmObjectFocusTakeEvent`: if `eventP->data.frmObjectFocusTake.formID == MainForm`, set `sObjectFocus = true`, `sFocusedObject = eventP->data.frmObjectFocusTake.objectID`; if object is `MainNoteList` and `gListCount > 0 && !gMainHasSelection`, call `PSSelectMainRow(..., 0)`. Return `false` (observe only, allow OS ring handling).
- `frmObjectFocusLostEvent`: if form matches `MainForm`, set `sObjectFocus = false`, `sFocusedObject = 0`; return `false`.
- `keyDownEvent` before the existing switch:
  - If `sObjectFocus && chr == vchrRockerCenter`: return `PSActivateMainFocused()`; that helper handles `MainNoteList` (if selection row valid, `PSActivateMainListRow(row)`), `MainNewButton` (`PSActivateMainControl(MainNewButton)`), `MainCategoryTrigger` (`PSActivateMainControl(MainCategoryTrigger)`), else returns `false`.
  - If `sObjectFocus && sFocusedObject == MainNoteList && (chr == vchrRockerUp || chr == vchrRockerDown)`: call `PSMoveMainSelection(..., chr == vchrRockerUp)` and return `true`.
  - Do not consume `vchrRockerLeft`/`vchrRockerRight` or Up/Down on other objects: return `false` to let OS follow `fnav`.
  - In application focus mode (`!sObjectFocus`) do not consume `vchrRockerCenter`: return `false` so OS enters object focus once using `fnav` `INITIALSTATE`/`INITIALOBJECTID`.

`PSActivateMainControl`/`PSActivateMainListRow` zero an `EventType` with `MemSet`, set `eType` and `data.ctlSelect.controlID` / `data.lstSelect.selection`, and call `PSMainFormHandleEvent(&event)`.

- [ ] **Step 4: Build and run tests**

Run: `make check`
Expected: PASS, including `tools.test_rocker_contract`.

- [ ] **Step 5: Commit**

```bash
git add src/navkeys.h src/mainform.c tools/test_rocker_contract.py
git commit -m "feat(nav): add MainForm 5-way object focus and rocker handling"
```

---

### Task 5: NoteForm object focus and body link-cursor mode

**Files:**
- Modify: `src/noteform.c`
- Modify: `src/noteform.h`
- Extend: `tools/test_rocker_contract.py`

**Interfaces:**
- Consumes: `navkeys.h`, `PSLinkSpan`/`PSEngCollectLinkSpans` (Task 2), `PSLinkCursor`/`PSLinkCursorReset`/`PSLinkCursorActivate`/`PSLinkCursorStep` (Task 3), `PSFollowLink`, `PSHandleLinkButton`, `PSSelectNoteCategory`, `PSGoBack`, `PSSaveCurrent`, `PSScrollBodyByLines`, `PSUpdateBodyScrollBar`, `FldSetSelection`, `FldDrawField`, `InsPtEnable`.
- Produces: static state `sLinkCursor`, `sLinkSpans[PS_MAX_LINK_SPANS]`, `sLinkSpanCount`, `sObjectFocus`, `sFocusedObject`; static helpers `PSDrawLinkHighlight(FormType *formP, FieldType *bodyP)`, `PSDeactivateLinkCursor(FormType *formP, Boolean redraw)`, `PSActivateLinkCursor(FormType *formP, FieldType *bodyP)` (returns true if link-cursor mode entered; false after entering plain text edit when no links), `PSScrollToLinkCursor(FormType *formP, FieldType *bodyP, ScrollBarPtr barP)`, `PSFollowLinkCursor(FormType *formP, FieldType *bodyP)`, `PSEnterFieldEdit(FormType *formP, UInt16 fieldID)`, `PSActivateNoteFocused(FormType *formP)`; exported `void PSNoteResetLinkCursor(void)` in `src/noteform.h`.

**Highlight technique decision:** use the OS field selection as the link highlight (`FldSetSelection(bodyP, span.start, span.end)` then `FldDrawField(bodyP)`), after `FrmSetFocus` on `NoteBodyField` + `FldGrabFocus(bodyP)` + `InsPtEnable(false)`. This is OS 3.5-safe, covers the exact `[[link]]` span including wrapping, and moves/erases correctly with `FldDrawField`/scrolling.

- [ ] **Step 1: Extend `tools/test_rocker_contract.py` with failing NoteForm assertions**

Add tests asserting `src/noteform.c` includes `navkeys.h`, `PSNoteFormHandleEvent` has `frmObjectFocusTakeEvent`/`frmObjectFocusLostEvent`; `keyDownEvent` handles `vchrRockerCenter` under `sObjectFocus`, `vchrRockerLeft`/`vchrRockerRight` via `PSLinkCursorStep`, and `vchrRockerUp`/`vchrRockerDown` via `PSScrollBodyByLines` when `sLinkCursor.active`; `PSActivateLinkCursor` calls `PSEngCollectLinkSpans`, calls `InsPtEnable(true)` on no-links edit path, and calls `FldSetSelection`/`FldDrawField`; `PSFollowLinkCursor` calls `PSEngLinkAtPosition` and `PSFollowLink`; `noteform.h` declares `PSNoteResetLinkCursor`.

Run: `python3 -m unittest tools.test_rocker_contract -v`
Expected: FAIL (new symbols/cases missing).

- [ ] **Step 2: Implement link-cursor state helpers in `src/noteform.c`**

Add file-static state and include `navkeys.h`, `linkcursor.h`, `engine.h`. Implement:
- `PSDrawLinkHighlight`: if active and `index < sLinkSpanCount`, set selection to `sLinkSpans[index].start`/`.end`; else set selection to `0,0`; call `FldDrawField(bodyP)`.
- `PSDeactivateLinkCursor`: return if not active; `PSLinkCursorReset(&sLinkCursor); sLinkSpanCount = 0;`; if form/body: `FldSetSelection(bodyP, 0, 0); InsPtEnable(true);` and `FldDrawField(bodyP)` when `redraw`.
- `PSActivateLinkCursor`: `PSReadField(bodyP, gNewBody, sizeof(gNewBody))`; `sLinkSpanCount = PSEngCollectLinkSpans(gNewBody, sLinkSpans, PS_MAX_LINK_SPANS)`; if 0: reset cursor, call `PSEnterFieldEdit(formP, NoteBodyField)`, return false. Else `PSLinkCursorActivate(&sLinkCursor, sLinkSpans, sLinkSpanCount, FldGetInsPtPosition(bodyP))`; `FrmSetFocus(formP, FrmGetObjectIndex(formP, NoteBodyField)); FldGrabFocus(bodyP); InsPtEnable(false); PSDrawLinkHighlight(formP, bodyP);` return true.
- `PSScrollToLinkCursor`: `FldSetScrollPosition(bodyP, span.start); PSUpdateBodyScrollBar(bodyP, barP); SclDrawScrollBar(barP); PSDrawLinkHighlight(formP, bodyP);`.
- `PSFollowLinkCursor`: `PSReadField(bodyP, gNewBody, sizeof(gNewBody))`; get active span; `PSEngLinkAtPosition(gNewBody, (UInt16)(span.start + 2), target, sizeof(target))`; clear cursor (`PSLinkCursorReset`, `sLinkSpanCount = 0`, `FldSetSelection(bodyP, 0, 0)`, `InsPtEnable(true)`) then if `errNone` call `PSFollowLink(target)`.
- `PSEnterFieldEdit`: if link cursor active `PSDeactivateLinkCursor(formP, false)`; `FrmSetFocus(formP, FrmGetObjectIndex(formP, fieldID)); FldGrabFocus(fieldP); InsPtEnable(true); FldDrawField(fieldP);`; return true.

- [ ] **Step 3: Implement NoteForm object-focus key routing**

Reset `sObjectFocus=false; sFocusedObject=0; PSNoteResetLinkCursor();` at start of `frmOpenEvent` and `frmGotoEvent`. Add `frmObjectFocusTakeEvent`/`frmObjectFocusLostEvent` cases: take sets active/focused object and, if object != `NoteBodyField` and link cursor active, calls `PSDeactivateLinkCursor(formP, true)`; lost clears active/focused and deactivates link cursor. Both return `false`.

Add `PSActivateNoteFocused(formP)` switch on `sFocusedObject`:
- `NoteBodyField`: if `sLinkCursor.active` -> `PSFollowLinkCursor(formP, bodyP)`; else `PSActivateLinkCursor(formP, bodyP)` (which enters plain edit if no links); return true.
- `NoteTitleField`: `PSEnterFieldEdit(formP, NoteTitleField)`; return true.
- `NoteDoneCommand`, `NoteCategoryTrigger`, `NoteLinkButton`, `NoteBackButton`: synthesize `ctlSelectEvent` (`MemSet`, `eType`, `data.ctlSelect.controlID`) and call `PSNoteFormHandleEvent(&event)`; return true.
- default return false.

In `keyDownEvent`:
- If `sObjectFocus && chr == vchrRockerCenter`: return `PSActivateNoteFocused(formP)`.
- If `sLinkCursor.active && (chr == vchrRockerLeft || chr == vchrRockerRight)`: call `PSLinkCursorStep(&sLinkCursor, chr == vchrRockerLeft ? -1 : 1)`; if it moved, call `PSScrollToLinkCursor(formP, bodyP, barP)`; return true even at boundaries (non-wrapping, consumed).
- If `sLinkCursor.active && (chr == vchrRockerUp || chr == vchrRockerDown)`: `PSScrollBodyByLines(bodyP, barP, chr == vchrRockerUp ? -pageLines : pageLines)`; `PSDrawLinkHighlight(formP, bodyP)`; return true.
- Keep existing `chrUpArrow`/`chrDownArrow`/`vchrPageUp`/`vchrPageDown` paging; after each scroll, if `sLinkCursor.active` call `PSDrawLinkHighlight(formP, bodyP)` before returning true.
- Do not consume `vchrRockerLeft`/`vchrRockerRight`/`vchrRockerUp`/`vchrRockerDown` when link cursor is inactive; return `false` so OS `fnav` moves focus. In application focus mode do not consume `vchrRockerCenter`.

- [ ] **Step 4: Add `frmUpdateEvent` highlight redraw`

In `frmUpdateEvent` after `FrmDrawForm` and separator line, if `sLinkCursor.active`, get body field and call `PSDrawLinkHighlight(formP, bodyP)` plus `PSUpdateBodyScrollBar`/`SclDrawScrollBar` so the highlight is redrawn without stale pixels.

- [ ] **Step 5: Build and run tests**

Run: `make check`
Expected: PASS, including updated `tools.test_rocker_contract`.

- [ ] **Step 6: Commit**

```bash
git add src/noteform.c src/noteform.h tools/test_rocker_contract.py
git commit -m "feat(nav): add NoteForm object focus and link-cursor mode"
```

---

### Task 6: Link-cursor lifecycle resets and dialog list confirmation

**Files:**
- Modify: `src/noteform.c`
- Modify: `src/notesession.c`
- Create: `tools/test_link_lifecycle_contract.py`

**Interfaces:**
- Consumes: `PSDeactivateLinkCursor`, `PSNoteResetLinkCursor` from Task 5; `PSHandleLinkButton`/`PSInsertLinkMenu` in `src/noteform.c`; `PSPopulateNoteForm` in `src/notesession.c`.
- Produces: `PSNoteResetLinkCursor` clears cursor state/spans and body selection and, when `sObjectFocus` is true, sets `sFocusedObject = NoteBodyField` (because populating a note form focuses the body field). Dialog acceptance accepts `LinkList` alongside `LinkOpenButton` and `InsertLinkList` alongside `InsertLinkSelectButton`.

- [ ] **Step 1: Write `tools/test_link_lifecycle_contract.py` with failing assertions**

Use the existing function-body helper style from `tools/test_navigation_contract.py`. Assert:
- `PSPopulateNoteForm` calls `PSNoteResetLinkCursor()`.
- `PSNoteFormHandleEvent` contains `case penDownEvent:` which calls `PSDeactivateLinkCursor` when `sLinkCursor.active` and returns `false` (so the field receives the tap/insertion point).
- `fldChangedEvent` for `NoteBodyField` calls `PSDeactivateLinkCursor` when `sLinkCursor.active` (edited body cannot leave stale offsets).
- `PSApplyEditCommand`, `PSInsertLinkPlaceholder`, `PSInsertLinkMenu`, and `PSHandleLinkButton` clear/deactivate link-cursor mode before editing/following/dialog work.
- `NoteDoneCommand`, `NoteBackButton`, `PSDeleteCurrent` reset link cursor state before leaving/deleting.
- `PSHandleLinkButton` accepts `button == LinkList` in addition to `LinkOpenButton`; `PSInsertLinkMenu` accepts `button == InsertLinkList` in addition to `InsertLinkSelectButton`.
- `PSFollowLinkCursor` clears link cursor state even if the follow is cancelled.

Run: `python3 -m unittest tools.test_link_lifecycle_contract -v`
Expected: FAIL.

- [ ] **Step 2: Implement lifecycle resets in `src/noteform.c` and `src/notesession.c`**

- Add exported `PSNoteResetLinkCursor` in `noteform.c` and declaration in `noteform.h`; reset `sLinkCursor`, `sLinkSpanCount`; if `FrmGetFormPtr(NoteForm)` exists clear body selection; if `sObjectFocus` set `sFocusedObject = NoteBodyField`. Call it from `PSPopulateNoteForm` in `notesession.c` (include `noteform.h`) before/around populating fields.
- In `PSNoteFormHandleEvent` add `penDownEvent`: if `sLinkCursor.active`, `PSDeactivateLinkCursor(FrmGetActiveForm(), true)` and return `false`; otherwise break/return false. (Tap inside or outside body exits mode and then the normal tap path gives the insertion point/control action.)
- In `fldChangedEvent` `NoteBodyField`: if active call `PSDeactivateLinkCursor(formP, true)` before updating the scrollbar.
- In `PSApplyEditCommand`, `PSInsertLinkPlaceholder`, `PSInsertLinkMenu`: if active call `PSDeactivateLinkCursor(FrmGetFormPtr(NoteForm), true)` before acting.
- In `NoteDoneCommand`, `NoteBackButton`, `PSDeleteCurrent`: reset link cursor (`PSLinkCursorReset(&sLinkCursor); sLinkSpanCount = 0;`) and clear `sObjectFocus`/`sFocusedObject` before saving/going back/deleting; `PSHandleLinkButton` also deactivates active link cursor before reading/following/opening `LinkForm`.
- Update `PSHandleLinkButton` confirmation condition to `(button == LinkOpenButton || button == LinkList) && selection >= 0 ...`; update `PSInsertLinkMenu` to allow `button == InsertLinkSelectButton || button == InsertLinkList` then perform existing selection/length/insert logic. Keep existing behavior if Center does not dismiss on list row.

- [ ] **Step 3: Verify tests pass**

Run: `make check`
Expected: PASS, including `tools.test_link_lifecycle_contract`.

- [ ] **Step 4: Final verification and commit**

Run: `make check && git status --short`
Expected: all device/host/sync/tool tests pass; only intended files changed.

```bash
git add src/noteform.c src/noteform.h src/notesession.c tools/test_link_lifecycle_contract.py
git commit -m "feat(nav): harden link cursor lifecycle and dialog confirmation"
```

---

## Post-implementation checks (manual, from spec Verification)

- POSE64 smoke test with a Tungsten E / 5-way ROM: focus rings on all forms, Center enters object focus, body link cursor steps/follows/pages, LinkForm/InsertLinkForm show focus on list and buttons.
- POSE64 runtime smoke test on a Palm OS 3.5 ROM: no regressions, no missing-syscall errors, existing Up/Down paging and stylus flows still work.
- On Tungsten E hardware: confirm ring appearance, link highlight drawing/redraw on scroll/update, and Center behavior (including held Center if applicable).
