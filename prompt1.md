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

