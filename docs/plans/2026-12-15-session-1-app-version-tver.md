# Session 1: App Version (Palm OS `tver`) Implementation Plan

> **As-built update (v0.6.0):** the `tver` resource ID was corrected from 1 to 1000 (Launcher Info); the About dialog reads ID 1000 and the release workflow verifies it. See `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`; `ID 1` references below are historical plan instructions.

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the Palm OS system app-info version (`tver`) report the PalmSid release version from a single `VERSION` source of truth.

**Architecture:** Add a `VERSION` file (SemVer) read by the Makefile. During resource build, generate a small PilRC resource file containing `VERSION ID 1 "<version>"` and compile it with the existing `src/app.rcp` so the produced PRC carries the OS-visible version. No C code and no in-app About-dialog changes.

**Tech Stack:** POSIX make, PilRC, prc-tools/build-prc (existing), Python/cc host tests (existing).

**Spec:** User request (this conversation): "semantic versioning... tagging... displaying the current version number in the application info on the Palm itself"; clarified to "Palm OS system app-info/version for sure" and "no need to duplicate entities" (do not add version to About). Existing About dialog remains unchanged.

## Global Constraints

- Palm OS system app-info version only (`tver` resource the launcher/OS reads). Do NOT surface version in the in-app About dialog (`src/app.rcp` `AlertAbout` / `src/lifecycle.c` handler stay unchanged).
- Single source of truth: `VERSION` file, SemVer `MAJOR.MINOR.PATCH` (e.g. `0.1.0`). No duplicated version literals in source/rcp.
- App version is independent of DB schema version (`src/schema.h` / `PS_DB_SCHEMA_CURRENT` / AppInfo schema bytes in `src/db.c` and `sync/palmsid_pdb.py` must not be repurposed for app version).
- Keep the 68k/Palm OS 3.5 build constraints and existing warning-as-fatal resource build intact (`make` fails on pilrc warnings).
- Bump policy (human process, document it): bump `VERSION` only for meaningful changes — patch=fix, minor=user-visible feature or sync/behavior change, major=breaking DB/sync format. A release = bump `VERSION` + commit + annotated tag `vX.Y.Z`.

## Review Focus

- `VERSION` missing/empty/malformed -> build fails with a clear message (not a silent empty `tver`).
- Generated version resource is actually linked into the PRC (a second pilrc invocation must not overwrite `out/resource_ids.h` / break the stamp; prefer one pilrc invocation taking both inputs).
- `make` works on macOS default make (no GNU-make-only features required by this change).
- Existing host/sync tests still pass; no DB schema/app-info-format byte changes.

---

### Task 1: Add the version source of truth and release note

**Files:**
- Create: `VERSION`
- Modify: `README.md` (small "Versioning / Releasing" section) OR Create: `RELEASING.md` (pick one; prefer `RELEASING.md` to keep README lean)

- [ ] **Step 1: Create `VERSION`**

Content (single line, no `v` prefix):
```text
0.1.0
```
Rationale: matches existing git tag `v0.1.0`; next meaningful change bumps this file.

- [ ] **Step 2: Document the policy**

Add a short note covering:
- Canonical version is `VERSION` (SemVer `MAJOR.MINOR.PATCH`); Palm OS system app-info version (`tver`) is generated from it at build time.
- "Meaningful change" bump rule (patch/minor/major as in Global Constraints).
- Release steps: update `VERSION` -> commit -> `git tag -a vX.Y.Z -m "PalmSid vX.Y.Z"` -> push commit and tag.
- App version is separate from the PalmSidDB schema version.

- [ ] **Step 3: Confirm**

Run: `cat VERSION`
Expected: `0.1.0`

- [ ] **Step 4: Commit**

```bash
git add VERSION RELEASING.md   # or README.md if used instead
git commit -m "docs(release): add VERSION source of truth and release policy"
```

### Task 2: Generate the Palm OS `tver` resource from `VERSION`

**Files:**
- Modify: `Makefile`
- Generated (build output, not committed): `$(BUILD_DIR)/version.rcp` (or equivalent)

**Interfaces:**
- Consumes: `VERSION` file.
- Produces: Make variables/targets `APP_VERSION`, `check-version`, `print-version` (or `version`); a generated `out/version.rcp` containing `VERSION ID 1 "$(APP_VERSION)"`; `out/PalmSid.prc` includes that `tver` resource.

- [ ] **Step 1: Read and validate the version in `Makefile`**

Add near the top (after tool vars):
```make
APP_VERSION := $(strip $(shell cat VERSION 2>/dev/null))
```
Add targets:
```make
check-version:
	@test -n "$(APP_VERSION)" || { echo "missing VERSION" >&2; exit 1; }
	@printf '%s\n' "$(APP_VERSION)" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$$' || { echo "invalid VERSION: $(APP_VERSION) (expected MAJOR.MINOR.PATCH)" >&2; exit 1; }
	@echo "PalmSid version: $(APP_VERSION)"

print-version:
	@printf '%s\n' "$(APP_VERSION)"
```
Add `check-version` to `.PHONY` and make `check-tools` (or `resources`) depend on it so a bad version fails before compilation.

- [ ] **Step 2: Generate the `tver` resource file**

Add a rule (generated into build dir, which is gitignored):
```make
$(BUILD_DIR)/version.rcp: VERSION | $(BUILD_DIR)
	printf 'VERSION ID 1 "%s"\n' "$(APP_VERSION)" > $@
```
(Use `printf` for portability; version is validated so no quoting issue.)

- [ ] **Step 3: Compile the generated resource with existing resources (single pilrc invocation)**

Update the resource rule so the stamp depends on `VERSION` and `$(BUILD_DIR)/version.rcp`, and pilrc compiles both inputs in one call (so the single `-H $(RESOURCE_IDS)` remains authoritative):
```make
$(RESOURCE_STAMP): src/app.rcp $(BUILD_DIR)/version.rcp src/app.h tools/check_layout.py | $(BUILD_DIR) check-tools
	@rm -f $(BUILD_DIR)/*.bin $(RESOURCE_IDS)
	@"$(PILRC)" -H $(RESOURCE_IDS) -o $(BUILD_DIR) src/app.rcp $(BUILD_DIR)/version.rcp > $(BUILD_DIR)/pilrc.log 2>&1 || { cat $(BUILD_DIR)/pilrc.log >&2; exit 1; }
	@if grep -Ei 'warning|error' $(BUILD_DIR)/pilrc.log >/dev/null; then cat $(BUILD_DIR)/pilrc.log >&2; echo "resource compiler warnings are fatal" >&2; exit 1; fi
	@touch $@
```
Implementation note: confirm PilRC accepts multiple `.rcp` inputs in this order (it does in common PilRC usage). If the local PilRC build rejects multiple inputs, fallback: generate a single `$(BUILD_DIR)/app_all.rcp` that contains a line to `include version.rcp`-equivalent content by concatenation (`cat src/app.rcp $(BUILD_DIR)/version.rcp > $(BUILD_DIR)/app_all.rcp`) and compile that one file; keep one `-H` output.

- [ ] **Step 4: Verify the make wiring (no Palm toolchain required for these checks)**

Run: `make print-version`
Expected: `0.1.0`

Run: `make check-version`
Expected: prints `PalmSid version: 0.1.0` and exits 0.

Run (negative): `printf 'bad\n' > /tmp/VERSION.bad && ! make -n print-version VERSION_FILE=/tmp/VERSION.bad` (or temporarily test by running the same grep against a bad value). At minimum confirm the grep rejects `1`, `1.2`, `v1.2.3`, `1.2.3.4`.

- [ ] **Step 5: Commit**

```bash
git add Makefile
git commit -m "build(version): generate Palm OS tver from VERSION"
```

### Task 3: Build/test verification and OS-version confirmation

**Files:**
- No source changes expected. (If a small test/tool script is added to assert version format, place it under `tools/` and wire into `make test`/`make check-version` — only if needed.)

- [ ] **Step 1: Host and sync regression tests**

Run: `make test`
Expected: all host tests pass (`test_engine`, `test_db`, `test_alerts`, `test_navigation`, `test_find`, `test_navstate`) and `python3 -m unittest discover -s tools -p 'test_*.py'` passes.

Run: `make sync-test`
Expected: `python3 -m unittest discover -s sync -p 'test_*.py'` passes.

- [ ] **Step 2: Build the PRC (requires Palm toolchain/SDK)**

Run: `make clean && make build`
Expected: exits 0; `out/PalmSid.prc` produced; `out/version.rcp` contains `VERSION ID 1 "0.1.0"`.

- [ ] **Step 3: Confirm the OS app-info version is present in the build artifact**

Run: `grep -ao "0.1.0" out/PalmSid.prc | head -1` (sanity check the version string is embedded) and/or inspect generated resource bins for a `tver`/`version` resource (e.g. `ls out/*tver* out/*ver* 2>/dev/null; strings out/*.bin | grep 0.1.0`).
Expected: version string `0.1.0` present in the built PRC resources.

Manual confirmation (when emulator/device available): install/load `out/PalmSid.prc` and check Palm OS application info/version display for PalmSid shows `0.1.0`. (This is the authoritative acceptance check for the clarified requirement.)

- [ ] **Step 4: Confirm no About-dialog duplication**

Run: `grep -n "0.1.0\|PS_APP_VERSION" src/app.rcp src/lifecycle.c src/mainform.c src/noteform.c`
Expected: no matches (version not wired into in-app UI).

- [ ] **Step 5: Commit (if any fixups needed) / record verification notes**

If verification required fixups, commit them with a focused message. Otherwise no commit.

## Done when
- `VERSION` is the only version literal for the app.
- `make build` produces a PRC whose Palm OS system app-info version equals `VERSION`.
- About dialog is unchanged.
- Host/sync tests pass.
- Release policy is documented (bump `VERSION` + tag `vX.Y.Z`).
