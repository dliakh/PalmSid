Now build the desktop sync tool (`sync/palmsid_sync.py`) in Python 3 (standard library only, zero external pip dependencies) to synchronize a local desktop Obsidian vault folder with `PalmSidDB.pdb`, matching the device app implemented by prompt1.

### Requirements

1. **Pure-Python `.pdb` Reader & Writer:**
   - Implement binary serialization and deserialization for the Palm Database (`.pdb`) format: 78-byte PDB header, 8-byte record entries, big-endian `struct` packing, `CreatorID` `'PlmS'`, `Type` `'DATA'`, Name `"PalmSidDB"`.
   - Each record unpacks to `(title, body, category)` where the bytes are still `[title]\0[body]\0`; the category is the low 4 bits of the PDB record entry attributes and maps through the database AppInfo `AppInfoType.categoryLabels`. Convert line endings cleanly between Palm OS (`\n`) and desktop (`\n` or `\r\n`). Enforce title `<=80` bytes and encoded body `<=4096` bytes.
   - Read and write the PDB header schema version and the AppInfo extension guard used by the device app. Header version `0` is legacy (no categories); version `1` is current. The AppInfo block starts with the 276-byte `AppInfoType`, then an 8-byte extension: magic `'PS01'` (`0x50533031`) at offset 276, big-endian UInt16 version `1` at offset 280, and UInt16 reserved `0` at offset 282. Reject newer unsupported versions or bad/mismatched guards without overwriting; accept legacy databases by assigning `Unfiled`.
   - Write records sorted by the device's canonical title order so `DmQuickSort` order remains intact. Canonicalization must match the device: trim/collapse ASCII whitespace, lowercase ASCII `A-Z`, drop other control characters, preserve high bytes. Titles are unique case-insensitively across all categories while original casing is preserved for display.

2. **Two-Way Sync Logic (`--vault /path/to/vault --pdb /path/to/PalmSidDB.pdb`):**
   - Maintain `.palmsid_state.json` in the sync folder with content hashes for every note and vault-file timestamps as diagnostic metadata only. The packed record has no per-note timestamp, so detect every change by hash.
   - Notes modified/created on the Palm since last sync update `<Title>.md` in the vault; notes modified/created in the vault since last sync are packed into the PDB.
   - Categories are tags/views over the flat note namespace, not folders or separate namespaces. Represent a note's category as YAML frontmatter such as `palmsid_category: Work`; `Unfiled` may be omitted or stored explicitly. Never use category folders for uniqueness, and never create two notes with the same canonical title in different categories.
   - If both sides changed, keep the desktop `.md` and save the Palm version as `<Title> (Palm Conflict).md` so zero data is lost.
   - Record tombstones in the manifest and propagate deletions as trash artifacts rather than hard deletes. Treat a title change as delete-plus-create; the device deletes notes through its Note menu.
   - Ignore Obsidian hidden folders (`.obsidian/`, `.trash/`). Notes whose encoded body exceeds 4096 bytes are packed as truncated previews, marked `truncated` in the manifest, with a warning and no PDB corruption.
   - For a `truncated` record, never overwrite the full desktop `.md` on a Palm-only change; save any Palm edit to a conflict file so the desktop body remains authoritative.
   - Derive vault filenames from a normalized slug with collision suffixes; reject/strip path separators, `..`, and control characters, and assert the resolved path stays under the vault root before every write.

3. **HotSync / `pilot-xfer` Wrapper (`sync/sync.sh`):**
   - Provide a wrapper that pulls `PalmSidDB.pdb` via `pilot-xfer` (or a local HotSync backup directory), runs `palmsid_sync.py`, and pushes the updated PDB back. Assume the device app installs with `make install`.

4. **Tests:**
   - Write `sync/test_sync.py` using stdlib `unittest`, covering round-trip `.md` -> `.pdb` -> `.md`, category/frontmatter round-trip, legacy no-category databases, both-changed conflicts, Palm-only and vault-only changes, delete tombstones, oversized/truncated notes, unsupported schema versions, and traversal titles. Run it and require all tests to pass.

5. **Schema Compatibility & Migration:**
   - Follow the device app's versioning contract. The sync tool must be able to read the current schema, accept explicitly supported older schemas, and refuse schemas it does not understand without writing a single byte back.
   - When accepting an older database, normalize it in memory only: initialize categories, map records without category attributes to `Unfiled`, and preserve title/body bytes. Any version bump performed by the sync tool must be deterministic and must not silently discard unknown data.
   - Chosen compatibility procedure: understand header versions 0 and 1 only. Read legacy version 0 databases, normalize them in memory to version 1, and write version 1 deterministically. Refuse any other version, bad guard, or header/AppInfo mismatch before touching the vault or PDB; print an error and require a manual backup and explicit migration. The device app now self-heals missing/corrupt/mismatched AppInfo for supported header versions; the sync tool deliberately stays strict and does not recreate AppInfo, so launch the repaired database once on the device before syncing. Never quarantine, wipe, or recreate an unknown database implicitly.
