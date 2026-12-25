# App State Persistence Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Persist and restore PalmSid app state across app switches: flush the active note edit, persist an unsaved draft title while keeping the record valid, restore the last form/note/category/list state, and handle `sysAppLaunchCmdSaveData`.

**Architecture:** Add `src/appstate.c` for the preference block (creator `PS_DB_CREATOR`, ID `0x5053`, version 1). The flush path saves a valid, unique draft title with the body through the existing validated save/rename path (updating the record index after any rename), and uses a raw `PSDBSaveBody` path that writes body text while keeping the stored title when the draft title is invalid or duplicate; track fresh-session notes in `uistate`; flush active edits through `notesession`; wire startup, stop, and SaveData launch handling in `lifecycle.c`.

**Tech Stack:** C89 (68k Palm OS 3.5-compatible, SDK 5r3 headers), PilRC 3.2, GNU make, host C tests, Python `unittest` contract tests, POSE64 emulator.

**Spec:** `docs/superpowers/specs/2026-12-25-v0.6-release-design.md` and the audit-branch findings sketch `docs/plans/2026-12-25-app-state-persistence.md` (available on `master` after Session 0 integrates the audit branch).

## Global Constraints

- Palm OS 3.5 remains the minimum runtime; keep the 68k SDK 3.5-compatible build working. PilRC warnings are fatal.
- No database schema, PDB, or sync-tool changes. No `PSShowError`/`FrmAlert`/`FrmCustomAlert` calls on the app-stop or `sysAppLaunchCmdSaveData` flush path.
- Preference block uses `PS_DB_CREATOR`, preference ID `< 0x8000`, version 1, `saved = true`, and exact struct-size checks on read. Missing/invalid prefs fall back to defaults (`MainForm`, `dmAllCategories`, no selection, top 0, no draft title).
- A fresh-session note is identified by `gNoteFresh` (set by `PSNewNote`, cleared by loading/saving/deleting). It is deleted on stop only when its body is empty and its title field is empty or equal to the stored generated title; whitespace in the body counts as content; category-only changes do not keep an empty note.
- On stop and `sysAppLaunchCmdSaveData`, the flush keeps the database record valid without blocking or alerting: the body is saved; if the draft title is valid and unique (non-empty, within `PS_TITLE_MAX`, and not a canonical duplicate of another note), the draft title is saved with the body to the record. If the draft title is empty, over-length, or a duplicate, the record keeps its last valid stored title and the draft title lives in preferences until restored; Done validates and saves the title as today.
- Check title validity and uniqueness non-destructively before renaming. `PSDBRenameWithBody` deletes and recreates the record, so after any rename update `gCurrentIndex`/`gMainSelectedIndex` and the `lastNoteID` saved in preferences from the returned index.
- Existing in-app navigation (Link, Back, Find/GoTo) keeps the validating commit path (`PSCommitCurrentNote`/`PSSaveCurrent`); the non-validating flush applies only to app-stop and `sysAppLaunchCmdSaveData`.
- Host test recipes use `$(HOST_CC)` with `-std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc`. Python tests stay standard-library `unittest`.
- Do not commit untracked machine-local files (`handoff.md`, `docs/reference/`, local review/backup files).

## Review Focus

- App switch while editing a new note with an untouched generated title and empty body: record is deleted, main form is restored, and no `Untitled` leftover appears.
- Valid unique title edit while editing a note then switching apps: the new title and body are saved in the record (visible to sync/global Find before Done), NoteForm is restored with the new title, and `lastNoteID` points to the recreated record.
- Clearing a note's title (or typing a duplicate title) then switching apps: the returned form shows the draft title exactly as left, while the database record remains valid under its previous title until Done.
- Whitespace-only body is preserved (kept), while a category-only change on an empty note still deletes it.
- Missing/corrupt/wrong-size/old-version preferences, invalid category, missing record ID: defaults are used without crash or data loss.
- Global Find while editing: `sysAppLaunchCmdSaveData` flushes body text (and a valid unique title) to the record so Find sees just-typed text and raises no alerts; Find/GoTo launches override restored startup state.

---

### Task 1: Raw body-save DB helper

**Requirement:** Spec Goals / A7 behavior details — flush the body without validation alerts while keeping the record's last valid stored title when the draft title cannot be committed.

**Files:**
- Modify: `src/db.h`
- Modify: `src/db.c`
- Test: `tests/host/test_db.c`

**Interfaces:**
- Produces: `Err PSDBSaveBody(UInt16 index, const Char *body);` — rewrites only the body of an existing record, keeping its stored title, without validating or sorting; rejects missing DB, NULL body, body longer than `PS_BODY_MAX`, or out-of-range index.

#### RED

- [ ] **Step 1: Add failing host test**

Add to `tests/host/test_db.c`:

```c
static void test_save_body_keeps_title_and_allows_unvalidated_content(void)
{
    UInt16 index;
    Char title[PS_TITLE_MAX + 2];
    Char body[PS_BODY_MAX + 1];
    Char longBody[PS_BODY_MAX + 2];

    open_database();
    assert(PSDBCreateNote("Keep title", "old", &index) == errNone);
    assert(PSDBSaveBody(index, "new body") == errNone);
    assert(PSDBLoadNote(index, title, sizeof(title), body, sizeof(body)) == errNone);
    assert(strcmp(title, "Keep title") == 0);
    assert(strcmp(body, "new body") == 0);

    assert(PSDBSaveBody(index, "") == errNone);
    assert(PSDBLoadNote(index, title, sizeof(title), body, sizeof(body)) == errNone);
    assert(strcmp(title, "Keep title") == 0);
    assert(body[0] == '\0');

    memset(longBody, 'x', PS_BODY_MAX + 1);
    longBody[PS_BODY_MAX + 1] = '\0';
    assert(PSDBSaveBody(index, longBody) == PS_ERR_BODY_TOO_LONG);
    assert(PSDBSaveBody(index, NULL) == PS_ERR_BAD_TITLE);
    assert(PSDBSaveBody(99, "body") == PS_ERR_NOT_FOUND);
    PSDBClose();
    assert(PSDBSaveBody(0, "body") == PS_ERR_DATABASE);
}
```

Call `test_save_body_keeps_title_and_allows_unvalidated_content();` from `main()`.

- [ ] **Step 2: Run the test and verify it fails**

Run: `make out/test_db && ./out/test_db`
Expected: compile/link failure because `PSDBSaveBody` is not declared/defined.
If it passes unexpectedly: the helper already exists or the test is not exercising it — stop and investigate before writing code.

#### GREEN

- [ ] **Step 3: Implement `PSDBSaveBody`**

Declare it in `src/db.h` beside `PSDBSaveNote`. Implement in `src/db.c` using `PSDBGetTitle`, `DmGetRecord`, `DmResizeRecord`, `PSDBWriteRecord`, and `DmReleaseRecord`; use `PSDBRecordSize(title, body)`; do not call `PSDBValidateNote`, `PSDBCheckDuplicate`, `PSDBSort`, alerts, or `PSShowError`. Return `PS_ERR_BAD_TITLE` for NULL body, `PS_ERR_BODY_TOO_LONG` when `StrLen(body) > PS_BODY_MAX`, `PS_ERR_NOT_FOUND` for out-of-range index, and `PS_ERR_DATABASE` when the DB is closed.

- [ ] **Step 4: Run the test and verify it passes**

Run: `make out/test_db && ./out/test_db`
Expected: `database tests passed`.

#### REFACTOR

- [ ] **Step 5: Look for cleanup opportunities**

Look for: duplicated lock/resize/release structure with `PSDBSaveNote`; shared record-size calculation; consistent error returns (no alert/error helpers). Keep the helper minimal; do not add anticipatory abstractions.
Run: `make out/test_db && ./out/test_db`
Expected: `database tests passed`.

- [ ] **Step 6: Commit**

```bash
git add src/db.h src/db.c tests/host/test_db.c
git commit -m "feat(state): add raw body save helper"
```

### Task 2: App-state preference module

**Requirement:** Spec Goals / A7 behavior details — persist and restore startup/stop state in one versioned preference block with strict validation and safe defaults.

**Files:**
- Create: `src/appstate.h`
- Create: `src/appstate.c`
- Create: `tests/host/test_appstate.c`
- Modify: `tests/host/PalmOS.h`
- Modify: `Makefile`

**Interfaces:**
- Produces in `src/appstate.h`:
  - `#define PS_PERSIST_PREF_ID 0x5053`
  - `#define PS_PERSIST_VERSION 1`
  - `#define PS_PERSIST_NO_SELECTION 0xFFFF`
  - `typedef struct PSPersistStateTag { UInt32 lastNoteID; UInt16 version; UInt16 lastFormID; UInt16 category; UInt16 selectedIndex; UInt16 topItem; UInt16 hasDraftTitle; UInt16 draftTitleLen; Char draftTitle[PS_TITLE_MAX + 1]; } PSPersistState;`
  - `void PSAppStateDefaults(PSPersistState *stateP);`
  - `Boolean PSAppStateValid(const PSPersistState *stateP);`
  - `Boolean PSAppStateLoad(PSPersistState *stateP);`
  - `void PSAppStateSave(const PSPersistState *stateP);`

#### RED

- [ ] **Step 1: Add failing host tests and test target**

Add `PrefGetAppPreferences` / `PrefSetAppPreferences` declarations to `tests/host/PalmOS.h`:

```c
extern Int16 PrefGetAppPreferences(UInt32 creator, UInt16 id, void *prefs,
    UInt16 *prefsSize, Boolean saved);
extern Err PrefSetAppPreferences(UInt32 creator, UInt16 id, Int16 version,
    const void *prefs, UInt16 prefsSize, Boolean saved);
```

Create `tests/host/test_appstate.c` with static fake preference storage and the real Palm OS signatures. Stub `MemSet` (or fill struct bytes) and test:

- `PSAppStateDefaults` yields `version == PS_PERSIST_VERSION`, `lastFormID == MainForm`, `lastNoteID == 0`, `category == dmAllCategories`, `selectedIndex == PS_PERSIST_NO_SELECTION`, `topItem == 0`, `hasDraftTitle == 0`, `draftTitleLen == 0`, empty draft title.
- `PSAppStateSave` then `PSAppStateLoad` round-trips a state with a non-zero `lastNoteID`, `NoteForm`, a valid category, selection/top, and a non-empty draft title; assert creator `PS_DB_CREATOR`, ID `0x5053`, saved `true`, and stored version.
- Round-trip an empty draft title with `hasDraftTitle == 1` and `draftTitleLen == 0`.
- Load with no preference returns defaults and `false`.
- Load rejects (returns defaults/false): wrong stored version, `prefsSize` mismatch, invalid `lastFormID`, invalid category (`>= dmRecNumCategories` and not `dmAllCategories`), `hasDraftTitle > 1`, `draftTitleLen > PS_TITLE_MAX`, non-terminated draft title.
- `PSAppStateSave` with an invalid state does not call `PrefSetAppPreferences`.

Wire `src/appstate.c` into `SOURCES`, `src/appstate.h` into `HEADERS`, and add a `$(BUILD_DIR)/test_appstate` host target (compile `tests/host/test_appstate.c src/appstate.c`) to `test` prerequisites and commands.

Run: `make out/test_appstate`
Expected: compile/link failure because `src/appstate.c` / functions do not exist.
If it passes unexpectedly: the module or a stale object already exists — stop and investigate.

#### GREEN

- [ ] **Step 2: Implement `src/appstate.c`**

- `PSAppStateDefaults`: zero the struct, set version, `MainForm`, `dmAllCategories`, `PS_PERSIST_NO_SELECTION`, empty values.
- `PSAppStateValid`: non-NULL; version exact; `lastFormID` is `MainForm` or `NoteForm`; category is `dmAllCategories` or `< dmRecNumCategories`; `topItem <= 0x7FFF`; `hasDraftTitle` is 0/1; `draftTitleLen <= PS_TITLE_MAX`; `draftTitle[draftTitleLen] == '\0'`; if `hasDraftTitle == 0`, `draftTitleLen == 0`.
- `PSAppStateLoad`: initialize defaults, set `size = sizeof(*stateP)`, call `PrefGetAppPreferences(PS_DB_CREATOR, PS_PERSIST_PREF_ID, stateP, &size, true)`; require returned version `== PS_PERSIST_VERSION`, `size == sizeof(*stateP)`, and `PSAppStateValid(stateP)`; otherwise reset defaults and return `false`.
- `PSAppStateSave`: return without calling Palm OS if `!PSAppStateValid(stateP)`; otherwise call `PrefSetAppPreferences(PS_DB_CREATOR, PS_PERSIST_PREF_ID, PS_PERSIST_VERSION, stateP, sizeof(*stateP), true)`.

- [ ] **Step 3: Run the test and verify it passes**

Run: `make out/test_appstate && ./out/test_appstate`
Expected: `app state tests passed`.

#### REFACTOR

- [ ] **Step 4: Look for cleanup opportunities**

Look for: duplicated defaults/reset logic between `PSAppStateDefaults` and the load-failure path (extract a small static reset helper if needed); repeated constants; const-correct save signature; no magic numbers outside the header.
Run: `make out/test_appstate && ./out/test_appstate`
Expected: `app state tests passed`.

- [ ] **Step 5: Commit**

```bash
git add src/appstate.h src/appstate.c tests/host/test_appstate.c tests/host/PalmOS.h Makefile
git commit -m "feat(state): add app preference codec"
```

### Task 3: Fresh-note tracking and active-note flush

**Requirement:** Spec Goals / A7 behavior details — flush the active edit without validation alerts, save a valid unique draft title with the body (updating the record index after rename), keep an invalid draft title only in preferences, delete an untouched fresh note, and track fresh notes per session.

**Files:**
- Modify: `src/uistate.h`
- Modify: `src/uistate.c`
- Modify: `src/notesession.h`
- Modify: `src/notesession.c`
- Modify: `src/noteform.c`
- Create: `tools/test_state_contract.py`

**Interfaces:**
- Produces: `extern Boolean gNoteFresh;`
- Produces in `src/notesession.h`:
  - `typedef enum PSFlushResultTag { PS_FLUSH_NONE = 0, PS_FLUSH_SAVED = 1, PS_FLUSH_DRAFT = 2, PS_FLUSH_DELETED = 3 } PSFlushResult;`
  - `PSFlushResult PSFlushActiveNote(Boolean allowDelete, Char *titleBuf, UInt16 titleCap);`
  - Return meanings: `PS_FLUSH_SAVED` = active note flushed with its title committed (valid unique title saved/renamed, or title unchanged); `PS_FLUSH_DRAFT` = body flushed but draft title could not be committed, so it must be persisted in preferences; `PS_FLUSH_DELETED` = fresh empty note deleted; `PS_FLUSH_NONE` = no active note or a write failed.

#### RED

- [ ] **Step 1: Add failing contract tests**

Create `tools/test_state_contract.py` with the same `strip_comments`/`function_body` helpers used in `tools/test_link_lifecycle_contract.py`. Add tests:

- `gNoteFresh` is declared in `src/uistate.h` and defined in `src/uistate.c`.
- `PSNewNote` sets `gNoteFresh = true` after opening the new note; `PSLoadNote`, successful `PSSaveCurrent`, and `PSDeleteCurrent` set `gNoteFresh = false`.
- `PSFlushActiveNote` exists with signature `PSFlushResult PSFlushActiveNote(Boolean allowDelete, Char *titleBuf, UInt16 titleCap)`, contains `PSReadField`, `gNoteFresh`, `PSDBGetTitle`, `PSDBDeleteNote`, `PSDBSaveBody`, `PSEngValidateTitle`, `PSDBFindByTitle`, `PSDBSaveNote`, and contains none of `PSShowError`, `FrmAlert`, `FrmCustomAlert`.
- The delete branch checks `allowDelete` plus `gNoteFresh` plus empty body plus title-empty-or-equal-stored-title before `PSDBDeleteNote` and clears current/main state on success, returning `PS_FLUSH_DELETED`.
- The valid-unique-title branch checks title validity/uniqueness non-destructively (`PSEngValidateTitle`, `PSDBFindByTitle`) before `PSDBSaveNote`, updates `gCurrentIndex`/`gMainSelectedIndex` from the returned index, updates `gTitle`/`gBody`, and returns `PS_FLUSH_SAVED`.
- The invalid/duplicate-title branch calls `PSDBSaveBody(gCurrentIndex, gNewBody)` and returns `PS_FLUSH_DRAFT`; it never calls `PSShowError` or alerts.

Run: `python3 tools/test_state_contract.py`
Expected: FAIL (missing symbol/function).

#### GREEN

- [ ] **Step 2: Implement fresh tracking and flush**

- Add `Boolean gNoteFresh = false;` in `uistate.c` and declaration in `uistate.h`.
- In `PSLoadNote` set `gNoteFresh = false;` before returning success.
- In `PSNewNote` (`src/noteform.c`) set `gNoteFresh = true;` after `PSOpenNote(newIndex);`.
- In `PSSaveCurrent` set `gNoteFresh = false;` on successful save.
- In `PSDeleteCurrent` set `gNoteFresh = false;`.
- Implement `PSFlushActiveNote` in `notesession.c`:
  - If `FrmGetActiveFormID() != NoteForm` or `!gCurrentValid`, write an empty string to `titleBuf` when provided and return `PS_FLUSH_NONE`.
  - Read title/body fields into `gNewTitle` / `gNewBody` with `PSReadField`; copy title to `titleBuf` (bounded, NUL-terminated).
  - Deletion rule: if `allowDelete && gNoteFresh && gNewBody[0] == '\0'`: read stored title with `PSDBGetTitle(gCurrentIndex, stored, sizeof(stored))`; if title is empty or `StrCompare(gNewTitle, stored) == 0`, call `PSDBDeleteNote(gCurrentIndex)`; on success clear `gCurrentValid`, `gTitle`, `gBody`, `gNoteFresh`, `gMainHasSelection = false`, `gMainSelectedIndex = 0`, and return `PS_FLUSH_DELETED`. (If the stored-title read or delete fails, do not call the body save path on a deleted/unknown record; return `PS_FLUSH_NONE`.)
  - Valid-title rule: determine `titleValid` with `PSEngValidateTitle(gNewTitle) == errNone`. If valid, check uniqueness non-destructively with `PSDBFindByTitle(gNewTitle, &existingIndex)`: unique when the lookup returns `PS_ERR_NOT_FOUND`, or returns `errNone` with `existingIndex == gCurrentIndex`; any other result is not safe to commit. If valid and unique, call `PSDBSaveNote(gCurrentIndex, gNewTitle, gNewBody, &newIndex)`; on success set `gCurrentIndex = newIndex`, `gMainHasSelection = true`, `gMainSelectedIndex = newIndex`, copy `gNewTitle` into `gTitle` and `gNewBody` into `gBody`, and return `PS_FLUSH_SAVED`. On failure return `PS_FLUSH_NONE` without alerts.
  - Invalid/duplicate draft rule: call `PSDBSaveBody(gCurrentIndex, gNewBody)`; on success copy `gNewBody` into `gBody` (leave `gTitle` as the stored title and leave `gNoteFresh` as-is) and return `PS_FLUSH_DRAFT`; on failure return `PS_FLUSH_NONE`. Never call alert/error helpers.

- [ ] **Step 3: Run the contract test**

Run: `python3 tools/test_state_contract.py`
Expected: PASS.

- [ ] **Step 4: Run the host suite**

Run: `make test`
Expected: all host and tool tests pass.

#### REFACTOR

- [ ] **Step 5: Look for cleanup opportunities**

Look for: duplicated bounded-copy logic for `titleBuf` and body/title state; a small static helper for title-can-be-committed (validity + uniqueness) if it reduces nesting; repeated alert/error patterns; consistent use of `PS_ERR_NOT_FOUND` handling.
Run: `python3 tools/test_state_contract.py && make test`
Expected: all pass.

- [ ] **Step 6: Commit**

```bash
git add src/uistate.h src/uistate.c src/notesession.h src/notesession.c src/noteform.c tools/test_state_contract.py
git commit -m "feat(state): track fresh notes and flush active edits"
```

### Task 4: Startup, stop, and SaveData lifecycle integration

**Requirement:** Spec Goals / A7 behavior details — restore the saved form/note/category/list/scroll state, save preferences on stop in the required order, update the saved note ID after rename, handle `sysAppLaunchCmdSaveData` without alerts, and keep Find/GoTo overrides authoritative.

**Files:**
- Modify: `src/lifecycle.c`
- Modify: `tools/test_state_contract.py`

**Interfaces:**
- Consumes: `PSAppStateDefaults/Load/Save`, `PSFlushActiveNote` (`PS_FLUSH_SAVED`/`PS_FLUSH_DRAFT`/`PS_FLUSH_DELETED`), `PSDBSaveBody`, `gNoteFresh`.
- Produces: static `UInt16 sStartupFormID` in `lifecycle.c`; `PilotMain` uses `FrmGotoForm(sStartupFormID)` for `sysAppLaunchCmdNormalLaunch`; `PilotMain` handles `sysAppLaunchCmdSaveData`.

#### RED

- [ ] **Step 1: Add failing lifecycle contract tests**

Append to `tools/test_state_contract.py`:

- `PSStopApplication` calls, in order: `PSFlushActiveNote(true`, `PSAppStateSave(&state)`, `FrmSaveAllForms()`, `FrmCloseAllForms()`, `PSFreeList()`, `PSDBClose()`. It contains `PSDBGetRecordInfo`, `PS_FLUSH_DRAFT`, `hasDraftTitle`, `draftTitle`, and none of `PSShowError`, `FrmAlert`, `FrmCustomAlert`. It sets `hasDraftTitle` only for `PS_FLUSH_DRAFT` and takes `lastNoteID` from `PSDBGetRecordInfo(gCurrentIndex, ...)` after the flush.
- `PSStartApplication` contains `PSAppStateLoad(&state)`, category validation using `dmAllCategories`/`PSDBCategoryIsValid`, `PSDBFindRecordByID`, `PSLoadNote(`, `hasDraftTitle`, `draftTitle`, `sStartupFormID = MainForm`, and `sStartupFormID = NoteForm`.
- `PilotMain` normal-launch branch uses `FrmGotoForm(sStartupFormID)` (not hardcoded `FrmGotoForm(MainForm)`), and has a `sysAppLaunchCmdSaveData` branch guarded by `FrmGetActiveFormID() == NoteForm` and `gCurrentValid` that calls `PSFlushActiveNote(false`.
- `PilotMain` leaves the `sysAppLaunchCmdFind` and `sysAppLaunchCmdGoTo` branches in place; `PSGoToRecord` still closes forms and queues NoteForm `frmLoadEvent`/`frmGotoEvent` so GoTo overrides restored startup state.

Run: `python3 tools/test_state_contract.py`
Expected: FAIL on the new lifecycle assertions.

#### GREEN

- [ ] **Step 2: Implement lifecycle wiring**

In `src/lifecycle.c` include `"appstate.h"`:
- Add `static UInt16 sStartupFormID = MainForm;`.
- `PSStartApplication`:
  - after opening DB, reset `gCurrentValid = false`, `gNoteFresh = false`, `gMainCategory = dmAllCategories`, `gNoteCategory = dmUnfiledCategory`, `PSResetMainState()`, `PSNavReset()`, `sStartupFormID = MainForm`.
  - declare `PSPersistState state;`; if `PSAppStateLoad(&state)`:
    - if `state.category == dmAllCategories || PSDBCategoryIsValid(state.category)` set `gMainCategory = state.category`.
    - if `state.lastFormID == NoteForm && state.lastNoteID != 0`: call `PSDBFindRecordByID(state.lastNoteID, &index)`; if found and `index < PSDBCount()` and `PSLoadNote(index, false)`: if `state.hasDraftTitle`, replace `gTitle` with `state.draftTitle`; set `sStartupFormID = NoteForm`.
    - if `sStartupFormID == MainForm`: if `state.selectedIndex != PS_PERSIST_NO_SELECTION` set `gMainHasSelection = true`, `gMainSelectedIndex = state.selectedIndex`; set `gMainTopItem = state.topItem <= 0x7FFF ? (Int16)state.topItem : 0`.
  - return error as before.
- `PSStopApplication`:
  - declare `PSPersistState state;`, `UInt16 attrs;`, `UInt32 noteID;`, `Char draftTitle[PS_TITLE_MAX + 1];`, `PSFlushResult flushed = PS_FLUSH_NONE;`.
  - call `PSAppStateDefaults(&state)`; initialize `draftTitle[0] = '\0'`.
  - if `FrmGetActiveFormID() == NoteForm && gCurrentValid`, call `flushed = PSFlushActiveNote(true, draftTitle, sizeof(draftTitle));`.
  - state fields: `category = gMainCategory`; `selectedIndex = gMainHasSelection ? gMainSelectedIndex : PS_PERSIST_NO_SELECTION`; `topItem = gMainTopItem > 0 ? (UInt16)gMainTopItem : 0`.
  - if `flushed == PS_FLUSH_SAVED || flushed == PS_FLUSH_DRAFT`: call `PSDBGetRecordInfo(gCurrentIndex, &attrs, &noteID)`; on success set `lastFormID = NoteForm`, `lastNoteID = noteID`; if `flushed == PS_FLUSH_DRAFT`, set `hasDraftTitle = 1`, copy `draftTitle` into `state.draftTitle` bounded/NUL-terminated, `draftTitleLen = StrLen(state.draftTitle)`; otherwise leave `hasDraftTitle = 0`. If `PSDBGetRecordInfo` fails, keep `MainForm`/no note defaults.
  - otherwise (`PS_FLUSH_NONE`/`PS_FLUSH_DELETED`) leave defaults (`MainForm`, `lastNoteID = 0`, `hasDraftTitle = 0`; deletion already cleared in-memory state).
  - call `PSAppStateSave(&state);`, then `FrmSaveAllForms(); FrmCloseAllForms(); PSFreeList(); PSDBClose();` in that order.
- `PilotMain`:
  - `sysAppLaunchCmdNormalLaunch`: after `PSStartApplication`, call `FrmGotoForm(sStartupFormID);`.
  - add `else if (cmd == sysAppLaunchCmdSaveData)`: if `FrmGetActiveFormID() == NoteForm && gCurrentValid` call `(void)PSFlushActiveNote(false, NULL, 0);`.
  - leave `sysAppLaunchCmdFind` and `sysAppLaunchCmdGoTo` behavior unchanged (GoTo still closes forms and queues NoteForm load/goto, overriding restored startup form).

- [ ] **Step 3: Run the contract test**

Run: `python3 tools/test_state_contract.py`
Expected: PASS.

- [ ] **Step 4: Run the full suite**

Run: `make test && make sync-test && python3 tools/check_layout.py`
Expected: all pass (`layout: all forms within 160x160, no resource overlaps`).

#### REFACTOR

- [ ] **Step 5: Look for cleanup opportunities**

Look for: duplicated defaults/state-filling logic in `PSStopApplication` and `PSStartApplication`; repeated bounded copy of draft title; magic form/selection constants; ensure `sStartupFormID` is reset on every startup path and Find/GoTo untouched.
Run: `python3 tools/test_state_contract.py && make test && make sync-test && python3 tools/check_layout.py`
Expected: all pass.

- [ ] **Step 6: Commit**

```bash
git add src/lifecycle.c tools/test_state_contract.py
git commit -m "feat(state): restore and save app state across switches"
```

### Task 5: Build and emulator verification

**Requirement:** Spec Verification / Session 2 — verify A7 behavior in a resource/device build and emulator scenarios before merge.

**Files:** none (verification only; record findings in the session report/ledger).

- [ ] **Step 1: Build the PRC with the pinned Docker image**

Run the Docker build command from the release design's constraints (SDK `/opt/palmdev/sdk-3.5`, output `out/PalmSid.prc`); fix `out/` ownership inside the container if needed.
Expected: exit 0, `out/PalmSid.prc` exists, no PilRC warnings.

- [ ] **Step 2: Run the POSE64/Palm III scenarios** (if POSE64 and a Palm OS ROM are available; otherwise leave them for the Session 6 Tungsten E physical pass):

- new note, type title/body, switch to Console/Calculator, return: same NoteForm and text; no extra `Untitled` record;
- existing note edit, switch away/back: edit kept; return to NoteForm;
- existing note, rename to a valid unique title, switch away/back: new title is in the record before Done (visible to global Find/sync) and NoteForm restores with it;
- existing note, clear title or type a duplicate title, switch away/back: NoteForm restores the draft title exactly; record still has its old valid title;
- select a category on MainForm, switch away/back: same category; selection/top preserved;
- new note, type nothing, switch away/back: main list, no leftover record;
- new note, clear title, switch away/back: empty title field restored (record stays valid until Done);
- global Find while editing new body text or a valid new title: finds the just-typed text and raises no alert.

Expected: all scenarios match. If any fails, fix in this branch with a test and re-run the suite before merging.

- [ ] **Step 3: Record verification** in the session result; no commit needed if no files changed.
