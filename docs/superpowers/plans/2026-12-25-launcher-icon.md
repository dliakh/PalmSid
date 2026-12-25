# Launcher Icon Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the unframed diamond 1-bit launcher icon with a circular badge that matches Palm OS built-in launcher icons on Palm III monochrome, and attempt an optional, timeboxed Tungsten E high-density/colour variant.

**Architecture:** Keep `tools/generate_palmsid_icons.py` as the artwork source of truth for the existing 1-bit PBM/BMP assets (`icon_lg_1bpp.*`, `icon_sm_1bpp.*`) and the existing `ICONFAMILYEX`/`SMALLICONFAMILYEX` resources. Tighten `tools/test_guidelines_contract.py` around the circular structure, regenerate both assets, and make the hi-res variant a separate optional task that can cleanly fall back to a follow-up milestone.

**Tech Stack:** Python 3 standard-library bitmap generator, ASCII PBM (P1) + 1-bit BMP, Palm OS resource file `src/app.rcp`, PilRC 3.2, host contract tests, POSE64/Tungsten E verification.

**Spec:** `docs/superpowers/specs/2026-12-25-v0.6-release-design.md` (Icon details)

## Global Constraints

- PalmSid targets Palm OS 3.5 with SDK 5r3 headers and PilRC 3.2; PilRC warnings are fatal and the build must stay warning-free.
- Required 1-bit resources keep the existing filenames (`resources/icons/icon_lg_1bpp.pbm/.bmp`, `icon_sm_1bpp.pbm/.bmp`) and resource blocks. Large icon is 22×22, small icon 15×9.
- PBM is what PilRC reads (64-bit BMP loader is broken); BMP remains the human-facing artwork. Both must carry identical pixels and match the generator grids.
- `ICONFAMILYEX`/`SMALLICONFAMILYEX` declarations and resource dimensions must remain contract-tested. Do not hand-edit generated assets; regenerate with `python3 tools/generate_palmsid_icons.py`.
- The optional Tungsten E hi-res/colour task is timeboxed and must not leave partial/broken resource entries or block the release; if the pinned toolchain cannot do it cleanly, record a future-milestone plan and skip it.
- Do not commit untracked machine-local files.

## Review Focus

- The 22×22 large icon reads as a circular badge (corners background, ring touches the mid-edges, non-empty glyph inside) rather than the old full-canvas diamond.
- Small 15×9 icon stays legible and stylistically consistent with the large badge, with no blank/all-black pixels.
- Generator drift/BMP-PBM agreement tests catch hand-edits; `make test` and the resource build pass with zero PilRC warnings.
- Optional hi-res attempt does not change the working 1-bit entries or prevent the release if deferred.

---

### Task 1: Circular 1-bit launcher icon

**Requirement:** Spec Goals / Icon details / Session 4 — replace the diamond with a native-style circular 1-bit badge for Palm III monochrome, keep the small icon consistent, and keep the generator as the tested source of truth.

**Files:**
- Modify: `tools/generate_palmsid_icons.py`
- Modify: `tools/test_guidelines_contract.py`
- Regenerate: `resources/icons/icon_lg_1bpp.pbm`, `resources/icons/icon_lg_1bpp.bmp`, `resources/icons/icon_sm_1bpp.pbm`, `resources/icons/icon_sm_1bpp.bmp`

**Interfaces:**
- Generator exports `large_icon` (22-row, 22-column ASCII grid) and `small_icon` (9-row, 15-column ASCII grid) instead of `large_gem`/`small_gem`; `main()` writes the same four files.
- `tools/test_guidelines_contract.py` imports those names and verifies the circular badge structure.

#### RED

- [ ] **Step 1: Update the failing contract tests**

In `tools/test_guidelines_contract.py`:

- Replace the generator grid references `large_gem`/`small_gem` with `large_icon`/`small_icon`.
- Add `test_large_icon_is_a_circular_badge`:
  - read `icon_lg_1bpp.pbm` as 22×22;
  - all four corner pixels are background (`False`);
  - the middle row (row 11) has a black pixel within the first 3 columns and within the last 3 columns (ring touches left/right), and the middle column band (columns 10/11) has a black pixel within the first 3 rows and last 3 rows (ring touches top/bottom);
  - horizontal symmetry: each row equals its reverse; vertical symmetry: `rows == list(reversed(rows))`;
  - the inner 14×14 region (`rows[4:18]`, columns 4..17) contains at least one black pixel and at least one white pixel (a non-empty interior glyph on a white interior).
- Keep the existing tests for 22×22/15×9 sizes, BMP/PBM agreement, generator drift, and non-blank icons; the small-icon non-blank check remains in place.

Run: `python3 -m unittest tools/test_guidelines_contract.py`
Expected: FAIL because the generator still has the old grid names and the old icon is not a circular badge.
If it passes unexpectedly: the test is not reading the generator's real grids or the icon already satisfies the badge assertions — stop and investigate.

#### GREEN

- [ ] **Step 2: Replace the generator artwork**

In `tools/generate_palmsid_icons.py` replace `large_gem` and `small_gem` with `large_icon` and `small_icon` drawn as a native-style circular badge:

- 22×22 large: 1-pixel black circular ring filling the 22×22 canvas (white corners/background), white interior, and a simple high-contrast note/link glyph in the middle (e.g. a small note page/lines or bracket-link mark that remains recognizable in 1-bit). Ensure horizontal and vertical symmetry, corners background, and ring touching mid-edges satisfy the tests. Keep all other generator/encoding logic unchanged.
- 15×9 small: a simplified, legible version of the same circular badge/glyph; keep it non-blank with background visible.

- [ ] **Step 3: Regenerate assets and run tests**

Run: `python3 tools/generate_palmsid_icons.py`
Then: `python3 -m unittest tools/test_guidelines_contract.py`
Expected: PASS (all icon/contract tests).

Run: `make test && make sync-test && python3 tools/check_layout.py`
Expected: all pass.

#### REFACTOR

- [ ] **Step 4: Look for cleanup opportunities**

Look for: hand-edited generated assets; duplicated grid-size/encoding logic; stale `large_gem`/`small_gem` references or comments; keep generator constants/comments accurate for the badge. Ensure the tests still cover dimensions, resource declarations, BMP/PBM agreement, generator drift, and non-blank icons.
Run: `python3 -m unittest tools/test_guidelines_contract.py && make test && make sync-test && python3 tools/check_layout.py`
Expected: all pass.

- [ ] **Step 5: Verify resource build**

Run the pinned Docker build command from the release design (`out/PalmSid.prc`); if `pose64` and a Palm III/Palm IIIx ROM are available, install and inspect the launcher screenshot.
Expected: exit 0, no PilRC warnings, launcher icon is circular and legible.

- [ ] **Step 6: Commit**

```bash
git add tools/generate_palmsid_icons.py tools/test_guidelines_contract.py resources/icons/icon_lg_1bpp.pbm resources/icons/icon_lg_1bpp.bmp resources/icons/icon_sm_1bpp.pbm resources/icons/icon_sm_1bpp.bmp
git commit -m "feat(icon): give the launcher icon a circular native badge"
```

### Task 2: Optional Tungsten E hi-res/colour icon (timeboxed, skippable)

**Requirement:** Spec Goals / Icon details / Session 5 — optionally add a verified high-density/colour icon-family entry for Tungsten E; if the pinned toolchain or format blocks it cleanly, defer it to a written follow-up milestone without touching the working 1-bit entries.

**Files:**
- If feasible: modify `tools/generate_palmsid_icons.py`, `src/app.rcp`, `tools/test_guidelines_contract.py`, add generated hi-res asset(s) under `resources/icons/`.
- If deferred: create `docs/plans/2026-12-25-tungsten-e-icon-future-milestone.md`.

**Interfaces:**
- Consumes the existing `ICONFAMILYEX`/`SMALLICONFAMILYEX` blocks and generator.
- Produces either verified additional high-density `BITMAP` entries for the icon family or a written follow-up milestone; never partial switching of the working 1-bit entries.

#### RED

- [ ] **Step 1: Probe the pinned toolchain and Palm OS format**

Inspect the pinned PilRC 3.2/build image for supported `ICONFAMILYEX` bitmap formats, `DENSITY`/`BPP` combinations, and image file readers (remember the 64-bit BMP loader is broken; PBM is 1-bit only). Determine the double-density dimensions matching the 22×22/15×9 physical size and the colour depth the Tungsten E launcher expects. If the probe shows the format/toolchain cannot add a verified hi-res family entry cleanly in this session, stop this task, record the probe findings in the deferred path below, and leave the 1-bit entries untouched.

- [ ] **Step 2: If feasible, write the failing contract assertions**

Write contract assertions for the new hi-res `BITMAP` entry/dimensions/format and generator agreement; run them to see them fail before changing the generator or `src/app.rcp`.

#### GREEN

- [ ] **Step 3: If feasible, add the hi-res icon family entry**

Extend the generator and `src/app.rcp` (`ICONFAMILYEX`/`SMALLICONFAMILYEX` additional `BITMAP ... DENSITY 144 ...` entries with the verified BPP/format); regenerate assets; run `make test` and the Docker build; verify compiled `tAIB` resources contain both entries and the low-density 1-bit entries still match.

- [ ] **Step 4: If feasible, verify on emulator/device if available**

Install on POSE64/Tungsten E or leave the final launcher check for the Session 6 physical pass. Expected: hi-res icon renders and the 1-bit icon remains unchanged on monochrome.

Deferred path: create `docs/plans/2026-12-25-tungsten-e-icon-future-milestone.md` recording what the probe found (supported/unsupported formats, dimensions/density/BPP, the exact toolchain blocker, and suggested next step), leave `src/app.rcp` and the 1-bit assets untouched.

#### REFACTOR

- [ ] **Step 5: Look for cleanup opportunities (feasible path)**

Look for: duplicated bitmap-generation paths between 1-bit and hi-res assets; generator source-of-truth drift tests for any new asset; resource declaration comments/format accuracy; ensure no partial resource entries remain.
Run: `python3 -m unittest tools/test_guidelines_contract.py && make test && make sync-test && python3 tools/check_layout.py`
Expected: all pass.

- [ ] **Step 6: Commit**

```bash
git add tools/generate_palmsid_icons.py src/app.rcp tools/test_guidelines_contract.py resources/icons/
git commit -m "feat(icon): add Tungsten E hi-res icon family variant"
```

Or for the deferred path:

```bash
git add docs/plans/2026-12-25-tungsten-e-icon-future-milestone.md
git commit -m "docs: record Tungsten E hi-res icon follow-up"
```
