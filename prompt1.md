Now implement the core note-taking and [[wikilink]] engine in PalmSid while strictly obeying the Palm OS 3.5 (160x160, 68k, 4,096-byte body) constraints.

### Requirements

1. **Database Layer (`src/db.c`):**
   - Use a custom Palm Database (`CreatorID`: `'PlmS'`, `Type`: `'DATA'`, Name: `"PalmSidDB"`). Store each note as one packed record: `[title]\0[body]\0`.
   - Keep records sorted by canonical title with `DmQuickSort`; use the same canonicalization for sort, binary search, duplicate checks, and wikilink resolution.
   - Canonicalization: trim/collapse ASCII whitespace, lowercase ASCII `A-Z`, drop other control characters, preserve high bytes; title uniqueness is case-insensitive but original casing is preserved for display.
   - Provide list/load/save/create/delete APIs. Save in place with `DmGetRecord` / `DmResizeRecord` / `DmReleaseRecord`; implement a title change as delete-plus-create so the sync boundary can reconcile it.
   - Never write directly into storage-heap records with `MemMove`; use `DmWrite` / `DmSet` on a locked record handle.
   - Accept records whose body is a 4,096-byte truncated preview written by desktop sync; treat it as a device view and let desktop conflict handling resolve Palm edits.

2. **UI Forms (`src/app.rcp` & `src/main.c`) — Strictly 160x160:**
   - `MainForm`: title band with a Filter/Search trigger, a `ListType` at (0,16,160,126), and a bottom bar with New, Find, and count indicator. The list scrollbar is inset at (152,20,7,110) so its arrows stay clear of the title band and bottom bar, is hidden when all matches fit, and the list area is erased before a clipped redraw so selection highlighting never leaves artifacts under the scrollbar. Hardware up/down scroll keys move the top item and selection together; Palm OS 3.5 has no `LstGetTopItem()`, so track the top item explicitly.
   - Filter/Find share one dialog with a text field and Clear / OK / Cancel. Apply applies a canonical substring match against both title and body; Find also opens the first match; Cancel leaves the active filter unchanged; Clear deactivates the filter and shows all notes. While a filter is active, the title-band trigger reads `Clear` and the count reads `matched/total`.
   - `NoteForm`: editable title at y=16, separator, multi-line body at y=32 with scrollbar, and bottom bar with Done, Link, Back. Use `FrmSetFocus`, not `FldGrabFocus`. Detach a field's text handle with `FldSetTextHandle(fieldP, NULL)` before resizing/writing it, then reattach and recalculate.
   - Wire the hardware Menu button through `MenuHandleEvent`. Provide a `Note` menu with `Delete Note` (confirmation, then remove the record; from `NoteForm` return to the list, from `MainForm` delete the selected list row and refresh in place) and `About`.
   - Modal dialogs created with `FrmInitForm` + `FrmDoDialog` do not receive `frmOpenEvent`: initialize and set controls before `FrmDoDialog`, let `FrmDoDialog` draw and restore the screen, read the returned button ID, and delete the form afterward. Do not call `FrmDrawForm()` before `FrmDoDialog()` or `FrmReturnToForm()` from their handlers.

3. **Wikilink Parsing & Navigation (`src/engine.c` + `src/main.c`):**
   - Keep 68k big-endian/ARM little-endian concerns explicit; avoid unaligned pointer casts in `src/engine.c`.
   - When Link is pressed: follow the link under the cursor, or follow the sole `[[Note Title]]` token, or show a `LinkForm` list of up to 32 outgoing links with Open/Cancel.
   - Before following a link, save the current note, push its canonical title onto a depth-16 history stack, resolve the target by canonical title, open it if found, otherwise prompt `Create note 'Title'?` and create it on confirmation. Copy the target into a local buffer before saving, because save routines overwrite global title buffers.
   - Back re-resolves stored titles and skips entries whose notes no longer exist.

4. **Build & Verification Contract (`Makefile`, `tools/check_layout.py`, `tests/host/`):**
   - Provide configurable `PALMOS_SDK`, `PILRC`, `BUILD_DIR`, `PILOT_XFER`, `PILOT_PORT`, and `EMULATOR` variables (default emulator `pose64`), with explicit `build`, `resources`, `test`, `check`, `install`, and `emulate`/`run` targets. The emulator target loads the built PRC with `pose64 -load_apps ... -run_app PalmSid` and accepts `ROM_IMAGE` and `EMU_ARGS`.
   - Compile with `-Wall -Werror -Wstrict-prototypes -Wmissing-prototypes`; fail on any warning, any `pilrc` warning/error, and any resource overlap or out-of-bounds object. Enforce 160x160 layout in `tools/check_layout.py`.
   - Provide stdlib C host tests for the engine in `tests/host/test_engine.c` with a minimal `tests/host/PalmOS.h`; `make check` runs `build` and `test`.
   - Final verification is `make clean && make check`.
