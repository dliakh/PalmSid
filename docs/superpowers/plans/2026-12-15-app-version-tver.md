# App Version (Palm OS `tver`) Implementation Plan

**Implementation status:** Implemented on `master` (`0790aae`, `2f88ce0`, `250a773`). This plan is kept as the historical execution record.

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the Palm OS launcher/system app-info version (`tver`) report the PalmSid release version from a single `VERSION` source of truth.

**Architecture:** Add a root `VERSION` file (SemVer). The Makefile validates it, generates `out/version.rcp` containing `VERSION ID 1 "<version>"`, and compiles it with `src/app.rcp` in one `pilrc` invocation so the built PRC carries the OS-visible version. No C code, no in-app About-dialog change, no DB/schema change.

**Tech Stack:** POSIX make, PilRC, prc-tools/build-prc (existing), Python/cc host tests (existing).

**Spec:** `docs/superpowers/specs/2026-12-15-app-version-tver-design.md`

> **As-built update (v0.6.0):** the `tver` resource ID was corrected from 1 to 1000 so the Palm OS Launcher displays the version; the About dialog also reads ID 1000, and the release workflow verifies it. See `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md` for current behavior; `ID 1` references below are historical plan instructions.

## Global Constraints

- Palm OS system/launcher app-info version only (`tver` resource). Do NOT surface version in the in-app About dialog (`src/app.rcp` `AlertAbout` and `src/lifecycle.c` remain unchanged).
- Single source of truth: root `VERSION` file, SemVer `MAJOR.MINOR.PATCH` (e.g. `0.1.0`), no `v` prefix, no duplicated version literals in source/rcp.
- App version is independent of DB schema version (`src/schema.h` `PS_DB_SCHEMA_CURRENT` and schema bytes in `src/db.c` / `sync/palmsid_pdb.py` must not change).
- Preserve 68k/Palm OS 3.5 build constraints and fatal `pilrc` warning behavior (`resource compiler warnings are fatal`).
- Works with macOS default `make` (no GNU-make-only features required by this change).
- Bump policy (human process): patch=fix, minor=user-visible feature or sync/behavior change, major=breaking DB/sync format. Release = bump `VERSION` + commit + annotated tag `vX.Y.Z`.

## Review Focus

- `VERSION` missing/empty/malformed -> build fails early with a clear message (not a silent/empty `tver`). Most likely: a typo like `v0.1.0` or trailing garbage passes/fails unexpectedly.
- Generated version resource is actually linked into the PRC and the single `-H $(RESOURCE_IDS)` header remains authoritative (a second `pilrc` invocation that overwrites `out/resource_ids.h` would break the build).
- `pilrc` multi-input handling: if the local `pilrc` rejects `src/app.rcp out/version.rcp` in one invocation, the fallback must still compile one authoritative resource set and keep fatal-warning behavior.
- Version bump does not trigger a rebuild unless the resource stamp depends on `VERSION` / the generated rcp.
- No accidental About-dialog/DB/schema drift (version string must not appear in C UI code; schema constants/bytes unchanged).

---

## File Structure

- Create: `VERSION` — canonical app version (`0.1.0`).
- Create: `RELEASING.md` — version/tag/release policy (small, keeps README lean).
- Modify: `Makefile` — version validation, generated `out/version.rcp`, resource build wiring.
- Generated (not committed, already under `out/` gitignore): `out/version.rcp`.
- Unchanged: `src/app.rcp`, `src/lifecycle.c`, `src/schema.h`, `src/db.c`, `sync/palmsid_pdb.py`.

### Task 1: Add version source of truth and release policy

**Files:**
- Create: `VERSION`
- Create: `RELEASING.md`

**Interfaces:**
- Produces: `VERSION` file containing exactly `0.1.0` (single line, SemVer `MAJOR.MINOR.PATCH`, no `v` prefix), consumed by Makefile and release process.

- [ ] **Step 1: Create `VERSION`**

Write `VERSION` with this exact content:
```text
0.1.0
```

- [ ] **Step 2: Confirm `VERSION` content**

Run: `cat VERSION`
Expected: `0.1.0`

- [ ] **Step 3: Create `RELEASING.md`**

Create `RELEASING.md` with these exact facts (wording may be tight/clear, but must include every item):
- Canonical app version is the root `VERSION` file (SemVer `MAJOR.MINOR.PATCH`, no `v` prefix).
- The Palm OS system/launcher app-info version (`tver`) is generated from `VERSION` at build time; the in-app About dialog does not show the version.
- Bump only for meaningful changes: patch = fix; minor = user-visible feature or sync/behavior change; major = breaking DB/sync format.
- App version is independent of the PalmSidDB schema version (`PS_DB_SCHEMA_CURRENT` / AppInfo schema bytes).
- Release steps:
  1. Update `VERSION` to `X.Y.Z`.
  2. Commit the change.
  3. Create annotated tag: `git tag -a vX.Y.Z -m "PalmSid vX.Y.Z"`.
  4. Push the commit and tag.

- [ ] **Step 4: Confirm policy file exists**

Run: `grep -n "Palm OS system/launcher app-info version" RELEASING.md`
Expected: a matching line.

- [ ] **Step 5: Commit**

```bash
git add VERSION RELEASING.md
git commit -m "docs(release): add VERSION source of truth and release policy"
```

### Task 2: Generate the Palm OS `tver` resource from `VERSION`

**Files:**
- Modify: `Makefile`
- Generated: `out/version.rcp`

**Interfaces:**
- Consumes: `VERSION`.
- Produces: Make variables/targets `APP_VERSION`, `check-version`, `print-version`; generated `$(BUILD_DIR)/version.rcp` containing `VERSION ID 1 "$(APP_VERSION)"`; `$(PRC)` includes the `tver` resource.

- [ ] **Step 1: Add version variables and validation targets**

In `Makefile`, near the top (after tool vars / before build vars), add:
```make
APP_VERSION := $(strip $(shell cat VERSION 2>/dev/null))
```

Add targets (and add `check-version print-version` to `.PHONY`):
```make
check-version:
	@test -n "$(APP_VERSION)" || { echo "missing VERSION" >&2; exit 1; }
	@printf '%s\n' "$(APP_VERSION)" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$$' || { echo "invalid VERSION: $(APP_VERSION) (expected MAJOR.MINOR.PATCH)" >&2; exit 1; }
	@echo "PalmSid version: $(APP_VERSION)"

print-version:
	@printf '%s\n' "$(APP_VERSION)"
```

Wire `check-version` so it runs before resource compilation. Preferred: make `check-tools` depend on `check-version` (keeps the existing `resources`/build dependency chain) OR make `$(RESOURCE_STAMP)` depend on `check-version`. Use one clear dependency (not both redundant).

- [ ] **Step 2: Add the generated version resource rule**

Add:
```make
$(BUILD_DIR)/version.rcp: VERSION | $(BUILD_DIR)
	printf 'VERSION ID 1 "%s"\n' "$(APP_VERSION)" > $@
```

Use `printf` (portable). The version is validated by `check-version`, so quoting is safe for the `MAJOR.MINOR.PATCH` form.

- [ ] **Step 3: Wire `pilrc` to compile both resource inputs in one invocation**

Update `$(RESOURCE_STAMP)` so it depends on `VERSION` and `$(BUILD_DIR)/version.rcp`, and compiles both inputs together (single `-H` output, preserving fatal-warning handling):

```make
$(RESOURCE_STAMP): src/app.rcp $(BUILD_DIR)/version.rcp src/app.h tools/check_layout.py | $(BUILD_DIR) check-tools
	@rm -f $(BUILD_DIR)/*.bin $(RESOURCE_IDS)
	@"$(PILRC)" -H $(RESOURCE_IDS) -o $(BUILD_DIR) src/app.rcp $(BUILD_DIR)/version.rcp > $(BUILD_DIR)/pilrc.log 2>&1 || { cat $(BUILD_DIR)/pilrc.log >&2; exit 1; }
	@if grep -Ei 'warning|error' $(BUILD_DIR)/pilrc.log >/dev/null; then cat $(BUILD_DIR)/pilrc.log >&2; echo "resource compiler warnings are fatal" >&2; exit 1; fi
	@touch $@
```

If the local `pilrc` rejects multiple `.rcp` inputs, use this fallback instead (same single `-H`, same warning check): generate `$(BUILD_DIR)/app_all.rcp` by concatenating `src/app.rcp` and `$(BUILD_DIR)/version.rcp`, then compile only `$(BUILD_DIR)/app_all.rcp`. Do not invoke `pilrc` twice with the same `-H`.

- [ ] **Step 4: Verify the make wiring (no Palm toolchain required)**

Run: `make print-version`
Expected: `0.1.0`

Run: `make check-version`
Expected: prints `PalmSid version: 0.1.0` and exits 0.

Run: `printf 'VERSION ID 1 "%s"\n' "$(make -s print-version)"` (or inspect the rule logic by generating the file via `make out/version.rcp` only if build dir/tooling allows in this environment; otherwise confirm by reading the rule). Minimum check: the rule text uses `VERSION ID 1` and `$(APP_VERSION)`.

Run a negative validation check (shell-level, no file mutation required in repo): `printf 'bad\n' | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$'`
Expected: exits non-zero (confirms the regex rejects malformed versions). Also mentally confirm it rejects `v1.2.3`, `1.2`, `1.2.3.4`.

- [ ] **Step 5: Confirm no source/UI drift**

Run: `grep -n "0.1.0" src/app.rcp src/lifecycle.c src/mainform.c src/noteform.c src/db.c src/schema.h`
Expected: no matches.

- [ ] **Step 6: Commit**

```bash
git add Makefile
git commit -m "build(version): generate Palm OS tver from VERSION"
```

### Task 3: Verify build/tests and OS-version embedding

**Files:**
- No source changes expected. (Only fixups if verification reveals an issue.)

**Interfaces:**
- Consumes: everything from Tasks 1-2.
- Produces: verified `out/PalmSid.prc` embedding `tver` `0.1.0`; passing host/sync tests.

- [ ] **Step 1: Run host regression tests**

Run: `make test`
Expected: exits 0; `test_engine`, `test_db`, `test_alerts`, `test_navigation`, `test_find`, `test_navstate` pass; `python3 -m unittest discover -s tools -p 'test_*.py'` passes.

- [ ] **Step 2: Run sync regression tests**

Run: `make sync-test`
Expected: exits 0; `python3 -m unittest discover -s sync -p 'test_*.py'` passes.

- [ ] **Step 3: Build the PRC (requires local Palm toolchain/SDK)**

Run: `make clean && make build`
Expected: exits 0; `out/PalmSid.prc` produced; `out/version.rcp` contains `VERSION ID 1 "0.1.0"`.

- [ ] **Step 4: Confirm `tver` is embedded in build artifacts**

Run: `cat out/version.rcp`
Expected: `VERSION ID 1 "0.1.0"`

Run: `grep -ao "0.1.0" out/PalmSid.prc | head -1`
Expected: `0.1.0`

Run: `strings out/*.bin | grep -n "0.1.0" | head -5` (or inspect the generated version resource bin name if present)
Expected: shows `0.1.0` in a generated resource bin.

- [ ] **Step 5: Confirm scope boundaries**

Run: `grep -n "0.1.0" src/app.rcp src/lifecycle.c src/mainform.c src/noteform.c src/db.c src/schema.h sync/palmsid_pdb.py`
Expected: no matches (version not wired into in-app UI and not mixed into DB/schema).

Manual authoritative check (when emulator/device available): install/load `out/PalmSid.prc` and confirm Palm OS application info shows version `0.1.0` for PalmSid.

- [ ] **Step 6: Commit fixups only if needed**

If verification required a fix, commit it with a focused message (e.g. `fix(build): ...`). If no fixups, no commit.

## Done when

- `VERSION` is the only app-version literal for the app.
- `make build` produces a PRC whose Palm OS system/launcher app-info version equals `VERSION`.
- About dialog and DB/schema are unchanged.
- `make test` and `make sync-test` pass.
- Release policy is documented (bump `VERSION` + tag `vX.Y.Z`).
