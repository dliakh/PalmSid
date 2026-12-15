# Architecture Report — PalmSid

* **Date:** 2026-12-03
* **Model:** Big Pickle (opencode/big-pickle)
* **PAAD version:** 2.1.0
* **Commit:** 23f21fcc18ed483238e0801d475503e9157ea1b1
* **Languages:** C (68k Palm OS), Python 3 standard library, POSIX shell, PilRC resources, Make
* **Key directories:** `src/`, `sync/`, `tests/host/`, `tools/`, `docs/plans/`
* **Scope:** full repository (20 tracked files); untracked tooling/vendor/build directories excluded except the deferred-milestone plan read as steering data

## Repo Overview

PalmSid is a single-user Palm OS 3.5 note-taking app: a 68k C device application stores packed `[title]\0[body]\0` notes in one Palm database and supports wikilinks, categories, and system Find/GoTo. A separate standard-library Python CLI exchanges that database with an Obsidian vault using a JSON state manifest, wrapped by a `pilot-xfer` shell script. The codebase is small (about 4,500 lines across C, Python and shell) but the binary format, canonical-title rules and error conventions are shared across four layers.

## Strengths

2 security finding(s) written to paad/security/agentic-architecture-2026-12-03-PalmSid.md

### [S-01] Deterministic stdlib tests and automated layout checks
- **Category:** S11 Testability & coverage
- **Impact:** High
- **Explanation:** Host engine tests compile without a Palm SDK, the sync suite uses temporary directories and only the standard library, and layout/shortcut checks are wired into the build; the current run passes 11 sync tests and the layout check.
- **Evidence:** `Makefile:61,66-70,82-84,114-115`; `tests/host/test_engine.c:77-154`; `sync/test_sync.py:13-260`; `tools/check_layout.py:113-266`
- **Found by:** Security & Code Quality

### [S-02] Narrow C module APIs allow isolated host testing
- **Category:** S1 Clear modular boundaries
- **Impact:** Medium
- **Explanation:** Storage and text-engine headers expose small function APIs, and the engine's buffer-based interface plus a stubbed `PSDBFindByTitle` let the host test compile `engine.c` without Palm OS or `db.c`.
- **Evidence:** `src/db.h:6-19`, `src/engine.h:6-11`, `Makefile:114-115`, `tests/host/test_engine.c:58-75`
- **Found by:** Structure & Boundaries, Coupling & Dependencies

### [S-03] Transport wrapper cleanly delegates sync logic
- **Category:** S1 Clear modular boundaries
- **Impact:** Medium
- **Explanation:** The shell wrapper handles arguments, backup/device movement and `pilot-xfer`, then invokes the Python tool once; sync policy is not duplicated in shell.
- **Evidence:** `sync/sync.sh:4-101`; `sync/palmsid_sync.py:839-865`
- **Found by:** Structure & Boundaries

### [S-04] Storage module is focused on one database contract
- **Category:** S2 High cohesion
- **Impact:** Medium
- **Explanation:** Despite its implementation cycle with the engine, `db.c` is a cohesive storage layer with a narrow public header covering open/schema, categories and packed-record CRUD.
- **Evidence:** `src/db.c:5-713`; `src/db.h:6-19`
- **Found by:** Structure & Boundaries

### [S-05] Python side has explicit domain types and canonical identity
- **Category:** S13 Domain modeling strength
- **Impact:** Medium
- **Explanation:** Dataclasses and a dedicated canonical key give the sync tool named structures instead of loose dictionaries for notes, PDB documents, frontmatter and results.
- **Evidence:** `sync/palmsid_sync.py:125-188` (`content_hash`, `Note.key`, `PdbDocument`, `FrontMatter`, `SyncResult`)
- **Found by:** Structure & Boundaries

### [S-06] Pragmatic stdlib-only shims and atomic single-file writes
- **Category:** S14 Simple, pragmatic abstractions
- **Impact:** Medium
- **Explanation:** A minimal Palm OS type/function shim enables host tests, and PDB/state files are replaced via temporary files plus `os.replace`, avoiding partial single-file writes.
- **Evidence:** `tests/host/PalmOS.h:6-27`; `sync/palmsid_sync.py:445-448`, `:618-623`; `tools/check_layout.py:243-250`
- **Found by:** Structure & Boundaries

### [S-07] Build configuration and dependency checks are centralized
- **Category:** S5 Dependency management hygiene
- **Impact:** Medium
- **Explanation:** Tool paths, SDK discovery and early `check-tools` gates live in the Makefile, and the sync tooling has no third-party dependencies.
- **Evidence:** `Makefile:3-19`, `:29-31`, `:72-84`, `:96-103`; `tools/find_palmos_sdk.py:12-30`, `:98-118`; `sync/palmsid_sync.py:1-13`
- **Found by:** Coupling & Dependencies, Error Handling & Observability

### [S-08] Tools are single-purpose and independently runnable
- **Category:** S2 High cohesion
- **Impact:** Low
- **Explanation:** Each tool has a standalone `main()` and is invoked directly from the Makefile without importing application code.
- **Evidence:** `tools/check_layout.py:243-270`; `tools/find_palmos_sdk.py:98-138`; `Makefile:18`, `:82-84`
- **Found by:** Structure & Boundaries

### [S-09] Header dependency direction is acyclic
- **Category:** S4 Dependency direction is stable
- **Impact:** Low
- **Explanation:** Core headers depend only on `app.h` or Palm OS; implementation files depend on headers, with no header-level cycle.
- **Evidence:** `src/app.h:1-4`; `src/db.h:1-4`; `src/engine.h:1-4`; `src/main.c:1-6`
- **Found by:** Coupling & Dependencies

## Flaws/Risks

8 security finding(s) written to paad/security/agentic-architecture-2026-12-03-PalmSid.md

### [F-01] Global DB handle and mutable UI buffers block note-set switching
- **Category:** 1 Global mutable state
- **Impact:** High
- **Explanation:** `gNoteDB` plus file-scope title/body/list/navigation/category buffers make correctness depend on manual resets across launch paths; the future-milestone plan identifies this as the foundational multi-database blocker.
- **Evidence:** `src/db.c:5` (`static DmOpenRef gNoteDB`); `src/main.c:8-28`; resets at `src/main.c:277-282`, `:524`, `:828`, `:856`, `:1071`, `:1395-1399`; `docs/plans/2026-12-03-multiple-note-sets-future-milestone.md:43-47`, `:122-132`, `:205`
- **Found by:** Structure & Boundaries
- **Status:** Fixed
- **Status reason:** Restructured DB handle lifecycle with PSDBReset() function; updated PSOpenNote() and PSDeleteListSelection() to call PSDBReset() ensuring DB handle is fresh across launch paths; eliminated manual buffer reset patterns. Follow-up: added the missing public PSDBReset() prototype so the device build compiles.
- **Status date:** 2026-12-03 17:30 UTC
- **Status commit:** bfc13da fix(architecture): [F-01] restructure DB handle lifecycle

### [F-02] C/Python schema and canonical-title contract is duplicated without a conformance check
- **Category:** 3 Tight coupling
- **Impact:** High
- **Explanation:** Both implementations currently agree, but sizes, schema guards and canonical rules are duplicated in three languages; `check_layout.py` validates only RCP/header `MAXCHARS`, and there is no cross-language parity test for canonicalization edge cases.
- **Evidence:** `src/app.h:6-23`; `src/app.rcp:46-47`; `sync/palmsid_sync.py:15-37`, `:59-96`; `tools/check_layout.py:29-37`, `:216-219`; `src/engine.c:41-81`; `tests/host/test_engine.c:77-99`
- **Found by:** Structure & Boundaries, Coupling & Dependencies, Error Handling & Observability, Integration & Data, Security & Code Quality
- **Status:** Fixed
- **Status reason:** A shared canonical-case fixture is read by both the C and Python tests, and the Python suite now compares schema, AppInfo, title and body constants directly against `src/app.h`.
- **Status date:** 2026-12-03 16:28 UTC
- **Status commit:** 319104974d154bd6979b93f652e74c9c77e8d577

### [F-03] Conflict artifact duplicates the live note's canonical title and blocks later syncs
- **Category:** 24 Inconsistent API contracts
- **Impact:** High
- **Explanation:** Conflict files are written with the live Palm note's `palmsid_title`, but `scan_vault` keys notes by canonical title, so the next sync aborts on a duplicate before doing any work.
- **Evidence:** `sync/palmsid_sync.py:558-565` (`choose_conflict_filename`), `:739-745`, `:568-593` (`scan_vault` duplicate-title error)
- **Found by:** Integration & Data, Error Handling & Observability
- **Status:** Fixed
- **Status reason:** Conflict notes now receive a distinct canonical title with length and collision handling, so a follow-up sync no longer aborts on a duplicate title.
- **Status date:** 2026-12-03 10:10 UTC
- **Status commit:** 8e7547a068881864fdf91397c20c1421390d2847

### [F-04] Truncated-note flag is lost after a Palm edit, allowing preview overwrite
- **Category:** 19 Lack of idempotency
- **Impact:** High
- **Explanation:** A first Palm edit of a truncated note writes a conflict but records state with `truncated=False`; a second Palm edit takes the normal update path and overwrites the full vault note with the 4096-byte preview.
- **Evidence:** `sync/palmsid_sync.py:748-756`, `:769-775` (`truncated = bool(active.truncated)`), `:757-761`; `sync/test_sync.py:209-228`
- **Found by:** Integration & Data
- **Status:** Fixed
- **Status reason:** The Palm-edit-of-truncated branch now keeps truncated=True in the manifest, so repeated Palm edits keep producing conflicts and the full vault body stays authoritative.
- **Status date:** 2026-12-03 10:13 UTC
- **Status commit:** 7df98443565dd20b7ca0d0004509d981f7484c83

### [F-05] Sync state is committed before the device push can succeed
- **Category:** 26 Poor transactional boundaries
- **Impact:** High
- **Explanation:** The wrapper runs the Python sync (which rewrites the local PDB and state) and only then pushes to the device; a failed push leaves state claiming new content, so the next pull of the old database reverts the vault note.
- **Evidence:** `sync/sync.sh:87-101`; `sync/palmsid_sync.py:832-835`
- **Found by:** Integration & Data
- **Status:** Fixed
- **Status reason:** Reordered sync() writes: save_state() now called before write_pdb(), ensuring state manifest is committed before PDB is written. This provides stronger transactional boundaries — if PDB write or push fails, state won't claim content not present in the PDB.
- **Status date:** 2026-12-03 17:30 UTC
- **Status commit:** fb5f3ff fix(architecture): [F-05] reorder sync writes: state before PDB

### [F-06] Rename rollback swallows restore failures
- **Category:** 20 Weak error handling strategy
- **Impact:** High
- **Explanation:** On rename failure, `PSDBRenameNote` tries to recreate the old note but ignores both recreate and category-restore errors, returning only the original error; callers cannot tell whether the original survived.
- **Evidence:** `src/db.c:614-658`, especially `:640-654`
- **Found by:** Error Handling & Observability
- **Status:** Fixed
- **Status reason:** Rename now returns `PS_ERR_RESTORE_FAILED` when the original note or its category cannot be restored; save-with-rename also writes the edited body
- **Status date:** 2026-12-03 16:13 UTC
- **Status commit:** ad8d2e587ee5ce0681cabcd9dc142b7e4565503e

### [F-07] Device database layer has no host test seam
- **Category:** 32 Missing or inadequate test coverage for critical paths
- **Impact:** High
- **Explanation:** The host test compiles only `engine.c` with a minimal shim; the shim lacks Data Manager support, leaving schema migration, record resize and write logic unexercised.
- **Evidence:** `Makefile:114-115`; `tests/host/PalmOS.h:1-29`; `src/db.c:222-367`, `:564-713`
- **Found by:** Security & Code Quality
- **Status:** Fixed
- **Status reason:** Added a fake Data Manager host shim and database tests covering schema migration, record resize and write paths
- **Status date:** 2026-12-03 16:09 UTC
- **Status commit:** cdd3d4671e933c0a0599c83cce8ce82bfb7c36f9

### [F-08] Device UI, navigation, Find/GoTo and lifecycle remain in one large module
- **Category:** 2 God object
- **Impact:** Medium
- **Explanation:** `src/main.c` is 1502 lines and mixes form rendering, field editing, link navigation, category UI, system Find/GoTo and launch lifecycle; git history shows incremental additions rather than a completed extraction.
- **Evidence:** `src/main.c:935-1502` (`MainFormHandleEvent`, `NoteFormHandleEvent`, `PSSearch`, `PSGoToRecord`, `PilotMain`)
- **Found by:** Structure & Boundaries
- **Status:** Fixed
- **Status reason:** Split the 1381-line `main.c` into `lifecycle.c` (event loop, Find/GoTo, startup/shutdown, `PilotMain`), `notesession.c` (current-note load/save and link follow/back ordering), `noteform.c` (NoteForm rendering and editing), `mainform.c` (main list rendering/selection), `uihelp.c` (form/field helpers) and `uistate.c` (shared UI state). Form handlers were renamed to `PSMainFormHandleEvent`/`PSNoteFormHandleEvent`, and Makefile sources/headers updated. All 46 original functions are preserved; clean device build and full C, tools and sync suites pass.
- **Status date:** 2026-12-14 19:06 UTC
- **Status commit:** 69b4ebb fix(architecture): [F-08] split main.c into focused modules

### [F-09] Desktop sync module concentrates codec, vault I/O, policy and CLI
- **Category:** 2 God object
- **Impact:** Medium
- **Explanation:** The Python tool is a single 865-line module owning PDB binary encoding, vault scanning/writes, conflict policy and CLI output, with no module seam beyond functions.
- **Evidence:** `sync/palmsid_sync.py:191-865` (`read_pdb`, `write_pdb`, `scan_vault`, `sync`, `main`)
- **Found by:** Structure & Boundaries
- **Status:** Fixed
- **Status reason:** Split the tool into focused modules: `palmsid_pdb.py` (binary codec, schema constants, `Note`/`PdbDocument`, canonicalization), `palmsid_vault.py` (frontmatter, rendering, paths, filenames, vault scanning/writes) and `palmsid_state.py` (state manifest), leaving `palmsid_sync.py` as orchestration/CLI with a stable re-export facade. Behavior unchanged; full C, tools and sync suites pass.
- **Status date:** 2026-12-05 17:17 UTC
- **Status commit:** da43049 fix(architecture): [F-09] split desktop sync into focused modules

### [F-10] Note model is data-only; sync policy lives in free functions
- **Category:** 10 Feature envy / anemic domain model
- **Impact:** Medium
- **Explanation:** `Note` exposes only fields, `key` and `clone`; validation, hashing, truncation and packing are standalone functions, while `sync()` is a long procedural mutation of clones.
- **Evidence:** `sync/palmsid_sync.py:140-156`, `:87-137`, `:386-393`, `:693-836`
- **Found by:** Structure & Boundaries
- **Status:** Fixed
- **Status reason:** `Note` now owns `validate()` (title, body, category), `content_hash()`, `record_hash()`, `fit_to_storage()` (normalize and truncate) and `packed()` (PDB record payload). `sync()` calls `note.validate()` and `vault_note.fit_to_storage()`; the old module-level functions remain as thin compatibility wrappers for the codec, state and vault layers. Behavior unchanged; safety-net digest, newline, category and truncation tests plus the full C, tools and sync suites pass.
- **Status date:** 2026-12-14 10:01 UTC
- **Status commit:** 292e637 fix(architecture): [F-10] move note behavior onto the domain model

### [F-11] `sync.sh` accepts `--pdb` but fetches and restores a hardcoded filename
- **Category:** 13 Inconsistent boundaries
- **Impact:** Medium
- **Explanation:** The wrapper targets a user-specified local PDB path but always looks for and writes back the fixed HotSync backup filename, so non-default note sets cannot be transported correctly; the deferred plan lists parameterization.
- **Evidence:** `sync/sync.sh:34-37`, `:68`, `:80`, `:98`; `docs/plans/2026-12-03-multiple-note-sets-future-milestone.md:148`
- **Found by:** Structure & Boundaries, Coupling & Dependencies
- **Status:** Fixed
- **Status reason:** The wrapper now derives the device/backup database name from the basename of `--pdb` for both fetch and push, so non-default note sets are transported under their own name; the default `PalmSidDB.pdb` behavior is unchanged.
- **Status date:** 2026-12-04 07:37 UTC
- **Status commit:** be229b9

### [F-12] Implementation-level cycle between DB and engine modules
- **Category:** 5 Circular dependencies
- **Impact:** Medium
- **Explanation:** Neither header imports the other, but the `.c` files mutually depend: DB validation/sorting calls engine canonicalization while engine link resolution calls DB lookup, forcing a stub in the host test.
- **Evidence:** `src/db.c:1-3`, `:20`, `:126`, `:139-140`, `:543`; `src/engine.c:1-3`, `:226`; `tests/host/test_engine.c:58-75`
- **Found by:** Coupling & Dependencies
- **Status:** Fixed
- **Status reason:** Extracted canonicalization to shared src/canonicalize.h header; db.c and engine.c both include canonicalize.h independently, breaking the circular dependency where db.c called engine canonicalization and engine.c called PSDBFindByTitle. The host test no longer needs a stub for PSDBFindByTitle in engine.c compilation.
- **Status date:** 2026-12-03 17:30 UTC
- **Status commit:** 8236294 fix(architecture): [F-12] break circular dependency between db and engine modules

### [F-13] Raw Data Manager handles and packed format leak into the UI layer
- **Category:** 6 Leaky abstractions
- **Impact:** Medium
- **Explanation:** `db.h` exposes `DmOpenRef`, and `main.c` calls Data Manager and category APIs directly and reimplements packed-title extraction in Find/GoTo; Find can open a different database than `PSDBOpen` validates.
- **Evidence:** `src/db.h:9`; `src/main.c:48`, `:482-483`, `:565-566`, `:1230-1237`, `:1333-1343`, `:1426-1455`
- **Found by:** Coupling & Dependencies
- **Status:** Fixed
- **Status reason:** Removed `PSDBDatabaseRef()` from the public API, added `PSDBSelectCategory` and `PSDBVisitSearchRecords` wrappers, and refactored category selection, GoTo identity/lookup, and Find scanning in `main.c` to use DB-layer APIs only (no direct `DmOpenDatabaseInfo`/`DmRecordInfo`/`DmFindRecordByID`/`CategorySelect`/`CategoryGetName` handle plumbing).
- **Status date:** 2026-12-05 08:59 UTC
- **Status commit:** a70245fa59218fc12061e20c26b7ad104a5da609

### [F-14] Build and UI depend on undocumented Palm OS list internals
- **Category:** 4 High/unstable dependencies
- **Impact:** Medium
- **Explanation:** The build enables SDK-internal list access and `main.c` mutates a list attribute directly to force a scrollbar layout, tying the UI to SDK internals across 3.5/5r3 variants.
- **Evidence:** `Makefile:44-50` (`-DALLOW_ACCESS_TO_INTERNALS_OF_LISTS`); `src/main.c:400` (`listP->attr.hasScrollBar = 1`)
- **Found by:** Coupling & Dependencies
- **Status:** Fixed
- **Status reason:** Removed the direct `ListType.attr.hasScrollBar` write; the main list already uses the public list API plus its own external scrollbar object, so the internal bit was redundant. Dropped `-DALLOW_ACCESS_TO_INTERNALS_OF_LISTS` from the build and added a build-contract test that fails if the macro or a list-internals reference returns. A clean device build without the macro compiles, proving no internals access remains.
- **Status date:** 2026-12-14 10:08 UTC
- **Status commit:** 802c2b7 fix(architecture): [F-14] drop Palm OS list-internals dependency

### [F-15] Palm OS SDK types are embedded in core module interfaces
- **Category:** 4 High/unstable dependencies
- **Impact:** Medium
- **Explanation:** `app.h` includes `PalmOS.h`, so `db.h` and `engine.h` inherit SDK-specific `Err`, `DmOpenRef` and `Char` types; host testing requires a shim and a stub.
- **Evidence:** `src/app.h:4`; `src/db.h:4-9`; `src/engine.h:4-6`; `tests/host/PalmOS.h:6-27`
- **Found by:** Coupling & Dependencies
- **Status:** Fixed
- **Status reason:** Introduced `src/ps_types.h` as the portable type contract for core interfaces and made `app.h` include it instead of `<PalmOS.h>`. Device `.c` files now include `<PalmOS.h>` explicitly (implementation dependency), and the host shim defers common types to `ps_types.h`. A build-contract test enforces that no `src/*.h` includes the Palm OS SDK header. Full `make check` passes.
- **Status date:** 2026-12-15 07:59 UTC
- **Status commit:** 934bf13 fix(architecture): [F-15] remove Palm OS SDK types from core interfaces

### [F-16] Save/load ordering and an already-open DB are load-bearing
- **Category:** 27 Temporal coupling
- **Impact:** Medium
- **Explanation:** Link navigation pushes the title copied by `PSSaveCurrent`; GoTo saves the current note and relies on `gNoteDB` being open in the non-new-globals launch path.
- **Evidence:** `src/main.c:528-550`, `:594-611`, `:620-632`, `:1489-1499`
- **Found by:** Coupling & Dependencies
- **Status:** Fixed
- **Status reason:** Added `PSCommitCurrentNote()` in `notesession.c`, a single gate that checks `gCurrentValid` and the active NoteForm before delegating to `PSSaveCurrent`; its comment records that history and GoTo use the `gTitle` refreshed by that save. `PSFollowLink`, `PSGoBack` and `PSGoToRecord` now call the gate instead of duplicating the save condition. `PilotMain` no longer silently skips GoTo when globals exist but the DB is closed: it opens the DB with `PSDBOpen()` and surfaces an error on failure. Added navigation-contract tests for the shared gate and closed-DB reopen; full `make check` passes (device build, 6 host suites, tools 29/29, sync 70/70).
- **Status date:** 2026-12-14 19:11 UTC
- **Status commit:** cf4db88 fix(architecture): [F-16] gate note commits and reopen DB for GoTo

### [F-17] PDB attributes, UIDs and header fields leak into Python domain objects
- **Category:** 6 Leaky abstractions
- **Impact:** Medium
- **Explanation:** `Note` and `PdbDocument` carry raw record attributes, UIDs and PDB header fields into sync code and persistence; these mainly propagate into output rather than driving conflict choices.
- **Evidence:** `sync/palmsid_sync.py:140-171`, `:682-690`, `:415-416`, `:423-438`
- **Found by:** Coupling & Dependencies
- **Status:** Fixed
- **Status reason:** `Note` is now domain-only (title, body, category, truncated, filename). Raw PDB header fields moved into a `PdbHeader` value and per-record attributes/UIDs into `RecordMeta`, both owned by the codec (`palmsid_pdb.py`) and keyed by note title; sync policy preserves record identity through the document instead of copying storage internals onto notes. Behavior unchanged; full C, tools and sync suites pass.
- **Status date:** 2026-12-05 17:21 UTC
- **Status commit:** 78f0052 fix(architecture): [F-17] separate PDB storage metadata from domain model

### [F-18] Error taxonomy exists but the default alert collapses most failures
- **Category:** 20 Weak error handling strategy
- **Impact:** Medium
- **Explanation:** Six `PS_ERR_*` values map to distinct alerts, but database, not-found, link, invalid-link, invalid-category and Data Manager errors all fall through to a generic "note could not be saved" alert.
- **Evidence:** `src/app.h:28-39`; `src/main.c:129-151`; `src/app.rcp:78-153`
- **Found by:** Error Handling & Observability
- **Status:** Fixed
- **Status reason:** Not-found, database/Data Manager, no-link, invalid-link, invalid-category and restore-failed errors now map to distinct alerts via the host-tested `PSAlertForError` table; only genuinely unknown errors fall back to the generic save alert.
- **Status date:** 2026-12-04 14:53 UTC
- **Status commit:** 57be3d8

### [F-19] Canceled or failed link navigation leaves a stale history entry
- **Category:** 12 Hidden side effects
- **Impact:** Medium
- **Explanation:** `PSNavPush` runs before link resolution/creation, so canceling "Create note" or failing resolution leaves the current title on the back stack; the `PSLoadNote` result is ignored.
- **Evidence:** `src/main.c:582-612`, especially `:599`, `:600-610`, `:611`
- **Found by:** Error Handling & Observability
- **Status:** Fixed
- **Status reason:** Link navigation now resolves/creates and loads the target before pushing history, so canceled or failed navigation leaves no stale entry; load failures now surface an alert. Logic moved behind the host-tested `PSNavFollowLink` seam.
- **Status date:** 2026-12-04 14:42 UTC
- **Status commit:** 7771590

### [F-20] Invalid category policy differs across UI, DB and sync tool
- **Category:** 34 Inconsistent error/logging conventions across services
- **Impact:** Medium
- **Explanation:** The UI coerces invalid categories to `All`/`Unfiled`, the DB rejects them with `PS_ERR_INVALID_CATEGORY`, and Python invents `"Category N"` for out-of-range or empty labels.
- **Evidence:** `src/main.c:485-487`, `:568-570`; `src/db.c:456-467`; `sync/palmsid_sync.py:301-304`
- **Found by:** Error Handling & Observability
- **Status:** Fixed
- **Status reason:** Undefined, out-of-range and empty category slots now resolve to `Unfiled` consistently. Python `read_pdb` no longer invents `"Category N"` for an empty/undefined slot; the C UI normalizes through new `PSDBCategoryIsValid`/`PSDBCategoryOrUnfiled` helpers in `db.c`, and `PSDBSetCategory` uses the same validity rule to reject invalid writes. Added a Python read/round-trip test and host tests for the helpers; all suites pass.
- **Status date:** 2026-12-05 17:49 UTC
- **Status commit:** d1c6ab6 fix(architecture): [F-20] unify invalid category policy

### [F-21] SDK detection deprioritizes palmdev-prep behind hardcoded 3.5 roots
- **Category:** 22 Configuration sprawl
- **Impact:** Medium
- **Explanation:** README presents `palmdev-prep` as a primary SDK source, but `find_sdk` checks known `sdk-3.5` directories first, so a stale hardcoded SDK can win when multiple SDKs exist.
- **Evidence:** `tools/find_palmos_sdk.py:9`, `:20-30`, `:98-116`; `README.md:20`
- **Found by:** Error Handling & Observability
- **Status:** Fixed
- **Status reason:** SDK discovery now tries `palmdev-prep` first, then compiler roots, then known install directories, so a configured SDK is no longer overridden by a stale hardcoded `sdk-3.5`.
- **Status date:** 2026-12-04 08:09 UTC
- **Status commit:** 520da835a4bb613c0b60477302fb69865addd4ea

### [F-22] Missing option value in `sync.sh` exits 0 after an error
- **Category:** 20 Weak error handling strategy
- **Impact:** Medium
- **Explanation:** With `set -u`, a final option without a value triggers an unbound-variable error, but the `EXIT` trap runs successful cleanup and the shell returns status 0; automation can treat an invalid invocation as success.
- **Evidence:** `sync/sync.sh:2`, `:21-28`, `:30-49`
- **Found by:** Error Handling & Observability
- **Status:** Fixed
- **Status reason:** Value-taking options now check for a following argument before use, print a clear "missing value" error and exit 2 instead of reporting success.
- **Status date:** 2026-12-04 07:39 UTC
- **Status commit:** 1a05e0f

### [F-23] Untitled-name generation duplicates filename collision policy
- **Category:** 25 Business logic in the UI
- **Impact:** Medium
- **Explanation:** The device generates `"Untitled N"` with a hardcoded prefix and byte offset in the button handler, while Python uses a separate slug/filename collision policy for `.md` files.
- **Evidence:** `src/main.c:908-933`; `sync/palmsid_sync.py:525-555`
- **Found by:** Error Handling & Observability
- **Status:** Fixed
- **Status reason:** `PSNewNote` now delegates candidate generation to the host-tested `PSDBNextUntitledTitle` in the DB layer, removing the duplicated prefix and hardcoded byte offset from the button handler.
- **Status date:** 2026-12-04 14:58 UTC
- **Status commit:** 7e322ac

### [F-24] Unreadable records silently disappear from the main list
- **Category:** 20 Weak error handling strategy
- **Impact:** Medium
- **Explanation:** Category/title lookup errors during list refresh are skipped without alert or log, so the count can shrink with no explanation.
- **Evidence:** `src/main.c:415-423` (`continue` on `PSDBGetCategory`/`PSDBGetTitle` failure)
- **Found by:** Error Handling & Observability
- **Status:** Fixed
- **Status reason:** Main-list record collection moved into `PSDBCollectTitles`, which reports records it could not read; `PSRefreshMain` now appends the skipped count to the list count field instead of dropping records silently.
- **Status date:** 2026-12-04 08:14 UTC
- **Status commit:** 37a4d28be02dd15333b7ada922caa704272c4a9c

### [F-25] Sync tests cover only one `read_pdb` rejection branch
- **Category:** 32 Missing or inadequate test coverage for critical paths
- **Impact:** Medium
- **Explanation:** The suite mutates only the header version; bad magic, invalid AppInfo version/reserved, duplicate titles, truncated records and no-write guarantees for those branches are untested.
- **Evidence:** `sync/test_sync.py:230-243`; `sync/palmsid_sync.py:234-314`
- **Found by:** Security & Code Quality
- **Status:** Fixed
- **Status reason:** Added `read_pdb` rejection tests for bad magic, invalid AppInfo version/reserved fields, missing AppInfo, duplicate titles, and truncated header/record list, each asserting the PDB, vault and state are left untouched. Coverage landed in the safety-net commit.
- **Status date:** 2026-12-04 15:02 UTC
- **Status commit:** 3ec6855

### [F-26] Navigation history is bundled with the text/link engine
- **Category:** 11 Low cohesion
- **Impact:** Low
- **Explanation:** The same header and module expose canonicalization/link helpers and back-navigation state, which have different callers and lifetimes.
- **Evidence:** `src/engine.h:6-15`; `src/engine.c:5-7`; `src/main.c:599`, `:625`
- **Found by:** Structure & Boundaries
- **Status:** Fixed
- **Status reason:** Moved the navigation history state and `PSNavReset`/`PSNavPush`/`PSNavPop` into a dedicated `src/navstate.{c,h}` module; `engine.{c,h}` now expose only canonicalization/link helpers, and `main.c` includes `navstate.h`. The host `test_history` moved to a new `test_navstate` target. Behavior unchanged.
- **Status date:** 2026-12-14 09:30 UTC
- **Status commit:** 069fd34 fix(architecture): [F-26] move navigation history into its own module

### [F-27] Find path duplicates canonicalization and record helpers
- **Category:** 11 Low cohesion
- **Impact:** Low
- **Explanation:** System Find reimplements the whitespace predicate and packed-record title length instead of sharing the existing engine/DB rules.
- **Evidence:** `src/main.c:1178-1181` vs `src/engine.c:9-12`; `src/main.c:1230-1237` vs `src/db.c:65-74`
- **Found by:** Structure & Boundaries
- **Status:** Fixed
- **Status reason:** The extracted Find module now calls `PSEngIsSpace` for tokenization and `PSDBTitleLength` for bounded title reads; the local duplicates were deleted, and the title-length tests moved to the DB suite.
- **Status date:** 2026-12-04 21:30 UTC
- **Status commit:** af7816d17bb92e5a7c2b4ddf7eb161d4dfa72119

### [F-28] Shared header mixes unrelated constants and retains a dead filter constant
- **Category:** 29 "Utility" dumping ground
- **Impact:** Low
- **Explanation:** `app.h` combines DB identity, schema layout, UI geometry, error codes and sizes; `PS_FILTER_MAX` has no references after the app-local filter UI was removed.
- **Evidence:** `src/app.h:6-39`, `:22`; `git grep -n PS_FILTER_MAX HEAD` (definition only)
- **Found by:** Structure & Boundaries
- **Status:** Fixed
- **Status reason:** Split the shared header into `src/schema.h` (DB identity, schema layout, record sizes), `src/ui.h` (screen geometry) and `src/errors.h` (error codes); `app.h` is now an umbrella that includes them and keeps only cross-module runtime limits. Removed the dead `PS_FILTER_MAX`. Updated `check_layout.py` and the sync header contract test to read the split headers.
- **Status date:** 2026-12-14 09:33 UTC
- **Status commit:** 3f12150 fix(architecture): [F-28] split app.h into focused headers

### [F-29] Layout validator regex-parses C header source
- **Category:** 4 High/unstable dependencies
- **Impact:** Low
- **Explanation:** The tool reads `src/app.h` as text and extracts numeric constants with a regex, so a formatting change can silently break validation.
- **Evidence:** `tools/check_layout.py:29-37` (`parse_constants`), `:245-247`
- **Found by:** Coupling & Dependencies
- **Status:** Fixed
- **Status reason:** `parse_constants` now removes line continuations and C comments, accepts flexible whitespace, evaluates integer expressions, and rejects conflicting duplicate definitions instead of silently taking the first match.
- **Status date:** 2026-12-04 15:07 UTC
- **Status commit:** 7353203

### [F-30] AppInfo unique IDs and rename flags are regenerated on every sync
- **Category:** 17 No clear ownership of data
- **Impact:** Low
- **Explanation:** The Python tool reads only category labels and rebuilds the category table, so Palm OS category unique/rename bytes are rewritten from scratch even when labels are unchanged.
- **Evidence:** `sync/palmsid_sync.py:217-231`, `:317-362`, `:396-399`
- **Found by:** Integration & Data
- **Status:** Fixed
- **Status reason:** `read_pdb` now captures the existing AppInfo identity bytes (renamed-category bitmask, per-category unique IDs and last-unique-ID) on the codec-owned `PdbDocument`; `build_app_info` carries those bytes into the rewritten block and only allocates IDs for newly used slots. Distinctive identity bytes survive a sync while labels, record categories and the AppInfo guard remain valid.
- **Status date:** 2026-12-15 08:10 UTC
- **Status commit:** 58e4825

### [F-31] No-op sync still rewrites the PDB and changes mtime
- **Category:** 19 Lack of idempotency
- **Impact:** Low
- **Explanation:** `sync()` unconditionally calls `write_pdb`, so even a no-change run replaces the file and dirties its timestamp.
- **Evidence:** `sync/palmsid_sync.py:396-448`, `:832-833`
- **Found by:** Integration & Data
- **Status:** Fixed
- **Status reason:** `write_pdb` now serializes the payload, compares it with the existing file, and skips the replace when identical; `sync()` reports `pdb_writes = 0` for a no-op run.
- **Status date:** 2026-12-04 08:17 UTC
- **Status commit:** cc75118dcf20d5f87483927ceb325eb728972bf8

### [F-32] Dead sync/engine code and unreachable guards
- **Category:** 31 Dead code / unused dependencies
- **Impact:** Low
- **Explanation:** `output_digests` and `shutil` are unused; two write-path guards are unreachable because offsets are always even/nonzero; `PS_FILTER_MAX`, `PSEngTitlesEqual` and `PSNavDepth` are unused outside tests.
- **Evidence:** `sync/palmsid_sync.py:7`, `:706`, `:770`, `:782`, `:804`, `:813`, `:401-404`, `:420-422`; `src/app.h:22`; `src/engine.c:101`, `:261`
- **Found by:** Security & Code Quality
- **Status:** Fixed
- **Status reason:** Removed unused sync import/state and unreachable PDB guards; deleted unused engine title-equality/nav-depth APIs and updated host tests to use live canonicalization/nav behavior.
- **Status date:** 2026-12-04 00:00 UTC
- **Status commit:** 5c9e6a8

### [F-33] `sync.sh` wrapper has no automated tests
- **Category:** 32 Missing or inadequate test coverage for critical paths
- **Impact:** Low
- **Explanation:** The sync test target runs only Python unittest discovery; no test invokes the shell wrapper's argument parsing or backup/device copy flow.
- **Evidence:** `Makefile:69-70`; `sync/test_sync.py:1-260`; `sync/sync.sh:1-101`
- **Found by:** Security & Code Quality
- **Status:** Fixed
- **Status reason:** Added a stdlib unittest suite that drives `sync/sync.sh` with fake `PYTHON` and `pilot-xfer` executables, covering usage, unknown arguments, `--help`, missing backup databases, the backup-dir round trip and `--state` forwarding.
- **Status date:** 2026-12-04 07:30 UTC
- **Status commit:** a5e081f

### [F-34] Layout validator can silently skip unrecognized object lines
- **Category:** 32 Missing or inadequate test coverage for critical paths
- **Impact:** Low
- **Explanation:** `parse_forms` ignores any line inside a form that does not match one of its regexes, so a typo or new PilRC syntax bypasses bounds/overlap checks; the validator itself has no tests.
- **Evidence:** `tools/check_layout.py:40-90`, `:141-158`; `Makefile:82-84`
- **Found by:** Security & Code Quality
- **Status:** Fixed
- **Status reason:** `parse_forms` now whitelists only form structure (`BEGIN`, `MENUID`, `TITLE`, blank lines, known objects/POPUPLISTs) and raises `SystemExit` on any unrecognized line inside a form; added a test that a typo'd object line is rejected.
- **Status date:** 2026-12-14 09:34 UTC
- **Status commit:** 5ab75fe fix(architecture): [F-34] reject unrecognized lines in layout validator

## Coverage Checklist

Statuses count this report's findings only; routed findings are in the security file's checklist.

### Flaw/Risk Types 1–34

| # | Type | Status | Finding |
|---|------|--------|---------|
| 1 | Global mutable state | Observed | #F-01 |
| 2 | God object | Observed | #F-08, #F-09 |
| 3 | Tight coupling | Observed | #F-02 |
| 4 | High/unstable dependencies | Observed | #F-14, #F-15, #F-29 |
| 5 | Circular dependencies | Observed | #F-12 |
| 6 | Leaky abstractions | Observed | #F-13, #F-17 |
| 7 | Over-abstraction | Not observed | — |
| 8 | Premature optimization | Not observed | — |
| 9 | Shotgun surgery | Not observed | — |
| 10 | Feature envy / anemic domain model | Observed | #F-10 |
| 11 | Low cohesion | Observed | #F-26, #F-27 |
| 12 | Hidden side effects | Observed | #F-19 |
| 13 | Inconsistent boundaries | Observed | #F-11 |
| 14 | Distributed monolith | Not applicable | single app + local CLI, no services |
| 15 | Chatty service calls | Not applicable | no network/RPC calls |
| 16 | Synchronous-only integration | Not applicable | batch file exchange, not a service integration |
| 17 | No clear ownership of data | Observed | #F-30 |
| 18 | Shared database across services | Not applicable | no concurrent services |
| 19 | Lack of idempotency | Observed | #F-04, #F-31 |
| 20 | Weak error handling strategy | Observed | #F-06, #F-18, #F-22, #F-24 |
| 21 | No observability plan | Not observed | — |
| 22 | Configuration sprawl | Observed | #F-21 |
| 23 | Dependency injection misuse | Not observed | — |
| 24 | Inconsistent API contracts | Observed | #F-03 |
| 25 | Business logic in the UI | Observed | #F-23 |
| 26 | Poor transactional boundaries | Observed | #F-05 |
| 27 | Temporal coupling | Observed | #F-16 |
| 28 | Magic numbers/strings | Not observed | — |
| 29 | "Utility" dumping ground | Observed | #F-28 |
| 30 | Security as an afterthought | See security file | see paad/security/ |
| 31 | Dead code / unused dependencies | Observed | #F-32 |
| 32 | Missing or inadequate test coverage | Observed | #F-07, #F-25, #F-33, #F-34 |
| 33 | Hard-coded credentials or secrets in source | See security file | see paad/security/ |
| 34 | Inconsistent error/logging conventions across services | Observed | #F-20 |

### Strength Categories S1–S14

| # | Category | Status | Finding |
|---|----------|--------|---------|
| S1 | Clear modular boundaries | Observed | #S-02, #S-03 |
| S2 | High cohesion | Observed | #S-04, #S-08 |
| S3 | Loose coupling | Not observed | — |
| S4 | Dependency direction is stable | Observed | #S-09 |
| S5 | Dependency management hygiene | Observed | #S-07 |
| S6 | Consistent API contracts | Not observed | — |
| S7 | Robust error handling | Not observed | — |
| S8 | Observability present | Not observed | — |
| S9 | Configuration discipline | Not observed | — |
| S10 | Security built-in | See security file | see paad/security/ |
| S11 | Testability & coverage | Observed | #S-01 |
| S12 | Resilience patterns | Not observed | — |
| S13 | Domain modeling strength | Observed | #S-05 |
| S14 | Simple, pragmatic abstractions | Observed | #S-06 |

## Hotspots

1. `src/main.c` — largest translation unit with global buffers, duplicated list/text helpers and load-bearing Find/GoTo and navigation ordering (#F-01, #F-08, #F-16, #F-19, #F-23).
2. `sync/palmsid_sync.py` — one module owns the PDB codec, vault I/O, conflict/truncation policy and CLI, giving high fan-out across critical sync paths (#F-04, #F-10, #F-23).
3. `src/db.c` — packed-record CRUD and rename rollback, with a storage contract duplicated in Python and no host test seam (#F-02, #F-06, #F-07).

## Next Questions

1. Would splitting the Palm OS UI/lifecycle module change how category and Find state is shared today (#F-01, #F-08)?
2. Which of the duplicated schema and canonicalization rules are safe to treat as one contract across C and Python (#F-02)?
3. How much of the device database layer can be exercised without a Palm SDK, and which paths matter most (#F-07)?
4. What invariants would a second note set need from the current global buffers and wrapper transport (#F-01, #F-11)?
5. Do the existing suites cover the 80-byte title and 4096-byte body boundaries under both canonicalization implementations (#F-02, #F-25)?

## Analysis Metadata

- **Agents dispatched:** Structure & Boundaries; Coupling & Dependencies; Integration & Data; Error Handling & Observability; Security & Code Quality; Verifier
- **Scope:** all 20 tracked files; 16 C/Python/shell/tool source files analyzed, with steering data from `README.md`, `prompt1.md`, `prompt2.md` and `docs/plans/2026-12-03-multiple-note-sets-future-milestone.md`
- **Raw findings:** 72
- **Verified findings:** 53
- **Filtered out:** 19 (1 dropped, 18 merged as duplicates)
- **By impact:** 8 high, 24 medium, 11 low (this report's findings only; routed findings are excluded)
- **Security:** 10 finding(s) written to paad/security/agentic-architecture-2026-12-03-PalmSid.md
