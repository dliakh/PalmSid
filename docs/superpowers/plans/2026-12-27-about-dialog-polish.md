# About Dialog Polish Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Give the PalmSid About dialog a native modal title/frame and a centered 1-bit gem-in-circle product badge while preserving the standard 156×156 About-box layout and lifecycle behavior.

**Architecture:** Declare `AboutForm` as a PilRC `MODAL` form, reuse the existing 1-bit badge PBM through a top-level `BITMAP` resource and a `FORMBITMAP` object, and move the existing fields below the badge without touching `lifecycle.c`. Extend `tools/check_layout.py` to understand modal form attributes and resolved form bitmaps, then pin the resource layout and updated docs with contract tests.

**Tech Stack:** PilRC 3.2 resource script, Palm OS 3.5 68k PRC, Python standard-library contract/layout tests.

**Spec:** `docs/superpowers/specs/2026-12-27-about-dialog-polish-design.md`

## Global Constraints

- No DB/PDB schema, sync, preferences, navigation-state, or 5-way focus behavior changes.
- Use native PilRC resources only; do not custom-draw the title bar/frame/icon in `lifecycle.c`. Keep `PSShowAboutDialog` behavior (`FrmInitForm`/`FrmDoDialog`/`FrmDeleteForm`, `tver` ID 1000, previous-form restore + `FrmUpdateForm(..., frmRedrawUpdateCode)`, Options menu, no Cancel) unchanged.
- `AboutForm` stays `AT (2 2 156 156)`, `TITLE "About PalmSid"`, field IDs `AboutVersionField`/`AboutCopyrightField`/`AboutSupportField`, and `BUTTON "OK" ID AboutOkButton AT (51 136 54 13)`.
- Exact new layout: `MODAL` attribute line before `BEGIN` (PilRC 3.2 syntax; `SAVEBEHIND` is accepted by the checker but not added unless emulator/hardware verification proves it necessary); `FORMBITMAP AT (67 18) BITMAP AboutBadgeBitmap`; version `(8 44 140 12)`; copyright `(8 60 140 24)`; support `(8 92 140 24)`. All objects stay inside the 2 px dialog border (form-local x/y ≥ 2, right/bottom ≤ 154), below the 16 px title band, and non-overlapping.
- Reuse `resources/icons/icon_lg_1bpp.pbm` (22×22) directly via `#define AboutBadgeBitmap 1120` and top-level `BITMAP ID AboutBadgeBitmap "resources/icons/icon_lg_1bpp.pbm"`. No new asset, generator change, Makefile change, or Launcher icon change.
- PilRC warnings are fatal. Stage explicit paths only; publish feature branch, never push directly to `master` or push tags. `VERSION`, `CHANGELOG.md`, and `docs/releasing/RELEASE_NOTES.md` are updated during release preparation for the combined post-v0.6 UI/UX release, not on this feature branch.

## Review Focus

- A top-level `BITMAP` source path is missing, unreadable, or not an ASCII PBM: `check_layout.py` must exit with a clear `SystemExit`, never a traceback or silently skipped badge.
- Duplicate top-level `BITMAP ID`s or a `FORMBITMAP` naming an undeclared bitmap ID: `check_layout.py` must reject the resource file.
- An object in a modal dialog sits in the title band (y < 16) or touches/exceeds the 2 px border: `check_layout.py` must reject it (boundary checks tested at the edge).
- A form bitmap overlaps a field or button: the standard overlap check must include its resolved 22×22 rectangle.
- Unknown form attributes or malformed `FORMBITMAP` lines: the parser must reject them rather than ignore or misparse them.

---

### Task 1: Layout checker support for modal form attributes and form bitmaps

**Requirement:** Design constraints “Resource build/layout checks” and the Behavior/layout requirement to update `tools/check_layout.py` and `tools/test_check_layout.py`; the checker must accept `MODAL`/`SAVEBEHIND`, resolve form bitmaps through top-level `BITMAP` sources, and include them in bounds and overlap checks.

**Files:**
- Modify: `tools/check_layout.py`
- Test: `tools/test_check_layout.py`

**Interfaces:**
- Consumes: existing `parse_forms(rcp_text)`, `check_form(name, form)`, `main()`.
- Produces:
  - `FORM_ATTRS = {"MODAL", "SAVEBEHIND"}` and `DIALOG_BORDER = 2`.
  - `parse_bitmaps(rcp_text) -> dict[str, str]` mapping top-level `BITMAP ID <name> "<path>"` to its relative source path; duplicate IDs raise `SystemExit`.
  - `read_bitmap_size(path) -> tuple[int, int]` reading an ASCII PBM (`P1`), raising `SystemExit` on missing/unreadable/unsupported/malformed input.
  - `parse_forms(rcp_text, bitmap_sizes=None) -> dict`: each form gains `"attributes": set[str]`; `FORMBITMAP AT (x y) BITMAP <id>` becomes an object `{"name": <id>, "kind": "FORMBITMAP", "rect": (x, y, w, h)}` using `bitmap_sizes[<id>]`; unknown IDs raise `SystemExit`. One-argument callers remain compatible for resource text without `FORMBITMAP`; resources containing `FORMBITMAP` must pass resolved `bitmap_sizes`.
  - `check_form` additionally requires objects in `DIALOG_FORM_RECTS` to stay inside `DIALOG_BORDER`, and requires objects in `MODAL` dialog forms to have `y >= TITLE_BAND_H` (16).
  - `main()` resolves top-level bitmap sources relative to repo root and passes resolved dimensions into `parse_forms`.

#### RED

- Write tests that fail because the checker does not yet understand modal form attributes or `FORMBITMAP`:

  Add `import shutil` to `tools/test_check_layout.py`, define `REPO_ROOT`, and update `write_repo` to copy `resources/icons` into the temporary repo so `main()` can resolve the real badge file:

  ```python
  import shutil
  ...
  REPO_ROOT = Path(__file__).resolve().parent.parent

  def write_repo(self, root, rcp_text=None, header_text=None):
      # existing src/setup unchanged ...
      shutil.copytree(REPO_ROOT / "resources" / "icons",
                      root / "resources" / "icons")
      return root
  ```

  Update the existing `test_parse_forms_reads_main_and_note_objects` test so it resolves bitmap sizes rather than calling `parse_forms` with only the resource text. This keeps it passing before and after Task 2 introduces `FORMBITMAP`:

  ```python
  def test_parse_forms_reads_main_and_note_objects(self):
      rcp = (Path(__file__).resolve().parent.parent / "src" / "app.rcp").read_text()
      bitmaps = check_layout.parse_bitmaps(rcp)
      sizes = {
          name: check_layout.read_bitmap_size(REPO_ROOT / relative)
          for name, relative in bitmaps.items()
      }
      forms = check_layout.parse_forms(rcp, sizes)
      self.assertIn("MainForm", forms)
      self.assertIn("NoteForm", forms)
      main = forms["MainForm"]
      self.assertEqual(main["visible"].get("MainNoteList"), 11)
      note = forms["NoteForm"]
      self.assertEqual(note["maxchars"].get("NoteTitleField"), 80)
      self.assertEqual(note["maxchars"].get("NoteBodyField"), 4096)
  ```

  Add these tests to `CheckLayoutSafetyNetTests`:

  ```python
  def about_with(self, bitmap_at="(67 18)", version_at="(8 44 140 12)"):
      rcp = "\n".join([
          "FORM ID AboutForm AT (2 2 156 156)",
          "MODAL",
          "BEGIN",
          '  TITLE "About PalmSid"',
          "  FORMBITMAP AT %s BITMAP Badge" % bitmap_at,
          "  FIELD ID AboutVersionField AT %s MAXCHARS 32 NONEDITABLE"
          % version_at,
          '  BUTTON "OK" ID AboutOkButton AT (51 136 54 13)',
          "END",
          "",
      ])
      form = check_layout.parse_forms(rcp, {"Badge": (22, 22)})["AboutForm"]
      form["name"] = "AboutForm"
      return form

  def test_parse_forms_accepts_modal_and_savebehind_attributes(self):
      standalone = "\n".join([
          "FORM ID Sample AT (2 2 156 156)",
          "MODAL",
          "SAVEBEHIND",
          "BEGIN",
          '  BUTTON "OK" ID SampleOk AT (51 136 54 13)',
          "END", "",
      ])
      header = "FORM ID HeaderModal AT (2 2 156 156) MODAL SAVEBEHIND\nBEGIN\nEND\n"
      self.assertEqual(check_layout.parse_forms(standalone)["Sample"]["attributes"],
                       {"MODAL", "SAVEBEHIND"})
      self.assertEqual(check_layout.parse_forms(header)["HeaderModal"]["attributes"],
                       {"MODAL", "SAVEBEHIND"})

  def test_parse_forms_rejects_unknown_form_attribute(self):
      rcp = "FORM ID Sample AT (0 0 160 160)\nBOGUS\nBEGIN\nEND\n"
      with self.assertRaises(SystemExit):
          check_layout.parse_forms(rcp)

  def test_parse_bitmaps_resolves_top_level_sources_and_rejects_duplicates(self):
      rcp = 'ICONFAMILYEX\nBEGIN\n  BITMAP "launcher.pbm" BPP 1 DENSITY 72\nEND\n' \
            'BITMAP ID Badge "resources/icons/icon_lg_1bpp.pbm"\n'
      self.assertEqual(check_layout.parse_bitmaps(rcp),
                       {"Badge": "resources/icons/icon_lg_1bpp.pbm"})
      duplicate = 'BITMAP ID Badge "a.pbm"\nBITMAP ID Badge "b.pbm"\n'
      with self.assertRaises(SystemExit):
          check_layout.parse_bitmaps(duplicate)

  def test_read_bitmap_size_reads_p1_and_rejects_bad_sources(self):
      with tempfile.TemporaryDirectory() as name:
          good = Path(name) / "good.pbm"
          good.write_text("P1\n22 22\n" + "0 " * 484 + "\n", encoding="ascii")
          self.assertEqual(check_layout.read_bitmap_size(good), (22, 22))
          with self.assertRaises(SystemExit):
              check_layout.read_bitmap_size(Path(name) / "missing.pbm")
          bad = Path(name) / "bad.pbm"
          bad.write_text("P3\n1 1\n255\n0 0 0\n", encoding="ascii")
          with self.assertRaises(SystemExit):
              check_layout.read_bitmap_size(bad)

  def test_parse_forms_reads_formbitmap_with_resolved_dimensions(self):
      forms = check_layout.parse_forms(
          'FORM ID AboutForm AT (2 2 156 156)\nMODAL\nBEGIN\n'
          '  FORMBITMAP AT (67 18) BITMAP Badge\nEND\n',
          {"Badge": (22, 22)})
      obj = check_layout.find_object(forms["AboutForm"], "Badge")
      self.assertEqual(obj["kind"], "FORMBITMAP")
      self.assertEqual(obj["rect"], (67, 18, 22, 22))

  def test_parse_forms_rejects_formbitmap_with_unknown_bitmap_id(self):
      rcp = ("FORM ID AboutForm AT (2 2 156 156)\nBEGIN\n"
             "  FORMBITMAP AT (67 18) BITMAP Missing\nEND\n")
      with self.assertRaises(SystemExit):
          check_layout.parse_forms(rcp, {})

  def test_parse_forms_rejects_malformed_formbitmap(self):
      rcp = ("FORM ID AboutForm AT (2 2 156 156)\nBEGIN\n"
             "  FORMBITMAP AT (67 18) Badge\nEND\n")
      with self.assertRaises(SystemExit):
          check_layout.parse_forms(rcp, {"Badge": (22, 22)})

  def test_check_form_accepts_about_modal_badge_layout(self):
      check_layout.check_form("AboutForm", self.about_with())

  def test_check_form_rejects_badge_inside_title_bar(self):
      with self.assertRaises(SystemExit):
          check_layout.check_form("AboutForm", self.about_with("(67 15)"))

  def test_check_form_rejects_object_outside_dialog_border(self):
      with self.assertRaises(SystemExit):
          check_layout.check_form("AboutForm", self.about_with("(1 18)"))
      with self.assertRaises(SystemExit):
          check_layout.check_form(
              "AboutForm", self.about_with(version_at="(10 44 145 12)"))

  def test_check_form_rejects_formbitmap_overlap(self):
      with self.assertRaises(SystemExit):
          check_layout.check_form(
              "AboutForm", self.about_with(version_at="(50 20 70 12)"))
  ```

- Expected failure: `check_layout` lacks `parse_bitmaps`, `read_bitmap_size`, and form-attribute handling, and `parse_forms` rejects `FORMBITMAP` lines.
- If the tests pass unexpectedly: the checker already has equivalent support, or the test cases are not exercising the new parser paths; verify the tests actually call the new behavior.

#### GREEN

- Implement the minimum checker changes in `tools/check_layout.py`:

  ```python
  FORM_ATTRS = {"MODAL", "SAVEBEHIND"}
  DIALOG_BORDER = 2
  FORM_RE = re.compile(r"^FORM\s+ID\s+(\w+)\s+AT\s+\(([^)]*)\)(.*)$")
  BITMAP_ID_RE = re.compile(r'^BITMAP\s+ID\s+(\w+)\s+"([^"]+)"\s*$')
  FORMBITMAP_RE = re.compile(
      r"^FORMBITMAP\s+AT\s+\(([^)]*)\)\s+BITMAP\s+(\w+)\s*$")

  def parse_bitmaps(rcp_text):
      # top-level BITMAP ID <name> "<relative path>"; reject duplicate names

  def read_bitmap_size(path):
      # open/read as ASCII P1; raise SystemExit on OSError, non-P1,
      # bad dimensions, or pixel-count mismatch; return (width, height)
  ```

  - In `parse_forms`, initialize `"attributes": set()`. Parse trailing tokens on the `FORM` line (reject any not in `FORM_ATTRS`), and accept standalone `MODAL`/`SAVEBEHIND` lines before `BEGIN` into `form["attributes"]`. Recognize `FORMBITMAP_RE`: parse x/y, look up `bitmap_sizes[bitmap_id]` (default `{}`), raise `SystemExit` if absent, and append an object with `name=bitmap_id`, `kind="FORMBITMAP"`, `rect=(x, y, width, height)`.
  - In `check_form`, for forms in `DIALOG_FORM_RECTS`, require every object to satisfy `ox >= DIALOG_BORDER`, `oy >= DIALOG_BORDER`, `ox + ow <= width - DIALOG_BORDER`, `oy + oh <= height - DIALOG_BORDER`. If `"MODAL" in form["attributes"]`, also require `oy >= TITLE_BAND_H`. Existing overlap/bounds checks now include `FORMBITMAP` objects automatically.
  - In `main`, compute `bitmap_sizes = {name: read_bitmap_size(root / relative) for name, relative in parse_bitmaps(rcp_text).items()}` and call `parse_forms(rcp_text, bitmap_sizes)`.
- Constraints: keep it simple — no anticipatory abstractions; reject bad input with `SystemExit`, not tracebacks.

- Run the layout tests and layout checker and verify they pass:

  ```bash
  python3 -m unittest discover -s tools -p 'test_check_layout.py' -v
  python3 tools/check_layout.py
  ```

  Expected: all tests PASS; layout checker prints `layout: all forms within 160x160, no resource overlaps`.

#### REFACTOR

- Look for:
  - Duplicated attribute validation or geometry-boundary logic that should share helpers/constants.
  - Repeated error-message construction for malformed/missing bitmap resources; keep messages clear and consistent.
  - Parser state handling that could accidentally accept form attributes after `BEGIN`; keep the before-`BEGIN` rule explicit.
  - Naming/sectioning in `tools/check_layout.py` so new parsing helpers align with existing style.
- Re-run the layout tests and `python3 tools/check_layout.py` after cleanup.
- Commit:

  ```bash
  git add tools/check_layout.py tools/test_check_layout.py
  git commit -m "feat(layout): validate modal form attributes and form bitmaps"
  ```

---

### Task 2: Modal AboutForm resource and centered badge

**Requirement:** Design Goals, Behavior/layout, and Verification requirements for `AboutForm`: declare `MODAL`, embed the 1-bit gem-in-circle badge as a form bitmap, update the fields/OK geometry, and pin it with guideline/fnav contracts without changing lifecycle behavior.

**Files:**
- Modify: `src/nav_ids.h`
- Modify: `src/app.rcp`
- Test: `tools/test_fnav_contract.py`, `tools/test_guidelines_contract.py`

**Interfaces:**
- Consumes: Task 1 checker support for `MODAL`, `FORMBITMAP`, and top-level `BITMAP ID`.
- Produces: `#define AboutBadgeBitmap 1120` in `src/nav_ids.h`; `AboutForm` with `MODAL`, `FORMBITMAP AT (67 18) BITMAP AboutBadgeBitmap`, and fields at `(8 44 140 12)`, `(8 60 140 24)`, `(8 92 140 24)`; top-level `BITMAP ID AboutBadgeBitmap "resources/icons/icon_lg_1bpp.pbm"`.

#### RED

- Write tests that fail because the resource still has the modeless About form without a badge:
  - In `tools/test_fnav_contract.py`, add `"AboutBadgeBitmap": 1120,` to `EXPECTED_IDS` after `"AboutForm": 1119`.
  - In `tools/test_guidelines_contract.py`, add an `about_form` helper and update/add About tests:

  ```python
      def about_form(self):
          text = rcp_text()
          match = re.search(
              r"FORM\s+ID\s+AboutForm\s+AT\s+\(([^)]*)\)(.*?)\nEND", text, re.S)
          self.assertIsNotNone(match, "no AboutForm found")
          return [int(part) for part in match.group(1).split()], match.group(2)

      def test_about_dialog_follows_the_standard_geometry(self):
          geometry, body = self.about_form()
          self.assertEqual(geometry, [2, 2, 156, 156],
                           "About dialog must be 156x156 at (2,2) "
                           "(UI Guidelines Table 3.6)")
          self.assertRegex(body, r"(?m)^\s*MODAL\s*$",
                           "AboutForm must be MODAL so Palm OS draws the "
                           "native modal title bar and frame")
          self.assertIn('TITLE "About PalmSid"', body)
          self.assertRegex(
              body,
              r'BUTTON\s+"OK"\s+ID\s+AboutOkButton\s+AT\s+\(51 136 54 13\)',
              "About dialog must keep a single centered OK button at "
              "(51 136 54 13)")
          self.assertNotIn("Cancel", body,
                           "About dialog must not have a Cancel button "
                           "(UI Guidelines: About Dialogs)")

      def test_about_dialog_embeds_centered_monochrome_badge(self):
          _, body = self.about_form()
          badge = re.search(
              r"FORMBITMAP\s+AT\s+\((\d+)\s+(\d+)\)\s+BITMAP\s+(\w+)",
              body)
          self.assertIsNotNone(
              badge, "AboutForm must embed the product badge form bitmap")
          x, y, bitmap_id = (int(badge.group(1)), int(badge.group(2)),
                             badge.group(3))
          self.assertEqual(bitmap_id, "AboutBadgeBitmap")
          self.assertRegex(
              rcp_text(),
              r'BITMAP\s+ID\s+AboutBadgeBitmap\s+'
              r'"resources/icons/icon_lg_1bpp\.pbm"',
              "AboutBadgeBitmap must reuse the 1-bit gem-in-circle badge")
          width, height, _ = read_pbm(ICON_DIR / "icon_lg_1bpp.pbm")
          self.assertEqual((width, height), (22, 22))
          self.assertEqual((x, y), (67, 18),
                           "badge must be centered below the modal title bar")
          self.assertEqual(x + width // 2, 156 // 2)
          self.assertGreaterEqual(x, 2)
          self.assertGreaterEqual(y, 16)
          self.assertLessEqual(x + width, 154)
          self.assertLessEqual(y + height, 154)
          expected_fields = {
              "AboutVersionField": (8, 44, 140, 12),
              "AboutCopyrightField": (8, 60, 140, 24),
              "AboutSupportField": (8, 92, 140, 24),
          }
          for name, expected in expected_fields.items():
              match = re.search(
                  r"FIELD\s+ID\s+%s\s+AT\s+\(([^)]*)\)" % name, body)
              self.assertIsNotNone(match, "missing field %s" % name)
              rect = tuple(int(part) for part in match.group(1).split())
              self.assertEqual(rect, expected)
              fx, fy, fw, fh = rect
              self.assertGreaterEqual(fx, 2)
              self.assertGreaterEqual(fy, 16,
                                      "%s must stay below the modal title bar" % name)
              self.assertLessEqual(fx + fw, 154)
              self.assertLessEqual(fy + fh, 154)
  ```

- Run the contract tests and verify they fail:

  ```bash
  python3 -m unittest discover -s tools -p 'test_fnav_contract.py' -v
  python3 -m unittest discover -s tools -p 'test_guidelines_contract.py' -v
  ```

  Expected failure: `AboutBadgeBitmap` is undefined and `AboutForm` lacks `MODAL`/`FORMBITMAP`/new field coordinates.
- If the tests pass unexpectedly: the resource has already changed or the regex/helper is too permissive; tighten the assertion before continuing.

#### GREEN

- Update the resources minimally:
  - In `src/nav_ids.h`, after `#define AboutForm 1119`, add:

    ```c
    #define AboutBadgeBitmap 1120
    ```

  - In `src/app.rcp`, replace `AboutForm` and add the top-level bitmap resource:

    ```pascal
    FORM ID AboutForm AT (2 2 156 156)
    MODAL
    BEGIN
      TITLE "About PalmSid"
      FORMBITMAP AT (67 18) BITMAP AboutBadgeBitmap
      FIELD ID AboutVersionField AT (8 44 140 12) MAXCHARS 32 NONEDITABLE
      FIELD ID AboutCopyrightField AT (8 60 140 24) MAXCHARS 96 MULTIPLELINES NONEDITABLE
      FIELD ID AboutSupportField AT (8 92 140 24) MAXCHARS 48 MULTIPLELINES NONEDITABLE
      BUTTON "OK" ID AboutOkButton AT (51 136 54 13)
    END
    ```

  - Add the top-level bitmap declaration outside all form blocks (for example next to the icon-family declarations):

    ```pascal
    BITMAP ID AboutBadgeBitmap "resources/icons/icon_lg_1bpp.pbm"
    ```

- Constraints: keep it simple — do not modify `src/lifecycle.c`, `Makefile`, `tools/generate_palmsid_icons.py`, or any Launcher icon resource; no custom drawing or extra resources.

- Run targeted checks and verify they pass:

  ```bash
  python3 tools/check_layout.py
  python3 -m unittest discover -s tools -p 'test_check_layout.py' -v
  python3 -m unittest discover -s tools -p 'test_fnav_contract.py' -v
  python3 -m unittest discover -s tools -p 'test_guidelines_contract.py' -v
  ```

  Expected: all PASS; layout reports no overlaps.

#### REFACTOR

- Look for:
  - Duplicated regex/extraction in the new guideline tests; keep the `about_form` helper as the single parser for the About form body.
  - Hard-coded layout numbers repeated across tests; keep each pin in one clear assertion with an explanatory message.
  - Resource-script ordering/comments that affect readability; keep `BITMAP ID` placement clear and PilRC warning-free.
- Re-run the targeted layout and contract checks after cleanup.
- Commit:

  ```bash
  git add src/nav_ids.h src/app.rcp tools/test_fnav_contract.py tools/test_guidelines_contract.py
  git commit -m "feat(ui): add modal About dialog and product badge"
  ```

---

### Task 3: Canonical docs, checklist, backlog status, and docs contract tests

**Requirement:** Design verification/closure requirements to update the canonical system specification, guideline checklist, backlog status, and physical test checklist, with contract tests pinning the new About dialog documentation.

**Files:**
- Modify: `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`
- Modify: `docs/reviews/palmos-guidelines-checklist.md`
- Modify: `docs/plans/2026-12-26-post-v0.6-backlog.md`
- Modify: `docs/releasing/physical-test-checklist.md`
- Test: `tools/test_docs_contract.py`

**Interfaces:**
- Consumes: final resource layout and test names from Tasks 1–2.
- Produces: docs recording `AboutForm` `MODAL` + `FORMBITMAP AT (67 18) BITMAP AboutBadgeBitmap`, updated field coordinates, resolved backlog items 1–2, and physical-test About checks.

#### RED

- Update/add tests in `tools/test_docs_contract.py` and verify they fail:
  - In `BacklogDocsContractTests.test_backlog_keeps_about_icon_and_records_title_styling_polish`, keep the existing phrase assertions and add:

    ```python
    self.assertIn("implemented in the post-v0.6 ui/ux batch", self.text)
    ```

  - Add to `ChecklistDocsContractTests` a test that includes both replacement About lines. Select both lines that contain `"options → about"` or `"about dialog"`:

    ```python
    def test_checklist_covers_about_modal_title_and_badge(self):
        text = "\n".join(
            line for line in self.unchecked
            if "options → about" in line or "about dialog" in line)
        self.assertTrue(text)
        for phrase in ("native modal title", "product badge", "legible",
                       "redrawn", "note form"):
            self.assertIn(phrase, text)
    ```

  - Add to `SystemSpecContractTests`:

    ```python
    def test_system_spec_records_about_modal_badge_polish(self):
        text = SYSTEM_SPEC.read_text(encoding="utf-8").lower()
        for phrase in ("aboutbadgebitmap", "formbitmap", "modal", "67 18"):
            self.assertIn(phrase, text)
    ```

- Run the docs tests and verify they fail:

  ```bash
  python3 -m unittest discover -s tools -p 'test_docs_contract.py' -v
  ```

  Expected failure: the new/updated assertions fail because the backlog status, system spec, and checklist do not yet contain the planned phrases.
- If the tests pass unexpectedly: the docs already contain the phrases, or the assertions are too loose; verify each assertion pins the intended text.

#### GREEN

- Update the docs minimally:
  - In `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`:
    - §3.2 `check_layout.py` description: note support for `MODAL`/`SAVEBEHIND` form attributes, `FORMBITMAP` resolution through top-level `BITMAP ID` sources, dialog border/title-band checks.
    - §3.3 resource table: add `AboutBadgeBitmap | 1120` after `AboutForm`; update the `AboutForm` bullet to `MODAL`, `FORMBITMAP AT (67 18) BITMAP AboutBadgeBitmap`, fields `(8,44,140,12)`, `(8,60,140,24)`, `(8,92,140,24)`, unchanged OK button `(51,136,54,13)`, top-level bitmap source `resources/icons/icon_lg_1bpp.pbm`.
    - §3.4: mention the form badge reuses the 1-bit gem-in-circle asset via top-level `BITMAP ID AboutBadgeBitmap`.
    - §6.4: describe native modal title/frame from the form's `MODAL` attribute and the centered badge rendered from the form bitmap; keep the lifecycle sequence unchanged.
    - §9: remove the two resolved About limitations (icon and tab-like title) and renumber the remaining deferred issues.
    - Status line: note the About modal-title/badge polish from the post-v0.6 UI/UX batch is included in this canonical specification.
  - In `docs/reviews/palmos-guidelines-checklist.md`, update B4 evidence: `AboutForm` is `MODAL` (native modal title/frame), embeds `FORMBITMAP AT (67 18) BITMAP AboutBadgeBitmap` (22×22 `icon_lg_1bpp.pbm`), field coordinates updated, OK still `(51,136,54,13)`, no Cancel; pinned by contract/layout tests. Update the verification-plan contract-test summary to mention the modal attribute and badge.
  - In `docs/plans/2026-12-26-post-v0.6-backlog.md`, add `- **Status:** Implemented in the post-v0.6 UI/UX batch: ...` to items 1 and 2 with the modal/badge outcome; preserve existing headings and phrases (`about dialog icon`, `about dialog title styling`, `window title`, `tab`, `resource layout`) required by contract tests.
  - In `docs/releasing/physical-test-checklist.md`, replace the two About lines with:

    ```markdown
    - [ ] Options → About PalmSid opens a standard 156×156 dialog with the native modal title bar/frame (not a tab-like modeless title), shows the release version and expected license/support text, and closing it returns to the form it was opened from (main list or note form) with that form fully redrawn and no About text/artifacts remaining.
    - [ ] The About dialog shows the centered 1-bit gem-in-circle product badge above the text fields with no overlap, legible on the Tungsten E colour/density display, while the centered OK button and no-Cancel layout stay standard; reachable from both MainForm and NoteForm.
    ```

- Constraints: keep it simple — do not edit `VERSION`, `CHANGELOG.md`, or `docs/releasing/RELEASE_NOTES.md` on this branch; combined release preparation updates them with the 5-way focus alignment batch.

- Run the docs tests and verify they pass:

  ```bash
  python3 -m unittest discover -s tools -p 'test_docs_contract.py' -v
  ```

  Expected: all PASS.

#### REFACTOR

- Look for:
  - Inconsistent terminology across the system spec, checklist, backlog, and physical checklist (e.g. modal title/frame, `AboutBadgeBitmap`, exact coordinates).
  - Stale cross-references or numbering after renumbering system spec §9.
  - Backlog headings/phrases that existing contract tests require; preserve them while making status clear.
- Re-run `python3 -m unittest discover -s tools -p 'test_docs_contract.py' -v` after cleanup.
- Commit:

  ```bash
  git add docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md docs/reviews/palmos-guidelines-checklist.md docs/plans/2026-12-26-post-v0.6-backlog.md docs/releasing/physical-test-checklist.md tools/test_docs_contract.py
  git commit -m "docs: record modal About dialog polish"
  ```

---

### Task 4: Full verification, candidate build, and emulator/hardware check

**Requirement:** Design Goals/Verification require full automated suites, a clean device build, POSE64 verification, and Tungsten E physical verification tracking.

**Non-code verification task:** TDD rewrite is not applicable unless verification exposes a defect; if it does, add a failing test in the relevant task above before fixing it.

**Files:**
- No source changes required unless verification finds a defect.
- Optional evidence: `docs/reviews/screenshots/2026-12-27-about-dialog-modal.png`

**Interfaces:**
- Consumes: all tasks above.
- Produces: verified test/build evidence and recorded emulator/physical results; release candidate ready for the combined post-v0.6 UI/UX release.

- [ ] **Step 1: Run the full automated suites and clean device build**

Run:
```bash
make test
make sync-test
python3 tools/check_layout.py
make clean && make build
```
Expected: all host/contract/sync tests PASS; layout reports no overlaps; `make build` succeeds with zero PilRC warnings and produces `out/PalmSid.prc`. If the native SDK/toolchain is unavailable, use the pinned Docker image from `RELEASING.md`, then restore `out/` ownership (`sudo chown -R "$(id -u):$(id -g)" out`).

Verify the built resources include the new form bitmap: `ls out/tFRM045f.bin out/Tbmp0460.bin` (AboutForm ID 1119 = 0x45F; AboutBadgeBitmap ID 1120 = 0x460). If filenames differ, inspect `out/resource_ids.h`/build log for the same IDs.

- [ ] **Step 2: Emulator verification (POSE64)**

If a POSE64 emulator and Palm OS 3.5 ROM are available, run:
```bash
make emulate ROM_IMAGE=<rom> EMU_ARGS='-device PalmIII -ram 2048'
```
Open Options → About PalmSid from both MainForm and NoteForm. Verify: native modal title bar/frame (no tab-like modeless title), 1-bit badge centered above the three text fields with no overlap, centered OK button at the bottom, close returns to the originating form fully redrawn without About artifacts. Capture the dialog screenshot as `docs/reviews/screenshots/2026-12-27-about-dialog-modal.png`. If POSE64/ROM is unavailable, record that emulator verification is pending rather than claiming a pass.

- [ ] **Step 3: Physical verification tracking**

Confirm the updated About items in `docs/releasing/physical-test-checklist.md` are scheduled for the release candidate on the Tungsten E: modal title/frame appearance compared with native dialogs, 1-bit badge legibility/colour presentation, layout/OK button, About reachable from MainForm and NoteForm, no redraw artifacts. Do not mark physical verification complete until manually tested; do not merge a release PR or push a tag before explicit developer approval.

- [ ] **Step 4: Commit verification evidence (if a screenshot or fix was added)**

```bash
git add docs/reviews/screenshots/2026-12-27-about-dialog-modal.png
git commit -m "docs: record modal About dialog emulator screenshot"
```

If no files changed in this task, skip the commit and report verification results in the handoff.
