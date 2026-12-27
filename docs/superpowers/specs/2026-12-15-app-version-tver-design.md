# PalmSid App Version (Palm OS `tver`) — Design

**Date:** 2026-12-15  
**Status:** Approved (user approved short design in chat)  
**Scope:** Session 1 only (semantic versioning + OS/launcher app-info version). GitHub release pipeline is deferred to session 2.  
**Implementation status:** Implemented on `master` (`0790aae`, `2f88ce0`, `250a773`); as-built updated for `v0.6.0` (see `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`). The original `VERSION ID 1` design was corrected to Launcher `tver` ID 1000 during the guidelines audit; the About dialog now reads that same resource, and the tag-triggered release workflow verifies ID 1000. See `VERSION`, `Makefile`, `RELEASING.md`, and the as-built system specification.

## Intent

Give PalmSid an explicit SemVer identity so releases are consistent and the Palm OS launcher/system app-info shows the current version. The version is bumped only for meaningful changes.

## Goals

- Palm OS system/launcher app-info version (`tver`) reports the PalmSid release version.
- A single source of truth for the app version.
- Document the bump/tag/release policy.

## Non-goals

- ~~No version shown in the in-app About dialog (and no About-dialog text change).~~ Superseded in `v0.6.0`: the standard About dialog displays the version read from the same `tver` ID 1000 resource as the Launcher.
- ~~No GitHub Actions/release pipeline (session 2).~~ Session 2 and later releases added the tag-triggered workflow; see `RELEASING.md` and the as-built system specification.
- No automatic version bumping.
- No changes to the PalmSidDB schema version or on-disk/app-info schema bytes (the app version remains independent of DB schema).

## Constraints

- Palm OS 3.5 / 68k build (`m68k-palmos-gcc`, `pilrc`, `build-prc`).
- `pilrc` warnings are treated as fatal by the build (existing behavior preserved).
- Must work with macOS default `make`.
- DB schema version (`src/schema.h` `PS_DB_SCHEMA_CURRENT` and schema bytes in `src/db.c` / `sync/palmsid_pdb.py`) is independent of the app version and must not be repurposed.

## Approaches considered

1. **`VERSION` file + generated `tver` at build time (chosen).** `VERSION` holds `0.1.0` (SemVer) at original design time and `VERSION` is the single source of truth. Makefile validates it and generates `out/version.rcp` containing `VERSION ID 1000 "<version>"` (the original `ID 1` was corrected during the guidelines audit so the Launcher can display it), compiled with `src/app.rcp` in one `pilrc` invocation. Deterministic, single source of truth, explicit bump point.
2. **Hardcode `VERSION "..."` in `src/app.rcp` (rejected).** Simple but duplicates the version across rcp/tags/docs and drifts.
3. **Derive from `git describe` (rejected).** Implicit; ambiguous on untagged/dirty builds, not a clean SemVer, and less reproducible outside the exact git context.

## Design

### Source of truth

- Add a `VERSION` file at the repo root containing a single line: `0.1.0` (SemVer `MAJOR.MINOR.PATCH`, no `v` prefix). This matches the existing `v0.1.0` tag.
- `VERSION` is the only app-version literal for the app.

### Build integration

- `Makefile` reads and validates the version:
  - `APP_VERSION := $(strip $(shell cat VERSION 2>/dev/null))`
  - `check-version` fails with a clear message if `VERSION` is missing/empty or does not match `^[0-9]+\.[0-9]+\.[0-9]+$`.
  - `print-version` prints the version.
  - `check-version` is wired so a bad version fails before resource compilation (e.g. dependency of `check-tools` / resource build).
- Generate `out/version.rcp` (build dir, gitignored) from `VERSION`:
  - `printf 'VERSION ID 1000 "%s"\n' "$(APP_VERSION)" > out/version.rcp`
- Compile the generated resource with existing resources in a **single** `pilrc` invocation so the single `-H $(RESOURCE_IDS)` remains authoritative and the existing fatal-warning check applies:
  - `pilrc -H $(RESOURCE_IDS) -o $(BUILD_DIR) src/app.rcp $(BUILD_DIR)/version.rcp`
  - Fallback only if the local `pilrc` rejects multiple inputs: generate one combined rcp (concatenate `src/app.rcp` + `out/version.rcp`) and compile that single file.
- The resource stamp depends on `VERSION` (and the generated version rcp) so version bumps rebuild resources.

### What stays unchanged

- DB schema/constants and PDB format (`src/schema.h`, `src/db.c`, `sync/palmsid_pdb.py`).
- At original `v0.1.0` design time no version was surfaced in-app; `v0.6.0` later added the standard About dialog that displays the same `tver` ID 1000 string (`AboutForm` fields in `src/app.rcp`, `PSBuildAboutVersion` in `src/lifecycle.c`).

### Release policy (documented)

Add `RELEASING.md` covering:
- Canonical version is `VERSION` (SemVer); the Palm OS system app-info `tver` is generated from it at build time.
- Bump policy (meaningful changes only): patch = fix; minor = user-visible feature or sync/behavior change; major = breaking DB/sync format.
- Release steps: update `VERSION` -> commit -> `git tag -a vX.Y.Z -m "PalmSid vX.Y.Z"` -> push commit and tag.
- App version is separate from the PalmSidDB schema version.

## Verification

- `make print-version` prints `0.1.0`; `make check-version` passes.
- Invalid/missing `VERSION` fails with a clear error (not an empty `tver`).
- `make test` and `make sync-test` pass (no regressions).
- `make clean && make build` produces `out/PalmSid.prc`; `out/version.rcp` contains `VERSION ID 1000 "<version>"` (Launcher `tver` ID 1000); the version string is embedded in the built PRC resources and verified by the release workflow and contract tests.
- Manual (authoritative, when emulator/device available): install/load `out/PalmSid.prc` and confirm Palm OS app info shows version `0.1.0`.
- `grep` confirms no `0.1.0` / version wiring in `src/app.rcp` About or C UI code.

## Out of scope / follow-up

- Session 2: GitHub Actions tag-triggered build that publishes `PalmSid.prc` (+ checksum) to a GitHub Release, with a pinned/verified Palm toolchain and a tag==`VERSION` guard.
