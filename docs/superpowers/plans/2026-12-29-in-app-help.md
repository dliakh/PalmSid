# In-App Help Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a native Options > Help overview and native modal Tips to PalmSid's Link and Insert Link dialogs, with short plain-text help resources and no custom help UI.

**Architecture:** The overview is one PilRC `tSTR` resource shown by `FrmHelp` from the existing shared Options menu handler. The two list pickers become `MODAL` forms with `HELPID` string resources so Palm OS draws its native title-bar **i** and system Tips dialog; no help code is added to `modallist.c`. The layout checker learns to validate modal-only `HELPID` references, and contract tests pin the menu, resources, form attributes, and copy constraints.

**Tech Stack:** Palm OS 3.5 (68k PRC, C89), PilRC 3.2, Palm OS SDK 5r3, Python 3 standard-library tests.

**Spec:** `docs/superpowers/specs/2026-12-29-in-app-help-design.md`

## Global Constraints

- Target Palm OS 3.5, 160x160, 68k PRC, C89, system fonts only; keep `make build` free of PilRC warnings (warnings are fatal).
- Copy stays short, imperative, plain-text, English, ASCII plus optional Palm bullet `0x95`; no internal terms ("app focus", "object focus", "fnav", "link cursor", "modal"); total raw help strings at most 4,096 bytes.
- Use native `FrmHelp` for the overview and native `HELPID` Tips for modal pickers; do not add a custom Help form or app-side help handling in `modallist.c`.
- `HELPID` is valid only on `MODAL` forms; `LinkForm` and `InsertLinkForm` become `MODAL`; remove `InsertLinkForm`'s Graffiti state indicator; keep their `(0,0,160,160)` geometry, all list/button coordinates, and `fnav` resources unchanged.
- No database/schema, sync, preference, navigation-state, link-workflow, About-geometry, or 5-way focus changes; no external reader documentation.
- Commit only explicit paths; never stage machine-local untracked files (`handoff.md`, `.bak`, review files).

## Review Focus

- A modeless form accidentally getting `HELPID` (native **i** would not appear and the checker must reject it): covered by Task 1 layout-checker tests and Task 3 form tests.
- Missing, undefined, duplicate, or misplaced help string references: covered by Task 1 `parse_string_ids`/`HELPID` tests and Task 2/3 resource tests.
- Help copy exceeding the byte budget or containing unsupported characters/internal jargon: covered by Task 2/3 plain-text and budget tests.
- Picker forms losing selection/browse mode or 5-way behavior when converted to `MODAL`, or intercepting the **i** tap: covered by Task 3 no-custom-help test and Task 3/4 emulator/physical checklist steps.
- Help/Tips overlaying an unsaved note loses edits/focus, or the previous screen fails to redraw: covered by Task 4 physical checklist items; no application state code is added or changed.

---

### Task 1: Extend the layout checker for `HELPID` and `STRING ID`

**Requirement:** Design §Constraints (`check_layout.py` must learn modal-only `HELPID` and validate referenced `STRING` resources), §Behavior/Resource and code shape, and §Verification (reject modeless/undefined help references).

**Files:**
- Modify: `tools/check_layout.py`
- Test: `tools/test_check_layout.py`

**Interfaces:**
- Consumes: existing `parse_forms`, `check_form`, `main`, and test helpers in `tools/test_check_layout.py`.
- Produces: `parse_string_ids(rcp_text) -> set[str]`; `parse_forms(rcp_text, bitmap_sizes=None, string_ids=None)` with a `help_id` key on each form; `check_form(name, form)` rejecting `HELPID` on non-modal forms; `main()` wiring.

#### RED

- [ ] **Step 1: Add failing layout-checker tests**

Add these tests to `tools/test_check_layout.py` (in `CheckLayoutSafetyNetTests` or a new class):

```python
def test_parse_string_ids_reads_top_level_strings_and_rejects_duplicates(self):
    self.assertEqual(
        check_layout.parse_string_ids(
            'STRING ID HelpOne "one"\nSTRING ID HelpTwo "two"\n'),
        {"HelpOne", "HelpTwo"})
    with self.assertRaises(SystemExit):
        check_layout.parse_string_ids(
            'STRING ID HelpOne "one"\nSTRING ID HelpOne "two"\n')

def test_parse_forms_reads_helpid_before_begin_for_modal_form(self):
    rcp = ('FORM ID Sample AT (2 2 156 156)\nMODAL\nHELPID HelpTip\nBEGIN\n'
           '  BUTTON "OK" ID SampleOk AT (51 136 54 13)\nEND\n')
    form = check_layout.parse_forms(rcp, string_ids={"HelpTip"})["Sample"]
    self.assertEqual(form["attributes"], {"MODAL"})
    self.assertEqual(form["help_id"], "HelpTip")

def test_parse_forms_rejects_helpid_after_begin(self):
    rcp = ('FORM ID Sample AT (2 2 156 156)\nMODAL\nBEGIN\nHELPID HelpTip\nEND\n')
    with self.assertRaises(SystemExit):
        check_layout.parse_forms(rcp, string_ids={"HelpTip"})

def test_parse_forms_rejects_unknown_help_string_id(self):
    rcp = ('FORM ID Sample AT (2 2 156 156)\nMODAL\nHELPID Missing\nBEGIN\nEND\n')
    with self.assertRaises(SystemExit):
        check_layout.parse_forms(rcp, string_ids={"HelpTip"})

def test_check_form_rejects_helpid_on_non_modal_form(self):
    rcp = 'FORM ID Sample AT (0 0 160 160)\nHELPID HelpTip\nBEGIN\nEND\n'
    form = check_layout.parse_forms(rcp, string_ids={"HelpTip"})["Sample"]
    form["name"] = "Sample"
    with self.assertRaises(SystemExit):
        check_layout.check_form("Sample", form)
```

- [ ] **Step 2: Run the tests and verify they fail**

Run: `python3 -m unittest discover -s tools -p 'test_check_layout.py' -v`
Expected: FAIL — `parse_string_ids` does not exist / `HELPID` is an unrecognized form line.
If it passes unexpectedly: `parse_forms` already accepts `HELPID`; inspect the existing parser before changing it.

#### GREEN

- [ ] **Step 3: Implement checker support**

In `tools/check_layout.py`:

- Add `STRING_ID_RE = re.compile(r'^STRING\s+ID\s+(\w+)\b')` and `HELPID_RE = re.compile(r'^HELPID\s+(\w+)\s*$')`.
- Implement `def parse_string_ids(rcp_text)` returning the set of top-level `STRING ID <name>` names; raise `SystemExit("duplicate STRING ID ...")` on duplicates.
- Change `parse_forms(rcp_text, bitmap_sizes=None, string_ids=None)`:
  - initialize each form dict with `"help_id": None`;
  - handle `HELPID` lines before `BEGIN` only: raise `SystemExit` if outside a form, after `BEGIN`, malformed, duplicated, or (when `string_ids is not None`) referencing an unknown string;
  - keep all existing form-attribute/object parsing unchanged.
- In `check_form(name, form)`, after computing `modal`, raise `SystemExit` if `form.get("help_id")` is set and `modal` is false.
- In `main()`, call `string_ids = parse_string_ids(rcp_text)` and pass `string_ids` to `parse_forms(rcp_text, bitmap_sizes, string_ids)`.
- Constraint: do not relax existing geometry, overlap, attribute, or menu-shortcut checks.

- [ ] **Step 4: Run the layout tests and checker**

Run: `python3 -m unittest discover -s tools -p 'test_check_layout.py' -v`
Expected: PASS.
Run: `python3 tools/check_layout.py`
Expected: `layout: all forms within 160x160, no resource overlaps`.

#### REFACTOR

- [ ] **Step 5: Clean up checker/test structure**

Look for duplicated attribute-position logic or repeated test fixtures in `tools/check_layout.py`/`tools/test_check_layout.py`; extract small helpers only if they remove real duplication. Re-run `python3 -m unittest discover -s tools -p 'test_check_layout.py' -v` and expect PASS.

- [ ] **Step 6: Commit**

```bash
git add tools/check_layout.py tools/test_check_layout.py
git commit -m "feat(layout): validate modal form help IDs"
```

---

### Task 2: Add the Options > Help overview

**Requirement:** Design §Behavior/Overview Help, §Behavior/Help content scope and copy rules (overview), §Behavior/Resource and code shape, and §Goals (Help from both main list and note form).

**Files:**
- Modify: `src/app.rcp`
- Modify: `src/lifecycle.c`
- Create: `tools/test_help_contract.py`
- Test: `tools/test_help_contract.py`

**Interfaces:**
- Consumes: `PSAppHandleEvent` menu-event switch in `src/lifecycle.c`; PilRC-generated `MenuHelp` and `HelpOverviewText` macros from `src/app.rcp` via `out/resource_ids.h`.
- Produces: Options menu `Help` item with shortcut `H`; `case MenuHelp: FrmHelp(HelpOverviewText); return true;`; shared test helpers in `tools/test_help_contract.py` (`rcp_text`, `form_body`, `pulldown_body`, `function_body`, `case_section`, `string_resources`, `decode_pilrc`, `assert_plain_help_text`, `OVERVIEW_TOKENS`).

#### RED

- [ ] **Step 1: Create the help contract tests and verify they fail**

Create `tools/test_help_contract.py`, reusing `strip_comments`/`function_body` from `tools/test_guidelines_contract.py`. Define `ROOT`, `RCP`, `LIFECYCLE`, and `MODALLIST` paths. Use these helpers:

```python
def rcp_text():
    # Read src/app.rcp with /* ... */ comments stripped.

def form_body(name):
    match = re.search(
        r"(?ms)^FORM\s+ID\s+%s\s+AT\s+\([^)]*\)(.*?)^END\s*$" % re.escape(name),
        rcp_text())
    assert match is not None, "no FORM %s" % name
    return match.group(1)

def pulldown_body(name):
    # Match PULLDOWN "<name>" followed by BEGIN ... END, same as
    # tools/test_guidelines_contract.py.

def string_resources():
    # Parse ^STRING ID <name> "<pilrc escaped>"$ and return decoded dict.
    # Decode \n -> newline, \xNN -> chr(int(NN, 16)), \\ and \" -> literals.

def assert_plain_help_text(case, text):
    for char in text:
        case.assertTrue(
            char == "\n" or char == "\x95" or 32 <= ord(char) <= 126,
            "unsupported help character %r" % char)
    for term in ("app focus", "object focus", "fnav", "link cursor", "modal"):
        case.assertNotIn(term, text.lower())
```

Add:

```python
OVERVIEW_TOKENS = (
    "PalmSid Help", "MAIN LIST", "5-WAY ON THE MAIN LIST", "NOTE SCREEN",
    "5-WAY ON A NOTE", "LINKS", "LINK AND INSERT LINK DIALOGS",
    "Press Left to leave the list selection.", "If none is selected",
    "Tap a note", "category name", "Tap New",
    "Note menu: New Link, Insert Link, Delete Note.",
    "Edit menu: Undo, Cut, Copy, Paste, Select All.",
    "Options menu: Help, About PalmSid.", "Tap the title or body",
    "Done saves", "Back returns", "Link opens", "asks to create it",
    "[[Note Title]]", "New Link [[]]", "Insert Link", "Up/Down",
    "Center", "Left", "Open or Insert", "i in the title bar",
)

class HelpOverviewContractTests(unittest.TestCase):
    def test_main_and_note_forms_share_app_menu(self):
        for name in ("MainForm", "NoteForm"):
            self.assertRegex(form_body(name), r"\bMENUID\s+AppMenu\b")

    def test_options_menu_has_help_before_separator_and_about(self):
        body = pulldown_body("Options")
        self.assertRegex(body, r'MENUITEM\s+"Help"\s+ID\s+MenuHelp\s+"H"')
        help_pos = body.index("ID MenuHelp")
        sep_pos = body.index("MENUITEM SEPARATOR")
        about_pos = body.index("MenuAbout")
        self.assertLess(help_pos, sep_pos)
        self.assertLess(sep_pos, about_pos)

    def test_menu_help_calls_frmhelp_with_defined_overview_string(self):
        body = function_body(LIFECYCLE, "PSAppHandleEvent")
        section = case_section(body, "MenuHelp", ["MenuAbout"])
        self.assertIn("FrmHelp(HelpOverviewText)", section)
        self.assertRegex(section, r"return\s+true\s*;")
        self.assertNotIn("FrmInitForm", section)
        self.assertIn("HelpOverviewText", string_resources())

    def test_help_overview_text_is_plain_and_covers_required_topics(self):
        text = string_resources()["HelpOverviewText"]
        self.assertTrue(text.strip())
        for token in OVERVIEW_TOKENS:
            self.assertIn(token, text)
        assert_plain_help_text(self, text)
        self.assertLessEqual(len(text.encode("latin-1")), 4096)
```

`case_section` returns the body from `case <label>:` up to the next label in `next_labels` (here `MenuAbout`).

Run: `python3 -m unittest discover -s tools -p 'test_help_contract.py' -v`
Expected: FAIL — no Help menu/`HelpOverviewText`.
If it passes unexpectedly: the resources/menu already exist; check the current `app.rcp`/`lifecycle.c` before editing.

#### GREEN

- [ ] **Step 2: Implement the Options > Help menu and overview call**

In `src/app.rcp`:
- Change the Options pulldown to:

```text
  PULLDOWN "Options"
  BEGIN
    MENUITEM "Help" ID MenuHelp "H"
    MENUITEM SEPARATOR
    MENUITEM "About PalmSid" ID MenuAbout "A"
  END
```

- Add this resource after `BITMAP ID AboutBadgeBitmap ...` and before `ICONFAMILYEX` (one quoted literal; `\n` is a PilRC escape, verified to emit newline bytes):

```text
STRING ID HelpOverviewText "PalmSid Help\n\nMAIN LIST\nTap a note to open it.\nTap the category name at top right to filter the list.\nTap New to create a note.\nNote menu: New Link, Insert Link, Delete Note.\nEdit menu: Undo, Cut, Copy, Paste, Select All.\nOptions menu: Help, About PalmSid.\n\n5-WAY ON THE MAIN LIST\nPress Left to leave the list selection. If none is selected, this does nothing.\nUp/Down page through the list.\nPress Center, choose a note with Up/Down, press Center to open it.\n\nNOTE SCREEN\nTap the title or body to edit.\nDone saves and returns to the list.\nBack returns to the previous note.\nLink opens the link at the cursor, the only link, or a list of links.\nIf a linked note does not exist, PalmSid asks to create it.\n\n5-WAY ON A NOTE\nUp/Down scroll the note.\nPress Center to work in the body. With links, Up/Down choose a link and Center opens it. Without links, Center edits the body.\nTap the body to edit with the stylus.\nWith a control selected, arrows move between controls and Center activates it. When no control is selected, Left goes Back, or Done if there is no previous note.\n\nLINKS\nType [[Note Title]] in the body to make a link.\nNote > New Link [[]] wraps selected text in [[ ]], or inserts an empty link at the cursor.\nNote > Insert Link inserts a link to an existing note at the cursor.\n\nLINK AND INSERT LINK DIALOGS\nTap a note, then Open or Insert.\nWith 5-way: Up/Down page the list. Press Center, choose with Up/Down, press Center again to Open or Insert.\nLeft clears the selection; press Left again to cancel.\nA dialog with an i in the title bar has a short tip."
```

In `src/lifecycle.c`, in `PSAppHandleEvent`'s `menuEvent` switch immediately before `case MenuAbout:`:

```c
        case MenuHelp:
            FrmHelp(HelpOverviewText);
            return true;
```

Do not create or manage a custom form; `FrmHelp` owns the native dialog.

- [ ] **Step 3: Run the focused and full test suites**

Run: `python3 -m unittest discover -s tools -p 'test_help_contract.py' -v`
Expected: PASS.
Run: `make test`
Expected: all host and Python tests PASS.

#### REFACTOR

- [ ] **Step 4: Review test helper reuse and resource placement**

Check that `tools/test_help_contract.py` helpers are not duplicated unnecessarily from other contract tests and that the string resource is placed with the other top-level resources (not inside a form). Re-run the focused test and `make test`; expect PASS.

- [ ] **Step 5: Commit**

```bash
git add src/app.rcp src/lifecycle.c tools/test_help_contract.py
git commit -m "feat(help): add native Options Help overview"
```

---

### Task 3: Add native modal Tips to LinkForm and InsertLinkForm

**Requirement:** Design §Behavior/Modal Tips, §Behavior/Help content scope and copy rules (tips), §Constraints (`MODAL` + `HELPID` + remove Insert Link Graffiti indicator), and §Verification.

**Files:**
- Modify: `src/app.rcp`
- Test: `tools/test_help_contract.py`

**Interfaces:**
- Consumes: Task 1 `HELPID` checker validation; Task 2 test helpers and `HelpOverviewText`.
- Produces: `MODAL` + `HELPID HelpLinkTips` on `LinkForm`; `MODAL` + `HELPID HelpInsertLinkTips` on `InsertLinkForm`; no Graffiti indicator on `InsertLinkForm`; `HelpLinkTips` and `HelpInsertLinkTips` string resources.

#### RED

- [ ] **Step 1: Add failing modal-tips contract tests**

Extend `tools/test_help_contract.py` with:

```python
class ModalTipsContractTests(unittest.TestCase):
    def test_picker_forms_are_modal_with_native_tips(self):
        link = form_body("LinkForm")
        insert = form_body("InsertLinkForm")
        self.assertRegex(link, r"(?m)^\s*MODAL\s*$")
        self.assertRegex(link, r"(?m)^\s*HELPID\s+HelpLinkTips\s*$")
        self.assertRegex(insert, r"(?m)^\s*MODAL\s*$")
        self.assertRegex(insert, r"(?m)^\s*HELPID\s+HelpInsertLinkTips\s*$")

    def test_insert_graffiti_removed_and_note_graffiti_kept(self):
        self.assertNotIn("GRAFFITISTATEINDICATOR", form_body("InsertLinkForm"))
        self.assertNotIn("GRAFFITISTATEINDICATOR", form_body("LinkForm"))
        self.assertIn("GRAFFITISTATEINDICATOR", form_body("NoteForm"))

    def test_modeless_and_about_forms_have_no_help_id(self):
        for name in ("MainForm", "NoteForm", "AboutForm"):
            self.assertNotRegex(form_body(name), r"(?m)^\s*HELPID\b")

    def test_tip_strings_cover_actions_and_total_budget(self):
        strings = string_resources()
        for name, action in (
                ("HelpLinkTips", "tap Open"),
                ("HelpInsertLinkTips", "tap Insert")):
            self.assertIn(name, strings)
            text = strings[name]
            for token in (action, "With 5-way:", "Up/Down", "Center", "Left"):
                self.assertIn(token, text)
            assert_plain_help_text(self, text)
        total = sum(len(text.encode("latin-1")) for text in strings.values())
        self.assertLessEqual(total, 4096)

    def test_modal_list_handler_has_no_custom_help_code(self):
        text = strip_comments(MODALLIST.read_text(encoding="utf-8"))
        self.assertNotIn("FrmHelp", text)
        self.assertNotIn("HELPID", text)
```

- [ ] **Step 2: Run the help tests and verify they fail**

Run: `python3 -m unittest discover -s tools -p 'test_help_contract.py' -v`
Expected: FAIL — picker forms are not `MODAL`/have no `HELPID`; tip strings missing.
If it passes unexpectedly: inspect whether the picker forms already have modal tips or the test helper is not reading the form block correctly.

#### GREEN

- [ ] **Step 3: Implement modal picker tips and copy**

In `src/app.rcp`:
- Add `MODAL` and `HELPID HelpLinkTips` to `LinkForm` after the `FORM` line and before `BEGIN`.
- Add `MODAL` and `HELPID HelpInsertLinkTips` to `InsertLinkForm` after the `FORM` line and before `BEGIN`; remove its `GRAFFITISTATEINDICATOR AT (146 3)` line. Leave all list/button coordinates and `NAVIGATION` resources unchanged.
- Add these two string resources after `HelpOverviewText`:

```text
STRING ID HelpLinkTips "Links\n\nChoose a link from this note, then tap Open.\n\nWith 5-way: Up/Down page the list. Press Center, choose with Up/Down, press Center again to open.\n\nLeft clears the selection; press Left again to cancel."
STRING ID HelpInsertLinkTips "Insert Link\n\nChoose a note to link to, then tap Insert.\n\nWith 5-way: Up/Down page the list. Press Center, choose with Up/Down, press Center again to insert.\n\nLeft clears the selection; press Left again to cancel."
```

Do not change `src/modallist.c` or `src/noteform.c`; the system Form Manager handles the **i** tap and Tips dialog through `FrmDoDialog`/`FrmHandleEvent`.

- [ ] **Step 4: Run focused tests, layout check, and clean build**

Run: `python3 -m unittest discover -s tools -p 'test_help_contract.py' -v`
Expected: PASS.
Run: `python3 tools/check_layout.py`
Expected: succeeds (modal `HELPID` validation passes).
Run: `make clean && make build`
Expected: builds with zero PilRC warnings; `out/PalmSid.prc` exists.
Run: `ls -l out/tSTR*.bin out/PalmSid.prc` and `wc -c out/PalmSid.prc`
Expected: three new `tSTR` resources exist; record their sizes and the PRC size delta from the pre-change 35,041-byte baseline for Task 4.

- [ ] **Step 5: Emulator smoke verification when POSE64/ROM is available**

Using the available POSE64/ROM workflow (`make emulate ROM_IMAGE=...` or the local ReControl session), verify and record:

- Options > Help opens the native scrollable Help dialog from the main list and from a note; section breaks/blank lines render as plain text (no literal `\n` characters), the text scrolls to the end, and Done returns to the same screen redrawn.
- Opening Help from a note with unsaved edits preserves title/body/focus/cursor on return; main-list selection/top item remains.
- Opening Help from a note reached through a link or Back history and closing it preserves navigation history: pressing Back still returns to the previous note, and opening/closing Help neither commits nor clears the note or its navigation state.
- `LinkForm` and `InsertLinkForm` show the native modal title bar/frame and **i** cleanly with all list/buttons fully visible/unclipped and no redraw artifacts; tapping **i** opens the system Tips dialog with the matching text; Done returns to the picker with the same selection, top item, and browse/selection mode; Open/Insert/Cancel are not triggered.
- Picker 5-way browse/selection behavior is unchanged; About has no **i**.
- If the emulator/ROM is unavailable, leave these as pending in the Task 4 physical checklist rather than claiming they passed.

#### REFACTOR

- [ ] **Step 6: Clean up and re-run**

Review the new form attributes/string ordering for consistency with existing resources; extract any repeated assertion helpers in `tools/test_help_contract.py`. Re-run `python3 -m unittest discover -s tools -p 'test_help_contract.py' -v`, `python3 tools/check_layout.py`, and `make build`; expect PASS/clean build.

- [ ] **Step 7: Commit**

```bash
git add src/app.rcp tools/test_help_contract.py
git commit -m "feat(help): add native modal tips to link pickers"
```

---

### Task 4: Update docs and record verification

**Requirement:** Design §Behavior/Resource and code shape (Documentation), §Verification, and §What is left to the builder (record measured sizes/PRC delta).

**Files:**
- Modify: `tools/test_docs_contract.py`
- Modify: `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`
- Modify: `docs/reviews/palmos-guidelines-checklist.md`
- Modify: `docs/releasing/physical-test-checklist.md`

**Interfaces:**
- Consumes: resource names/behavior from Tasks 1–3 and measured sizes/PRC delta from Task 3 Step 4.
- Produces: docs contract tests and updated canonical spec, guidelines checklist, and physical checklist.

#### RED

- [ ] **Step 1: Add failing docs contract tests**

In `tools/test_docs_contract.py`:
- Add `GUIDELINES = ROOT / "docs" / "reviews" / "palmos-guidelines-checklist.md"`.
- Add to `SystemSpecContractTests`:
```python
def test_system_spec_documents_in_app_help_and_modal_tips(self):
    text = SYSTEM_SPEC.read_text(encoding="utf-8").lower()
    for phrase in ("helpoverviewtext", "frmhelp", "helplinktips",
                   "helpinsertlinktips", "helpid"):
        self.assertIn(phrase, text)
```
- Add to `ChecklistDocsContractTests`:
```python
def test_checklist_covers_help_overview_and_modal_tips(self):
    text = "\n".join(self.unchecked).lower()
    for phrase in (
        "options → help", "native scrollable help dialog", "unsaved edits",
        "navigation history", "back still returns",
        "linkform and insertlinkform", "native modal title bar",
        "system **i**", "tips dialog", "about still has no tips",
        "hardware controls",
    ):
        self.assertIn(phrase, text)
```
- Add:
```python
class GuidelinesChecklistDocsContractTests(unittest.TestCase):
    def test_guidelines_checklist_records_help_and_affected_rows(self):
        text = GUIDELINES.read_text(encoding="utf-8").lower()
        for phrase in ("helpid", "frmhelp", "helpoverviewtext",
                       "tips dialog", "insertlinkform", "graffiti",
                       "menuhelp"):
            self.assertIn(phrase, text)
```

Run: `python3 -m unittest discover -s tools -p 'test_docs_contract.py' -v`
Expected: FAIL — docs do not yet mention the new help resources/checks.
If it passes unexpectedly: the docs were already updated; verify they match the actual implementation before continuing.

#### GREEN

- [ ] **Step 2: Update documentation**

Update `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`:

- In §1 product capabilities, add an in-app help bullet (Options > Help overview plus native modal tips).
- In §2 module table `lifecycle.c` row, mention Help; `app.rcp` row mention help strings.
- In §3.2 `check_layout.py` bullet, append: it accepts `HELPID <name>` only before `BEGIN` on `MODAL` forms, parses top-level `STRING ID <name>` declarations, resolves the reference, and rejects modeless/after-BEGIN/unknown help references.
- In §3.3 forms:
  - `LinkForm` line: `MODAL`, title `"Links"`, `HELPID HelpLinkTips`; keep existing list/button coordinates.
  - `InsertLinkForm` line: `MODAL`, title `"Insert Link"`, `HELPID HelpInsertLinkTips`; remove `GRAFFITISTATEINDICATOR`; keep existing list/button coordinates.
  - Add the three `STRING ID` resources (`HelpOverviewText`, `HelpLinkTips`, `HelpInsertLinkTips`), noting PilRC-allocated IDs (no `nav_ids.h` change), the measured raw byte sizes from Task 3, and the measured PRC size delta from the 35,041-byte baseline.
  - Under Menus > Options, list `Help` shortcut `H` (`MenuHelp`) before the separator and `About PalmSid`.
- In §6.4/§6.5:
  - Note that Options > Help on `MainForm`/`NoteForm` calls `FrmHelp(HelpOverviewText)` from `PSAppHandleEvent` (`case MenuHelp`), using the native scrollable dialog with Done and no custom form/state changes.
  - Note that `LinkForm`/`InsertLinkForm` are `MODAL` with `HELPID` so the system draws the **i** and Tips dialog; `AboutForm` has no `HELPID`; no help handling exists in `modallist.c`.
- In §10, add the help verification step and include `tools/test_help_contract.py` in the contract-test list.

Update `docs/reviews/palmos-guidelines-checklist.md`:
- B1 evidence: `LinkForm`/`InsertLinkForm` are `MODAL` picker forms with native `HELPID` tips.
- B7 evidence: note `LinkForm`/`InsertLinkForm` are now `MODAL` forms (shown via `FrmDoDialog`) with the native modal title bar/frame and **i**.
- C3 evidence: `GRAFFITISTATEINDICATOR` remains only in `NoteForm`; removed from `InsertLinkForm` because it has no editable field and would collide with the modal **i**.
- C4 evidence: shortcuts include new Help `H`; list P/L/D/H/A + U/X/C/V/S as unique.
- Add B8 row: Tips dialogs on modal forms, system **i**, `HELPID` `HelpLinkTips`/`HelpInsertLinkTips`; About has no `HELPID`; pinned by `tools/test_help_contract.py` (API Reference `FormType.helpRscId`/`FrmHandleEvent`).
- Add C6 row: Options > Help calls native `FrmHelp(HelpOverviewText)` via `MenuHelp`, no custom form; pinned by `tools/test_help_contract.py`.
- Mention `tools/test_help_contract.py` in the verification-plan contract-test summary.

Add a `## Help and tips` section to `docs/releasing/physical-test-checklist.md` with these exact unchecked items:

```markdown
## Help and tips

- [ ] Options → Help opens the native scrollable Help dialog from both the main list and the note form; the text is readable, scrolls to the end, and Done closes it returning to the same screen cleanly redrawn.
- [ ] Opening Options → Help from a note with unsaved edits and closing it preserves the note title/body, field focus and cursor/scroll position; returning from Help on the main list preserves the list selection and top item.
- [ ] Opening Options → Help from a note reached through a link or Back history and closing it preserves navigation history: pressing Back still returns to the previous note, and opening/closing Help does not commit, clear, or navigate the note.
- [ ] LinkForm and InsertLinkForm show the native modal title bar/frame and the system **i** button; tapping **i** opens the Tips dialog with the matching tip text, and Done returns to the picker with the same list selection, top item, and browse/selection mode without triggering Open, Insert, or Cancel.
- [ ] 5-way browse/selection behavior on LinkForm and InsertLinkForm is unchanged after the modal conversion (Up/Down page, Center enter selection, Up/Down choose, Center accept, Left exit selection then cancel); About still has no Tips **i**.
- [ ] Native Help and Tips dialogs can be scrolled and dismissed with the available hardware controls on the Tungsten E (or with the system-drawn scroll controls and Done).
```

- [ ] **Step 3: Run docs tests and full verification**

Run: `python3 -m unittest discover -s tools -p 'test_docs_contract.py' -v`
Expected: PASS.
Run: `make test`
Expected: all host + Python tests PASS.
Run: `make sync-test`
Expected: all sync tests PASS.
Run: `python3 tools/check_layout.py`
Expected: layout passes.
Run: `make clean && make build`
Expected: clean build, zero PilRC warnings.

Emulator/physical: complete the new `## Help and tips` checklist items on POSE64 if available and on the Tungsten E at release testing; do not mark physical items passed unless actually executed.
Before release/tagging, also verify the pinned Docker SDK 3.5 build per `AGENTS.md`/`RELEASING.md` (warnings are fatal); if Docker is unavailable in the local environment, record it as pending for the release gate.

#### REFACTOR

- [ ] **Step 4: Check doc consistency and measured values**

Confirm the recorded `tSTR` sizes/PRC delta match `out/` from Task 3, that the three docs use the same resource/form names (`HelpLinkTips`, `HelpInsertLinkTips`, `HelpOverviewText`, `HELPID`, `FrmHelp`), and that no unrelated rows/items were changed. Re-run `python3 -m unittest discover -s tools -p 'test_docs_contract.py' -v`; expect PASS.

- [ ] **Step 5: Commit**

```bash
git add tools/test_docs_contract.py docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md docs/reviews/palmos-guidelines-checklist.md docs/releasing/physical-test-checklist.md
git commit -m "docs(help): document in-app help and modal tips"
```
