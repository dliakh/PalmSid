# Insert Link Category Selector Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a stylus-operated category pop-up below `InsertLinkList` on `InsertLinkForm` that defaults to the current note's category and filters the linkable notes list immediately when changed.

**Architecture:** Update `InsertLinkForm` resources and navigation IDs, add a `POPUPTRIGGER`/`NONUSABLE LIST` pair below a shorter list, let `noteform.c` own the dialog's category state and a thin event-handler wrapper around the shared `modallist.c` handler, and add a small reset helper in `modallist.c` so category changes clear list navigation state. Keep existing global alerts and 5-way behavior unchanged.

**Tech Stack:** Palm OS 3.5 68k C89, PilRC `.rcp` resources, Python stdlib contract tests, host C tests.

**Spec:** `docs/superpowers/specs/2027-01-01-insert-link-category-design.md`

## Global Constraints

- Target is Palm OS 3.5 / 68k PRC, C89, `-std=c89 -Wall -Werror -Wno-multichar` for host C tests; PilRC warnings are fatal.
- Form remains 160x160, `MODAL`, title `"Insert Link"`, `HELPID HelpInsertLinkTips`; bottom buttons stay at `(18 146 54 13)` and `(88 146 54 13)`.
- Category pop-up is a `POPUPTRIGGER` + hidden `NONUSABLE` `LIST` paired by `POPUPLIST`; it is stylus-only and must not change 5-way browse/selection behavior.
- Keep `AlertNoNotes` for an empty database and `AlertNoLinkableNotes` when no note in any category is linkable, both before the dialog opens; an empty selected category keeps the dialog open with an empty list.
- Do not change database/PDB schema, sync behavior, `VERSION`, `CHANGELOG.md`, or release notes.
- Tests use only the Python standard library; contract tests are updated deliberately, not weakened.
- Repository rules: stage files with explicit paths, commit on the feature branch, do not touch untracked machine-local files.

## Review Focus

- **Empty category after switching:** switching to a category with zero linkable notes must clear the row selection and top item, and Insert must not insert a note from the previously shown category.
- **Category edited or deleted in the system picker:** an invalid non-All category result must fall back to `dmAllCategories` ("All") and leave the trigger label and filtered list consistent with that category.
- **Selection mode active during a stylus category change:** resetting the shared modal-list state must leave selection mode and release list focus so subsequent 5-way keys do not act on a stale row.
- **Current note in Unfiled or an invalid category:** opening the dialog must show and filter on Unfiled (via `PSDBCategoryOrUnfiled(gNoteCategory)`), never an empty or invalid category.
- **Global versus per-category empty results:** an empty DB alerts `AlertNoNotes`, zero linkable notes anywhere alerts `AlertNoLinkableNotes` before opening, and a category with no linkable notes opens an empty picker without an alert.

---

### Task 1: Layout checker POPUPLIST overlap exemption

**Requirement:** The hidden `NONUSABLE` category list sits over its popup trigger; allow overlap only for a `POPUPTRIGGER` and the list named by its `POPUPLIST` pairing (design Constraints and Contracts).

**Files:**
- Modify: `tools/check_layout.py:375-407`
- Modify: `tools/test_check_layout.py` (add tests near `test_check_form_rejects_formbitmap_overlap`)

**Interfaces:**
- Consumes: `parse_forms` already records `form["poplists"]` as `(triggerName, listName)` pairs and object `kind` values including `POPUPTRIGGER` and `LIST`.
- Produces: `check_form` allows overlap only between a `POPUPTRIGGER` and the `LIST` named in its `form["poplists"]` pairing; all other overlaps remain fatal.

#### RED
- [ ] Write failing layout tests in `CheckLayoutSafetyNetTests`:

```python
    def test_check_form_allows_popup_trigger_overlap_with_paired_list(self):
        rcp = "\n".join([
            "FORM ID Sample AT (0 0 160 160)",
            "BEGIN",
            '  POPUPTRIGGER "Unfiled" ID SampleTrigger AT (86 128 72 13)',
            "  LIST ID SampleList AT (86 128 72 1) VISIBLEITEMS 1 NONUSABLE",
            "  POPUPLIST ID SampleTrigger SampleList",
            '  BUTTON "OK" ID SampleOk AT (18 146 54 13)',
            "END", "",
        ])
        form = check_layout.parse_forms(rcp)["Sample"]
        form["name"] = "Sample"
        check_layout.check_form("Sample", form)

    def test_check_form_rejects_unpaired_popup_trigger_overlap(self):
        rcp = "\n".join([
            "FORM ID Sample AT (0 0 160 160)",
            "BEGIN",
            '  POPUPTRIGGER "Unfiled" ID SampleTrigger AT (86 128 72 13)',
            "  LIST ID SampleList AT (86 128 72 1) VISIBLEITEMS 1 NONUSABLE",
            '  BUTTON "OK" ID SampleOk AT (18 146 54 13)',
            "END", "",
        ])
        form = check_layout.parse_forms(rcp)["Sample"]
        form["name"] = "Sample"
        with self.assertRaises(SystemExit):
            check_layout.check_form("Sample", form)
```

- [ ] Run: `python3 tools/test_check_layout.py -v`
- Expected failure: the paired-overlap test raises `SystemExit` from the overlap check.
- If it passes unexpectedly: the overlap loop is not checking these two objects (wrong coordinates or kinds), so fix the fixture before proceeding.

#### GREEN
- [ ] Add a helper next to `overlaps`:

```python
def paired_popup_overlap(form, first, second):
    if first["kind"] == "POPUPTRIGGER" and second["kind"] == "LIST":
        trigger, list_name = first["name"], second["name"]
    elif second["kind"] == "POPUPTRIGGER" and first["kind"] == "LIST":
        trigger, list_name = second["name"], first["name"]
    else:
        return False
    return (trigger, list_name) in form.get("poplists", [])
```

- [ ] In `check_form`'s object-pair loop, after the `ALLOWED_OVERLAPS` check, skip the pair when `paired_popup_overlap(form, obj, other)` is true; leave every other overlap check strict.
- [ ] Run: `python3 tools/test_check_layout.py -v && python3 tools/check_layout.py`
- Expected: all tests pass and `layout: all forms within 160x160, no resource overlaps` prints.

#### REFACTOR
- [ ] Check that the helper handles either object order and rejects mismatched `POPUPLIST` pairs without weakening unrelated overlap checks.
- [ ] Commit:

```bash
git add tools/check_layout.py tools/test_check_layout.py
git commit -m "feat: allow paired popup trigger/list overlap in layout check"
```

---

### Task 2: Insert Link form category pop-up resources and navigation

**Requirement:** Form geometry, `InsertLinkCategoryTrigger` ID `1121`, hidden category list, `POPUPLIST`, navigation row, and layout pins (design Form and resources).

**Files:**
- Modify: `src/nav_ids.h`
- Modify: `src/app.rcp:70-78` and `src/app.rcp:269-275`
- Modify: `tools/check_layout.py:509-520`
- Modify: `tools/test_fnav_contract.py`

**Interfaces:**
- Consumes: `InsertLinkForm` and existing PilRC object/navigation conventions.
- Produces: `InsertLinkCategoryTrigger` resource ID `1121`; `InsertLinkForm` resources:
  `InsertLinkList` `(4 16 152 110)` `VISIBLEITEMS 10`,
  `InsertLinkCategoryTrigger` `POPUPTRIGGER "Unfiled"` `(160 128 0 13)` `RIGHTANCHOR`,
  `InsertLinkCategoryList` `(88 128 72 1)` `VISIBLEITEMS 1 NONUSABLE`,
  `POPUPLIST ID InsertLinkCategoryTrigger InsertLinkCategoryList`;
  `NAVIGATION ID InsertLinkForm` rows: `InsertLinkList`, then `InsertLinkCategoryTrigger`, then `InsertLinkSelectButton InsertLinkCancelButton`.

#### RED
- [ ] Update `tools/test_fnav_contract.py`:
  - Add `"InsertLinkCategoryTrigger": 1121` to `EXPECTED_IDS`.
  - Change the `InsertLinkForm` `order` to:

```python
        "order": [
            "InsertLinkList",
            "InsertLinkCategoryTrigger",
            "InsertLinkSelectButton",
            "InsertLinkCancelButton",
        ],
```

- [ ] Run: `python3 tools/test_fnav_contract.py -v`
- Expected failure: FAIL because `nav_ids.h`/`app.rcp` lack `InsertLinkCategoryTrigger` and the new row.
- If it passes unexpectedly: the expected-IDs/order fixture is not reading the edited file, so verify the test file before editing resources.

#### GREEN
- [ ] In `src/nav_ids.h`, after `#define AboutBadgeBitmap 1120`, add:

```c
#define InsertLinkCategoryTrigger 1121
```

- [ ] In `src/app.rcp`, replace the `InsertLinkForm` body with:

```
  LIST ID InsertLinkList AT (4 16 152 110) VISIBLEITEMS 10
  POPUPTRIGGER "Unfiled" ID InsertLinkCategoryTrigger AT (160 128 0 13) RIGHTANCHOR
  LIST ID InsertLinkCategoryList AT (88 128 72 1) VISIBLEITEMS 1 NONUSABLE
  POPUPLIST ID InsertLinkCategoryTrigger InsertLinkCategoryList
  BUTTON "Insert" ID InsertLinkSelectButton AT (18 146 54 13)
  BUTTON "Cancel" ID InsertLinkCancelButton AT (88 146 54 13)
```

- [ ] In the `InsertLinkForm` `NAVIGATION` resource, add a row between the list and button rows:

```
    ROW InsertLinkList
    ROW InsertLinkCategoryTrigger
    ROW InsertLinkSelectButton InsertLinkCancelButton
```

- [ ] In `tools/check_layout.py` `main`, replace the Insert Link pins with:

```python
    insert_form = forms["InsertLinkForm"]
    insert_list = find_object(insert_form, "InsertLinkList")
    require(insert_list["rect"] == (4, 16, 152, 110),
            "InsertLinkList must be at 4,16,152,110")
    require(insert_form["visible"].get("InsertLinkList") == 10,
            "InsertLinkList must show 10 rows")
    require(insert_list["rect"][1] >= TITLE_BAND_H,
            "InsertLinkList must start below the title band")
    trigger = find_object(insert_form, "InsertLinkCategoryTrigger")
    require(trigger["kind"] == "POPUPTRIGGER"
            and trigger["rect"] == (160, 128, 0, 13)
            and "InsertLinkCategoryTrigger" in insert_form["rightanchored"],
            "InsertLinkCategoryTrigger must be a 0-width right-anchored "
            "POPUPTRIGGER at 160,128,0,13")
    require(trigger["rect"][0] + trigger["rect"][2] == SCREEN_W,
            "InsertLinkCategoryTrigger must be flush right")
    require(trigger["rect"][1] >= insert_list["rect"][1] + insert_list["rect"][3],
            "InsertLinkCategoryTrigger must sit below InsertLinkList")
    require(trigger["rect"][1] + trigger["rect"][3] <= BOTTOM_BAR_Y,
            "InsertLinkCategoryTrigger must sit above the bottom bar")
    category_list = find_object(insert_form, "InsertLinkCategoryList")
    require("InsertLinkCategoryList" in insert_form["nonusable"],
            "InsertLinkCategoryList must be NONUSABLE")
    require(("InsertLinkCategoryTrigger", "InsertLinkCategoryList")
            in insert_form["poplists"],
            "InsertLinkCategoryTrigger must use InsertLinkCategoryList")
    for name in ("InsertLinkSelectButton", "InsertLinkCancelButton"):
        require(find_object(insert_form, name)["rect"][1] >= BOTTOM_BAR_Y,
                name + " must be in the bottom bar")
```

- [ ] Run: `python3 tools/test_fnav_contract.py -v && python3 tools/check_layout.py && python3 tools/test_check_layout.py -v`
- Expected: PASS and layout check prints OK.

#### REFACTOR
- [ ] Confirm the resource block still keeps `MODAL`, `HELPID HelpInsertLinkTips`, title, and button coordinates unchanged, and that `InsertLinkCategoryList` parsing relies on the Task 1 exemption.
- [ ] Commit:

```bash
git add src/nav_ids.h src/app.rcp tools/check_layout.py tools/test_fnav_contract.py
git commit -m "feat: add category popup resources to insert link form"
```

---

### Task 3: Shared modal-list reset helper

**Requirement:** Category changes must clear shared modal-list selection mode/focus/top item without changing 5-way behavior (design Behavior and code structure).

**Files:**
- Modify: `src/modallist.h`
- Modify: `src/modallist.c`
- Modify: `tools/test_modallist_contract.py`

**Interfaces:**
- Consumes: existing static `sSelectionMode`, `sTopItem`, `PSModalListIDs`, and `PSNavReleaseFocus` in `modallist.c`.
- Produces: `void PSModalListDialogReset(FormType *formP);` — for a known modal-list form, releases list focus if selection mode was active, sets `sSelectionMode = false`, and resets `sTopItem = 0`.

#### RED
- [ ] Add to `ModalListDialogContractTests` in `tools/test_modallist_contract.py`:

```python
    def test_reset_helper_clears_selection_mode_and_top_and_releases_focus(self):
        header = strip_comments(MODALLIST_H.read_text(encoding="utf-8"))
        self.assertRegex(
            header,
            r"\bvoid\s+PSModalListDialogReset\s*\(\s*FormType\s*\*\s*formP\s*\)\s*;",
        )
        body = function_body(MODALLIST, "PSModalListDialogReset")
        for token in (
            "formP == NULL",
            "PSModalListIDs(",
            "PSNavReleaseFocus(formP, listID)",
            "sSelectionMode = false",
            "sTopItem = 0",
        ):
            self.assertIn(token, body)
        release = body.find("if (sSelectionMode)")
        clear = body.find("sSelectionMode = false")
        top = body.find("sTopItem = 0")
        self.assertGreaterEqual(release, 0)
        self.assertLess(release, clear)
        self.assertLess(clear, top)
```

- [ ] Run: `python3 tools/test_modallist_contract.py -v`
- Expected failure: FAIL because `PSModalListDialogReset` does not exist.
- If it passes unexpectedly: the test helper is not reading `src/modallist.c`, so verify the path before implementing.

#### GREEN
- [ ] In `src/modallist.h`, declare:

```c
void PSModalListDialogReset(FormType *formP);
```

- [ ] In `src/modallist.c`, add:

```c
void PSModalListDialogReset(FormType *formP)
{
    UInt16 formID;
    UInt16 listID;
    UInt16 acceptID;
    UInt16 cancelID;

    if (formP == NULL) {
        return;
    }
    formID = FrmGetFormId(formP);
    if (!PSModalListIDs(formID, &listID, &acceptID, &cancelID)) {
        return;
    }
    if (sSelectionMode) {
        PSNavReleaseFocus(formP, listID);
    }
    sSelectionMode = false;
    sTopItem = 0;
}
```

- [ ] Run: `python3 tools/test_modallist_contract.py -v`
- Expected: PASS.

#### REFACTOR
- [ ] Check that the new helper reuses `PSModalListIDs` and does not duplicate setup/event-handler installation or touch form-specific state.
- [ ] Commit:

```bash
git add src/modallist.h src/modallist.c tools/test_modallist_contract.py
git commit -m "feat: add modal list dialog reset helper"
```

---

### Task 4: Insert Link category filtering and event wrapper

**Requirement:** Default to the current note's category, filter by category with immediate refresh, preserve global alerts and empty-category dialog behavior, reset selection/top on category change, and delegate 5-way keys unchanged (design Behavior and code structure).

**Files:**
- Modify: `src/noteform.c` (`PSInsertLinkMenu`, new static state/helpers/handler)
- Create: `tools/test_insert_link_category_contract.py`
- Modify: `tools/test_wikilink_alias_contract.py`

**Interfaces:**
- Consumes: `PSDBCollectTitles(category, titles, titleStride, indices, capacity, skippedP)`, `PSDBSelectCategory(formP, ctlID, lstID, showAll, categoryP, categoryName, numUneditable, editingStrID)`, `PSDBCategoryIsValid`, `PSDBCategoryOrUnfiled`, `PSSetCategoryTriggerLabel`, `PSModalListDialogSetup`, `PSModalListDialogHandleEvent`, `PSModalListDialogReset`, `PSWikilinkUnsafeTitle`, `gNoteCategory`, `dmAllCategories`, `categoryDefaultEditCategoryString`.
- Produces in `noteform.c`:
  - static state: `Char *sInsertLinkTitles`, `Char **sInsertLinkChoices`, `UInt16 *sInsertLinkIndices`, `UInt16 sInsertLinkTotal`, `UInt16 sInsertLinkCount`, `UInt16 sInsertLinkCategory`, `Char sInsertLinkCategoryName[dmCategoryLength]`.
  - `static UInt16 PSFillInsertLinkChoices(UInt16 category)`
  - `static void PSFreeInsertLinkChoices(void)`
  - `static void PSInsertLinkRefresh(FormType *formP)`
  - `static Boolean PSInsertLinkDialogHandleEvent(EventType *eventP)`

#### RED
- [ ] Create `tools/test_insert_link_category_contract.py` with the same `strip_comments`/`function_body` helpers used by `tools/test_modallist_contract.py`, pinning these in `InsertLinkCategoryContractTests`:

```python
    def test_wrapper_installed_after_shared_setup_and_before_dialog(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        init = body.find("FrmInitForm(InsertLinkForm)")
        setup = body.find("PSModalListDialogSetup(dialogP)")
        wrapper = body.find(
            "FrmSetEventHandler(dialogP, PSInsertLinkDialogHandleEvent)")
        dialog = body.find("FrmDoDialog(", init)
        self.assertGreaterEqual(init, 0)
        self.assertLess(init, setup)
        self.assertLess(setup, wrapper)
        self.assertLess(wrapper, dialog)

    def test_open_defaults_to_note_category_and_populates_trigger_and_list(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        for token in (
            "PSDBCategoryOrUnfiled(gNoteCategory)",
            "PSSetCategoryTriggerLabel(dialogP, InsertLinkCategoryTrigger",
            "PSInsertLinkRefresh(dialogP)",
        ):
            self.assertIn(token, body)
        init = body.find("FrmInitForm(InsertLinkForm)")
        default_cat = body.find("PSDBCategoryOrUnfiled(gNoteCategory)")
        label = body.find("PSSetCategoryTriggerLabel(dialogP, InsertLinkCategoryTrigger")
        refresh = body.find("PSInsertLinkRefresh(dialogP)")
        dialog = body.find("FrmDoDialog(", init)
        self.assertLess(init, default_cat)
        self.assertLess(default_cat, label)
        self.assertLess(label, refresh)
        self.assertLess(refresh, dialog)

    def test_open_resets_static_state_before_allocating_and_filling(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        free = body.find("PSFreeInsertLinkChoices()")
        alloc = body.find("MemPtrNew(")
        init = body.find("FrmInitForm(InsertLinkForm)")
        self.assertGreaterEqual(free, 0)
        self.assertLess(free, alloc)
        self.assertLess(free, init)

    def test_global_alerts_preserved_before_dialog(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        no_notes = body.find("FrmAlert(AlertNoNotes)")
        global_fill = body.find("PSFillInsertLinkChoices(dmAllCategories)")
        no_linkable = body.find("FrmAlert(AlertNoLinkableNotes)")
        init = body.find("FrmInitForm(InsertLinkForm)")
        self.assertGreaterEqual(no_notes, 0)
        self.assertLess(no_notes, global_fill)
        self.assertLess(global_fill, no_linkable)
        self.assertLess(no_linkable, init)
        self.assertEqual(body.count("FrmAlert(AlertNoLinkableNotes)"), 1)

    def test_empty_category_keeps_dialog_open_without_alert(self):
        for name in (
            "PSFillInsertLinkChoices",
            "PSInsertLinkRefresh",
            "PSInsertLinkDialogHandleEvent",
        ):
            body = function_body(NOTEFORM, name)
            self.assertNotIn("FrmAlert(", body,
                             "%s must not alert on an empty category" % name)

    def test_filter_helper_uses_category_aware_collection_and_skips_unsafe(self):
        body = function_body(NOTEFORM, "PSFillInsertLinkChoices")
        for token in (
            "PSDBCollectTitles(category",
            "PSWikilinkUnsafeTitle(title)",
            "continue;",
            "sInsertLinkChoices[count]",
        ):
            self.assertIn(token, body)
        self.assertLess(body.find("PSDBCollectTitles("),
                        body.find("PSWikilinkUnsafeTitle(title)"))

    def test_refresh_resets_list_state_and_redraws(self):
        body = function_body(NOTEFORM, "PSInsertLinkRefresh")
        for token in (
            "PSFillInsertLinkChoices(sInsertLinkCategory)",
            "LstSetListChoices(listP, sInsertLinkChoices",
            "LstSetSelection(listP, -1)",
            "LstSetTopItem(listP, 0)",
            "LstDrawList(listP)",
        ):
            self.assertIn(token, body)
        self.assertLess(body.find("PSFillInsertLinkChoices("),
                        body.find("LstSetListChoices("))
        self.assertLess(body.find("LstSetSelection("),
                        body.find("LstSetTopItem("))
        self.assertLess(body.find("LstSetTopItem("),
                        body.find("LstDrawList("))

    def test_category_handler_uses_system_picker_and_normalizes_invalid(self):
        body = function_body(NOTEFORM, "PSInsertLinkDialogHandleEvent")
        for token in (
            "ctlSelectEvent",
            "InsertLinkCategoryTrigger",
            "PSDBSelectCategory(formP, InsertLinkCategoryTrigger",
            "InsertLinkCategoryList, true",
            "categoryDefaultEditCategoryString",
            "category != dmAllCategories && !PSDBCategoryIsValid(category)",
            "category = dmAllCategories;",
            "sInsertLinkCategory = category;",
            "PSModalListDialogReset(formP)",
            "PSSetCategoryTriggerLabel(formP, InsertLinkCategoryTrigger",
            "PSInsertLinkRefresh(formP)",
            "return PSModalListDialogHandleEvent(eventP);",
        ):
            self.assertIn(token, body)
        picker = body.find("PSDBSelectCategory(")
        normalize = body.find("category = dmAllCategories;")
        store = body.find("sInsertLinkCategory = category;")
        reset = body.find("PSModalListDialogReset(formP)")
        label = body.find("PSSetCategoryTriggerLabel(formP")
        refresh = body.find("PSInsertLinkRefresh(formP)")
        self.assertLess(picker, normalize)
        self.assertLess(normalize, store)
        self.assertLess(store, reset)
        self.assertLess(reset, label)
        self.assertLess(label, refresh)

    def test_acceptance_uses_current_filtered_count_and_choices(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        self.assertIn("selection >= (Int16)sInsertLinkCount", body)
        self.assertIn("sInsertLinkChoices[selection]", body)
```

- [ ] Update `tools/test_wikilink_alias_contract.py`'s `test_insert_link_skips_unaddressable_titles`:

```python
    def test_insert_link_skips_unaddressable_titles(self):
        menu = function_body(NOTEFORM, "PSInsertLinkMenu")
        helper = function_body(NOTEFORM, "PSFillInsertLinkChoices")
        self.assertIn("PSWikilinkUnsafeTitle(title)", helper)
        self.assertIn("continue;", helper)
        self.assertIn("FrmAlert(AlertNoNotes)", menu)
        self.assertIn("FrmAlert(AlertNoLinkableNotes)", menu)
        no_notes = menu.find("FrmAlert(AlertNoNotes)")
        no_linkable = menu.find("FrmAlert(AlertNoLinkableNotes)")
        form_pos = menu.find("FrmInitForm(InsertLinkForm)")
        self.assertGreaterEqual(no_notes, 0)
        self.assertGreaterEqual(no_linkable, 0)
        self.assertLess(no_notes, form_pos)
        self.assertLess(no_linkable, form_pos)
```

- [ ] Run: `python3 tools/test_insert_link_category_contract.py -v && python3 tools/test_wikilink_alias_contract.py -v`
- Expected failure: FAIL because the new helper/wrapper do not exist.
- If it passes unexpectedly: the new contract file is not locating `src/noteform.c`, so verify the path before implementing.

#### GREEN
- [ ] Add the static state near the other static declarations in `src/noteform.c`.
- [ ] Implement `PSFillInsertLinkChoices(UInt16 category)`: call `PSDBCollectTitles(category, sInsertLinkTitles, PS_TITLE_MAX + 1, sInsertLinkIndices, sInsertLinkTotal, &skipped)`, then compact in DB order into `sInsertLinkTitles`/`sInsertLinkChoices`, skipping `PSWikilinkUnsafeTitle(title)`, store `sInsertLinkCount`, and return it.
- [ ] Implement `PSFreeInsertLinkChoices(void)`: free `sInsertLinkIndices`, `sInsertLinkChoices`, `sInsertLinkTitles` (null-check each), null them, and reset `sInsertLinkTotal`/`sInsertLinkCount` to 0.
- [ ] Implement `PSInsertLinkRefresh(FormType *formP)`: call `PSFillInsertLinkChoices(sInsertLinkCategory)`, set `InsertLinkList` choices to `sInsertLinkChoices`/`sInsertLinkCount`, selection `-1`, top `0`, and `LstDrawList(listP)`.
- [ ] Implement `PSInsertLinkDialogHandleEvent(EventType *eventP)`: if `ctlSelectEvent` for `InsertLinkCategoryTrigger`, get `formP = FrmGetFormPtr(InsertLinkForm)`, call `PSDBSelectCategory(formP, InsertLinkCategoryTrigger, InsertLinkCategoryList, true, &category, sInsertLinkCategoryName, 1, categoryDefaultEditCategoryString)`, normalize an invalid non-All category to `dmAllCategories`, and on edited/changed category store `sInsertLinkCategory = category;`, call `PSModalListDialogReset(formP)`, `PSSetCategoryTriggerLabel(formP, InsertLinkCategoryTrigger, category, sInsertLinkCategoryName)`, and `PSInsertLinkRefresh(formP)`; return `true`. All other events return `PSModalListDialogHandleEvent(eventP)`.
- [ ] Rework `PSInsertLinkMenu` to:
  - reset the static dialog state with `PSFreeInsertLinkChoices()` on open;
  - keep `PSDBCount() == 0` → `AlertNoNotes`;
  - allocate the static title/choice/index buffers for `total` notes and fail with `AlertSaveFailed` after freeing;
  - call `PSFillInsertLinkChoices(dmAllCategories)`; if 0, free and raise `AlertNoLinkableNotes`, returning before `FrmInitForm`;
  - initialize `sInsertLinkCategory = PSDBCategoryOrUnfiled(gNoteCategory)`, set the trigger label with `PSSetCategoryTriggerLabel(dialogP, InsertLinkCategoryTrigger, sInsertLinkCategory, sInsertLinkCategoryName)`, then call `PSInsertLinkRefresh(dialogP)` to fill and initialize the list;
  - install `PSModalListDialogSetup(dialogP)` then `FrmSetEventHandler(dialogP, PSInsertLinkDialogHandleEvent)` before `FrmDoDialog`;
  - after the dialog, keep the existing acceptance condition shape `if (!(button == InsertLinkSelectButton || button == InsertLinkList) || selection < 0 || selection >= (Int16)sInsertLinkCount)`, build `link` from `sInsertLinkChoices[selection]`, free the static buffers before the existing fit/insert/focus logic, and free them on every early return.
- [ ] Run: `python3 tools/test_insert_link_category_contract.py -v && python3 tools/test_wikilink_alias_contract.py -v && python3 tools/test_modallist_contract.py -v && python3 tools/test_link_lifecycle_contract.py -v`
- Expected: PASS.

#### REFACTOR
- [ ] Check for duplicated cleanup paths: `PSInsertLinkMenu` should free the static buffers through `PSFreeInsertLinkChoices` on every exit after allocation, and confirm both open and category-change paths update the list only through `PSInsertLinkRefresh`.
- [ ] Confirm no `FrmAlert` was added to refresh/filter/category-handler paths, and that the wrapper only intercepts the category `ctlSelectEvent`.
- [ ] Commit:

```bash
git add src/noteform.c tools/test_insert_link_category_contract.py tools/test_wikilink_alias_contract.py
git commit -m "feat: filter insert link notes by selected category"
```

---

### Task 5: Help text, living docs, and checklist contracts

**Requirement:** Update user-facing help and living docs/checklists for the category selector (design Help and documentation, Contracts and tests).

**Files:**
- Modify: `src/app.rcp` (`HelpOverviewText`, `HelpInsertLinkTips`)
- Modify: `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`
- Modify: `docs/releasing/physical-test-checklist.md`
- Modify: `docs/reviews/palmos-guidelines-checklist.md`
- Modify: `tools/test_help_contract.py`
- Modify: `tools/test_docs_contract.py`

**Interfaces:**
- Consumes: the implemented resources/behavior from Tasks 1–4.
- Produces: user-facing help copy and documentation contracts covering the selector.

#### RED
- [ ] In `tools/test_help_contract.py`:
  - Add `"this note's category"` to `OVERVIEW_TOKENS`.
  - In `ModalTipsContractTests.test_tip_strings_cover_actions_and_total_budget`, after the existing loop add:

```python
        self.assertIn("category below the list", strings["HelpInsertLinkTips"])
        self.assertIn("this note's category", strings["HelpInsertLinkTips"])
```

- [ ] In `tools/test_docs_contract.py`:
  - Add to `SystemSpecContractTests`:

```python
    def test_system_spec_documents_insert_link_category_selector(self):
        text = SYSTEM_SPEC.read_text(encoding="utf-8").lower()
        for phrase in (
            "insertlinkcategorytrigger",
            "insertlinkcategorylist",
            "psmodallistdialogreset",
            "this note's category",
            "empty list",
            "stylus-only",
        ):
            self.assertIn(phrase, text)
```

  - Add to `ChecklistDocsContractTests`:

```python
    def test_checklist_covers_insert_link_category_selector(self):
        matching = [
            line.lower()
            for line in self.unchecked
            if "insert link" in line.lower() and "category" in line.lower()
        ]
        text = "\n".join(matching)
        for phrase in (
            "current note's category",
            "category pop-up below the list",
            "empty category",
            "all",
            "stylus-only",
        ):
            self.assertIn(phrase, text)
```

  - Add to `GuidelinesChecklistDocsContractTests`:

```python
    def test_guidelines_checklist_records_insert_link_category_popup(self):
        text = GUIDELINES.read_text(encoding="utf-8").lower()
        for phrase in (
            "insertlinkcategorytrigger",
            "stylus-only",
            "category pop-up",
            "title bar",
        ):
            self.assertIn(phrase, text)
```

- [ ] Run: `python3 tools/test_help_contract.py -v && python3 tools/test_docs_contract.py -v`
- Expected failure: FAIL on the new assertions.
- If it passes unexpectedly: the doc test constants are pointing at the wrong file; verify them before editing copy.

#### GREEN
- [ ] Update `HelpInsertLinkTips` in `src/app.rcp` to:

```
STRING ID HelpInsertLinkTips "Insert Link\n\nChoose a note to link to, then tap Insert.\nTap the category below the list to show notes in another category. It starts on this note's category.\n\nWith 5-way: Up/Down page the list. Press Center, choose with Up/Down, press Center again to insert.\n\nLeft clears the selection; press Left again to cancel."
```

- [ ] Update the LINKS section of `HelpOverviewText` so the Insert Link sentence reads:
  `Note > Insert Link inserts a link to an existing note at the cursor. Tap the category below the list to filter notes; it starts on this note's category.`
- [ ] Update `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`:
  - Add `InsertLinkCategoryTrigger` `1121` to the nav ID table.
  - Update the `InsertLinkForm` entry with `InsertLinkList` `(4,16,152,110)` `VISIBLEITEMS 10`, `POPUPTRIGGER "Unfiled" InsertLinkCategoryTrigger` `(160,128,0,13)` `RIGHTANCHOR`, hidden `NONUSABLE` `InsertLinkCategoryList` `(88,128,72,1)`, and `POPUPLIST InsertLinkCategoryTrigger InsertLinkCategoryList`.
  - Update the `PSInsertLinkMenu` behavior bullets: default category `PSDBCategoryOrUnfiled(gNoteCategory)` described as "this note's category", category filtering via `PSDBCollectTitles`, global alerts preserved before the dialog, empty category keeps the dialog open with an empty list, wrapper handler with `PSDBSelectCategory` and `PSModalListDialogReset`, stylus-only category control, unchanged 5-way.
  - Update the modal-list section to document `PSModalListDialogReset`.
  - Update the §7 `fnav` table `InsertLinkForm` row to `InsertLinkList; InsertLinkCategoryTrigger; InsertLinkSelectButton InsertLinkCancelButton`.
- [ ] Update `docs/releasing/physical-test-checklist.md`:
  - Add under the modal dialogs section:

```
- [ ] Insert Link starts on the current note's category; the category pop-up below the list switches the visible notes immediately (including All), an empty category keeps the dialog open with an empty list, Insert with no selection does nothing, and 5-way browse/selection behavior is unchanged (the category pop-up is stylus-only).
```

  - Clarify the existing "Insert Link lists no titles containing ..." wikilink item so "when no selectable titles remain it shows the explanatory alert" means when no note anywhere is linkable.
- [ ] Update `docs/reviews/palmos-guidelines-checklist.md`: update C5/B7 evidence to record that `InsertLinkForm` uses `InsertLinkCategoryTrigger` as a `POPUPTRIGGER` with a hidden paired list below the list on the right; the modal title bar holds the system **i** tips button (per UI Guidelines ch. 3, title-bar controls should be informational and common controls belong near the bottom), and the category pop-up is stylus-only.
- [ ] Run: `python3 tools/test_help_contract.py -v && python3 tools/test_docs_contract.py -v && python3 tools/check_layout.py`
- Expected: PASS.

#### REFACTOR
- [ ] Check help text stays plain ASCII/newline text within the 4,096-byte budget and matches both tips/overview contracts; confirm docs wording matches the implemented behavior and no version/changelog files changed.
- [ ] Commit:

```bash
git add src/app.rcp docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md docs/releasing/physical-test-checklist.md docs/reviews/palmos-guidelines-checklist.md tools/test_help_contract.py tools/test_docs_contract.py
git commit -m "docs: document insert link category selector"
```

---

### Task 6: Full verification

**Requirement:** Verify layout, host/contract/sync tests, and device build before handoff, and record the final help string sizes/budget in the system spec (design Left to builder and Help and documentation; Global Constraints).

**Files:**
- Modify: `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md` (help string sizes/budget from the final build)

#### RED
- [ ] N/A: verification-only task; no new failing test.

#### GREEN
- [ ] Run:
```bash
python3 tools/check_layout.py
make test
make sync-test
```
- Expected: layout OK; all host C tests, all Python contract tests, and all sync tests pass.
- [ ] Run the device build: `make check-tools && make build` natively when the Palm OS SDK/PilRC toolchain is installed; otherwise run the pinned Docker build command from `RELEASING.md`. If a container build leaves root-owned `out/` files, return ownership per `AGENTS.md`.
- Expected: `out/PalmSid.prc` builds with no PilRC warnings/errors.
- [ ] Update the help string size/budget entries in `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md` (`HelpOverviewText`, `HelpInsertLinkTips`, total bytes, and built `out/PalmSid.prc` size) from the built resources, then run `python3 tools/test_docs_contract.py -v`.
- Expected: docs contract tests pass and the recorded sizes match the built resources.

#### REFACTOR
- [ ] Commit the post-build spec size update:
```bash
git add docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md
git commit -m "docs: record insert link category build sizes"
```
- [ ] Run `git status --short --branch` and confirm only intentional tracked changes are committed and untracked machine-local files are untouched.
- [ ] Report the passed commands; leave physical-device verification to the release checklist.

---

### Task 7: Post-physical-testing spacing and redraw fixes

**Requirement:** Physical Tungsten E testing found the gap below `InsertLinkList` too large and leftover dialog text on `NoteForm` after closing the modal picker (design Post-physical-testing fixes).

**Files:**
- Modify: `src/app.rcp` (`InsertLinkList` geometry)
- Modify: `tools/check_layout.py`
- Modify: `src/noteform.c` (`PSInsertLinkMenu`, `PSHandleLinkButton`)
- Modify: `tools/test_link_lifecycle_contract.py`
- Modify: `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`

**Interfaces:**
- `InsertLinkList` becomes 10 rows at `(4,16,152,110)`.
- After each modal link dialog's `FrmDeleteForm`, restore `NoteForm` via `FrmSetActiveForm` and request a full redraw with `FrmUpdateForm(FrmGetFormId(formP), frmRedrawUpdateCode)`.

#### RED
- [ ] Update `tools/check_layout.py` Insert Link pins to `(4,16,152,110)` / 10 rows and run `python3 tools/check_layout.py` to see the layout pin fail against `src/app.rcp`.
- [ ] Add `test_modal_link_dialogs_restore_and_redraw_note_form_after_close` to `tools/test_link_lifecycle_contract.py` asserting that in `PSInsertLinkMenu` and `PSHandleLinkButton`, `FrmDeleteForm(...)` is followed by `FrmSetActiveForm(...)` and `FrmUpdateForm(FrmGetFormId(...), frmRedrawUpdateCode)`; run the test to see it fail.

#### GREEN
- [ ] Set `InsertLinkList` to `LIST ID InsertLinkList AT (4 16 152 110) VISIBLEITEMS 10` in `src/app.rcp`.
- [ ] In `PSInsertLinkMenu` and `PSHandleLinkButton`, after `FrmDeleteForm`, restore `NoteForm` active and call `FrmUpdateForm(FrmGetFormId(formP), frmRedrawUpdateCode)` before any insertion/follow logic.
- [ ] Update the system spec `InsertLinkForm` entry to `InsertLinkList` `(4,16,152,110)` `VISIBLEITEMS 10` and record the redraw behavior in the link dialog behavior notes.

#### REFACTOR
- [ ] Right-align the category pop-up after emulator verification: change `InsertLinkCategoryTrigger` to `POPUPTRIGGER "Unfiled" ... AT (160 128 0 13) RIGHTANCHOR` (Palm OS auto-sizes the trigger label leftward from the right edge), move `InsertLinkCategoryList` to `(88 128 72 1)`, allow the zero-width right-anchored trigger in `check_layout.py`, and update the trigger/list pins (`rect == (160,128,0,13)`, in `rightanchored`, flush right, list at `88,128,72,1`).
- [ ] Confirm the redraw/alignment changes do not alter insertion/follow behavior or 5-way handling, run `python3 tools/check_layout.py`, the Python/host tests, `make build`, and verify the emulator `ui` bounds, then commit with explicit paths.
