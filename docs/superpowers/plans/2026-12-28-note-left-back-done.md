# NoteForm App-Focus Left Back/Done Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the 5-way Left button in NoteForm application focus behave like Back when history has a resolvable note, otherwise like Done, while leaving object-focus/link-cursor behavior unchanged.

**Architecture:** Add a non-mutating newest-first history peek and `PSNavCanGoBack()` resolvability scan in `navstate`, testable on the host with a programmable `PSDBFindByTitle` stub. In `noteform.c`, extract the existing synthetic `ctlSelectEvent` dispatch into `PSActivateNoteControl(controlID)` and use it from both object-focus Center activation and an explicit app-focus Left branch that ignores auto-repeat.

**Tech Stack:** Palm OS 68k C89 (Palm OS 3.5/SDK 3.5-compatible), host C tests (`cc -std=c89`), Python standard-library contract tests.

**Spec:** `docs/superpowers/specs/2026-12-28-note-left-back-done-design.md`

## Global Constraints

- Only `NoteForm` application focus (`!sObjectFocus`) changes: object focus, link-cursor mode, Left on focused body/controls, Right, hardware application buttons, Back button empty/stale-stack behavior, Done, and non-5-way workflows stay unchanged.
- No DB/PDB schema, sync, or navigation-history format changes.
- Palm OS 3.5 / SDK 3.5-compatible C89; keep code small and host/contract-test it.
- "Can go back" uses the same `PSEngResolveLink` / `PSDBFindByTitle` semantics as `PSGoBack`; an empty or all-stale stack returns false, and a resolvable deeper entry behind stale top entries returns true.
- The check is read-only: no history pop and no current-note save before the selected Back/Done action runs.
- Left auto-repeat is consumed without action.
- Final verification: `make test`, `make sync-test`, `python3 tools/check_layout.py`, and `make build` (use the pinned Docker command from `RELEASING.md` if the native toolchain is unavailable, and return ownership of `out/` afterward).

## Review Focus

- Left with a deleted/stale newest history entry above an older resolvable note: must take the Back path (pop stale entries, load older note), not Done.
- Held Left (auto-repeat): must not walk through several notes or dismiss the note.
- Left while object focus/link-cursor mode is active (including focused body and focused controls): must keep existing focus behavior, not route to Back/Done.
- Left on a note with an empty or all-stale history: must clean up and save/return to `MainForm` exactly like Done, including save-error behavior.
- Left with a resolvable history entry: must commit/save the current note and load the previous note exactly like Back, with the same cleanup/error handling.

---

### Task 1: Host-testable non-mutating history check

**Files:**
- Modify: `src/navstate.h`
- Modify: `src/navstate.c`
- Test: `tests/host/test_navstate.c`

**Interfaces:**
- Consumes: existing `PSNavReset()`, `PSNavPush(const Char *title)`, `PSNavPop(Char *titleBuf, UInt16 titleCap)`, `PSEngResolveLink(const Char *target, UInt16 *indexP)` (already included via `engine.h` in `navstate.c`).
- Produces: `Boolean PSNavStatePeek(UInt16 fromNewest, Char *titleBuf, UInt16 titleCap);` and `Boolean PSNavCanGoBack(void);`.

**Requirement:** Design "Read-only history peek and resolvability scan" and "Testing and documentation".

#### RED

- [ ] **Step 1: Write failing host tests for peek and can-go-back**

In `tests/host/test_navstate.c`, make the `PSDBFindByTitle` stub programmable. Add above the stub:

```c
static const Char *sResolvableTitle = NULL;
```

Replace the existing stub body with:

```c
Err PSDBFindByTitle(const Char *title, UInt16 *indexP)
{
    if (sResolvableTitle != NULL &&
        StrCompare(title, sResolvableTitle) == 0) {
        if (indexP != NULL) {
            *indexP = 7;
        }
        return errNone;
    }
    return PS_ERR_NOT_FOUND;
}
```

Add these tests before `main`:

```c
static void test_state_peek_is_newest_first_and_non_mutating(void)
{
    Char peeked[PS_TITLE_MAX + 1];
    Char popped[PS_TITLE_MAX + 1];

    PSNavReset();
    assert(!PSNavStatePeek(0, peeked, sizeof(peeked)));
    PSNavPush("First");
    PSNavPush(" Second  Note ");
    assert(PSNavStatePeek(0, peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "second note") == 0);
    assert(PSNavStatePeek(1, peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "first") == 0);
    assert(!PSNavStatePeek(2, peeked, sizeof(peeked)));
    assert(!PSNavStatePeek(0, NULL, sizeof(peeked)));
    assert(!PSNavStatePeek(0, peeked, 0));
    assert(PSNavStatePeek(0, popped, 4));
    assert(StrCompare(popped, "sec") == 0);
    assert(PSNavStatePeek(0, peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "second note") == 0);
    assert(PSNavPop(popped, sizeof(popped)));
    assert(StrCompare(popped, "second note") == 0);
    assert(PSNavPop(popped, sizeof(popped)));
    assert(StrCompare(popped, "first") == 0);
    assert(!PSNavPop(popped, sizeof(popped)));
}

static void test_can_go_back_checks_each_entry_without_mutating(void)
{
    Char peeked[PS_TITLE_MAX + 1];

    sResolvableTitle = NULL;
    PSNavReset();
    assert(!PSNavCanGoBack());

    PSNavPush("gone");
    sResolvableTitle = "other";
    assert(!PSNavCanGoBack());
    assert(PSNavStatePeek(0, peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "gone") == 0);
    assert(PSNavPop(peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "gone") == 0);

    PSNavReset();
    PSNavPush("first");
    PSNavPush("missing");
    sResolvableTitle = "first";
    assert(PSNavCanGoBack());
    assert(PSNavStatePeek(0, peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "missing") == 0);
    assert(PSNavStatePeek(1, peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "first") == 0);
    assert(PSNavPop(peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "missing") == 0);
    assert(PSNavPop(peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "first") == 0);
    sResolvableTitle = NULL;
}
```

Call both from `main` after the existing `test_state_set_validates_and_preserves_history_on_failure();`:

```c
    test_state_peek_is_newest_first_and_non_mutating();
    test_can_go_back_checks_each_entry_without_mutating();
```

- [ ] **Step 2: Run the host test and verify it fails**

Run: `make out/test_navstate && ./out/test_navstate`
Expected: compile failure because `PSNavStatePeek` and `PSNavCanGoBack` are not declared/defined.

#### GREEN

- [ ] **Step 3: Implement peek and can-go-back in `navstate`**

In `src/navstate.h`, declare after `PSNavPop`:

```c
/* Read-only newest-first history lookup: fromNewest 0 is the most recent
 * entry. Copies a truncated NUL-terminated title and returns false when
 * out of range, titleBuf is NULL, or titleCap is 0. Does not mutate history. */
Boolean PSNavStatePeek(UInt16 fromNewest, Char *titleBuf, UInt16 titleCap);
/* Read-only check whether any history entry resolves to an existing note
 * via PSEngResolveLink. Empty or all-stale history returns false. */
Boolean PSNavCanGoBack(void);
```

In `src/navstate.c`, add after `PSNavPop`:

```c
Boolean PSNavStatePeek(UInt16 fromNewest, Char *titleBuf, UInt16 titleCap)
{
    UInt16 index;

    if (titleBuf == NULL || titleCap == 0 || fromNewest >= sHistoryCount) {
        return false;
    }
    index = (UInt16)(sHistoryCount - 1 - fromNewest);
    StrNCopy(titleBuf, sHistory[index], titleCap);
    titleBuf[titleCap - 1] = '\0';
    return true;
}

Boolean PSNavCanGoBack(void)
{
    Char title[PS_TITLE_MAX + 1];
    UInt16 offset;
    UInt16 index;

    for (offset = 0; PSNavStatePeek(offset, title, sizeof(title)); offset++) {
        if (PSEngResolveLink(title, &index) == errNone) {
            return true;
        }
    }
    return false;
}
```

- [ ] **Step 4: Run the host test and verify it passes**

Run: `make out/test_navstate && ./out/test_navstate`
Expected: `navstate tests passed`.

#### REFACTOR

- [ ] **Step 5: Check naming/duplication/guards and commit**

Keep `PSNavStatePeek` as the single newest-first accessor used by `PSNavCanGoBack`; avoid duplicating index arithmetic or truncation logic. Re-run `make out/test_navstate && ./out/test_navstate` if anything changes, then commit:

```bash
git add src/navstate.h src/navstate.c tests/host/test_navstate.c
git commit -m "feat(nav): add read-only go-back availability check"
```

---

### Task 2: Route app-focus Left to the shared Back/Done control action

**Files:**
- Modify: `src/noteform.c:351-380` (`PSActivateNoteFocused`) and `src/noteform.c:881-942` (`keyDownEvent`)
- Test: `tools/test_rocker_contract.py`

**Interfaces:**
- Consumes: `PSNavCanGoBack()` from Task 1; existing `PSNavIsRepeat()`, `PSNoteFormHandleEvent()`, and IDs `NoteBackButton` / `NoteDoneCommand`.
- Produces: static `void PSActivateNoteControl(UInt16 controlID)` used by `PSActivateNoteFocused` and the new app-focus Left branch.

**Requirement:** Design "Left routing", "Shared action path", and contract-test requirements.

#### RED

- [ ] **Step 1: Update contract tests for the new branch and shared helper**

In `tools/test_rocker_contract.py`, update `NoteFormRockerContractTests.test_keydown_routes_rocker_keys` so the app-focus Left branch is recognized and exempted from the link-cursor-only Left/Right condition list. After `body_left_exit_conditions` add:

```python
        app_left_conditions = [
            c for c in conditions
            if "!sObjectFocus" in c and "PS_NAV_KEY_LEFT" in c
        ]
        self.assertTrue(
            app_left_conditions,
            "keyDownEvent must handle app-focus Left",
        )
```

and add `and c not in app_left_conditions` to the `left_right_conditions` filter.

Add these methods to `NoteFormRockerContractTests`:

```python
    def app_focus_left(self):
        body = function_body(NOTEFORM, "PSNoteFormHandleEvent")
        section = event_section(
            body, "keyDownEvent", ["fldChangedEvent", "sclRepeatEvent"]
        )
        for condition, block, index in if_statements(section):
            if "!sObjectFocus" in condition and "PS_NAV_KEY_LEFT" in condition:
                return section, condition, block, index
        self.fail("NoteForm app-focus Left branch not found")

    def test_app_focus_left_ignores_repeat_before_checking_history(self):
        _section, _condition, block, _index = self.app_focus_left()
        repeat = block.find("PSNavIsRepeat(")
        history = block.find("PSNavCanGoBack(")
        self.assertGreaterEqual(repeat, 0)
        self.assertGreaterEqual(history, 0)
        self.assertLess(repeat, history)
        self.assertIn("return true", block[repeat:history])

    def test_app_focus_left_routes_to_back_or_done_control_action(self):
        _section, _condition, block, _index = self.app_focus_left()
        check = block.find("PSNavCanGoBack(")
        back = block.find("PSActivateNoteControl(NoteBackButton)")
        done = block.find("PSActivateNoteControl(NoteDoneCommand)")
        self.assertGreaterEqual(check, 0)
        self.assertGreater(back, check)
        self.assertGreater(done, back)
        self.assertEqual(block.count("PSActivateNoteControl("), 2)
        self.assertIn("return true", block)

    def test_control_activation_helper_is_shared_by_center_and_left(self):
        helper = function_body(NOTEFORM, "PSActivateNoteControl")
        self.assertIn("ctlSelectEvent", helper)
        self.assertIn("event.data.ctlSelect.controlID = controlID", helper)
        self.assertIn("PSNoteFormHandleEvent(&event)", helper)
        focused = function_body(NOTEFORM, "PSActivateNoteFocused")
        self.assertRegex(
            focused,
            r"PSActivateNoteControl\s*\(\s*sFocusedObject\s*\)",
        )
        self.assertNotIn(
            "event.data.ctlSelect.controlID = sFocusedObject", focused
        )
        _section, _condition, block, _index = self.app_focus_left()
        self.assertRegex(
            block, r"PSActivateNoteControl\s*\(\s*NoteBackButton\s*\)"
        )
        self.assertRegex(
            block, r"PSActivateNoteControl\s*\(\s*NoteDoneCommand\s*\)"
        )
```

- [ ] **Step 2: Run the contract tests and verify they fail**

Run: `python3 -m unittest discover -s tools -p 'test_rocker_contract.py' -v`
Expected: FAIL for the new app-focus Left/shared-helper assertions.

#### GREEN

- [ ] **Step 3: Implement the shared helper and app-focus Left branch**

In `src/noteform.c`, add above `PSActivateNoteFocused`:

```c
static void PSActivateNoteControl(UInt16 controlID)
{
    EventType event;

    MemSet(&event, sizeof(EventType), 0);
    event.eType = ctlSelectEvent;
    event.data.ctlSelect.controlID = controlID;
    (void)PSNoteFormHandleEvent(&event);
}
```

In `PSActivateNoteFocused`, replace the inline synthetic-event block for the control cases with:

```c
    case NoteDoneCommand:
    case NoteCategoryTrigger:
    case NoteLinkButton:
    case NoteBackButton:
        PSActivateNoteControl(sFocusedObject);
        return true;
```

In `PSNoteFormHandleEvent`'s `keyDownEvent`, place this branch after `if (sObjectFocus && navEvent) { break; }` and before the existing `if (!sObjectFocus && navEvent && ...)` Left/Right/Nav-none swallow branch:

```c
        if (!sObjectFocus && navKey == PS_NAV_KEY_LEFT) {
            if (PSNavIsRepeat(eventP->data.keyDown.modifiers)) {
                return true;
            }
            if (PSNavCanGoBack()) {
                PSActivateNoteControl(NoteBackButton);
            } else {
                PSActivateNoteControl(NoteDoneCommand);
            }
            return true;
        }
```

Do not alter the object-focus body Left branch, link-cursor Left/Right branches, or the existing `sObjectFocus && navEvent` fallthrough.

- [ ] **Step 4: Run contract and host tests and verify they pass**

Run: `python3 -m unittest discover -s tools -p 'test_rocker_contract.py' -v && python3 -m unittest discover -s tools -p 'test_*contract.py' -v && make out/test_navstate && ./out/test_navstate`
Expected: all tests pass.

#### REFACTOR

- [ ] **Step 5: Check for duplicated dispatch and commit**

Confirm the only synthetic `ctlSelectEvent` construction for NoteForm control actions lives in `PSActivateNoteControl`, the object-focus body Left and link-cursor branches are untouched, and the new branch remains gated on `!sObjectFocus`. Re-run the commands from Step 4 if anything changes, then commit:

```bash
git add src/noteform.c tools/test_rocker_contract.py
git commit -m "feat(nav): use app-focus Left for Back or Done on NoteForm"
```

---

### Task 3: Update documentation and run the full verification gate

**Files:**
- Modify: `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`
- Modify: `docs/plans/2026-12-24-link-cursor-left-back-future-milestone.md`
- Test: `tools/test_docs_contract.py`

**Interfaces:**
- Consumes: Task 1 APIs (`PSNavStatePeek`, `PSNavCanGoBack`) and Task 2 behavior/helper (`PSActivateNoteControl`, app-focus Left routing).
- Produces: documentation contract updates only.

- [ ] **Step 1: Update docs contract tests**

In `tools/test_docs_contract.py`, extend `test_future_left_back_proposal_is_marked_superseded` with:

```python
        self.assertIn("2026-12-28-note-left-back-done-design.md", text)
```

In `SystemSpecContractTests`, add:

```python
    def test_system_spec_documents_noteform_app_focus_left(self):
        text = SYSTEM_SPEC.read_text(encoding="utf-8").lower()
        for phrase in (
            "psnavstatepeek",
            "psnavcangoback",
            "psactivatenotecontrol",
            "app-focus left",
        ):
            self.assertIn(phrase, text)
```

- [ ] **Step 2: Run the docs contract test and verify it fails**

Run: `python3 -m unittest discover -s tools -p 'test_docs_contract.py' -v`
Expected: FAIL because the system spec and future-milestone cross-reference do not yet contain these phrases.

- [ ] **Step 3: Update the documentation**

In `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md` §5.5 Navigation history, after the `PSNavPop` bullet add:

```markdown
- `PSNavStatePeek(fromNewest, buf, cap)` is a read-only newest-first lookup (`fromNewest == 0` is newest); copies a truncated NUL-terminated title and returns false for out-of-range/null/zero-cap without mutating the stack.
- `PSNavCanGoBack` scans peeked entries newest-first and returns true when `PSEngResolveLink` resolves any title to an existing note; read-only, returns false for empty or all-stale history.
```

In §6.2 NoteForm 5-way/focus, replace the app-focus bullet's `Left/Right/Nav-none consumed` wording with:

```markdown
- app-focus: Up/Down (`chrUpArrow/chrDownArrow`) scroll body by one line; PageUp/Down scroll by visible lines−1; Right/Nav-none consumed; **app-focus Left** (`PS_NAV_KEY_LEFT`): auto-repeat is consumed without action (`PSNavIsRepeat`); otherwise if `PSNavCanGoBack()` is true dispatch the `NoteBackButton` control action, else dispatch `NoteDoneCommand`, both through the shared `PSActivateNoteControl(controlID)` synthetic `ctlSelectEvent` path (the Back button's own empty/stale-stack behavior is unchanged); Center calls `PSNavFocusObject(NoteBodyField)`; on success sets object focus, captures the snapshot, and immediately calls `PSActivateNoteFocused` (body link cursor if links exist, otherwise normal field editing).
```

In the object-focus controls bullet, change the button line to reference the shared helper:

```markdown
  - Done/Link/Back/Category buttons: `PSActivateNoteControl(controlID)` synthesizes `ctlSelectEvent` and dispatches `PSNoteFormHandleEvent`.
```

In `docs/plans/2026-12-24-link-cursor-left-back-future-milestone.md`, keep the existing superseded attribution line and append after the superseded note:

```markdown
**App-focus update:** Non-focus (app-focus) Left Back/Done behavior on `NoteForm` is specified in `docs/superpowers/specs/2026-12-28-note-left-back-done-design.md`. Object-focus/link-cursor Left remains focus-mode exit.
```

- [ ] **Step 4: Run the docs contract test and verify it passes**

Run: `python3 -m unittest discover -s tools -p 'test_docs_contract.py' -v`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md docs/plans/2026-12-24-link-cursor-left-back-future-milestone.md tools/test_docs_contract.py
git commit -m "docs: document NoteForm app-focus Left Back/Done"
```

- [ ] **Step 6: Run the full verification gate**

Run: `make test && make sync-test && python3 tools/check_layout.py && make build`
Expected: all commands exit 0. If the native SDK/toolchain is unavailable, run the pinned Docker build from `RELEASING.md`, then restore ownership of `out/` (`sudo chown -R "$(id -u):$(id -g)" out`).
