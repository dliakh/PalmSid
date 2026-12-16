# Changelog

Versions follow SemVer. `v0.1.0` is the pre-architecture-fix baseline at `23f21fcc18ed483238e0801d475503e9157ea1b1`.

## [0.2.3] - 2026-12-16

### Fixed
- Sync safety-net tests assert the actual title-case vault filenames, so they pass on case-sensitive Linux filesystems as well as macOS.

## [0.2.2] - 2026-12-16

### Fixed
- Layout constant parsing no longer references the removed `ast.Num` attribute on Python 3.14, while retaining the Python 3.5 fallback.

## [0.2.1] - 2026-12-16

### Fixed
- Host test builds suppress GCC's `-Wmultichar` warning so the four-character Palm ID constants compile under `-Werror` on GitHub-hosted Linux runners.

## [0.2.0] - 2026-12-16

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
- Layout validation rejects unrecognized lines and hardens integer constant parsing.
- Conflict artifacts and untitled names use distinct canonical titles; failed link navigation stays out of history.
- Python 3.5 compatibility fallbacks allow the pinned Palm toolchain image to run repository tooling.

Changes in this section are between `23f21fcc18ed483238e0801d475503e9157ea1b1` (`v0.1.0`) and `701e8b55170a6cdee8db810354018023bbf2df31`.

## [0.1.0] - 2026-12-01

Baseline: the working PalmSid app at `23f21fcc18ed483238e0801d475503e9157ea1b1`, before the architecture-fix series began.
