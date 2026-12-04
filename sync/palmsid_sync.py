#!/usr/bin/env python3
import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import sys
import time
import unicodedata
from dataclasses import dataclass, field
from pathlib import Path

DB_NAME = "PalmSidDB"
DB_TYPE = b"DATA"
DB_CREATOR = b"PlmS"
HEADER_LEGACY = 0
HEADER_CURRENT = 1
APP_INFO_BASE_SIZE = 276
APP_INFO_EXT_SIZE = 8
APP_INFO_VERSION_OFFSET = APP_INFO_BASE_SIZE + 4
APP_INFO_SIZE = APP_INFO_BASE_SIZE + APP_INFO_EXT_SIZE
APP_INFO_MAGIC = b"PS01"
TITLE_MAX = 80
BODY_MAX = 4096
CATEGORY_COUNT = 16
CATEGORY_LENGTH = 16
CATEGORY_MASK = 0x0F
RECORD_DELETED = 0x80
HEADER_ATTR_APP_INFO_DIRTY = 0x0004
UNFILED = "Unfiled"
ALL_CATEGORIES = "All"
STATE_VERSION = 1
FRONT_TITLE = "palmsid_title"
FRONT_CATEGORY = "palmsid_category"
FRONT_TRUNCATED = "palmsid_truncated"
ASCII_SPACE_BYTES = b" \t\r\n\f\x0b"
FRONT_KEY_RE = re.compile(r"^([A-Za-z0-9_-]+):[ \t]*(.*)$")
SLUG_WS_RE = re.compile(r"\s+")
SLUG_UNDERSCORE_RE = re.compile(r"_+")


class SyncError(Exception):
    pass


def encode_text(value):
    return value.encode("utf-8", "surrogateescape")


def decode_text(value):
    return value.decode("utf-8", "surrogateescape")


def normalize_newlines(value):
    return value.replace("\r\n", "\n").replace("\r", "\n")


def canonicalize_title(title):
    data = encode_text(title)
    result = bytearray()
    pending_space = False
    for byte in data:
        if byte in ASCII_SPACE_BYTES:
            if result:
                pending_space = True
        elif byte < 0x20 or byte == 0x7F:
            continue
        else:
            if pending_space:
                result.append(0x20)
                pending_space = False
            if 0x41 <= byte <= 0x5A:
                byte += 0x20
            result.append(byte)
    return decode_text(bytes(result))


def canonicalize_category(category):
    return SLUG_WS_RE.sub(" ", category.strip()).casefold()


def display_category(category):
    return SLUG_WS_RE.sub(" ", category.strip())


def validate_title(title):
    raw = encode_text(title)
    if not raw or len(raw) > TITLE_MAX:
        raise SyncError("title must be 1 to %d bytes: %r" % (TITLE_MAX, title))
    if b"\x00" in raw:
        raise SyncError("title contains a NUL byte")
    key = canonicalize_title(title)
    if not key:
        raise SyncError("title has no usable characters")
    return key


def validate_body(body):
    raw = encode_text(normalize_newlines(body))
    if b"\x00" in raw:
        raise SyncError("body contains a NUL byte")
    return raw


def validate_category(category):
    shown = display_category(category)
    if not shown or canonicalize_category(shown) == canonicalize_category(ALL_CATEGORIES):
        raise SyncError("category %r is empty or reserved" % category)
    if len(encode_text(shown)) > CATEGORY_LENGTH - 1:
        raise SyncError("category must be at most %d bytes: %r" % (CATEGORY_LENGTH - 1, category))
    return canonicalize_category(shown)


def truncate_body(body):
    normalized = normalize_newlines(body)
    raw = encode_text(normalized)
    if b"\x00" in raw:
        raise SyncError("body contains a NUL byte")
    if len(raw) <= BODY_MAX:
        return normalized, False
    return decode_text(raw[:BODY_MAX]), True


def content_hash(note):
    digest = hashlib.sha256()
    digest.update(encode_text(note.title))
    digest.update(b"\x00")
    digest.update(encode_text(normalize_newlines(note.body)))
    digest.update(b"\x00")
    digest.update(encode_text(canonicalize_category(note.category)))
    digest.update(b"\x00")
    return digest.hexdigest()


def record_hash(note):
    return content_hash(note)


@dataclass
class Note:
    title: str
    body: str
    category: str = UNFILED
    attrs: int = 0
    uid: int = 0
    truncated: bool = False
    filename: str = ""

    @property
    def key(self):
        return canonicalize_title(self.title)

    def clone(self):
        return Note(self.title, self.body, self.category, self.attrs, self.uid,
                    self.truncated, self.filename)


@dataclass
class PdbDocument:
    attributes: int = 0
    version: int = HEADER_LEGACY
    created: int = 0
    modified: int = 0
    backup: int = 0
    mod_num: int = 0
    app_info_id: int = 0
    sort_info_id: int = 0
    unique_id_seed: int = 1
    categories: list = field(default_factory=lambda: [UNFILED])
    notes: list = field(default_factory=list)


@dataclass
class FrontMatter:
    values: dict
    lines: list
    body: str
    newline: str


@dataclass
class SyncResult:
    vault_writes: int = 0
    pdb_writes: int = 0
    conflicts: int = 0
    trash_writes: int = 0
    warnings: list = field(default_factory=list)


def read_exact(data, offset, size, what):
    if offset < 0 or offset + size > len(data):
        raise SyncError("truncated PDB while reading " + what)
    return data[offset:offset + size]


def parse_packed_record(raw):
    first = raw.find(b"\x00")
    if first < 0:
        raise SyncError("PDB record has no title terminator")
    second = raw.find(b"\x00", first + 1)
    if second < 0:
        raise SyncError("PDB record has no body terminator")
    if raw[second + 1:].strip(b"\x00"):
        raise SyncError("PDB record has data after the body terminator")
    title_raw = raw[:first]
    body_raw = raw[first + 1:second]
    if len(title_raw) > TITLE_MAX:
        raise SyncError("PDB record title exceeds %d bytes" % TITLE_MAX)
    if len(body_raw) > BODY_MAX:
        raise SyncError("PDB record body exceeds %d bytes" % BODY_MAX)
    title = decode_text(title_raw)
    body = normalize_newlines(decode_text(body_raw))
    validate_title(title)
    validate_body(body)
    return title, body


def parse_categories(app_info):
    labels = []
    for index in range(CATEGORY_COUNT):
        start = 2 + index * CATEGORY_LENGTH
        raw = app_info[start:start + CATEGORY_LENGTH]
        label = decode_text(raw.split(b"\x00", 1)[0]).strip()
        if index == 0:
            labels.append(UNFILED)
        elif label:
            if canonicalize_category(label) == canonicalize_category(ALL_CATEGORIES):
                raise SyncError("category label 'All' is reserved")
            labels.append(label)
        else:
            labels.append("")
    return labels


def read_pdb(path):
    data = path.read_bytes()
    if len(data) < 78:
        raise SyncError("PDB header is truncated")
    fields = struct.unpack_from(">32sHHIIIIII4s4sIIH", data, 0)
    name_raw, attributes, version, created, modified, backup, mod_num = fields[:7]
    app_info_id, sort_info_id, type_raw, creator_raw = fields[7:11]
    unique_id_seed, next_record_list_id, record_count = fields[11:14]
    name = decode_text(name_raw.split(b"\x00", 1)[0])
    if name != DB_NAME or type_raw != DB_TYPE or creator_raw != DB_CREATOR:
        raise SyncError("not a PalmSidDB database")
    if next_record_list_id != 0 or sort_info_id != 0:
        raise SyncError("unsupported PDB record list layout")
    if version > HEADER_CURRENT:
        raise SyncError("unsupported PDB schema version %d" % version)
    if record_count > (len(data) - 78) // 8:
        raise SyncError("PDB record list is truncated")
    entries = []
    previous_offset = 78 + record_count * 8
    for index in range(record_count):
        entry_offset = 78 + index * 8
        entry = read_exact(data, entry_offset, 8, "record list")
        offset = struct.unpack_from(">I", entry, 0)[0]
        record_attrs = entry[4]
        uid = int.from_bytes(entry[5:8], "big")
        if offset < previous_offset or offset >= len(data):
            raise SyncError("PDB record offsets are invalid")
        entries.append((offset, record_attrs, uid, index))
        previous_offset = offset
    if version == HEADER_LEGACY:
        if app_info_id != 0:
            raise SyncError("legacy PDB has an unexpected AppInfo block")
        categories = [UNFILED]
    else:
        if app_info_id == 0:
            raise SyncError("category PDB is missing its AppInfo block")
        if app_info_id + APP_INFO_SIZE > len(data):
            raise SyncError("PDB AppInfo block is truncated")
        magic = data[app_info_id + APP_INFO_BASE_SIZE:app_info_id + APP_INFO_BASE_SIZE + 4]
        app_version, reserved = struct.unpack_from(
            ">HH", data, app_info_id + APP_INFO_VERSION_OFFSET)
        if magic != APP_INFO_MAGIC:
            raise SyncError("PDB AppInfo guard is invalid")
        if app_version == 0 or app_version > HEADER_CURRENT:
            raise SyncError("unsupported AppInfo schema version %d" % app_version)
        if app_version != version or reserved != 0:
            raise SyncError("PDB header and AppInfo schema mismatch")
        categories = parse_categories(data[app_info_id:app_info_id + APP_INFO_BASE_SIZE])
        if not categories[0]:
            categories[0] = UNFILED
        if canonicalize_category(categories[0]) != canonicalize_category(UNFILED):
            raise SyncError("category 0 must be Unfiled")
    document = PdbDocument(attributes, version, created, modified, backup, mod_num,
                           app_info_id, sort_info_id, unique_id_seed, categories)
    seen = {}
    for position, (offset, record_attrs, uid, entry_index) in enumerate(entries):
        candidates = []
        if position + 1 < len(entries):
            candidates.append(entries[position + 1][0])
        for marker in (app_info_id, sort_info_id, len(data)):
            if marker > offset:
                candidates.append(marker)
        end = min(candidates)
        if end <= offset:
            raise SyncError("PDB record %d has an invalid length" % entry_index)
        if record_attrs & RECORD_DELETED:
            continue
        title, body = parse_packed_record(data[offset:end])
        category_index = record_attrs & CATEGORY_MASK
        if category_index >= len(categories) or not categories[category_index]:
            category = UNFILED if category_index == 0 else "Category %d" % (category_index + 1)
        else:
            category = categories[category_index]
        if canonicalize_category(category) == canonicalize_category(ALL_CATEGORIES):
            raise SyncError("record uses the reserved All category")
        note = Note(title, body, category, record_attrs, uid)
        key = note.key
        if key in seen:
            raise SyncError("duplicate note title in PDB: %r" % title)
        seen[key] = note
        document.notes.append(note)
    return document


def build_category_table(existing, notes):
    labels = [UNFILED] + [""] * (CATEGORY_COUNT - 1)
    for index, label in enumerate(existing[:CATEGORY_COUNT]):
        if index == 0 or not label:
            continue
        key = canonicalize_category(label)
        if key == canonicalize_category(ALL_CATEGORIES) or key == canonicalize_category(UNFILED):
            continue
        if any(other and canonicalize_category(other) == key for other in labels):
            continue
        labels[index] = label
    for note in sorted(notes, key=lambda item: canonicalize_category(item.category)):
        shown = display_category(note.category)
        key = canonicalize_category(shown)
        if not key or key == canonicalize_category(ALL_CATEGORIES):
            raise SyncError("invalid category %r" % note.category)
        if key == canonicalize_category(UNFILED):
            continue
        if any(other and canonicalize_category(other) == key for other in labels):
            continue
        if len(encode_text(shown)) > CATEGORY_LENGTH - 1:
            raise SyncError("category must be at most %d bytes: %r" % (CATEGORY_LENGTH - 1, shown))
        slot = next((index for index in range(1, CATEGORY_COUNT) if not labels[index]), None)
        if slot is None:
            raise SyncError("no category slots remain for %r" % shown)
        labels[slot] = shown
    return labels


def build_app_info(labels):
    block = bytearray(APP_INFO_BASE_SIZE)
    struct.pack_into(">H", block, 0, 0)
    for index, label in enumerate(labels[:CATEGORY_COUNT]):
        if index == 0:
            label = UNFILED
        if not label:
            continue
        raw = encode_text(label)
        start = 2 + index * CATEGORY_LENGTH
        block[start:start + len(raw)] = raw
    for index in range(CATEGORY_COUNT):
        block[258 + index] = 0 if index == 0 else 128 + index
    block[274] = 128 + (CATEGORY_COUNT - 1)
    block[275] = 0
    extension = struct.pack(">4sHH", APP_INFO_MAGIC, HEADER_CURRENT, 0)
    return bytes(block) + extension


def allocate_record_ids(notes, seed):
    used = set()
    next_uid = seed & 0xFFFFFF
    if next_uid == 0:
        next_uid = 1
    for note in notes:
        if note.uid and note.uid not in used:
            used.add(note.uid)
            continue
        while next_uid == 0 or next_uid in used:
            next_uid += 1
            if next_uid > 0xFFFFFF:
                next_uid = 1
        note.uid = next_uid
        used.add(next_uid)
        next_uid += 1
    if used:
        next_uid = max(next_uid, max(used) + 1)
    return 1 if next_uid > 0xFFFFFF else next_uid


def pack_note(note):
    title_raw = encode_text(note.title)
    body_raw = encode_text(normalize_newlines(note.body))
    if len(title_raw) > TITLE_MAX or not title_raw or b"\x00" in title_raw:
        raise SyncError("invalid title for PDB: %r" % note.title)
    if len(body_raw) > BODY_MAX or b"\x00" in body_raw:
        raise SyncError("invalid body for PDB: %r" % note.title)
    return title_raw + b"\x00" + body_raw + b"\x00"


def write_pdb(path, document, notes):
    ordered = sorted(notes, key=lambda note: (note.key, encode_text(note.title)))
    categories = build_category_table(document.categories, ordered)
    app_info = build_app_info(categories)
    next_uid = allocate_record_ids(ordered, document.unique_id_seed)
    header_size = 78 + len(ordered) * 8
    data = bytearray()
    if header_size % 2:
        data.append(0)
    entries = []
    for note in ordered:
        offset = header_size + len(data)
        raw = pack_note(note)
        category_index = 0
        key = canonicalize_category(note.category)
        for index, label in enumerate(categories):
            if label and canonicalize_category(label) == key:
                category_index = index
                break
        attrs = (note.attrs & ~CATEGORY_MASK) | category_index
        entries.append((offset, attrs, note.uid))
        data.extend(raw)
        if len(raw) % 2:
            data.append(0)
    app_info_id = header_size + len(data)
    if app_info_id == 0:
        app_info_id = header_size
    header = struct.pack(
        ">32sHHIIIIII4s4sIIH",
        DB_NAME.encode("ascii").ljust(32, b"\x00"),
        (document.attributes | HEADER_ATTR_APP_INFO_DIRTY) & 0xFFFF,
        HEADER_CURRENT,
        document.created,
        document.modified,
        document.backup,
        document.mod_num,
        app_info_id,
        0,
        DB_TYPE,
        DB_CREATOR,
        next_uid,
        0,
        len(ordered),
    )
    chunks = [header]
    for offset, attrs, uid in entries:
        chunks.append(struct.pack(">IB3s", offset, attrs, uid.to_bytes(3, "big")))
    chunks.append(bytes(data))
    chunks.append(app_info)
    payload = b"".join(chunks)
    if path.exists() and path.read_bytes() == payload:
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".palmsid-tmp")
    temporary.write_bytes(payload)
    os.replace(str(temporary), str(path))
    return True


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


def slugify_title(title):
    value = unicodedata.normalize("NFKD", title)
    chars = []
    for char in value:
        code = ord(char)
        if code < 0x20 or code == 0x7F or char in "/\\":
            continue
        if char.isalnum() or char in "-_.":
            chars.append(char)
        elif char.isspace():
            chars.append(" ")
        else:
            chars.append("_")
    slug = "".join(chars).strip(" .")
    slug = SLUG_WS_RE.sub(" ", slug).replace(" ", "_")
    slug = SLUG_UNDERSCORE_RE.sub("_", slug)
    if not slug or slug in (".", ".."):
        slug = "note"
    return slug[:80]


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


def write_conflict_note(vault, note, used_filenames, used_keys, result):
    conflict_name = choose_conflict_filename(vault, note.title, used_filenames)
    conflict_note = note.clone()
    conflict_note.title = choose_conflict_title(note.title, used_keys)
    conflict_note.filename = conflict_name
    used_filenames[conflict_name] = conflict_note.key
    used_keys.add(conflict_note.key)
    write_vault_note(vault, conflict_name, conflict_note, result)
    result.conflicts += 1
    return conflict_name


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


def write_vault_note(vault, relative, note, result):
    path = safe_vault_path(vault, relative)
    path.parent.mkdir(parents=True, exist_ok=True)
    existing = None
    if path.is_file():
        existing = path.read_text(encoding="utf-8", errors="surrogateescape")
    path.write_text(render_note_text(note, existing), encoding="utf-8", errors="surrogateescape")
    result.vault_writes += 1


def write_trash_artifact(vault, relative, text, label, result):
    root = vault / ".trash" / "PalmSid"
    root.mkdir(parents=True, exist_ok=True)
    stem = Path(relative).stem or "note"
    stamp = time.strftime("%Y%m%d-%H%M%S")
    candidate = root / (stem + "." + stamp + "." + label + ".md")
    counter = 2
    while candidate.exists():
        candidate = root / (stem + "." + stamp + "." + label + "_" + str(counter) + ".md")
        counter += 1
    path = safe_vault_path(vault, candidate.relative_to(vault).as_posix())
    path.write_text(text, encoding="utf-8", errors="surrogateescape")
    result.trash_writes += 1


def pdb_note_from_vault(vault_note, template=None):
    body, truncated = truncate_body(vault_note.body)
    note = vault_note.clone()
    note.body = body
    note.truncated = truncated
    if template is not None:
        note.attrs = template.attrs
        note.uid = template.uid
    return note


def sync(vault, pdb_path, state_path):
    vault_notes, vault_paths = scan_vault(vault)
    state = load_state(state_path)
    if not pdb_path.exists() and state["notes"]:
        raise SyncError("database file is missing: %s" % pdb_path)
    document = read_pdb(pdb_path) if pdb_path.exists() else PdbDocument()
    palm_notes = {note.key: note for note in document.notes}
    state_notes = state["notes"]
    result = SyncResult()
    used_filenames = dict(vault_paths)
    for entry in state_notes.values():
        filename = entry.get("filename")
        if filename and filename not in used_filenames:
            used_filenames[filename] = None
    output_notes = {key: note.clone() for key, note in palm_notes.items()}
    output_digests = {key: record_hash(note) for key, note in output_notes.items()}
    display_digests = {}
    next_state = {}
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
                write_conflict_note(vault, palm, used_filenames, used_keys, result)
                result.warnings.append("both sides changed %r; desktop kept and Palm conflict saved" % palm.title)
                active = pdb_note_from_vault(vault_note, palm)
                active.filename = filename
                display_digest = vault_digest
            elif palm_changed:
                was_truncated = bool((baseline or {}).get("truncated") or palm.truncated)
                if was_truncated:
                    write_conflict_note(vault, palm, used_filenames, used_keys, result)
                    result.warnings.append("Palm edit of truncated %r saved as a conflict" % palm.title)
                    display_digest = baseline_content or vault_digest
                    active.truncated = was_truncated
                else:
                    write_vault_note(vault, filename, palm, result)
                    active = palm.clone()
                    active.filename = filename
                    display_digest = palm_digest
            else:
                if vault_changed:
                    active = pdb_note_from_vault(vault_note, palm)
                    active.filename = filename
                else:
                    active.filename = filename
                display_digest = vault_digest
            output_notes[key] = active
            output_digests[key] = record_hash(active)
            display_digests[key] = display_digest
            next_state[key] = note_state(active, vault, display_digest)
            next_state[key]["record_hash"] = record_hash(active)
            next_state[key]["content_hash"] = display_digest
            next_state[key]["truncated"] = bool(active.truncated)
        elif palm is not None:
            if baseline and not revived:
                text = source_text_for_note(vault, palm) or render_note_text(palm)
                write_trash_artifact(vault, (baseline.get("filename") or "note"), text,
                                     "vault-deleted", result)
                output_notes.pop(key, None)
                output_digests.pop(key, None)
                next_state[key] = dict(baseline)
                next_state[key]["tombstone"] = "vault"
            else:
                filename = baseline.get("filename") if baseline else None
                if not filename or filename in used_filenames:
                    filename = choose_filename(vault, palm.title, used_filenames)
                palm.filename = filename
                used_filenames[filename] = key
                write_vault_note(vault, filename, palm, result)
                output_notes[key].filename = filename
                display_digests[key] = palm_digest
                next_state[key] = note_state(palm, vault, palm_digest)
        else:
            if baseline and not revived:
                source_name = vault_note.filename or baseline.get("filename") or "note"
                text = render_note_text(vault_note, source_text_for_note(vault, vault_note))
                write_trash_artifact(vault, source_name, text, "palm-deleted", result)
                source_path = safe_vault_path(vault, source_name)
                if source_path.is_file():
                    source_path.unlink()
                output_notes.pop(key, None)
                output_digests.pop(key, None)
                next_state[key] = dict(baseline)
                next_state[key]["tombstone"] = "palm"
            else:
                filename = vault_note.filename
                used_filenames[filename] = key
                active = pdb_note_from_vault(vault_note)
                active.filename = filename
                output_notes[key] = active
                output_digests[key] = record_hash(active)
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
        validate_title(note.title)
        validate_body(note.body)
    build_category_table(document.categories, planned_notes)

    state["notes"] = next_state
    save_state(state_path, state)

    if result.warnings:
        result.warnings.sort()
    wrote_pdb = write_pdb(pdb_path, document, list(output_notes.values()))
    result.pdb_writes = 1 if wrote_pdb else 0
    return result


def build_parser():
    parser = argparse.ArgumentParser(description="Sync a PalmSid PDB with an Obsidian vault")
    parser.add_argument("--vault", required=True, type=Path, help="Obsidian vault directory")
    parser.add_argument("--pdb", required=True, type=Path, help="path to PalmSidDB.pdb")
    parser.add_argument("--state", type=Path, help="path to .palmsid_state.json")
    return parser


def main(argv=None):
    args = build_parser().parse_args(argv)
    state_path = args.state or args.pdb.parent / ".palmsid_state.json"
    try:
        result = sync(args.vault, args.pdb, state_path)
    except (SyncError, OSError, UnicodeError) as exc:
        print("palmsid_sync: " + str(exc), file=sys.stderr)
        return 1
    print("vault writes: %d" % result.vault_writes)
    print("pdb writes: %d" % result.pdb_writes)
    print("conflicts: %d" % result.conflicts)
    print("trash artifacts: %d" % result.trash_writes)
    for warning in result.warnings:
        print("warning: " + warning, file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
