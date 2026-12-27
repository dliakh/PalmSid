# Host Sync Python Package Design

**Date:** 2026-12-17
**Status:** Implemented on `master` (approved 2026-12-17; delivered via `2d844fd`–`e80f5e7`, released in `0.3.0` / `6309f0c`); as-built details for `v0.6.0` are consolidated in `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`.

## Intent

Let a user install the host-side PalmSid sync tools with one command, without manually cloning the repository, and without needing to know where the Python modules live. The first delivery is a Python package. A Homebrew formula that also installs `pilot-xfer` (`pilot-link`) is recorded here as a separate follow-up session.

## Goals

- Install both host sync entry points with one command from a released tag or release artifact:
  - `palmsid-sync`: the core pure-Python PDB/obsidian sync CLI (currently `sync/palmsid_sync.py`).
  - `palmsid-sync-device`: the device/backup wrapper (currently `sync/sync.sh`), including `pilot-xfer` fetch/install, `--backup-dir`, settling delay and wrapper log events.
- Keep the package dependency-free (Python standard library only), matching the current sync tool.
- Track the repository's single version source (`VERSION`) so package metadata and release tags cannot drift.
- Keep running from a checkout working (`python3 sync/palmsid_sync.py`, `sync/sync.sh`), while docs lead with the installed commands.
- Publish `wheel` and `sdist` artifacts on GitHub Release tags and smoke-test that a clean venv can install the wheel and run both commands.
- Document `pilot-link`/`pilot-xfer` as the only external runtime prerequisite for `palmsid-sync-device` when talking to a device (not needed with `--backup-dir`); the Homebrew session will make it an automatic dependency.

## Non-goals (this session)

- No PyPI publication or PyPI trusted-publishing setup yet. One-command installs use a GitHub release tag (`uv tool install`/`pipx install git+...`) or the wheel attached to a GitHub release.
- No `deb`/`rpm` packaging and no Windows-specific packaging.
- No changes to sync policy, PDB format, CLI flags of the core sync, or wrapper semantics.
- No Homebrew formula implementation (see Follow-up below).

## Approaches Considered

1. **Python package with console scripts, install from git tag/release artifacts (chosen).** Smallest maintenance, works on macOS/Linux/Windows Python users, directly meets "one command, no clone". `pilot-xfer` remains documented as an external prerequisite for device transfers.
2. **Homebrew formula only.** Best macOS-native option and can depend on `pilot-link`, but excludes Linux and cannot be implemented without first having an installable Python artifact/versioned release. Deferred to the follow-up session.
3. **Native distro packages (`deb`/`rpm`), `.pkg`, or a zipapp.** More release surface and/or missing dependency handling for a two-script tool; zipapp still can't install `pilot-xfer`. Rejected for now.

## Design

### Package layout

- Add a PEP 621 `pyproject.toml` using `setuptools>=61` (`setuptools.build_meta`).
- Distribution name: `palmsid-sync`; Python requirement `>=3.7` (the sync code uses `dataclasses`); no runtime dependencies.
- Version: dynamic from root `VERSION` via `[tool.setuptools.dynamic]`, so the package version matches the app/release tag (`X.Y.Z`).
- Keep existing modules in `sync/` and expose them with `package-dir = {"" = "sync"}` and `py-modules`: `palmsid_pdb`, `palmsid_state`, `palmsid_sync`, `palmsid_vault`, and new `palmsid_wrapper`. This avoids moving the test suite or breaking direct script execution.
- Console scripts:
  - `palmsid-sync = palmsid_sync:main`
  - `palmsid-sync-device = palmsid_wrapper:main`

### Device wrapper

Port `sync/sync.sh` to `sync/palmsid_wrapper.py` so the installed command uses its own interpreter and does not depend on locating `python3` or `palmsid_sync.py` relative to the script directory. Preserve all existing behavior and env overrides (`PILOT_XFER`, `PILOT_PORT`, `PALMSID_RUN_ID`, `PALMSID_SETTLE_SECONDS`, `--backup-dir`, `--log`, prompts, exit codes, JSON log records, temp-dir cleanup).

- Default sync execution calls `palmsid_sync.main(sync_args)` in-process.
- Support `PALMSID_SYNC=<executable>` as a test/runtime override: when set, the wrapper runs that executable with the sync args instead of calling `palmsid_sync.main`. This lets the existing black-box wrapper tests substitute a fake sync binary.
- Keep `sync/sync.sh` as a tiny POSIX shim that executes `python3 sync/palmsid_wrapper.py "$@"` for backwards compatibility with existing checkouts and docs.

### Release and documentation

- Extend `.github/workflows/release.yml` so the existing tag work flow also builds `dist/*` (`sdist` + `wheel`), smoke-tests wheel installation in a fresh venv (`palmsid-sync --help`, `palmsid-sync-device --help`, metadata version equals `VERSION`), and uploads `dist/*` alongside `PalmSid.prc` and its checksum.
- Update `README.md` with one-command install commands from a release tag (and release wheel), installed command usage examples, the `pilot-xfer` prerequisite for device transfers, and a note that checkout-based invocations still work.
- Update `RELEASING.md` to mention the Python package artifacts in the automated release.

## Follow-up Session: Homebrew Formula (not part of this plan)

- Create a Homebrew tap/formula (e.g. `dliakh/homebrew-palmsid`, formula `palmsid-sync`) that installs the Python package from the GitHub release sdist/wheel and declares `pilot-link` (verify current formula name/availability) and Python as dependencies so `palmsid-sync-device` gets `pilot-xfer` automatically.
- Verify `brew audit --strict --online palmsid-sync` and `brew install --build-from-source` in a clean environment, then check `palmsid-sync --help` and `palmsid-sync-device --help`.
- Update `README.md` install section with the brew command after the formula is published.
- Open items for that session: confirm tap name, whether `pilot-link` is in homebrew-core and its formula name, and whether release automation should update the formula's `url`/`sha256` on each tag.
