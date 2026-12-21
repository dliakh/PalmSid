# Host Sync Python Package Implementation Plan

**Implementation status:** Implemented on `master` (`2d844fd`–`e80f5e7`, released in `0.3.0` / `6309f0c`). This plan is kept as the historical execution record.

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the host sync tools installable with one command via a dependency-free Python package (`palmsid-sync`, `palmsid-sync-device`), shipped as wheel/sdist GitHub Release assets.

**Architecture:** Add PEP 621 `pyproject.toml` that maps the existing modules in `sync/` to top-level modules and exposes `palmsid-sync` plus a Python port of the device wrapper as console scripts. Keep `sync.sh` as a compatibility shim and preserve all existing CLI/wrapper behavior and tests. Extend the tag release workflow to build and smoke-test the Python artifacts.

**Tech Stack:** Python 3 standard library, `unittest`, setuptools (`>=61`), `python -m build`, GitHub Actions, POSIX shell.

**Spec:** `docs/superpowers/specs/2026-12-17-sync-python-package-design.md`

## Global Constraints

- Distribution name is `palmsid-sync`; console scripts are `palmsid-sync = "palmsid_sync:main"` and `palmsid-sync-device = "palmsid_wrapper:main"`.
- Python runtime requirement is `>=3.7`; zero third-party runtime dependencies (stdlib only).
- Package version is dynamic from root `VERSION` (no duplicated version literal).
- Existing modules stay in `sync/` (mapped through `package-dir = {"" = "sync"}`) and existing checkout invocations must continue to work.
- Core sync CLI flags/output and sync policy remain unchanged; wrapper behavior must remain equivalent to current `sync/sync.sh` (including prompts, exit codes, temp-dir cleanup, env overrides and wrapper JSON log records).
- `palmsid-sync-device` must work without relying on a shell `palmsid_sync.py` path relative to its install location, and must not require a separately located `python3` once installed.
- Release assets remain `PalmSid.prc` and `PalmSid.prc.sha256`, plus new `dist/*` wheel/sdist; existing pinned action SHAs and the pinned Palm toolchain image must not change.
- Do not publish to PyPI or create the Homebrew formula in this plan.

## Review Focus

- An installed `palmsid-sync-device` invoked from outside the checkout would fail if it still tries to run `$SCRIPT_DIR/palmsid_sync.py` or shell out to `python3` — pinned by the Python wrapper tests in Task 2 and wheel smoke-install in Task 3.
- `pyproject.toml` package-dir/py-modules mapping omits a module or the wrapper module, producing an importable-looking wheel missing code — pinned by `tools/test_packaging.py` in Tasks 1–2 and the smoke-test `--help`/version check in Task 3.
- Package metadata version drifts from `VERSION` — pinned by dynamic-version assertion in `tools/test_packaging.py` and the wheel metadata version check in the release workflow test (Task 3).
- The wrapper port drops a `sync.sh` behavior (failed sync preserves existing PDB, backup-dir round trip, state/log forwarding, custom DB names, prompts, run IDs, missing option errors) — pinned by the existing wrapper test suite updated to invoke `palmsid_wrapper.py` in Task 2.
- A release tag publishes the PRC but omits the wheel/sdist or publishes an uninstallable wheel — pinned by workflow assertions plus the clean-venv install/help check in Task 3.

---

### Task 1: Add PEP 621 packaging and `palmsid-sync` console script

**Files:**
- Create: `pyproject.toml`
- Create: `tools/test_packaging.py`

**Interfaces:**
- Consumes: existing modules `sync/palmsid_sync.py` (`main(argv=None) -> int`), `sync/palmsid_pdb.py`, `sync/palmsid_vault.py`, `sync/palmsid_state.py`; root `VERSION`.
- Produces: `palmsid-sync` console script entry point `palmsid_sync:main`; distribution `palmsid-sync` versioned from `VERSION`.

- [ ] **Step 1: Write the failing packaging tests**

Create `tools/test_packaging.py`:

```python
import unittest
from pathlib import Path

try:
    import tomllib
except ImportError:
    try:
        from pip._vendor import tomli as tomllib
    except ImportError:
        import tomli as tomllib

ROOT = Path(__file__).resolve().parent.parent
PYPROJECT = ROOT / "pyproject.toml"


def load_pyproject():
    with PYPROJECT.open("rb") as handle:
        return tomllib.load(handle)


class PackagingTests(unittest.TestCase):
    def test_project_metadata_is_dependency_free_and_uses_root_version(self):
        data = load_pyproject()
        project = data["project"]
        self.assertEqual(project["name"], "palmsid-sync")
        self.assertEqual(project["requires-python"], ">=3.7")
        self.assertEqual(project.get("dependencies", []), [])
        self.assertIn("version", project["dynamic"])
        self.assertNotIn("version", project)
        self.assertEqual(
            data["tool"]["setuptools"]["dynamic"]["version"],
            {"file": ["VERSION"]},
        )

    def test_sync_console_script_is_declared(self):
        data = load_pyproject()
        self.assertEqual(
            data["project"]["scripts"]["palmsid-sync"],
            "palmsid_sync:main",
        )

    def test_existing_sync_modules_are_mapped_from_sync_directory(self):
        data = load_pyproject()
        setuptools = data["tool"]["setuptools"]
        self.assertEqual(setuptools["package-dir"], {"": "sync"})
        expected = {"palmsid_pdb", "palmsid_state", "palmsid_sync", "palmsid_vault"}
        self.assertEqual(set(setuptools["py-modules"]), expected)
        for module in expected:
            self.assertTrue((ROOT / "sync" / (module + ".py")).is_file())


if __name__ == "__main__":
    unittest.main()
```

- [ ] **Step 2: Run the tests to verify they fail**

Run: `python3 -m unittest discover -s tools -p 'test_packaging.py' -v`
Expected: FAIL because `pyproject.toml` does not exist.

- [ ] **Step 3: Create `pyproject.toml`**

Content:

```toml
[build-system]
requires = ["setuptools>=61"]
build-backend = "setuptools.build_meta"

[project]
name = "palmsid-sync"
dynamic = ["version"]
description = "Two-way sync between PalmSid PDB databases and an Obsidian vault"
readme = "README.md"
requires-python = ">=3.7"
license = {text = "CC0-1.0"}
dependencies = []

[project.scripts]
palmsid-sync = "palmsid_sync:main"

[tool.setuptools]
py-modules = ["palmsid_pdb", "palmsid_state", "palmsid_sync", "palmsid_vault"]
package-dir = {"" = "sync"}

[tool.setuptools.dynamic]
version = {file = ["VERSION"]}
```

- [ ] **Step 4: Run tests and verify a built wheel installs a working command**

Run:
```sh
python3 -m unittest discover -s tools -p 'test_packaging.py' -v
python3 -m pip wheel --no-deps -w /tmp/palmsid-pkg-test .
python3 -m venv /tmp/palmsid-pkg-venv
/tmp/palmsid-pkg-venv/bin/python -m pip install --no-deps /tmp/palmsid-pkg-test/palmsid_sync-$(cat VERSION)-py3-none-any.whl
/tmp/palmsid-pkg-venv/bin/palmsid-sync --help
```
Expected: tests PASS; wheel builds; `palmsid-sync --help` exits 0 and shows the existing `--vault`/`--pdb` arguments. (The wheel build uses build isolation, which may need network access to fetch setuptools>=61.)

- [ ] **Step 5: Run the existing test suites**

Run: `make test sync-test`
Expected: PASS (no behavior change).

- [ ] **Step 6: Commit**

```bash
git add pyproject.toml tools/test_packaging.py
git commit -m "build(sync): add Python package metadata and palmsid-sync console script"
```

---

### Task 2: Port device wrapper to Python console script and keep `sync.sh` shim

**Files:**
- Create: `sync/palmsid_wrapper.py`
- Modify: `sync/sync.sh`
- Modify: `pyproject.toml`
- Modify: `tools/test_packaging.py`
- Modify: `sync/test_sync_wrapper.py`

**Interfaces:**
- Consumes: `palmsid_sync.main(argv=None) -> int`; existing env vars `PILOT_XFER`, `PILOT_PORT`, `PALMSID_RUN_ID`, `PALMSID_SETTLE_SECONDS`; CLI flags `--vault`, `--pdb`, `--state`, `--port`, `--backup-dir`, `--log`, `-h/--help`.
- Produces: `sync/palmsid_wrapper.py` with `main(argv=None) -> int`; console script `palmsid-sync-device = "palmsid_wrapper:main"`; `PALMSID_SYNC` env override for substituting the sync executable; `sync/sync.sh` compatibility shim.

- [ ] **Step 1: Update wrapper tests to target `palmsid_wrapper.py` and expect it to fail**

Modify `sync/test_sync_wrapper.py`:
- Add `import sys`.
- Change `WRAPPER = ROOT / "sync" / "sync.sh"` to `WRAPPER = ROOT / "sync" / "palmsid_wrapper.py"` and add `SYNC_SHIM = ROOT / "sync" / "sync.sh"`.
- In `run_wrapper`, replace the environment entry `"PYTHON": str(self.fake_sync)` with `"PALMSID_SYNC": str(self.fake_sync)`, and change the subprocess invocation from `["sh", str(WRAPPER), *args]` to `[sys.executable, str(WRAPPER), *args]`.
- Add a test that the compatibility shim still works:

```python
def test_sync_shim_forwards_help(self):
    environment = os.environ.copy()
    environment["PYTHON"] = sys.executable
    result = subprocess.run(
        ["sh", str(SYNC_SHIM), "--help"],
        cwd=str(self.root),
        env=environment,
        capture_output=True,
        text=True,
    )
    self.assertEqual(0, result.returncode)
    self.assertIn("Usage:", result.stderr)
```

- Update `tools/test_packaging.py::test_sync_console_script_is_declared` to also assert:

```python
self.assertEqual(
    data["project"]["scripts"]["palmsid-sync-device"],
    "palmsid_wrapper:main",
)
```

- Update `tools/test_packaging.py::test_existing_sync_modules_are_mapped_from_sync_directory` expected set to include `"palmsid_wrapper"`.

- [ ] **Step 2: Run tests to verify they fail**

Run: `python3 -m unittest discover -s sync -p 'test_sync_wrapper.py' -v`
Expected: FAIL because `sync/palmsid_wrapper.py` does not exist.

- [ ] **Step 3: Implement `sync/palmsid_wrapper.py`**

Translate the existing `sync/sync.sh` behavior 1:1. Requirements to pin:

- Module exposes `main(argv=None) -> int` and a `if __name__ == "__main__": sys.exit(main())` guard.
- CLI help/usage (to stderr): `Usage: palmsid-sync-device --vault DIR --pdb PATH [--state PATH] [--port PORT] [--backup-dir DIR] [--log PATH]`.
  - `-h`/`--help`: print usage to stderr, exit 0.
  - Missing option value: stderr `missing value for <option>`, print usage, exit 2.
  - Unknown argument: stderr `unknown argument: <arg>`, print usage, exit 2.
  - Missing `--vault` or `--pdb`: print usage, exit 2 (matches existing tests).
- Env defaults: `PILOT_XFER=pilot-xfer`, `PILOT_PORT=usb:`, run id `PALMSID_RUN_ID` or `uuid.uuid4().hex`, settle seconds `PALMSID_SETTLE_SECONDS` default `2` (treat non-integer as 0, sleep only when > 0).
- With `--backup-dir`: source PDB is `<backup-dir>/<basename(pdb)>`; if absent print `missing <path>` to stderr and exit 1. Otherwise: require `pilot-xfer` on PATH or executable path (`shutil.which`), else stderr `missing pilot-xfer: <value>` exit 1; create a temp dir; print `palmsid-sync-device: waiting for HotSync to fetch <db_name> from the Palm (press the HotSync button now)...` to stderr; run `[pilot_xfer, "-p", port, "-f", db_stem]` with cwd=tempdir and inherited stdio; on non-zero log wrapper error `pilot-xfer fetch failed` and exit 1; verify `<tempdir>/<db_name>` exists else stderr `<db_name> was not found on the Palm`, exit 1.
- Always create a temp dir for the working copy, copy source to `<tempdir>/<db_name>`, ensure parent of final PDB exists, default state to `pdb.parent / ".palmsid_state.json"`.
- Sync args: `--vault`, `--pdb`, `--state`, `--run-id`, plus `--log` when given.
  - If `PALMSID_SYNC` is set, run `[PALMSID_SYNC, *sync_args]` via subprocess.
  - Otherwise call `palmsid_sync.main(sync_args)` in-process and use its return code.
  - On failure log wrapper error `sync failed` and exit 1 before modifying final PDB.
- Copy working PDB back to final PDB after successful sync.
- With `--backup-dir`: ensure backup dir exists and copy final PDB to `<backup-dir>/<db_name>`.
- Without `--backup-dir`: sleep settle seconds, print `palmsid-sync-device: waiting for HotSync to install <db_name> to the Palm (press the HotSync button now)...` to stderr, run `[pilot_xfer, "-p", port, "-i", pdb]` with inherited stdio; on failure log wrapper error `pilot-xfer install failed` exit 1.
- Log wrapper events only when `--log` is given: append JSON line with sorted keys and fields `ts` (UTC ISO Z), `run_id`, `component: "wrapper"`, `outcome` (`ok`/`error`), `vault`, `pdb`, `message`; create parent dirs.
- Clean up the temp dir in a `finally` block.

- [ ] **Step 4: Replace `sync/sync.sh` with the compatibility shim**

Content (keep executable bit):

```sh
#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec "${PYTHON:-python3}" "$SCRIPT_DIR/palmsid_wrapper.py" "$@"
```

- [ ] **Step 5: Add the wrapper module and console script to `pyproject.toml`**

Add `"palmsid_wrapper"` to `py-modules` and add:

```toml
[project.scripts]
palmsid-sync = "palmsid_sync:main"
palmsid-sync-device = "palmsid_wrapper:main"
```

- [ ] **Step 6: Run tests and build/install verification**

Run:
```sh
python3 -m unittest discover -s sync -p 'test_sync_wrapper.py' -v
python3 -m unittest discover -s tools -p 'test_packaging.py' -v
make sync-test
python3 -m pip wheel --no-deps -w /tmp/palmsid-pkg-test .
python3 -m venv /tmp/palmsid-pkg-venv2
/tmp/palmsid-pkg-venv2/bin/python -m pip install --no-deps /tmp/palmsid-pkg-test/palmsid_sync-$(cat VERSION)-py3-none-any.whl
/tmp/palmsid-pkg-venv2/bin/palmsid-sync-device --help
```
Expected: all tests PASS; wheel installs; `palmsid-sync-device --help` exits 0 and prints `Usage:` to stderr.

- [ ] **Step 7: Commit**

```bash
git add sync/palmsid_wrapper.py sync/sync.sh sync/test_sync_wrapper.py pyproject.toml tools/test_packaging.py
git commit -m "feat(sync): package device sync wrapper as palmsid-sync-device"
```

---

### Task 3: Build Python release artifacts in the tag workflow and document installation

**Files:**
- Modify: `.github/workflows/release.yml`
- Modify: `README.md`
- Modify: `RELEASING.md`
- Modify: `tools/test_release_workflow.py`
- Modify: `tools/test_packaging.py`

**Interfaces:**
- Consumes: `pyproject.toml`, `VERSION`, Task 2's two console scripts.
- Produces: GitHub Release assets `dist/palmsid_sync-<version>-py3-none-any.whl` and `dist/palmsid_sync-<version>.tar.gz`; README one-command install docs.

- [ ] **Step 1: Add failing assertions for workflow artifacts and docs**

Update `tools/test_release_workflow.py` (add a test or extend existing assertions) to check `.github/workflows/release.yml` contains:
- `python3 -m venv .package-venv`
- `.package-venv/bin/python -m build --outdir dist`
- `.smoke-venv/bin/palmsid-sync --help`
- `.smoke-venv/bin/palmsid-sync-device --help`
- `importlib.metadata.version("palmsid-sync")`
- `dist/*` in the publish `files:` list.

Update `tools/test_packaging.py`:

```python
def test_readme_documents_installed_commands_and_pilot_xfer_prerequisite(self):
    text = (ROOT / "README.md").read_text(encoding="utf-8")
    self.assertIn("uv tool install", text)
    self.assertIn("pipx install", text)
    self.assertIn("palmsid-sync --vault", text)
    self.assertIn("palmsid-sync-device --vault", text)
    self.assertIn("pilot-xfer", text)
    self.assertIn("--backup-dir", text)
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `python3 -m unittest discover -s tools -p 'test_*.py' -v`
Expected: FAIL on the new workflow/README assertions.

- [ ] **Step 3: Update `.github/workflows/release.yml`**

In the `build-release` job, after the PRC build/verification step, add a Python package build and smoke-install step:

```yaml
      - name: Build and smoke-test sync Python package
        run: |
          python3 -m venv .package-venv
          .package-venv/bin/python -m pip install --upgrade build
          .package-venv/bin/python -m build --outdir dist
          python3 -m venv .smoke-venv
          .smoke-venv/bin/python -m pip install --no-deps dist/*.whl
          .smoke-venv/bin/palmsid-sync --help >/dev/null
          .smoke-venv/bin/palmsid-sync-device --help >/dev/null 2>&1
          .smoke-venv/bin/python -c 'import importlib.metadata, pathlib; assert importlib.metadata.version("palmsid-sync") == pathlib.Path("VERSION").read_text().strip()'
          test -n "$(ls dist/*.whl)"
          test -n "$(ls dist/*.tar.gz)"
```

In the `Verify release assets` step, add checks that `dist/` has the wheel and sdist. In the `Publish GitHub Release` step, extend `files:`:

```yaml
          files: |
            out/PalmSid.prc
            out/PalmSid.prc.sha256
            dist/*
```

- [ ] **Step 4: Update `README.md`**

In the "Syncing with Obsidian" section, add an installation subsection before the existing usage commands. Include:
- One-command install from a release tag (tell the reader to substitute the latest tag for `vX.Y.Z`):
  ```sh
  uv tool install "git+https://github.com/dliakh/PalmSid.git@vX.Y.Z"
  # or
  pipx install "git+https://github.com/dliakh/PalmSid.git@vX.Y.Z"
  ```
- Alternatively install the wheel attached to the GitHub Release, using its release asset URL.
- Installed command examples:
  ```sh
  palmsid-sync --vault /path/to/vault --pdb /path/to/PalmSidDB.pdb
  palmsid-sync-device --vault /path/to/vault --pdb /path/to/PalmSidDB.pdb
  ```
- Note that `palmsid-sync-device` requires `pilot-xfer` (from pilot-link) for direct device HotSync transfers, or `--backup-dir` to work from a local HotSync backup without `pilot-xfer`.
- Keep the existing checkout-based commands (`python3 sync/palmsid_sync.py ...`, `sync/sync.sh ...`) under a "From a checkout" note.

- [ ] **Step 5: Update `RELEASING.md`**

In "Automated release artifacts", state that the tag workflow also builds and smoke-tests `palmsid_sync` wheel and sdist from the same `VERSION`/tag, and attaches `dist/*` to the GitHub Release.

- [ ] **Step 6: Run tests and verify**

Run:
```sh
make test sync-test
python3 -m unittest discover -s tools -p 'test_release_workflow.py' -v
python3 -m unittest discover -s tools -p 'test_packaging.py' -v
```
Expected: PASS. Also ensure `git diff --check` is clean.

- [ ] **Step 7: Commit**

```bash
git add .github/workflows/release.yml README.md RELEASING.md tools/test_release_workflow.py tools/test_packaging.py
git commit -m "ci(release): build sync Python package artifacts and document install"
```

---

## Follow-up (separate session, not implemented here)

The Homebrew formula work is intentionally excluded from this plan. Read the "Follow-up Session: Homebrew Formula" section of `docs/superpowers/specs/2026-12-17-sync-python-package-design.md` for the recorded context, constraints, and open questions before starting that session.
