#!/usr/bin/env python3
"""Obsidian vault I/O: frontmatter, rendering, paths and filenames.

Containment checks reject static symlinks that resolve outside the vault.
A concurrent local attacker able to modify the vault directory between
validation and filesystem syscalls is outside this tool's threat model.
"""

import errno
import json
import os
import re
import time
import unicodedata
from dataclasses import dataclass
from pathlib import Path

from palmsid_pdb import (
    Note,
    SyncError,
    TITLE_MAX,
    UNFILED,
    atomic_write,
    decode_text,
    display_category,
    encode_text,
    normalize_newlines,
    validate_category,
    validate_title,
)

FRONT_TITLE = "palmsid_title"
FRONT_CATEGORY = "palmsid_category"
FRONT_TRUNCATED = "palmsid_truncated"
FRONT_KEY_RE = re.compile(r"^([A-Za-z0-9_-]+):[ \t]*(.*)$")
SLUG_WS_RE = re.compile(r"\s+")
SLUG_MAX_CHARS = 80
# The longest generated filename suffix is a trash artifact:
# ".YYYYMMDD-HHMMSS.vault-deleted_9999.md" (38 bytes). Keep the slug
# within NAME_MAX (255 bytes) once that suffix is appended.
SLUG_MAX_BYTES = 255 - len(".YYYYMMDD-HHMMSS.vault-deleted_9999.md")

__all__ = [
    "FRONT_TITLE", "FRONT_CATEGORY", "FRONT_TRUNCATED", "FrontMatter",
    "format_front_value", "parse_front_matter", "render_note_text",
    "safe_vault_path", "slugify_title", "choose_filename",
    "choose_conflict_filename", "choose_conflict_title", "conflict_note",
    "scan_vault", "source_text_for_note", "write_vault_note",
    "write_trash_artifact",
]


@dataclass
class FrontMatter:
    values: dict
    lines: list
    body: str
    newline: str


def format_front_value(value):
    if value == "" or value != value.strip() or any(char in value for char in ":#\r\n"):
        return json.dumps(value, ensure_ascii=True)
    if value[0] in "-?:,[]{}#&*!|>'\"%@`~":
        return json.dumps(value, ensure_ascii=True)
    return value


def parse_front_matter(text):
    normalized = normalize_newlines(text)
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = normalized.split("\n")
    if not lines or lines[0] != "---":
        return FrontMatter({}, [], normalized, newline)
    end = None
    for index in range(1, len(lines)):
        if lines[index] == "---":
            end = index
            break
    if end is None:
        return FrontMatter({}, [], normalized, newline)
    values = {}
    front_lines = []
    for line in lines[1:end]:
        front_lines.append(line)
        match = FRONT_KEY_RE.match(line)
        if not match:
            continue
        key, value = match.group(1), match.group(2).strip()
        if len(value) >= 2 and value[0] == '"' and value[-1] == '"':
            try:
                value = json.loads(value)
            except ValueError:
                value = value[1:-1]
        elif len(value) >= 2 and value[0] == "'" and value[-1] == "'":
            value = value[1:-1].replace("''", "'")
        values[key] = value
    body = "\n".join(lines[end + 1:])
    return FrontMatter(values, front_lines, body, newline)


def render_note_text(note, existing_text=None):
    front = parse_front_matter(existing_text or "")
    values = dict(front.values)
    values[FRONT_TITLE] = note.title
    values[FRONT_CATEGORY] = display_category(note.category)
    values[FRONT_TRUNCATED] = "true" if note.truncated else "false"
    lines = []
    seen = set()
    for key in (FRONT_TITLE, FRONT_CATEGORY, FRONT_TRUNCATED):
        line = key + ": " + format_front_value(values[key])
        lines.append(line)
        seen.add(key)
    for line in front.lines:
        match = FRONT_KEY_RE.match(line)
        if match and match.group(1) in seen:
            continue
        lines.append(line)
    newline = front.newline
    body = normalize_newlines(note.body).replace("\n", newline)
    return newline.join(["---"] + lines + ["---", body])


def safe_vault_path(vault, relative):
    relative_path = Path(relative)
    if relative_path.is_absolute() or ".." in relative_path.parts:
        raise SyncError("unsafe vault path: %r" % relative)
    root = vault.resolve()
    candidate = vault.joinpath(relative_path).resolve()
    try:
        candidate.relative_to(root)
    except ValueError:
        raise SyncError("vault path escapes the vault root: %r" % relative)
    return candidate


def _truncate_utf8(text, max_bytes):
    parts = []
    used = 0
    for char in text:
        size = len(char.encode("utf-8"))
        if used + size > max_bytes:
            break
        parts.append(char)
        used += size
    return "".join(parts)


def slugify_title(title):
    value = unicodedata.normalize("NFKD", title)
    # Deny only desktop-unsafe characters and non-printable Unicode
    # (C1 controls, bidi/format controls, lone surrogates); *?"<>| are
    # legal on macOS/Linux and are kept until cross-platform Windows
    # vaults become a requirement.
    chars = []
    for char in value:
        code = ord(char)
        if code < 0x20 or code == 0x7F or char in "\\/:":
            continue
        if not char.isprintable():
            continue
        if char.isspace():
            chars.append(" ")
        else:
            chars.append(char)
    slug = SLUG_WS_RE.sub(" ", "".join(chars)).strip(" .")
    slug = slug[:SLUG_MAX_CHARS].strip(" .")
    slug = _truncate_utf8(slug, SLUG_MAX_BYTES).strip(" .")
    if not slug or slug in (".", ".."):
        slug = "note"
    return slug


def choose_filename(vault, title, used, suffix=None):
    base = slugify_title(title)
    if suffix:
        base = base + "_" + suffix
    candidate = base + ".md"
    counter = 2
    while candidate in used or safe_vault_path(vault, candidate).exists():
        candidate = base + "_" + str(counter) + ".md"
        counter += 1
    return candidate


def choose_conflict_filename(vault, title, used):
    base = slugify_title(title) + " (Palm Conflict)"
    candidate = base + ".md"
    counter = 2
    while candidate in used or safe_vault_path(vault, candidate).exists():
        candidate = base + " " + str(counter) + ".md"
        counter += 1
    return candidate


def choose_conflict_title(title, used_keys):
    suffix = " (Palm Conflict)"
    counter = 1
    while True:
        extra = "" if counter == 1 else " " + str(counter)
        room = TITLE_MAX - len(encode_text(suffix)) - len(encode_text(extra))
        base = decode_text(encode_text(title)[:room])
        candidate = base + suffix + extra
        key = validate_title(candidate)
        if key not in used_keys:
            return candidate
        counter += 1


def conflict_note(vault, note, used_filenames, used_keys):
    """Allocate a conflict filename and title without writing to the vault."""
    conflict_name = choose_conflict_filename(vault, note.title, used_filenames)
    conflict_note = note.clone()
    conflict_note.title = choose_conflict_title(note.title, used_keys)
    conflict_note.filename = conflict_name
    used_filenames[conflict_name] = conflict_note.key
    used_keys.add(conflict_note.key)
    return conflict_name, conflict_note


def scan_vault(vault):
    if not vault.is_dir():
        raise SyncError("vault directory does not exist: %s" % vault)
    notes = {}
    relative_paths = {}
    for path in sorted(vault.rglob("*.md")):
        relative = path.relative_to(vault)
        if any(part.startswith(".") for part in relative.parts[:-1]):
            continue
        relative_name = relative.as_posix()
        safe_vault_path(vault, relative_name)
        text = path.read_text(encoding="utf-8", errors="surrogateescape")
        front = parse_front_matter(text)
        title = front.values.get(FRONT_TITLE) or path.stem
        category = front.values.get(FRONT_CATEGORY) or UNFILED
        truncated_value = front.values.get(FRONT_TRUNCATED, "false").strip().lower()
        truncated = truncated_value in ("1", "true", "yes")
        key = validate_title(title)
        validate_category(category)
        if key in notes:
            raise SyncError("duplicate note title in vault: %r" % title)
        note = Note(title, normalize_newlines(front.body), display_category(category),
                    truncated=truncated, filename=relative_name)
        notes[key] = note
        relative_paths[relative_name] = key
    return notes, relative_paths


def source_text_for_note(vault, note):
    if not note.filename:
        return None
    try:
        path = safe_vault_path(vault, note.filename)
        if path.is_file():
            return path.read_text(encoding="utf-8", errors="surrogateescape")
    except (OSError, SyncError):
        pass
    return None


def _exclusive_write_flags():
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL
    if hasattr(os, "O_NOFOLLOW"):
        flags |= os.O_NOFOLLOW
    return flags


def _write_fd(fd, path, text):
    written = False
    try:
        try:
            handle = os.fdopen(
                fd, "w", encoding="utf-8", errors="surrogateescape"
            )
        except BaseException:
            os.close(fd)
            raise
        with handle:
            handle.write(text)
        written = True
    finally:
        if not written:
            try:
                os.unlink(str(path))
            except OSError:
                pass


def write_vault_note(vault, relative, note, result):
    path = safe_vault_path(vault, relative)
    path.parent.mkdir(parents=True, exist_ok=True)
    existing = None
    if path.is_file():
        existing = path.read_text(encoding="utf-8", errors="surrogateescape")
    text = render_note_text(note, existing)
    root = vault.resolve()

    def validate_temporary(temporary):
        relative_temporary = temporary.relative_to(root).as_posix()
        safe_vault_path(vault, relative_temporary)

    atomic_write(
        path,
        text,
        encoding="utf-8",
        errors="surrogateescape",
        validate=validate_temporary,
    )
    result.vault_writes += 1


def write_trash_artifact(vault, relative, text, label, result):
    trash_root = Path(".trash") / "PalmSid"
    root = safe_vault_path(vault, trash_root.as_posix())
    root.mkdir(parents=True, exist_ok=True)
    stem = Path(relative).stem or "note"
    stamp = time.strftime("%Y%m%d-%H%M%S")
    flags = _exclusive_write_flags()
    counter = 1
    while True:
        extra = "" if counter == 1 else "_" + str(counter)
        name = stem + "." + stamp + "." + label + extra + ".md"
        candidate = trash_root / name
        safe_vault_path(vault, candidate.as_posix())
        path = root / name
        if path.parent != root:
            raise SyncError("unsafe trash path: %r" % candidate.as_posix())
        try:
            fd = os.open(str(path), flags, 0o666)
            break
        except OSError as exc:
            if exc.errno in (errno.EEXIST, errno.ELOOP):
                counter += 1
                continue
            raise SyncError(
                "cannot create trash artifact %r: %s"
                % (candidate.as_posix(), exc)
            )
    _write_fd(fd, path, text)
    result.trash_writes += 1
