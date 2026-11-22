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

