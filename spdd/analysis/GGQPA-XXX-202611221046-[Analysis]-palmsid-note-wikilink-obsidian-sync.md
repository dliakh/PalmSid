# SPDD Analysis: PalmSid Note & Wikilink Engine with Desktop Obsidian Sync

## Original Business Requirement

### Source: @prompt1.md (verbatim)

Now implement the core note-taking and [[wikilink]] engine in PalmSid while strictly obeying the Palm OS 3.5 (160x160, 68k, max 32KB field limit) constraints:

1. **Database Layer (`src/db.c`):**
   - Use a custom Palm Database (`CreatorID`: `'PlmS'`, `Type`: `'DATA'`, Name: `"PalmSidDB"`).
   - Store each note as a single packed record: `[Null-terminated Note Title]\0[Null-terminated Markdown Body]\0`.
   - Keep records sorted alphabetically by title using `DmQuickSort` so binary search is fast on a 16 MHz 68k CPU.
   - Provide functions to: list note titles, load a note by record index, save/update a note in-place (resizing the handle safely via `DmResizeRecord`), create a new note, and delete a note.

2. **UI Forms (`src/app.rcp` & `src/main.c`) — Strictly 160x160 coordinates:**
   - **Main List Form (`MainForm`):**
     - Top title bar ("PalmSid") + quick filter/search trigger.
     - Scrollable `ListType` (`160x126`) showing all note titles.
     - Bottom bar (`y=146`): `[New]` button, `[Find]` button, and note count indicator.
   - **Note View/Edit Form (`NoteForm`):**
     - Editable `FieldType` for Note Title at the top (`y=16, height=14`) with a separator line.
     - Scrollable multi-line `FieldType` (`y=32, height=110`, max chars `4096` for IIIxe stability) with vertical scrollbar (`ScrollBarType`).
     - Bottom bar (`y=146`): `[Done]` button (saves & returns to list), `[Link]` button, and `[Back]` button (pops navigation history stack).

3. **Wikilink Parsing & Navigation (`src/engine.c` + `src/main.c`):**
   - Remember endianness: 68k is **big-endian** and ARM PNO is **little-endian**. Avoid unaligned pointer casts in `src/engine.c`.
   - When the user taps `[Link]` in `NoteForm`:
     - Check if the cursor is currently inside `[[...]]` in the body field, OR scan the current note for all `[[Note Title]]` tokens and display a popup list of outgoing links.
     - When a link target is selected:
       1. Save the current note and push its record index onto an in-memory navigation history stack (depth 16).
       2. Search `PalmSidDB` for a note matching that title (case-insensitive).
       3. If found, open it immediately in `NoteForm`.
       4. If not found, prompt with a Palm OS `FrmAlert` ("Create note 'Title'?")—if confirmed, create the new record and open it.

Compile with `make` and fix any compiler warnings or resource layout overlaps.

### Source: @prompt2.md (verbatim)

Now build the desktop sync tool (`sync/palmsid_sync.py`) in Python 3 (standard library only, zero external pip dependencies) to synchronize a local desktop Obsidian vault folder with `PalmSidDB.pdb`.

### Requirements:
1. **Pure-Python `.pdb` Reader & Writer:**
   - Implement binary serialization and deserialization for the Palm Database (`.pdb`) file format (78-byte PDB header, 8-byte record entry headers, big-endian `struct` packing, CreatorID `'PlmS'`, Type `'DATA'`).
   - Each record unpacks to `(title, body)` matching `[title]\0[body]\0` and converts line endings cleanly between Palm OS (`\n`) and desktop (`\r\n` or `\n`).
   - Ensure records are written back sorted alphabetically by `title` so the Palm app's `DmQuickSort` order remains intact.

2. **Two-Way Sync Logic (`--vault /path/to/vault --pdb /path/to/PalmSidDB.pdb`):**
   - Maintain a lightweight `.palmsid_state.json` manifest in the sync folder tracking note hashes and timestamps from the last sync to detect:
     - Notes modified/created on the Palm since last sync -> write/update `<Title>.md` in the Obsidian vault.
     - Notes modified/created in the Obsidian vault since last sync -> pack into `PalmSidDB.pdb`.
     - Conflict handling: if both sides changed since last sync, keep the desktop `.md` file and save the Palm version as `<Title> (Palm Conflict).md` so zero data is ever lost.
   - Ignore Obsidian hidden folders (`.obsidian/`, `.trash/`) and enforce the 4,096-byte per-note safety limit when packing for the Palm IIIxe (truncating with a warning rather than corrupting the `.pdb`).

3. **HotSync / `pilot-xfer` Wrapper (`sync/sync.sh`):**
   - Create a convenience wrapper script that pulls `PalmSidDB.pdb` from the Palm via `pilot-xfer` (or reads from a local HotSync backup directory), runs `palmsid_sync.py`, and pushes the updated `PalmSidDB.pdb` back to the Palm.

Write unit tests (`sync/test_sync.py`) verifying round-trip `.md` -> `.pdb` -> `.md` conversion and run them to confirm everything passes.

## Domain Concept Identification

### Existing Concepts (from codebase)

None. This is a greenfield repository, verified by exploration:

- Top level contains only `.git/`, `.opencode/`, `prompt1.md`, `prompt2.md`.
- No `src/`, `sync/`, `spdd/`, `Makefile`, `requirements.txt`, `.rcp`, `.c`, `.h`, `.py`, or `.sh` files exist anywhere.
- Git history has a single commit (`83d2dd7 Prompts`) tracking only the two prompt files.
- No migrations, schema definitions, ORM models, entity classes, or type definitions exist.
- No `spdd/prompt/` or `spdd/analysis/` directories exist; the only SPDD context is the workflow command definitions in `.opencode/commands/` (downstream `spdd-reasons-canvas.md` was read to align this output with its REASONS/Entities input expectations).

Consequence: all domain concepts below are new, and framework conventions must be inferred from the requirement text (classic Palm OS SDK C conventions on the device; Python 3 standard-library conventions on the desktop). No existing patterns, error formats, validation styles, or test conventions can be reused or preserved.

### New Concepts Required

**Device-side (Palm OS 3.5 / 68k):**

- **Note**: The core persisted business object; a single self-contained unit holding a title and Markdown body, created, edited, listed, deleted, and navigated to on the device.
- **PalmSidDB**: The note store/container, identified by creator/type/name, whose records are maintained in alphabetical title order; it is the sole on-device persistence boundary and the integration seam with the desktop tool.
- **NoteBody**: The bounded Markdown content of a note, constrained by device memory limits and a smaller per-note safety ceiling for IIIxe stability.
- **Wikilink**: A reference token embedded in a note body that names a target by title; it expresses an outgoing relationship between notes regardless of whether the target exists yet.
- **OutgoingLinkSet**: The collection of wikilinks discovered within one note, surfaced as the link-selection choices when no cursor-position link is active.
- **NavigationHistory**: A bounded, in-memory, LIFO trail of visited notes that provides "Back" semantics; it is transient session state, not persisted data.
- **NoteListForm**: The device's browsing surface, combining title listing, quick filtering/searching, note creation, and an aggregate note count.
- **NoteEditorForm**: The device's reading/editing surface, combining title editing, scrollable body editing, save-and-return, link invocation, and history-back.
- **CreateOnFollow**: The business behavior that turns a dangling wikilink into a new note after explicit user confirmation, unifying navigation and authoring.

**Desktop-side (Python 3 / stdlib):**

- **ObsidianVault**: The desktop-side collection of Markdown notes and hidden metadata folders; it is the user's authoring environment and the second authoritative copy of note content.
- **PdbCodec**: The binary contract implementation that translates between the PDB container and in-memory notes; it is the mirror of the device's record format and the only coupling point between the two deliverables.
- **StateManifest**: The persistent baseline of per-note hashes and timestamps from the last successful sync; it is the reference point that makes change detection and conflict detection possible.
- **SyncDecision**: The per-note reconciliation outcome (Palm-to-vault write, vault-to-PDB pack, conflict, or no change) derived from comparing both sides against the manifest.
- **ConflictArtifact**: A preserved desktop copy of the Palm's version of a note when both sides changed, embodying the zero-data-loss guarantee.
- **LineEndingNormalization**: The translation of newline conventions between Palm and desktop representations, required for byte-level round-trip fidelity.
- **SizeGuard**: The enforcement of the per-note byte ceiling when packing for the device, with a warning instead of file corruption.
- **HotSyncTransfer**: The device-transfer workflow that pulls the PDB from the device or a backup directory and pushes the reconciled PDB back.

**Conceptual relationships:**

- A Note is stored as a record inside PalmSidDB; PalmSidDB's ordering is defined by Note titles.
- A Wikilink belongs to a NoteBody and targets a Note title; the target Note may not yet exist.
- OutgoingLinkSet is derived from a NoteBody and feeds the link-selection interaction.
- NavigationHistory references Notes by record identity and drives NoteEditorForm transitions.
- NoteListForm and NoteEditorForm are the two device surfaces over the same Note store; CreateOnFollow bridges link navigation back into note creation.
- A vault Markdown file corresponds to a Note (mapped by title); the StateManifest references both the vault file and the packed record.
- SyncDecision is computed from PalmSidDB, ObsidianVault, and StateManifest together; ConflictArtifact and SizeGuard are possible outcomes/constraints of a SyncDecision.
- HotSyncTransfer moves PalmSidDB between device and desktop; PdbCodec is applied on the desktop side of that boundary.

**Ownership and lifecycle boundaries:**

- PalmSidDB is authoritative while on the device; ObsidianVault is authoritative while on the desktop; the StateManifest is derived coordination state that must survive across sync sessions.
- NavigationHistory lives and dies with the device session.
- ConflictArtifacts are created on the desktop and persist until a human resolves them — nothing in the requirement deletes or merges them automatically.
- Title is the cross-system logical identity: it drives on-device sort order, binary search, case-insensitive wikilink resolution, and desktop filename mapping. This single concept spans both halves of the system and is the highest-risk coupling point.

### Key Business Rules

- **One record per note**: each note is a single packed record composed of title and body with explicit terminators; no split or multi-record notes.
- **Title-ordered storage**: records remain alphabetically sorted by title so lookup can rely on binary search on the 16 MHz 68k.
- **Device resource envelope**: Palm OS 3.5, 160x160 display, 68k architecture, 32KB field limit, and a 4096-character body ceiling for IIIxe stability.
- **Architecture portability**: 68k is big-endian while ARM PNO is little-endian; the wikilink engine must not rely on unaligned pointer casts.
- **Bounded back-navigation**: following a link first saves the current note and pushes its record index onto a depth-16 in-memory stack; Back pops from that stack.
- **Case-insensitive link resolution**: wikilink targets are matched against note titles without regard to case.
- **Dangling-link creation**: an unresolved target triggers a confirmation alert; on confirmation a new record is created and opened.
- **Explicit desktop format contract**: PDB uses a 78-byte header and 8-byte record-entry headers with big-endian packing, creator `'PlmS'`, type `'DATA'`.
- **Byte-faithful conversion**: records unpack to title/body and line endings are converted cleanly in both directions.
- **Desktop preserves device order**: PDBs written back by the tool are re-sorted by title to preserve the device's binary-search assumption.
- **Three-way change detection**: Palm-side changes, vault-side changes, and both-changed are distinguished using the manifest baseline.
- **Zero-loss conflict policy**: when both sides changed, the desktop Markdown is kept and the Palm version is preserved as a separate conflict file.
- **Vault hygiene**: `.obsidian/` and `.trash/` are excluded from sync.
- **Device safety limit**: packing enforces the 4096-byte ceiling with a truncation warning rather than producing a corrupt PDB.
- **Dependency constraint**: the desktop tool uses only the Python 3 standard library.
- **Verifiability**: round-trip `.md` -> `.pdb` -> `.md` conversion is covered by unit tests that must pass.
- **Implicit rule to surface — title identity**: uniqueness and case normalization of titles are assumed by binary search, wikilink resolution, and vault filenames but are never stated.
- **Implicit rule to surface — change-detection source**: the packed record has no timestamp field, yet the manifest tracks timestamps; the authoritative time source for Palm-side changes is unspecified.
- **Implicit rule to surface — truncation semantics**: "truncating with a warning" coexists with "zero data is ever lost"; whether truncation is treated as a change, a conflict, or an accepted device-only divergence is undefined.

## Strategic Approach

### Solution Direction

- Treat this as a **greenfield, two-deliverable system joined by a single binary contract**. The device application and the desktop sync tool are built independently and never share code or runtime; the PDB layout, creator/type identity, and alphabetical title ordering are the shared integration contract. This keeps the 68k C world and the Python world decoupled while making format drift the primary thing to guard against.
- **Device direction**: a classic Palm OS event-driven C application with thin separation between data access, form/event handling, and link parsing/navigation. Records stay sorted so lookup is binary; mutable navigation state stays in memory only; all persistence goes through the custom PDB. UI work is bounded by the strict 160x160 coordinate budget and Palm OS 3.5 resource constraints.
- **Desktop direction**: a stdlib-only Python CLI organized around three concerns — the PDB codec, the manifest-based reconciliation engine, and the HotSync transfer wrapper — with the codec isolated so its round-trip behavior can be unit-tested independently of real devices.
- **General device data flow**: form event → form handler → data-access or link-engine operation → PDB record mutation → form refresh; link-follow adds parse → resolve → persist-and-push-history → open-or-create before the refresh.
- **General desktop data flow**: pull PDB → decode records → compare vault and manifest → derive per-note decisions → encode a sorted PDB and write vault/manifest updates → push PDB back.
- **Conventions to establish from scratch**: because nothing exists, this phase should feed the REASONS Canvas with newly defined naming, layering, error-handling, and test conventions for both stacks rather than attempting to preserve any existing style. The downstream prompt should also translate its generic layered-architecture template into device-appropriate terms (Palm OS form/event layer, data-access layer, link/engine layer) and Python-appropriate terms (CLI layer, codec layer, reconciliation layer, transfer layer).

### Key Design Decisions

- **Contract ownership — one documented PDB format spec mirrored in two languages**: trade-off is duplication of format knowledge versus tight runtime coupling. Recommend a single explicit format contract treated as the integration boundary, with the Python codec round-trip tests acting as the format's executable check. Rationale: no shared runtime exists between 68k C and Python, and the format is the only seam.
- **Title as logical identity**: trade-off is simplicity and alignment with wikilinks/filenames versus collisions and case ambiguity across case-insensitive device lookup and case-sensitive desktop filesystems. Recommend an explicit normalization rule and uniqueness enforcement as a prerequisite decision, plus a deterministic title-to-filename mapping, because every other concept depends on it.
- **Persist-before-navigate**: trade-off is data safety versus partial-write risk if persistence fails mid-transition. Recommend the order stated in the requirement (save, then push history, then resolve/open) with failure handling that leaves history unchanged if the save fails.
- **Sorted storage on both sides**: trade-off is per-write sorting cost versus fast lookup and cross-tool compatibility. Recommend maintaining sort order on device and re-sorting on desktop write, as required; any future change that breaks ordering silently breaks binary search.
- **Conflict policy — keep desktop, preserve Palm copy**: trade-off is manual merge burden versus the zero-data-loss guarantee. Recommend exactly as specified, with the conflict artifact made discoverable rather than silently accumulating.
- **Truncation under the size guard**: trade-off is device stability versus divergence between the shortened device note and the full desktop note. Recommend truncation with a prominent warning and an explicit rule for how the divergence is represented in the manifest, so a later sync does not mistake the shortened device body for an ordinary edit and overwrite the full desktop note.
- **Manifest as rebuildable coordination state**: trade-off is accurate delta detection versus vulnerability to missing/corrupt state on first run or after loss. Recommend defining first-run and manifest-loss behavior explicitly and treating the manifest as derived state, not as a second source of truth.
- **Strict dependency discipline**: Palm OS SDK only on device, Python standard library only on desktop. Recommend no exceptions, since the requirement states the zero-dependency property as a hard constraint and the test strategy must be self-contained.
- **Toolchain and verification prerequisites**: trade-off is implementation speed versus the ability to prove the `make`/warning-free and test-passing criteria. Recommend treating the Palm OS SDK/toolchain, resource compiler, and `pilot-xfer` availability as explicit prerequisites to resolve before design, since none are present in the repository.

### Alternatives Considered

- **Embedded relational storage on the device (e.g., SQLite)**: rejected — Palm OS 3.5 resource limits, the 32KB field constraint, and the explicit requirement for a custom PDB with sorted records and binary search.
- **Separate records for title and body**: rejected — the requirement mandates one packed record per note with title and body together.
- **Unsorted append with search-time linear scan**: rejected — contradicts the `DmQuickSort` ordering requirement and would degrade lookup on a 16 MHz 68k.
- **Third-party Python binary-parsing libraries**: rejected — the desktop tool must use only the standard library with zero external pip dependencies.
- **Overwriting the Palm version on conflict**: rejected — directly violates the zero-data-loss rule.
- **Persisting navigation history into the PDB**: rejected — the requirement defines it as an in-memory stack of depth 16; persistence adds storage cost and is not needed across sessions.
- **Case-sensitive wikilink resolution**: rejected — the requirement explicitly requires case-insensitive matching.
- **Silent truncation without a warning**: rejected — the requirement requires a warning and a non-corrupt PDB.

## Risk & Gap Analysis

### Requirement Ambiguities

- **Title uniqueness and identity**: nothing states whether two notes may share a title. Binary search, case-insensitive link resolution, and `<Title>.md` filenames all assume an unambiguous mapping. Needs a decision on uniqueness enforcement and on behavior when titles differ only by case.
- **Palm-side change detection source**: the manifest tracks hashes and timestamps, but the packed record format contains no timestamp. It is unclear whether device modification is inferred from record hashes, from the PDB file's modification time, or from some out-of-band metadata. This determines whether the sync can detect a Palm edit at all.
- **Manifest location and first run**: the manifest lives "in the sync folder," but its path relative to `--vault`, `--pdb`, and `sync/sync.sh` is undefined, as is behavior when the manifest is absent on a first run or lost.
- **Truncation versus zero data loss**: a note over 4096 bytes is truncated on the Palm with a warning, but the requirement also promises zero data loss. Whether the truncation is a transient device-only view, a recorded conflict, or an accepted divergence is unspecified.
- **Conflict artifact collisions**: naming `<Title> (Palm Conflict).md` does not define what happens on repeated conflicts for the same title, or if such a file already exists; nor how the user learns a conflict occurred.
- **Rename and delete propagation**: no rule covers renaming a note title, deleting a note on either side, or propagating those operations across device/vault/manifest.
- **Wikilink token semantics**: detection rules for incomplete brackets, nested brackets, multiple `[[...]]` occurrences, whitespace in titles, popup ordering, and whether the cursor-position check takes precedence over the full-note scan are unspecified.
- **Size-limit interpretation**: the relationship between the 32KB Palm OS field limit and the 4096-character body cap is not stated, and whether the 4096-byte packing limit is counted in bytes or characters (relevant for multibyte Markdown) is ambiguous.
- **Device toolchain and build contract**: the requirement says compile with `make`, but the repository has no Makefile, Palm OS SDK, resource compiler, or 68k toolchain. Target names, SDK paths, and device/emulator targets are undefined.
- **Transfer configuration**: `pilot-xfer` command shape, device name, local backup directory path, and failure behavior are undefined; the shell wrapper has no specified interface beyond its purpose.
- **Filter/search semantics**: the quick filter trigger's matching rules (substring, case sensitivity, prefix) and whether the note count reflects all notes or filtered notes are unspecified.
- **Back-stack boundary behavior**: behavior at an empty stack, at depth overflow beyond 16, and whether Back discards or saves unsaved title/body edits is unspecified.

### Edge Cases

- Empty title or empty body notes — affects record validity, sort order, and vault filename generation.
- Titles containing path separators, null bytes, or filesystem-invalid characters — desktop filename mapping could fail or escape the vault.
- Two notes whose titles differ only by case — breaks case-insensitive resolution and may collide on case-insensitive filesystems.
- Duplicate conflict artifacts for repeated conflicts on the same title — risk of overwriting or unresolvable ambiguity.
- Both sides changed but one side deleted the note — no stated rule for delete-versus-edit conflicts.
- A note whose encoded body crosses the 4096-byte boundary with multibyte characters — byte-versus-character counting changes the result.
- Mixed or missing line endings in Markdown files — round-trip fidelity depends on a defined normalization rule, including trailing newlines.
- Hidden folders with different casing or nested hidden directories — the ignore rule names only `.obsidian/` and `.trash/`.
- PDB header corruption or record-count mismatch — codec must fail safely rather than corrupt data.
- `DmResizeRecord` failure under 68k heap fragmentation — updating a note in place may be impossible when growing.
- PDB storage exhaustion when creating a note from a dangling link — the create-on-follow flow must handle a full database.
- Navigation cycles/self-links and stack overflow at depth 16 — need defined behavior for dropping oldest entries or refusing navigation.
- HotSync pull/push failure after a partial sync — the manifest and PDB could be left inconsistent.

### Technical Risks

- **No build or test infrastructure exists**: no Makefile, SDK, resource compiler, emulator, or test harness is present. Impact: the "compiles with no warnings" and "tests pass" criteria cannot currently be verified. Mitigation direction: treat toolchain and build targets as explicit upstream decisions and make verification prerequisites part of the design phase.
- **Endianness and alignment across device builds**: 68k big-endian versus ARM PNO little-endian, combined with the warning about unaligned pointer casts in the link engine. Impact: subtle memory corruption or misparsed wikilinks. Mitigation direction: define the format and parsing strictly at the byte level and avoid pointer casts on packed data.
- **68k memory pressure**: 32KB field limit, 4096-character body cap, and `DmResizeRecord` growth. Impact: record updates can fail or fragment the database. Mitigation direction: enforce size guards before mutation and define explicit failure paths.
- **Binary-search correctness depends on global discipline**: any unsorted write from either side silently breaks title lookup. Impact: intermittent missing notes. Mitigation direction: make title-order preservation an invariant enforced by both the device data layer and the desktop writer.
- **Change detection without device timestamps**: the manifest needs timestamps but records have none. Impact: Palm-originated edits may be undetectable or mis-attributed. Mitigation direction: resolve the authoritative time/hash source before detailed design.
- **Clock and metadata skew**: desktop file mtimes versus device/PDB times may not be comparable. Impact: false conflicts or missed syncs. Mitigation direction: prefer content hashes for change detection with time as a secondary hint, pending the decision above.
- **Zero-dependency constraint on Python**: all PDB parsing, hashing, and state persistence must be hand-rolled. Impact: more custom code and a larger correctness burden. Mitigation direction: isolate the codec behind unit-tested round-trip behavior.
- **No existing tests or conventions**: every test pattern must be introduced. Impact: higher chance of unverified edge cases. Mitigation direction: make round-trip and conflict scenarios first-class test targets in the downstream prompt.

### Acceptance Criteria Coverage

| AC# | Description | Addressable? | Gaps/Notes |
|-----|-------------|--------------|------------|
| AC-P1-1 | Custom PDB (`'PlmS'`/`'DATA'`/`"PalmSidDB"`), single packed record per note, `DmQuickSort` title ordering, and list/load/save-resize/create/delete operations | Partial | All functions are conceptually addressable, but title uniqueness, growth-failure behavior, and the absent toolchain are unresolved. |
| AC-P1-2 | `MainForm` at strict 160x160: title bar + filter trigger, scrollable 160x126 title list, bottom bar at y=146 with New/Find/count | Yes | Filter semantics and whether count reflects filtered notes need definition; layout must be validated by a resource compiler that is not yet present. |
| AC-P1-3 | `NoteForm`: title field y=16 h=14 with separator, scrollable body field y=32 h=110 capped at 4096 with scrollbar, bottom bar at y=146 with Done/Link/Back | Yes | Coordinate budget is fully specified; unsaved-edit behavior on Back and Done is unspecified. |
| AC-P1-4 | Wikilink engine: endianness awareness and no unaligned casts; `[Link]` detects cursor-position link or shows popup of all outgoing links | Partial | Token-detection semantics, popup ordering, and precedence between the two detection modes are undefined. |
| AC-P1-5 | Link selection: save + push depth-16 history, case-insensitive title search, open if found, `FrmAlert` create-on-confirm if not found | Partial | Title uniqueness/case normalization, stack overflow, and full-database handling are undefined. |
| AC-P1-6 | `make` succeeds with no compiler warnings or resource layout overlaps | Partial | No Makefile, SDK, resource compiler, or toolchain exists in the repository; verification is currently impossible. |
| AC-P2-1 | Pure-Python PDB reader/writer: 78-byte header, 8-byte entries, big-endian packing, `(title, body)` unpack, line-ending conversion, alphabetical write-back | Yes | Fully specified; byte-versus-character counting for the size cap should be aligned with AC-P2-3. |
| AC-P2-2 | Two-way sync via `--vault`/`--pdb` with `.palmsid_state.json` hashes/timestamps, both direction detection, and keep-desktop plus `<Title> (Palm Conflict).md` conflict policy | Partial | Timestamp source for Palm changes, manifest location/first-run behavior, conflict filename collisions, and rename/delete propagation are undefined. |
| AC-P2-3 | Ignore `.obsidian/` and `.trash/`; enforce 4096-byte packing limit with truncation warning and no PDB corruption | Partial | Truncation-versus-zero-data-loss contradiction and hidden-folder casing/nesting are unresolved. |
| AC-P2-4 | `sync/sync.sh` wrapper: pull via `pilot-xfer` or backup directory, run sync, push PDB back | Yes | Purpose is clear; exact command shape, paths, and failure semantics need definition during design. |
| AC-P2-5 | `sync/test_sync.py` unit tests for `.md` -> `.pdb` -> `.md` round trip, run and passing | Yes | Fully addressable; test framework must be Python `unittest` from the standard library to respect the zero-dependency rule. |

Coverage summary: 11/11 ACs assessed — 7 fully addressable, 4 partial. No AC is unaddressable, but none of the partial ones should be finalized without the corresponding ambiguity being resolved.

Total surfaced items: 12 ambiguities + 12 edge cases + 8 technical risks = 32 open questions/risks.
