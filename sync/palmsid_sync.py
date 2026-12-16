#!/usr/bin/env python3
"""PalmSid to Obsidian sync policy and command-line entry point.

The PDB codec, vault I/O and state manifest live in sibling modules; this
module keeps the public ``palmsid_sync`` API stable by re-exporting them.
"""

import argparse
import json
import os
import sys
import uuid
from datetime import datetime, timezone
from dataclasses import dataclass, field
from pathlib import Path

from palmsid_pdb import *  # noqa: F401,F403 - public API re-export
from palmsid_vault import *  # noqa: F401,F403 - public API re-export
from palmsid_state import *  # noqa: F401,F403 - public API re-export


@dataclass
class SyncResult:
    vault_writes: int = 0
    pdb_writes: int = 0
    conflicts: int = 0
    trash_writes: int = 0
    warnings: list = field(default_factory=list)


def pdb_note_from_vault(vault_note):
    return vault_note.fit_to_storage()


def plan_conflict_note(vault, note, used_filenames, used_keys, pending, result):
    filename, conflict = conflict_note(vault, note, used_filenames, used_keys)
    pending.append(("note", filename, conflict))
    result.conflicts += 1
    return filename


def apply_vault_ops(vault, pending, result):
    """Apply staged vault mutations once state and PDB are committed."""
    for op in pending:
        if op[0] == "note":
            write_vault_note(vault, op[1], op[2], result)
        elif op[0] == "trash":
            write_trash_artifact(vault, op[1], op[2], op[3], result)
        elif op[0] == "remove":
            path = safe_vault_path(vault, op[1])
            if path.is_file():
                path.unlink()


def sync(vault, pdb_path, state_path):
    vault_notes, vault_paths = scan_vault(vault)
    state = load_state(state_path)
    if not pdb_path.exists() and state["notes"]:
        raise SyncError("database file is missing: %s" % pdb_path)
    document = read_pdb(pdb_path) if pdb_path.exists() else PdbDocument()
    prior_seed = (state.get("pdb") or {}).get("unique_id_seed")
    highest_uid = max((meta.uid for meta in document.records.values()), default=0)
    database_seed = max(document.header.unique_id_seed,
                        highest_uid + 1 if highest_uid else 0)
    if prior_seed is not None and database_seed < prior_seed:
        raise SyncError(
            "database %s looks older than the last sync (seed %d < %d); refusing "
            "to modify the vault. Remove %s to import it as a new database."
            % (pdb_path, database_seed, prior_seed, state_path))
    palm_notes = {note.key: note for note in document.notes}
    state_notes = state["notes"]
    result = SyncResult()
    used_filenames = dict(vault_paths)
    for entry in state_notes.values():
        filename = entry.get("filename")
        if filename and filename not in used_filenames:
            used_filenames[filename] = None
    output_notes = {key: note.clone() for key, note in palm_notes.items()}
    display_digests = {}
    next_state = {}
    pending = []
    keys = sorted(set(palm_notes) | set(vault_notes) | set(state_notes))
    used_keys = set(keys)

    for key in keys:
        palm = palm_notes.get(key)
        vault_note = vault_notes.get(key)
        baseline = state_notes.get(key)
        revived = baseline is not None and baseline.get("tombstone")
        if revived:
            baseline = None
        if palm is None and vault_note is None:
            if key in state_notes:
                next_state[key] = dict(state_notes[key])
            continue
        palm_digest = record_hash(palm) if palm is not None else None
        vault_digest = content_hash(vault_note) if vault_note is not None else None
        baseline_record = baseline.get("record_hash") if baseline else None
        baseline_content = baseline.get("content_hash") if baseline else None
        palm_changed = palm is not None and (baseline is None or palm_digest != baseline_record)
        vault_changed = vault_note is not None and (baseline is None or vault_digest != baseline_content)
        if palm is not None and vault_note is not None and palm_digest == vault_digest:
            palm_changed = False
            vault_changed = False

        if palm is not None and vault_note is not None:
            filename = vault_note.filename or (baseline or {}).get("filename") or \
                choose_filename(vault, vault_note.title, used_filenames)
            vault_note.filename = filename
            used_filenames[filename] = key
            active = palm.clone()
            active.filename = filename
            if palm_changed and vault_changed:
                plan_conflict_note(vault, palm, used_filenames, used_keys, pending, result)
                result.warnings.append("both sides changed %r; desktop kept and Palm conflict saved" % palm.title)
                active = pdb_note_from_vault(vault_note)
                active.filename = filename
                display_digest = vault_digest
            elif palm_changed:
                was_truncated = bool((baseline or {}).get("truncated") or palm.truncated)
                if was_truncated:
                    plan_conflict_note(vault, palm, used_filenames, used_keys, pending, result)
                    result.warnings.append("Palm edit of truncated %r saved as a conflict" % palm.title)
                    display_digest = baseline_content or vault_digest
                    active.truncated = was_truncated
                else:
                    pending.append(("note", filename, palm.clone()))
                    active = palm.clone()
                    active.filename = filename
                    display_digest = palm_digest
            else:
                if vault_changed:
                    active = pdb_note_from_vault(vault_note)
                    active.filename = filename
                else:
                    active.filename = filename
                display_digest = vault_digest
            output_notes[key] = active
            display_digests[key] = display_digest
            next_state[key] = note_state(active, vault, display_digest)
            next_state[key]["record_hash"] = record_hash(active)
            next_state[key]["content_hash"] = display_digest
            next_state[key]["truncated"] = bool(active.truncated)
        elif palm is not None:
            if baseline and not revived:
                text = source_text_for_note(vault, palm) or render_note_text(palm)
                pending.append(("trash", (baseline.get("filename") or "note"), text,
                                "vault-deleted"))
                output_notes.pop(key, None)
                next_state[key] = dict(baseline)
                next_state[key]["tombstone"] = "vault"
            else:
                filename = baseline.get("filename") if baseline else None
                if not filename or filename in used_filenames:
                    filename = choose_filename(vault, palm.title, used_filenames)
                palm.filename = filename
                used_filenames[filename] = key
                pending.append(("note", filename, palm.clone()))
                output_notes[key].filename = filename
                display_digests[key] = palm_digest
                next_state[key] = note_state(palm, vault, palm_digest)
        else:
            if baseline and not revived:
                source_name = vault_note.filename or baseline.get("filename") or "note"
                text = render_note_text(vault_note, source_text_for_note(vault, vault_note))
                pending.append(("trash", source_name, text, "palm-deleted"))
                pending.append(("remove", source_name))
                output_notes.pop(key, None)
                next_state[key] = dict(baseline)
                next_state[key]["tombstone"] = "palm"
            else:
                filename = vault_note.filename
                used_filenames[filename] = key
                active = pdb_note_from_vault(vault_note)
                active.filename = filename
                output_notes[key] = active
                display_digests[key] = vault_digest
                next_state[key] = note_state(active, vault, vault_digest)
                next_state[key]["record_hash"] = record_hash(active)
                next_state[key]["content_hash"] = vault_digest
                next_state[key]["truncated"] = bool(active.truncated)

    for key, entry in state_notes.items():
        if key not in next_state and entry.get("tombstone"):
            next_state[key] = dict(entry)

    planned_notes = list(output_notes.values())
    for note in planned_notes:
        note.validate()
    build_category_table(document.categories, planned_notes)
    next_seed = prepare_record_ids(planned_notes, document.records,
                                   document.header.unique_id_seed)

    state["notes"] = next_state
    state["pdb"] = {"unique_id_seed": next_seed}
    save_state(state_path, state)

    if result.warnings:
        result.warnings.sort()
    wrote_pdb = write_pdb(pdb_path, document, list(output_notes.values()))
    result.pdb_writes = 1 if wrote_pdb else 0
    apply_vault_ops(vault, pending, result)
    return result


def build_parser():
    parser = argparse.ArgumentParser(description="Sync a PalmSid PDB with an Obsidian vault")
    parser.add_argument("--vault", required=True, type=Path, help="Obsidian vault directory")
    parser.add_argument("--pdb", required=True, type=Path, help="path to PalmSidDB.pdb")
    parser.add_argument("--state", type=Path, help="path to .palmsid_state.json")
    parser.add_argument("--run-id", help="run identifier for structured logging")
    parser.add_argument("--log", type=Path, help="append a JSON event to this log")
    return parser


def _utc_now():
    return datetime.now(timezone.utc).isoformat().replace("+00:00", "Z")


def _append_log(log_path, event):
    if log_path is None:
        return
    log_path = Path(log_path)
    log_path.parent.mkdir(parents=True, exist_ok=True)
    with log_path.open("a", encoding="utf-8") as handle:
        handle.write(json.dumps(event, sort_keys=True) + "\n")


def main(argv=None):
    args = build_parser().parse_args(argv)
    state_path = args.state or args.pdb.parent / ".palmsid_state.json"
    run_id = args.run_id or os.environ.get("PALMSID_RUN_ID") or uuid.uuid4().hex
    try:
        result = sync(args.vault, args.pdb, state_path)
    except (SyncError, OSError, UnicodeError) as exc:
        _append_log(args.log, {
            "ts": _utc_now(),
            "run_id": run_id,
            "component": "sync",
            "outcome": "error",
            "vault": str(args.vault),
            "pdb": str(args.pdb),
            "error_type": type(exc).__name__,
            "error": str(exc),
        })
        print("palmsid_sync: " + str(exc), file=sys.stderr)
        return 1
    _append_log(args.log, {
        "ts": _utc_now(),
        "run_id": run_id,
        "component": "sync",
        "outcome": "ok",
        "vault": str(args.vault),
        "pdb": str(args.pdb),
        "vault_writes": result.vault_writes,
        "pdb_writes": result.pdb_writes,
        "conflicts": result.conflicts,
        "trash_writes": result.trash_writes,
        "warnings": list(result.warnings),
    })
    print("vault writes: %d" % result.vault_writes)
    print("pdb writes: %d" % result.pdb_writes)
    print("conflicts: %d" % result.conflicts)
    print("trash artifacts: %d" % result.trash_writes)
    for warning in result.warnings:
        print("warning: " + warning, file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
