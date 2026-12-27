# Design: first release baseline, changelog, and v0.2.0 tag

**Status:** Implemented on `master` (`7bae9d0`, `701e8b5`, `6bd7523`, and follow-up changelog/version bumps through `e513da6`). Later releases extended the workflow to the pinned Docker build, Python package assets, `VERSION ID 1000`, and prepended `docs/releasing/RELEASE_NOTES.md`; see `RELEASING.md`, `.github/workflows/release.yml`, and `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`.

## Intent

PR #7 adds a tag-triggered release workflow. Once it merges, we need one real tag push to exercise the workflow and a durable changelog describing what changed. There are currently no tags, and `VERSION` is still `0.1.0`. The user identified `v0.1.0` as the state when the app was more or less working, before the architecture-fix series began.

## Goals

- Mark the pre-architecture-fix baseline as `v0.1.0`.
- Publish the first real GitHub release as `v0.2.0` from post-merge `master`.
- Add a curated `CHANGELOG.md` covering changes since the baseline.
- Leave the release workflow itself unchanged.

## Non-goals

- No published artifact for the baseline `v0.1.0` tag.
- No exhaustive commit-by-commit log.
- No history rewriting and no manual GitHub asset upload.
- No further changes to `.github/workflows/release.yml` beyond PR #7.

## Constraints

- The workflow hard-fails unless the tag equals `v$(cat VERSION)`, so `VERSION` must be `0.2.0` before the `v0.2.0` tag is pushed.
- For a tag push, GitHub Actions reads the workflow from the tagged commit. The baseline tag points to a commit that predates `release.yml`, so it intentionally will not trigger publishing.
- PR #7 must merge before `v0.2.0` is tagged, or the tagged commit will not contain the workflow.
- There are no existing tags, so `v0.1.0` must be created as a historical baseline.

## Approaches

- **Curated summary (chosen):** human-readable `Added` / `Changed` / `Fixed` sections plus the exact commit range. Readable, and it omits docs/status bookkeeping commits.
- **Exhaustive commit list:** every commit subject grouped by conventional-commit prefix. Auditable but noisy.
- **GitHub release notes only:** rely on `generate_release_notes: true` with no repo file. Least maintenance, but no durable repository changelog.

## Decisions

- **Baseline tag:** annotated `v0.1.0` at `23f21fc` (2026-12-01, “Auto-detect the installed Palm OS SDK”), interpreted as the last working state before architecture fixes started on 2026-12-03.
- **Version bump:** `VERSION` becomes `0.2.0`. This is a minor bump because the range includes user-visible sync and behavior changes plus security fixes; it does not introduce a declared breaking DB/schema format change.
- **Changelog file:** root `CHANGELOG.md` with `0.2.0` dated 2026-12-16 and `0.1.0` dated 2026-12-01. The `0.2.0` entry will group:
  - Added: release workflow, VERSION-derived `tver`, sync-wrapper tests and safety-net coverage.
  - Changed: architecture modularization across DB, sync, navigation, and UI; link/navigation behavior; SDK discovery.
  - Fixed: security hardening, PDB/state consistency, layout parsing, conflict/title handling, and build compatibility.
  - The `0.1.0` entry will summarize the working baseline app and link to `23f21fc`.
- **Delivery:** add a follow-up commit to PR #7 containing `CHANGELOG.md` and the `VERSION` bump. After merge, create annotated tags locally: `v0.1.0` at `23f21fc` and `v0.2.0` at merged `master`. Push tags only after explicit confirmation, then observe the workflow and verify the release assets.
- **Failure handling:** if the `v0.2.0` workflow fails, fix forward on `master` and tag the next patch version. Do not delete or recreate a published tag.

## What is left to the builder

- Generate exact bullet wording from `git log --no-merges 23f21fc..HEAD` and keep it consistent with `RELEASING.md`.
- Run `make check` and `python3 tools/test_release_workflow.py` after adding the files.
- Ask before pushing any tag.
- After the tag push, report the Actions run and the release URL, and confirm both `PalmSid.prc` and `PalmSid.prc.sha256` are attached.
