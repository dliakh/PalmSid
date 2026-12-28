# Remove Note List Border Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Hide the OS-drawn 1-pixel border around `MainNoteList` by erasing the pre-drawn 1-pixel-expanded border rectangle and clipping its draw to the list bounds, and route every main-list draw path through that helper.

**Architecture:** Extend the existing `PSDrawMainList` helper in `src/mainform.c` to compute a 1-pixel-expanded erase rectangle clamped to the display extent with `WinGetDisplayExtent`, save the window clip, erase that rectangle (Palm OS draws the list frame 1 px outside bounds and `FrmDrawForm` pre-draws it), set the clip to `MainNoteList` bounds, draw the list, and restore the clip. Replace the remaining direct `LstDrawList` call in the Left focus-exit path with the helper. Pin the behavior in contract tests and verify on POSE64 and hardware.

**Tech Stack:** Palm OS 3.5 68k C89, PilRC 3.2 resources, Python standard-library contract tests.

**Spec:** `docs/superpowers/specs/2026-12-28-remove-note-list-chrome-design.md`

## Global Constraints

- Only `MainForm`/`MainNoteList` presentation changes; `MainNoteList` stays at `(0,16,150,121)` with `VISIBLEITEMS 11`.
- Do not touch `src/app.rcp`, resource IDs, geometry, DB/PDB schema, sync, preferences, navigation state, or build flags.
- Do not add `HASSCROLLBAR` for `MainNoteList`, list-internals access, or any change to the built-in scroll-indicator arrows; arrows are a separate follow-up (see spec Out of scope).
- `LinkList` and `InsertLinkList` keep their borders.
- Keep all existing layout/guideline/navigation/scroll behavior tests passing; update only the Left-exit draw assertion that intentionally changes.
- Palm OS API calls must be public: `WinGetDisplayExtent(Coord *, Coord *)`, `WinGetClip(RectangleType *)`, `WinSetClip(const RectangleType *)`, `WinEraseRectangle(const RectangleType *, UInt16)`, `LstDrawList(ListType *)`.
- PilRC warnings are fatal. Stage explicit paths only; never `git add -A` or directory-level `git add docs`. Publish the branch on GitHub; do not push `master` or tags.

## Review Focus

- A future main-list draw path (or the existing Left-exit branch) calls `LstDrawList` directly: the border returns. Pin that `mainform.c` has exactly one `LstDrawList` call, inside `PSDrawMainList`, and that Left exit uses `PSDrawMainList(formP, listP)`.
- The border erase is not expanded by 1 px or the clip is not restored after drawing: the pre-drawn outer frame reappears or subsequent form/scrollbar drawing is clipped to the list bounds. Pin the 1-pixel-expanded `eraseBounds` (origin `> 0` and `WinGetDisplayExtent` edge guards) and the order `WinGetClip(&savedClip)` before `WinEraseRectangle(&eraseBounds, 0)` before `WinSetClip(&listBounds)` before `LstDrawList(listP)` and `WinSetClip(&savedClip)` after it.
- Clipping hides or cuts row text/selection highlight at the list edge: verify with a POSE64 screenshot showing normal rows, a selected row, and the external scroll bar.
- Main form redraw after open/update/return from a note still shows the border because `FrmDrawForm` pre-drew the frame 1 px outside the list bounds and the helper only clipped its own draw: verify the expanded erase-before-clip order and emulator/hardware refresh paths (`frmOpenEvent`, `frmUpdateEvent`, returning from NoteForm).
- Left exit, scrolling, and tapping a row must still behave as before with the clipped draw: verify emulator screenshot after scrolling and 5-way Left exit, plus existing contract tests.

---

### Task 1: Erase pre-drawn MainNoteList border, clip drawing, and route Left-exit redraw

**Requirement:** `docs/superpowers/specs/2026-12-28-remove-note-list-chrome-design.md` — Goals (border removed on every main-form refresh/redraw path including Left exit; contract test), Constraints (clip technique; Left-exit must route through helper; update existing Left-exit test), Behavior/implementation outline, and Verification.

**Files:**
- Modify: `src/mainform.c:26-56` (`PSDrawMainList`) and the Left-exit branch in `PSMainFormHandleEvent` (currently around lines 510-517)
- Test: `tools/test_guidelines_contract.py` (`ScrollingContractTests`)
- Test: `tools/test_focus_alignment_contract.py` (`MainFormFocusAlignmentContractTests.test_mainform_left_exit_clears_list_highlight_keeping_scroll`)

**Interfaces:**
- Consumes: existing `static void PSDrawMainList(FormType *formP, ListType *listP)`, `FrmGetObjectBounds`, `FrmGetObjectIndex`, `WinGetDisplayExtent`, `WinGetClip`, `WinSetClip`, `WinEraseRectangle`, `LstDrawList`.
- Produces: `PSDrawMainList(formP, listP)` copies `RectangleType listBounds` to `eraseBounds`, expands it by 1 px on each side clamped to the origin (`> 0`) and the display extent from `WinGetDisplayExtent`, saves the current clip in `RectangleType savedClip`, erases `eraseBounds`, sets clip to `listBounds`, draws the list, and restores `savedClip`; no signature change.

#### RED

- [ ] **Write the failing contract tests.**

  In `tools/test_guidelines_contract.py`, add to `ScrollingContractTests`:

  ```python
      def test_main_list_draw_clips_to_list_bounds_and_restores_clip(self):
          draw = function_body(MAINFORM, "PSDrawMainList")
          self.assertIn("FrmGetObjectBounds(", draw)
          self.assertIn("eraseBounds = listBounds;", draw)
          self.assertIn("WinGetDisplayExtent(", draw)
          self.assertIn("WinEraseRectangle(&eraseBounds, 0)", draw)
          self.assertNotIn("WinEraseRectangle(&listBounds, 0)", draw)
          self.assertRegex(draw, r"eraseBounds\.topLeft\.x\s*>\s*0")
          self.assertRegex(draw, r"eraseBounds\.topLeft\.x--")
          self.assertRegex(draw, r"eraseBounds\.topLeft\.y\s*>\s*0")
          self.assertRegex(draw, r"eraseBounds\.topLeft\.y--")
          self.assertGreaterEqual(
              len(re.findall(r"eraseBounds\.extent\.x\+\+", draw)), 2,
              "outer border must be erased one pixel past each visible side")
          self.assertGreaterEqual(
              len(re.findall(r"eraseBounds\.extent\.y\+\+", draw)), 2,
              "outer border must be erased one pixel past each visible side")
          self.assertIn("WinGetClip(&savedClip)", draw)
          self.assertIn("WinSetClip(&listBounds)", draw)
          self.assertIn("LstDrawList(listP)", draw)
          get_clip = draw.find("WinGetClip(&savedClip)")
          erase = draw.find("WinEraseRectangle(&eraseBounds, 0)")
          set_clip = draw.find("WinSetClip(&listBounds)")
          draw_list = draw.find("LstDrawList(listP)")
          restore_clip = draw.find("WinSetClip(&savedClip)", draw_list + 1)
          self.assertGreaterEqual(get_clip, 0)
          self.assertGreaterEqual(erase, get_clip)
          self.assertGreaterEqual(set_clip, erase)
          self.assertGreaterEqual(draw_list, set_clip)
          self.assertGreaterEqual(restore_clip, draw_list)
          self.assertEqual(draw.count("LstDrawList("), 1)

      def test_main_form_only_draws_lists_through_the_clipped_helper(self):
          text = strip_comments(MAINFORM.read_text(encoding="utf-8"))
          self.assertEqual(text.count("LstDrawList("), 1)
  ```

  In `tools/test_focus_alignment_contract.py`, update
  `test_mainform_left_exit_clears_list_highlight_keeping_scroll` so the draw
  assertion expects the helper and rejects a bare list draw:

  ```python
          self.assertIn("PSDrawMainList(formP, listP)", block)
          self.assertNotIn("LstDrawList(", block)
          release = block.find("PSNavReleaseFocus(formP, MainNoteList)")
          clear = block.find("LstSetSelection(listP, -1)")
          draw = block.find("PSDrawMainList(formP, listP)")
  ```

  Keep the existing `release < clear`, `clear < draw`, `LstSetTopItem`, and
  `PSSelectMainRow` assertions.

- [ ] **Run the tests to verify they fail.**

  Run:

  ```sh
  python3 -m unittest tools.test_guidelines_contract.ScrollingContractTests tools.test_focus_alignment_contract.MainFormFocusAlignmentContractTests.test_mainform_left_exit_clears_list_highlight_keeping_scroll
  ```

  Expected: FAIL — `PSDrawMainList` has no `eraseBounds`/`WinGetDisplayExtent`/expanded erase and no `WinGetClip`/`WinSetClip`, `mainform.c` has two `LstDrawList(` calls, and the Left-exit block has no `PSDrawMainList(formP, listP)`.

  If it passes unexpectedly, check whether `mainform.c` already has a clipped helper/direct call elsewhere and resolve the mismatch before implementing.

#### GREEN

- [ ] **Implement the minimal erase-before-clip helper in `src/mainform.c`.**

  Change `PSDrawMainList` to:

  ```c
  static void PSDrawMainList(FormType *formP, ListType *listP)
  {
      RectangleType listBounds;
      RectangleType eraseBounds;
      RectangleType savedClip;
      Coord screenWidth;
      Coord screenHeight;

      FrmGetObjectBounds(formP, FrmGetObjectIndex(formP, MainNoteList), &listBounds);
      WinGetDisplayExtent(&screenWidth, &screenHeight);
      eraseBounds = listBounds;
      if (eraseBounds.topLeft.x > 0) {
          eraseBounds.topLeft.x--;
          eraseBounds.extent.x++;
      }
      if (eraseBounds.topLeft.y > 0) {
          eraseBounds.topLeft.y--;
          eraseBounds.extent.y++;
      }
      if (eraseBounds.topLeft.x + eraseBounds.extent.x < screenWidth) {
          eraseBounds.extent.x++;
      }
      if (eraseBounds.topLeft.y + eraseBounds.extent.y < screenHeight) {
          eraseBounds.extent.y++;
      }
      WinGetClip(&savedClip);
      WinEraseRectangle(&eraseBounds, 0);
      WinSetClip(&listBounds);
      LstDrawList(listP);
      WinSetClip(&savedClip);
  }
  ```

  Erase the 1-pixel-expanded `eraseBounds` before setting the clip to
  `listBounds`: Palm OS draws the list frame 1 px outside the list bounds and
  `FrmDrawForm` pre-draws it, so clipping alone leaves the border visible.

  In the `PSMainFormHandleEvent` Left-exit branch for focused `MainNoteList`,
  replace:

  ```c
              if (listP != NULL) {
                  LstSetSelection(listP, -1);
                  LstDrawList(listP);
              }
  ```

  with:

  ```c
              if (listP != NULL) {
                  LstSetSelection(listP, -1);
                  PSDrawMainList(formP, listP);
              }
  ```

  Keep all state updates, `PSNavReleaseFocus`, selection clearing, and scroll
  position handling unchanged. Do not edit `src/app.rcp` or add any other draw
  path.

- [ ] **Run the focused tests to verify they pass.**

  Run:

  ```sh
  python3 -m unittest tools.test_guidelines_contract.ScrollingContractTests tools.test_focus_alignment_contract
  ```

  Expected: PASS for all tests in both modules.

- [ ] **Run the full test/layout/build checks.**

  Run:

  ```sh
  make test
  make sync-test
  python3 tools/check_layout.py
  make build
  ```

  Expected: all test suites pass, layout reports no problems, and the device build succeeds without PilRC warnings.

#### REFACTOR

- [ ] **Check for cleanup and keep the helper the single draw path.**

  Inspect the diff for duplicated erase/clipping logic or new direct `LstDrawList` calls. Keep the implementation as the single `PSDrawMainList` helper unless a second draw path genuinely needs it; do not introduce abstractions beyond the existing form/list parameters. Re-run the focused and full checks after any cleanup.

- [ ] **Commit the implementation and contract tests.**

  ```sh
  git add src/mainform.c tools/test_guidelines_contract.py tools/test_focus_alignment_contract.py
  git commit -m "fix(ui): hide note list border by clipping list drawing"
  ```

---

### Task 2: Verify on POSE64 and hardware (manual, no product code)

**Requirement:** Design Verification and What is left to the builder (confirm clipping does not cut text/highlights; external scroll bar, tap selection, and 5-way navigation still work; capture POSE64 evidence and verify on Tungsten E before release).

- [ ] **Verify on POSE64 with more than 11 notes.**

  Install the built `out/PalmSid.prc` into a temporary POSE64 session copy
  containing more than 11 notes (`~/Documents/POSE64/PalmSidDB.pdb` has 14
  notes; never modify the user's original session), launch PalmSid, and
  confirm via `ui`/`screenshot`:

  - `MainNoteList` bounds remain `(0,16,150,121)`; `MainListScrollBar`
    remains visible at `(152,16,7,121)` with `max=3`;
  - the 1-pixel border around the list is absent on open and after a redraw;
  - row text, a selected row highlight, and the external scroll bar render
    normally;
  - scrolling (pen on scroll bar, hardware Up/Down/Page keys) and Left exit
    from list object focus leave no border;
  - tapping a row still opens the note.

  If POSE64 is unavailable, record the verification as pending rather than
  claiming a pass. Do not commit screenshots or checklist edits unless the
  developer asks for them.

- [ ] **Verify on the target Tungsten E before release.**

  Install the PRC on the Tungsten E and confirm the same border-free main list
  with 14 notes, working scroll bar, selection highlight, tap-to-open, and
  5-way navigation. Do not claim hardware verification without the physical
  check.

---

## Self-Review

- Spec coverage: Goals (border removal on all draw paths, contract test,
  behavior unchanged), Constraints (erase-before-clip technique, Left-exit
  routing, existing test update), What is left to the builder (emulator/hardware visual
  check, test location `test_guidelines_contract.py`), and Verification
  commands are each covered by Task 1 and Task 2. Out-of-scope arrows are
  explicitly untouched.
- Step scan: Every step has a concrete file, code or assertion, command, and
  expected result; no TBD or generic "handle edge cases".
- Type consistency: `PSDrawMainList(FormType *, ListType *)` signature is
  unchanged; test names and strings match the planned code (`listBounds`,
  `eraseBounds`, `savedClip`, `WinGetDisplayExtent`,
  `PSDrawMainList(formP, listP)`).
- Review Focus: Single `LstDrawList` call, restore order, emulator visual
  checks, redraw paths, and navigation/tap behavior are pinned by contract
  tests and Task 2 verification.
- Proportion: One small code task plus verification; plan stays comparable
  in size to the spec and avoids restating the whole program.
