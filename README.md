# PalmSid

**100% "vibecoded"** note-taking app for Palm OS 3.5 devices, with `[[wikilink]]` navigation, categories, system Find integration, and two-way sync with an Obsidian vault.

PalmSid stores notes in `PalmSidDB.pdb` using the creator `PlmS`. Notes are limited to a 4,096-byte body preview on the device; the desktop sync tool keeps full Markdown notes in the vault.

## Features

- 160x160 Palm OS 3.5 interface with a 68k PRC build
- Sorted, case-insensitive note titles and category views; new notes inherit the selected list category
- `[[Note Title]]` links, Obsidian-style `[[Note Title|alternative text]]` aliases (including table-escaped `[[Note Title\|alternative text]]`), a link picker, and a 16-level navigation history; titles containing `#`, `^`, `[`, `]`, or `|` remain valid but cannot be wikilink targets
- Palm OS global Find and GoTo support
- Schema-versioned database with conservative migration behavior
- Pure-Python, two-way Obsidian sync with conflict and trash artifacts

## Building

The device build requires a Palm OS SDK, `prc-tools` (`m68k-palmos-gcc` and `m68k-palmos-obj-res`), `build-prc`, `pilrc`, Python 3, and a POSIX `make`/`cc`. The build prefers SDK 3.5 when available; newer `prc-tools` SDKs such as 5r3 also work.

`PALMOS_SDK` is detected automatically from the SDK configured by `palmdev-prep` or common install locations. `make check-tools` prints the selected SDK.

```sh
make build
```

Override the tool locations when needed:

```sh
make build PALMOS_SDK=/path/to/sdk PILRC=/path/to/pilrc
```

Run the host engine and sync tests with:

```sh
make test
make sync-test
```

`make check` runs the device build, host tests, and sync tests. `make clean` removes build artifacts from `out/`.

## Installing and emulating

```sh
make install PILOT_PORT=usb:
make emulate ROM_IMAGE=/path/to/rom
```

## Syncing with Obsidian

The sync tools use only the Python standard library.

### Install

Install both commands from a release tag (replace `vX.Y.Z` with the latest tag):

```sh
uv tool install "git+https://github.com/dliakh/PalmSid.git@vX.Y.Z"
# or
pipx install "git+https://github.com/dliakh/PalmSid.git@vX.Y.Z"
```

Alternatively, install the wheel attached to the GitHub Release:

```sh
pip install "https://github.com/dliakh/PalmSid/releases/download/vX.Y.Z/palmsid_sync-X.Y.Z-py3-none-any.whl"
```

### Usage

```sh
palmsid-sync --vault /path/to/vault --pdb /path/to/PalmSidDB.pdb
palmsid-sync-device --vault /path/to/vault --pdb /path/to/PalmSidDB.pdb
```

The state manifest defaults to `.palmsid_state.json` next to the PDB and can be set with `--state`.

`palmsid-sync-device` requires `pilot-xfer` (from `pilot-link`) for direct device HotSync transfers. Without `pilot-xfer`, use `--backup-dir` to sync from a local HotSync backup directory:

```sh
palmsid-sync-device --vault /path/to/vault --pdb /path/to/PalmSidDB.pdb --backup-dir /path/to/backup
```

### From a checkout

Both tools still run directly from a checkout:

```sh
python3 sync/palmsid_sync.py --vault /path/to/vault --pdb /path/to/PalmSidDB.pdb
sync/sync.sh --vault /path/to/vault --pdb /path/to/PalmSidDB.pdb
```

`palmsid-sync-device --help` and `sync/sync.sh --help` also document `--backup-dir`.

## License

Released under [CC0 1.0 Universal](LICENSE): take it and use it however you want.
