# Changelog

Versions follow SemVer. `v0.1.0` is the pre-architecture-fix baseline at `23f21fcc18ed483238e0801d475503e9157ea1b1`.

## [0.4.0] - 2026-12-22

### Changed
- Vault filenames keep printable punctuation from Palm note titles instead of rewriting it as `_`; `\`, `/`, `:`, and non-printable Unicode are still removed.
- Sync applies vault operations before committing state and PDB, so a vault write failure leaves state and PDB at their pre-sync baseline.

### Fixed
- Slug truncation re-strips trailing dots and spaces, caps UTF-8 byte length for generated conflict/trash names, and consistently drops non-printable Unicode.
- Atomic writes for vault notes, PDB files, and sync state use unique exclusive no-follow temporary files, ignore stale `.palmsid-tmp` leftovers, and clean up on interruption; trash artifacts no longer follow symlinks.

Changes in this section are between `v0.3.0` and `v0.4.0`.

## [0.3.0] - 2026-12-17

### Added
- Installable dependency-free `palmsid-sync` Python package with `palmsid-sync` and `palmsid-sync-device` console scripts.
- Python device/backup wrapper preserving `sync/sync.sh` behavior, environment overrides, logging, and `--backup-dir`; `sync/sync.sh` remains as a compatibility shim.
- Release workflow builds, smoke-tests, and attaches `palmsid_sync` wheel and sdist assets alongside `PalmSid.prc`.

### Changed
- README and release docs now lead with installed command usage and document the `pilot-xfer` prerequisite and `--backup-dir`.

Changes in this section are between `v0.2.4` and `v0.3.0`.

## [0.2.4] - 2026-12-16

### Fixed
- Note-list and note-body scrollbars now continue tracking the stylus during thumb drags by re-entering Palm OS `SclHandleEvent` on repeat events.
- Note-body scrolling now scrolls by line positions instead of character offsets, so the scrollbar arrows and track work on long notes.
- The note scrollbar is hidden when the note fits on one screen, updates while editing, and hardware Up/Down and Page Up/Page Down keys scroll the note view.

Changes in this section are between `v0.2.3` and `v0.2.4`.

## [0.2.3] - 2026-12-16

### Added
- GitHub Actions release workflow that builds and publishes `PalmSid.prc` and `PalmSid.prc.sha256` on version tags.
- VERSION-derived Palm OS `tver` generation and a release policy in `RELEASING.md`.
- Host/sync safety-net coverage and sync wrapper tests added before and during the architecture work.

### Changed
- Architecture modularization across DB access, desktop sync, navigation history, main UI, and app headers.
- Link navigation and note behavior now go through domain-level helpers.
- Palm OS SDK discovery now uses `palmdev-prep` where available.

### Fixed
- Security hardening for AppInfo consistency, YAML quoting, body terminators, and Find/DB boundary checks.
- Sync and PDB handling now preserve state on failures, refuse stale databases, skip unchanged rewrites, and report rename failures.
- Layout validation rejects unrecognized lines, hardens integer constant parsing, and no longer references the removed `ast.Num` attribute on Python 3.14 while retaining the Python 3.5 fallback.
- Conflict artifacts and untitled names use distinct canonical titles; failed link navigation stays out of history.
- Python 3.5 compatibility fallbacks allow the pinned Palm toolchain image to run repository tooling.
- Host test builds suppress GCC's `-Wmultichar` warning, and sync safety-net tests assert the actual title-case vault filenames so they pass on case-sensitive Linux filesystems.

Changes in this section are between `23f21fcc18ed483238e0801d475503e9157ea1b1` (`v0.1.0`) and `f8babe9748bb7b9d9f734c8cd5d6b53db78f25e3` (`v0.2.3`).

## [0.1.0] - 2026-12-01

Baseline: the working PalmSid app at `23f21fcc18ed483238e0801d475503e9157ea1b1`, before the architecture-fix series began.
