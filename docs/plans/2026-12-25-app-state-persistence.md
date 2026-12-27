# Future Milestone: App State Persistence Across App Switches

**Date:** 2026-12-25
**Status:** Implemented in `v0.6.0` (see the canonical `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md` §5.4–§5.5 and `docs/superpowers/plans/2026-12-25-app-state-persistence.md`); this file remains the original research findings and design sketch
**Target:** Implemented in the unreleased `v0.6.0` candidate on `release/v0.6.0`
**Affected Systems:** Palm OS app only (`src/lifecycle.c`, `src/noteform.c`,
`src/notesession.c`, `src/mainform.c`, `src/uistate.c`, `src/db.c`,
`src/app.rcp`). Sync tool untouched.
**Basis:** guidelines conformance audit of 2026-12-24/25
(`docs/reviews/palmos-guidelines-checklist.md`, rules A1/F1/F2) plus the
2026-12-25 emulator pass.

## Summary

Two user-visible symptoms, both the same underlying gap — PalmSid keeps no
session state across an app switch (`appStopEvent`):

1. **Unsaved edit is lost.** Edit a note (new or existing), switch to
   another app (Launcher, To Do List, …), come back: you are on the main
   list, the typed text is gone. For a *new* note there is a leftover empty
   record titled `Untitled`.
2. **Category selection is forgotten.** The main list's category filter
   resets to "All" on every launch/return.

The guidelines are explicit about both. They are not optional polish: the
Palm OS model assumes apps are "always running", so the user expects to
come back to the same screen with the same content.

## What the guidelines require

All quotes verified against `docs/reference/palmos-guidelines/` (local
copies; not committed — see `.gitignore`).

### 1. Return the user to where they left off

> "You do not necessarily display the base form when users launch your
> application. Do so only if it makes sense. It's often better to return to
> the place the user exited last. For example, Memo Pad always returns you
> to the memo you were last reading. Displaying the location where the user
> exited is desired because it creates a seamless interface. If you make
> your application behave like the user never exited, users can think of
> all Palm OS applications as running at the same time."

— *Palm OS User Interface Guidelines* (2003), ch. 2 "Fitting In" →
"Launching the Application", p. 39.

### 2. Save the edit before the user leaves the form

> "Allow the user to exit any form, including modal dialogs or alert
> dialogs, gracefully at any time. If the user has been editing data, save
> the data before the user exits the form. If the user is in the middle of
> editing a database record when the form is exited, your application
> should allow the user to exit the form and perform the least destructive
> operation on the data.
>
> The built-in applications define a minimum set of data that must be
> present for the record to be saved. In most cases, it is one character of
> data. … Address Book saves the changes you have made even though you have
> not tapped the Done button at the bottom of the screen. When you return to
> Address Book, you see the main form, and the record you last edited
> contains your changes."

— *UI Guidelines* (2003), ch. 2 → "Exiting the Application", p. 40.

### 3. Restore the edit form and the record; validate only on Done

> "Instead, consider having your application behave in a similar manner as
> Memo Pad. Define a minimum set of data that must be present. If the user
> leaves the application in the middle of editing a record, save the record
> without validating it as long as that minimum data has been entered.
> When the user returns to your application, restore the edit form and
> restore the record that was previously being edited. Validate the data
> only when the user taps the Done button at the bottom of your form."

— *UI Guidelines* (2003), ch. 3 "Forms" → "Avoid Modal Forms for Lengthy
Data Entry" / "Modeless Forms", pp. 47–48.

### 4. The stop routine is where state is saved

> "When an application stops, it is given an opportunity to perform cleanup
> activities including closing databases and saving state information.
> In the stop routine, an application should first flush all active
> records, then close the application's database, and finally save those
> aspects of the current state needed for startup."

— *Palm OS Programmer's Companion, Vol 1* (2004), ch. 2 "Application
Startup and Stop" → "Stopping an Application", pp. 28–29. Its Listing 2.3
(Datebook `StopApplication`) is the canonical shape:

```c
PrefSetAppPreferences (creator, prefID, versionNum, &prefs, sizeof (prefs), true);
FrmSaveAllForms ();
FrmCloseAllForms ();
DmCloseDatabase (ApptDB);
```

### 5. Startup reads the saved preferences

> "During the startup routine, your application should perform these
> actions: … 3. Get application-specific preferences and initialize related
> global variables."

— *Programmer's Companion*, ch. 2 → "Responding to Normal Launch", p. 23.

### 6. `appStopEvent` is the only "app switch" hook

> "When the system wants to launch a different application than the one
> currently running, the event manager sends this event to request the
> current application to terminate. In response, an application has to exit
> its event loop, close any open files and forms, and exit."

— *Palm OS API Reference (68K)* (2004), Event Reference → `appStopEvent`,
p. 45.

### 7. Related: `sysAppLaunchCmdSaveData` (global Find while editing)

> "Instructs the application to save all current data. … The system sends
> this launch code to the currently active application before it begins the
> search. The application receiving this launch code should respond by
> saving all buffered data so that the search is able to find matches in
> the text just entered."

— *API Reference* (68K), Application Launch Codes → `sysAppLaunchCmdSaveData`,
p. 33.

Related finding (same root cause): PalmSid does **not** handle this launch
code, so a global Find started while a note is being edited cannot see the
text just typed.

## What PalmSid does today (commit `8ee7e5e`)

| Where | Behaviour | Line numbers |
|---|---|---|
| `PilotMain` | Handles `sysAppLaunchCmdNormalLaunch`, `sysAppLaunchCmdFind`, `sysAppLaunchCmdGoTo` only — **no** `sysAppLaunchCmdSaveData` | `lifecycle.c:303-343` |
| Normal launch | `PSStartApplication(); FrmGotoForm(MainForm); PSEventLoop(); PSStopApplication();` — always opens the main form | `lifecycle.c:309-315` |
| `PSStartApplication` | `gMainCategory = dmAllCategories; gNoteCategory = dmUnfiledCategory;` — category reset every launch | `lifecycle.c:229-230` |
| `PSStopApplication` | `FrmCloseAllForms(); PSFreeList(); PSDBClose();` — no `FrmSaveAllForms`, no flush, no preferences | `lifecycle.c:236-241` |
| `PSNewNote` | Creates the empty record **immediately** (`PSDBNextUntitledTitle` → `PSDBCreateNote(title, "", &index)`) then `PSOpenNote` → `FrmGotoForm(NoteForm)` | `noteform.c:316-330` |
| `NoteDoneCommand` | The only place the edit is written back, via `PSSaveCurrent` (which also validates: duplicate/empty title) | `noteform.c:391`, `notesession.c:72-97` |

No `PrefSetAppPreferences` / `PrefGetAppPreferences` / `FrmSaveAllForms` call
exists anywhere in `src/` (grep). So an app switch discards the field
contents and resets the category filter — exactly the reported symptoms.

## Proposed design

### A. Preferences record

One `PrefSetAppPreferences(APP_CREATOR, prefID, version, &prefs, sizeof prefs, true)`
block, written in the stop routine and read in the startup routine:

```c
typedef struct {
    UInt16 version;         /* schema version of this struct */
    UInt16 lastFormID;      /* MainForm or NoteForm */
    UInt32 lastNoteID;      /* record uniqueID (0 = none) */
    UInt16 category;        /* main-list category filter */
    UInt16 selectedIndex;   /* list selection, or 0xFFFF */
    UInt16 topItem;         /* list scroll position */
} PSPersistState;
```

Use the record's **uniqueID** (`PSDBGetRecordInfo` / `PSDBFindRecordByID`,
`db.c:476`/`:487`) rather than a record index: the sync tool can insert or
remove records between sessions, and an index would then point at a
different note. Validate on read: `PrefGetAppPreferences` returns the stored
size (reject mismatches), `PSDBCategoryIsValid` for `category`,
`PSDBFindRecordByID` for the note (fall back to `MainForm` if not found).

Check `PrefGetAppPreferences` signature/edge cases in the SDK
(`Core/System/Preferences.h:418`) — it returns `noPreferenceFound` when
absent.

### B. Stop routine

Order per Companion Listing 2.3, adapted to PalmSid:

1. **Flush the active edit without validating** — if the note form is open
   and `gCurrentValid`, write the field text to the record using the
   non-validating path (the guidelines: "save the record without validating
   it as long as that minimum data has been entered"; the record title
   already exists and is unique because it came from `PSDBNextUntitledTitle`,
   so a plain `PSDBSaveNote` without the duplicate/empty checks is enough).
   Do **not** call `PSShowError`/alerts from the stop path.
2. **Minimum-data rule:** if the note is a fresh one that still has no body
   and only the auto-generated `Untitled` title, delete it instead of saving
   (Memo Pad behaviour: an empty memo is not a record). This also fixes the
   leftover `Untitled` entries the user sees today.
3. Write `PSPersistState` (`lastFormID = NoteForm` if the note form is
   active, else `MainForm`; `lastNoteID`; `category`; list selection/top).
4. `FrmSaveAllForms();` then `FrmCloseAllForms();` (currently only the
   latter) — `FrmCloseAllForms` frees field buffers, so it must come after
   the flush and after `FrmSaveAllForms`.
5. `PSFreeList(); PSDBClose();` as today.

### C. Startup routine

1. Read `PSPersistState` (absent/invalid → defaults: `MainForm`,
   `dmAllCategories`).
2. Validate the category (`PSDBCategoryIsValid`) and the note (by uniqueID).
3. If `lastFormID == NoteForm` and the note resolves:
   `PSLoadNote(index, …)` then `FrmGotoForm(NoteForm)` instead of
   `FrmGotoForm(MainForm)`. This is "restore the edit form and restore the
   record that was previously being edited".
4. Otherwise open `MainForm` and restore the category filter, selection and
   `topItem` (so the list looks as the user left it).
5. `sysAppLaunchCmdGoTo` continues to override all of this (Find → GoTo must
   land on the match, not on the saved state).

### D. `sysAppLaunchCmdSaveData`

Add a branch to `PilotMain` that flushes the active record the same way as
B.1 when the app is the current application (the launch code arrives with
globals, so guard with `FrmGetActiveFormID() == NoteForm && gCurrentValid`).
This is what makes global Find see freshly typed text.

## Edge cases / risks

- **Validation deferred to Done.** If the flushed note ends up with a
  duplicate title (user typed an existing title then switched apps), the
  alert appears when the user taps Done after returning — consistent with
  "validate the data only when the user taps Done".
- **Sync/conduit.** A half-edited note is ordinary record data; nothing in
  the PDB changes structurally, so the sync tool needs no change. The
  existing `Untitled` auto-naming keeps titles non-empty, so no record
  becomes unreadable to sync.
- **Restoring `NoteForm` after a cold launch** must not shadow Find/GoTo's
  `frmGotoEvent` replay (`PSGoToRecord` already uses `EvtAddEventToQueue`
  with a `frmGotoEvent`); order the startup restore so a GoTo launch always
  wins.
- **`gCurrentValid` today means "a loaded note".** Keep `PSLoadNote`'s
  contract; storing `lastNoteID` in prefs must happen when the note form is
  left/first opened, not only at stop (a crash must not lose the pointer).
- **Preferences and multi-user/Hotsync.** Preferences are per-device state
  (`PrefSetAppPreferences` with the `saved=true` flag writes to storage);
  they are not synced to the desktop, so nothing leaks into the vault.

## Acceptance tests (to add with the fix)

Contract tests (`tools/test_guidelines_contract.py` or a new
`tools/test_state_contract.py`):

- `PSStopApplication` calls `FrmSaveAllForms` before `FrmCloseAllForms`
  (Companion Listing 2.3).
- The stop path flushes the active note without calling `PSShowError`
  (no alerts from the stop path).
- `PilotMain` handles `sysAppLaunchCmdSaveData`.
- Startup reads the preference block and validates the category before use.
- The preference struct is written with `PrefSetAppPreferences` and read
  with `PrefGetAppPreferences` using the app's creator code.

Emulator pass (POSE64 + Palm III OS 3.5 ROM, same setup as the 2026-12-25
pass — see `docs/reviews/2026-12-25-*` screenshots and the checklist
verification plan):

1. New note → type title/body → switch to Launcher → return: same note
   form with the same text; no extra `Untitled` record in the list.
2. Existing note → edit → switch app → return: edit kept.
3. Select a category → switch app → return: same category selected.
4. New note, type nothing → switch app → return: no leftover record.
5. While editing, start global Find: the freshly typed text is found.
6. Ten switch cycles with `screen-hash` comparisons, no `SysFatalAlert`.

## Open questions

1. Should a brand-new *empty* note be discarded on switch (Memo Pad) or
   kept? The guidelines allow either; Memo Pad's discard is the smaller
   surprise and avoids `Untitled` litter. Recommended: discard.
2. Restore the *note form* after a cold launch (not just after a fast app
   switch)? The guidelines say "return to the place the user exited last"
   (Memo Pad does). Recommended: yes, with the uniqueID revalidation.
3. Scroll position (`topItem`) — worth persisting, or is list selection
   enough? Cheap to store either way.
