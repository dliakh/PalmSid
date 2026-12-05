#!/usr/bin/env python3
"""Sync state manifest: schema version, load/save and per-note entries."""

import json
import os
from pathlib import Path

from palmsid_pdb import SyncError, display_category, record_hash
from palmsid_vault import safe_vault_path

STATE_VERSION = 1

__all__ = ["STATE_VERSION", "empty_state", "load_state", "save_state", "note_state"]


def empty_state():
    return {"version": STATE_VERSION, "notes": {}}


def load_state(path):
    if not path.exists():
        return empty_state()
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as exc:
        raise SyncError("cannot read sync state: %s" % exc)
    if not isinstance(data, dict) or data.get("version") != STATE_VERSION:
        raise SyncError("unsupported sync state version")
    notes = data.get("notes")
    if not isinstance(notes, dict):
        raise SyncError("sync state notes must be an object")
    for key, entry in notes.items():
        if not isinstance(entry, dict):
            raise SyncError("invalid sync state entry for %s" % key)
    pdb = data.get("pdb")
    if pdb is not None and not isinstance(pdb, dict):
        raise SyncError("sync state pdb must be an object")
    return data


def save_state(path, state):
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".palmsid-tmp")
    text = json.dumps(state, indent=2, sort_keys=True, ensure_ascii=True) + "\n"
    temporary.write_text(text, encoding="utf-8")
    os.replace(str(temporary), str(path))


def note_state(note, vault_root, content_digest, tombstone=None):
    entry = {
        "title": note.title,
        "filename": note.filename,
        "category": display_category(note.category),
        "content_hash": content_digest,
        "record_hash": record_hash(note),
        "truncated": bool(note.truncated),
        "tombstone": tombstone,
        "mtime_ns": 0,
    }
    if note.filename and vault_root is not None:
        try:
            entry["mtime_ns"] = safe_vault_path(vault_root, note.filename).stat().st_mtime_ns
        except (OSError, SyncError):
            pass
    return entry
