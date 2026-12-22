#!/usr/bin/env python3
"""PalmSidDB binary format, schema constants and note domain types."""

import errno
import hashlib
import os
import re
import struct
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
ASCII_SPACE_BYTES = b" \t\r\n\f\x0b"
SLUG_WS_RE = re.compile(r"\s+")

__all__ = [
    "DB_NAME", "DB_TYPE", "DB_CREATOR", "HEADER_LEGACY", "HEADER_CURRENT",
    "APP_INFO_BASE_SIZE", "APP_INFO_EXT_SIZE", "APP_INFO_VERSION_OFFSET",
    "APP_INFO_SIZE", "APP_INFO_MAGIC", "TITLE_MAX", "BODY_MAX",
    "CATEGORY_COUNT", "CATEGORY_LENGTH", "CATEGORY_MASK", "RECORD_DELETED",
    "HEADER_ATTR_APP_INFO_DIRTY", "UNFILED", "ALL_CATEGORIES",
    "ASCII_SPACE_BYTES", "SyncError", "encode_text", "decode_text",
    "normalize_newlines", "canonicalize_title", "canonicalize_category",
    "display_category", "validate_title", "validate_body", "validate_category",
    "truncate_body", "content_hash", "record_hash", "Note", "PdbHeader",
    "RecordMeta", "PdbDocument",
    "read_exact", "parse_packed_record", "parse_categories", "read_pdb",
    "build_category_table", "build_app_info", "allocate_record_ids",
    "ordered_notes", "prepare_record_ids", "pack_note", "atomic_write",
    "write_pdb",
]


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


@dataclass
class Note:
    """A note as the application understands it (no storage metadata)."""

    title: str
    body: str
    category: str = UNFILED
    truncated: bool = False
    filename: str = ""

    @property
    def key(self):
        return canonicalize_title(self.title)

    def clone(self):
        return Note(self.title, self.body, self.category, self.truncated,
                    self.filename)

    def validate(self):
        """Check this note's domain invariants and return its canonical key."""
        key = validate_title(self.title)
        validate_body(self.body)
        validate_category(self.category)
        return key

    def content_hash(self):
        digest = hashlib.sha256()
        digest.update(encode_text(self.title))
        digest.update(b"\x00")
        digest.update(encode_text(normalize_newlines(self.body)))
        digest.update(b"\x00")
        digest.update(encode_text(canonicalize_category(self.category)))
        digest.update(b"\x00")
        return digest.hexdigest()

    def record_hash(self):
        return self.content_hash()

    def fit_to_storage(self):
        """Return a clone with the body normalized and truncated to fit."""
        body, truncated = truncate_body(self.body)
        note = self.clone()
        note.body = body
        note.truncated = truncated
        return note

    def packed(self):
        """Serialize this note as a packed PDB record payload."""
        title_raw = encode_text(self.title)
        body_raw = encode_text(normalize_newlines(self.body))
        if len(title_raw) > TITLE_MAX or not title_raw or b"\x00" in title_raw:
            raise SyncError("invalid title for PDB: %r" % self.title)
        if len(body_raw) > BODY_MAX or b"\x00" in body_raw:
            raise SyncError("invalid body for PDB: %r" % self.title)
        return title_raw + b"\x00" + body_raw + b"\x00"


def content_hash(note):
    return note.content_hash()


def record_hash(note):
    return note.record_hash()


@dataclass
class PdbHeader:
    """Raw PDB header fields; owned by the codec, not the sync policy."""

    attributes: int = 0
    version: int = HEADER_LEGACY
    created: int = 0
    modified: int = 0
    backup: int = 0
    mod_num: int = 0
    app_info_id: int = 0
    sort_info_id: int = 0
    unique_id_seed: int = 1


@dataclass
class RecordMeta:
    """Per-record storage metadata, keyed by canonical title in a document."""

    attrs: int = 0
    uid: int = 0


@dataclass
class PdbDocument:
    header: PdbHeader = field(default_factory=PdbHeader)
    categories: list = field(default_factory=lambda: [UNFILED])
    notes: list = field(default_factory=list)
    records: dict = field(default_factory=dict)
    category_identity: bytes = b""

    @property
    def version(self):
        return self.header.version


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
    category_identity = b""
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
        category_identity = bytes(data[app_info_id:app_info_id + APP_INFO_BASE_SIZE])
        categories = parse_categories(category_identity)
        if not categories[0]:
            categories[0] = UNFILED
        if canonicalize_category(categories[0]) != canonicalize_category(UNFILED):
            raise SyncError("category 0 must be Unfiled")
    header = PdbHeader(attributes, version, created, modified, backup, mod_num,
                       app_info_id, sort_info_id, unique_id_seed)
    document = PdbDocument(header, categories, category_identity=category_identity)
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
            category = UNFILED
        else:
            category = categories[category_index]
        if canonicalize_category(category) == canonicalize_category(ALL_CATEGORIES):
            raise SyncError("record uses the reserved All category")
        note = Note(title, body, category)
        key = note.key
        if key in seen:
            raise SyncError("duplicate note title in PDB: %r" % title)
        seen[key] = note
        document.records[key] = RecordMeta(record_attrs, uid)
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


def build_app_info(labels, existing=None):
    """Build AppInfo, carrying category identity bytes from an existing block."""
    block = bytearray(APP_INFO_BASE_SIZE)
    if existing and len(existing) >= APP_INFO_BASE_SIZE:
        block[:2] = existing[:2]
        block[258:276] = existing[258:276]
    else:
        struct.pack_into(">H", block, 0, 0)
        for index in range(CATEGORY_COUNT):
            block[258 + index] = 0 if index == 0 else 128 + index
        block[274] = 128 + (CATEGORY_COUNT - 1)
        block[275] = 0

    used = {value for value in block[258:274] if value}
    next_id = block[274] or 128 + (CATEGORY_COUNT - 1)
    for index in range(1, CATEGORY_COUNT):
        if block[258 + index] or not labels[index]:
            continue
        while next_id == 0 or next_id in used:
            next_id += 1
            if next_id > 255:
                next_id = 128
        block[258 + index] = next_id
        used.add(next_id)
        next_id = 128 if next_id >= 255 else next_id + 1
    if used:
        block[274] = max(block[274], max(used))
    for index, label in enumerate(labels[:CATEGORY_COUNT]):
        if index == 0:
            label = UNFILED
        if not label:
            continue
        raw = encode_text(label)
        start = 2 + index * CATEGORY_LENGTH
        block[start:start + len(raw)] = raw
    extension = struct.pack(">4sHH", APP_INFO_MAGIC, HEADER_CURRENT, 0)
    return bytes(block) + extension


def allocate_record_ids(notes, records, seed):
    used = set()
    next_uid = seed & 0xFFFFFF
    if next_uid == 0:
        next_uid = 1
    for note in notes:
        meta = records.get(note.key)
        if meta is None:
            meta = RecordMeta()
            records[note.key] = meta
        if meta.uid and meta.uid not in used:
            used.add(meta.uid)
            continue
        while next_uid == 0 or next_uid in used:
            next_uid += 1
            if next_uid > 0xFFFFFF:
                next_uid = 1
        meta.uid = next_uid
        used.add(next_uid)
        next_uid += 1
    if used:
        next_uid = max(next_uid, max(used) + 1)
    return 1 if next_uid > 0xFFFFFF else next_uid


def pack_note(note):
    return note.packed()


def ordered_notes(notes):
    return sorted(notes, key=lambda note: (note.key, encode_text(note.title)))


def prepare_record_ids(notes, records, seed):
    """Assign record ids up front so callers can record the resulting seed."""
    return allocate_record_ids(ordered_notes(notes), records, seed)


def atomic_write(path, payload, encoding=None, errors="strict", validate=None):
    """Write bytes or text to a target through an exclusive temp file."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    if encoding is not None:
        payload = payload.encode(encoding, errors)
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL
    if hasattr(os, "O_NOFOLLOW"):
        flags |= os.O_NOFOLLOW
    temporary = None
    fd = None
    for _ in range(16):
        temporary = path.with_name(
            path.name + "." + os.urandom(4).hex() + ".palmsid-tmp"
        )
        if validate is not None:
            validate(temporary)
        try:
            fd = os.open(str(temporary), flags, 0o666)
            break
        except OSError as exc:
            if exc.errno in (errno.EEXIST, errno.ELOOP):
                continue
            raise SyncError(
                "cannot create temporary path %r: %s"
                % (temporary.name, exc)
            )
    if fd is None:
        raise SyncError(
            "cannot create temporary path for %r: name collisions" % path
        )
    replaced = False
    try:
        try:
            handle = os.fdopen(fd, "wb")
        except BaseException:
            os.close(fd)
            raise
        with handle:
            handle.write(payload)
        os.replace(str(temporary), str(path))
        replaced = True
    finally:
        if not replaced:
            try:
                os.unlink(str(temporary))
            except OSError:
                pass


def write_pdb(path, document, notes):
    ordered = ordered_notes(notes)
    categories = build_category_table(document.categories, ordered)
    app_info = build_app_info(categories, document.category_identity)
    records = document.records
    next_uid = allocate_record_ids(ordered, records, document.header.unique_id_seed)
    header_size = 78 + len(ordered) * 8
    # Place AppInfo immediately after the record list (Palm layout), padded to
    # a 4-byte boundary, then record data with no inter-record padding.
    app_info_id = header_size
    if app_info_id % 4:
        app_info_id += 4 - (app_info_id % 4)
    record_data_offset = app_info_id + len(app_info)
    data = bytearray()
    entries = []
    for note in ordered:
        offset = record_data_offset + len(data)
        raw = note.packed()
        category_index = 0
        key = canonicalize_category(note.category)
        for index, label in enumerate(categories):
            if label and canonicalize_category(label) == key:
                category_index = index
                break
        meta = records[note.key]
        attrs = (meta.attrs & ~CATEGORY_MASK) | category_index
        entries.append((offset, attrs, meta.uid))
        data.extend(raw)
    document.header.version = HEADER_CURRENT
    document.header.app_info_id = app_info_id
    document.header.sort_info_id = 0
    document.header.unique_id_seed = next_uid
    header = struct.pack(
        ">32sHHIIIIII4s4sIIH",
        DB_NAME.encode("ascii").ljust(32, b"\x00"),
        (document.header.attributes | HEADER_ATTR_APP_INFO_DIRTY) & 0xFFFF,
        HEADER_CURRENT,
        document.header.created,
        document.header.modified,
        document.header.backup,
        document.header.mod_num,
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
    if app_info_id > header_size:
        chunks.append(b"\x00" * (app_info_id - header_size))
    chunks.append(app_info)
    chunks.append(bytes(data))
    payload = b"".join(chunks)
    if path.exists() and path.read_bytes() == payload:
        return False
    atomic_write(path, payload)
    return True
