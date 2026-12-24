# Changelog

Versions follow SemVer. `v0.1.0` is the pre-architecture-fix baseline at `23f21fcc18ed483238e0801d475503e9157ea1b1`.

## [0.5.0] - 2026-12-24

### Added
- 5-way rocker navigation support across `MainForm`, `NoteForm`, `LinkForm`, and `InsertLinkForm`, with explicit `fnav` resources and standard navigation order.
- Note-body link-cursor mode: Up/Down selects the previous/next `[[link]]` occurrence with auto-scroll, Center follows the selected link, and the text insertion cursor is hidden while links are highlighted.
- Host-tested pure link-occurrence scanner, link-cursor state machine, and palmOne/Handspring navigation event decoder.
- Runtime-gated focus handoff for palmOne Navigator v1 devices (including Tungsten E) using a synthetic focus-take event when focus API traps are unavailable; HsNav/FrmNav selector traps are used only when feature-detected.
- Future milestone plan for Left-button link-history back navigation (`docs/plans/2026-12-24-link-cursor-left-back-future-milestone.md`).

### Changed
- Note-screen focus/activation flow now avoids an extra Center press when opening a note from the note list, after following a link, or after returning to the note list with a selection.
- Link selection uses Up/Down reading order; Left/Right are currently consumed no-ops in link-cursor mode, reserved for future back navigation.
- Updated 5-way navigation spec and implementation plan documentation.

### Fixed
- Legacy palmOne Navigator v1 devices no longer fail with `Sys 0505` when Center is pressed; unsupported selector traps are not called.
- Opening a note after a link navigation restores editing focus/cursor state consistently and preserves focused link-selection behavior.
- Selecting a link at the end of a long note scrolls the body so the selected link is visible immediately.

Changes in this section are between `v0.4.0` and `v0.5.0`.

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
