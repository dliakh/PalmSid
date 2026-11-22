Now build the desktop sync tool (`sync/palmsid_sync.py`) in Python 3 (standard library only, zero external pip dependencies) to synchronize a local desktop Obsidian vault folder with `PalmSidDB.pdb`, matching the device app implemented by prompt1.

### Requirements

1. **Pure-Python `.pdb` Reader & Writer:**
   - Implement binary serialization and deserialization for the Palm Database (`.pdb`) format: 78-byte PDB header, 8-byte record entries, big-endian `struct` packing, `CreatorID` `'PlmS'`, `Type` `'DATA'`, Name `"PalmSidDB"`.
   - Each record unpacks to `(title, body)` matching `[title]\0[body]\0`; convert line endings cleanly between Palm OS (`\n`) and desktop (`\n` or `\r\n`). Enforce title `<=80` bytes and encoded body `<=4096` bytes.
   - Write records sorted by the device's canonical title order so `DmQuickSort` order remains intact. Canonicalization must match the device: trim/collapse ASCII whitespace, lowercase ASCII `A-Z`, drop other control characters, preserve high bytes. Titles are unique case-insensitively while original casing is preserved for display.

2. **Two-Way Sync Logic (`--vault /path/to/vault --pdb /path/to/PalmSidDB.pdb`):**
   - Maintain `.palmsid_state.json` in the sync folder with content hashes for every note and vault-file timestamps as diagnostic metadata only. The packed record has no per-note timestamp, so detect every change by hash.
   - Notes modified/created on the Palm since last sync update `<Title>.md` in the vault; notes modified/created in the vault since last sync are packed into the PDB.
   - If both sides changed, keep the desktop `.md` and save the Palm version as `<Title> (Palm Conflict).md` so zero data is lost.
   - Record tombstones in the manifest and propagate deletions as trash artifacts rather than hard deletes. Treat a title change as delete-plus-create; the device deletes notes through its Note menu.
   - Ignore Obsidian hidden folders (`.obsidian/`, `.trash/`). Notes whose encoded body exceeds 4096 bytes are packed as truncated previews, marked `truncated` in the manifest, with a warning and no PDB corruption.
   - For a `truncated` record, never overwrite the full desktop `.md` on a Palm-only change; save any Palm edit to a conflict file so the desktop body remains authoritative.
   - Derive vault filenames from a normalized slug with collision suffixes; reject/strip path separators, `..`, and control characters, and assert the resolved path stays under the vault root before every write.

3. **HotSync / `pilot-xfer` Wrapper (`sync/sync.sh`):**
   - Provide a wrapper that pulls `PalmSidDB.pdb` via `pilot-xfer` (or a local HotSync backup directory), runs `palmsid_sync.py`, and pushes the updated PDB back. Assume the device app installs with `make install`.

4. **Tests:**
   - Write `sync/test_sync.py` using stdlib `unittest`, covering round-trip `.md` -> `.pdb` -> `.md`, both-changed conflicts, Palm-only and vault-only changes, delete tombstones, oversized/truncated notes, and traversal titles. Run it and require all tests to pass.
