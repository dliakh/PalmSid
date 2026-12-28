# Remove Note List Border — Design

**Date:** 2026-12-28
**Status:** Approved (user approved the short design in chat; pushback split
out the built-in scroll indicators)
**Target:** MainForm note list (`MainNoteList`) presentation polish; separate
fix branch off `master`.
**Affected Systems:** `src/mainform.c`, contract tests in `tools/`. No
resource geometry, DB/PDB schema, sync, preferences, navigation state, or
build-flag changes.

## Intent

On the main Note List screen, remove the 1-pixel black border that Palm OS
draws around `MainNoteList`. The list fills the note-viewing area and already
has an external scroll bar; the box frame looks like an unnecessary nested
frame around the primary content.

The list keeps its current geometry (`0,16,150,121`), 11 visible items,
selection/highlight behavior, and all scrolling/navigation behavior. Only the
list's own border drawing changes; the modal `LinkList` and `InsertLinkList`
keep their borders.

## Goals

- `MainNoteList` renders without its OS-drawn rectangular border on every
  main-form refresh/redraw path, including leaving 5-way list object focus
  with Left.
- Add a contract test pinning the erase-then-clipped-`LstDrawList` implementation.
- Keep layout, selection, scrolling, and focus behavior unchanged; verify the
  result on POSE64 and the target Tungsten E.

## Non-goals and anti-goals

- **Built-in scroll-indicator arrows are out of scope.** They need a separate
  session/design: PilRC 3.2 rejects `HASSCROLLBAR` on `LIST`, and setting the
  `ListType.attr.hasScrollBar` bit in C is the Palm OS list-internals access
  that architecture F-14 removed and `tools/test_build_contract.py` forbids.
  Do not add that flag/access or change the arrow presentation on this branch.
- No change to `MainNoteList` bounds, `VISIBLEITEMS`, row height, scroll bar
  bounds/behavior, or any other form/list (`MainCategoryList`, `LinkList`,
  `InsertLinkList`).
- No replacement of `LIST` with a `TABLE`/custom control, and no custom list
  draw function that reimplements selection or text rendering.
- No change to the tile/background, fonts, row spacing, selection colors, or
  header/footer controls.
- No change to the border around other lists or to dialog borders.
- Do not weaken existing contract tests; update only the Left-exit assertion
  that currently expects a direct `LstDrawList(listP)` call.

## Constraints

- Palm OS 3.5 68k, C89, PilRC 3.2; PilRC warnings are fatal.
- Palm OS always draws the list border in `LstDrawList`, with no resource
  flag to disable it. The documented suppression technique (Palm OS
  Programmer's Companion Vol 1, "Suppressing the list border") is to clip
  drawing to the list's own bounds while calling `LstDrawList`, then restore
  the previous clip. Palm OS draws the list frame 1 px outside the list bounds,
  and `FrmDrawForm` pre-draws it, so the helper must also erase a rectangle
  expanded 1 px around `listBounds` (clamped to the display extent) before
  setting the clip and calling `LstDrawList`.
- `src/mainform.c` currently draws `MainNoteList` via `PSDrawMainList` in
  refresh/scroll/select paths, but the Left-exit branch in
  `PSMainFormHandleEvent` calls `LstDrawList(listP)` directly. That direct call
  must also go through the clipped draw helper or it will reintroduce the
  border.
- `tools/test_focus_alignment_contract.py` currently asserts
  `LstDrawList(listP)` in the Left-exit block; that assertion must move to the
  clipped helper call while preserving the existing ordering/state checks.

## Approaches considered

1. **Erase the pre-drawn outer frame, then clip list drawing to its bounds
   (chosen, as built).** Extend `PSDrawMainList` to obtain `listBounds`,
   copy it to `eraseBounds`, and expand `eraseBounds` by 1 px on each side:
   left/top only when the origin is `> 0`, and right/bottom only when the
   expanded edge stays within the display size from `WinGetDisplayExtent`.
   Then save the current clip with `WinGetClip(&savedClip)`, erase the
   pre-drawn border with `WinEraseRectangle(&eraseBounds, 0)` (Palm OS draws
   the list frame 1 px outside bounds and `FrmDrawForm` pre-draws it), set
   the clip to `listBounds` with `WinSetClip(&listBounds)`, call
   `LstDrawList(listP)`, and restore the saved clip with
   `WinSetClip(&savedClip)`. Route the Left-exit redraw through
   `PSDrawMainList`. Uses the platform-documented clipping mechanism, no
   geometry or resource change, and minimal code; the expanded erase removes
   the pre-drawn frame that clipping alone would leave behind.
2. **Clip list drawing to its bounds and erase the border after each
   `LstDrawList` call.** Simpler to write but fragile: every draw path must
   repeat the post-erase step, it overdraws adjacent pixels, and any new
   direct `LstDrawList` call (including OS redraws) can bring the border back.
   Rejected.
3. **Replace the list with a table or custom-drawn gadget.** Gives full
   pixel control but discards the list's selection, hit-testing, and 5-way
   behavior and adds significant code for a cosmetic fix. Rejected.

## Behavior and implementation outline

- `src/mainform.c`: keep `PSDrawMainList(FormType *formP, ListType *listP)` as
  the single main-list draw path. Inside it: obtain `listBounds` with
  `FrmGetObjectBounds`; call `WinGetDisplayExtent`; copy `listBounds` to
  `eraseBounds` and expand by 1 px on each side, clamping left/top to the
  origin (`> 0`) and right/bottom to the display extent; save the current
  clip with `WinGetClip(&savedClip)`; erase `eraseBounds` with
  `WinEraseRectangle(&eraseBounds, 0)` before setting the clip; set the clip
  to `listBounds` with `WinSetClip(&listBounds)`; call `LstDrawList(listP)`;
  and restore the saved clip with `WinSetClip(&savedClip)`. Replace the direct
  `LstDrawList` call in the Left focus-exit branch with
  `PSDrawMainList(formP, listP)`.
- Keep all existing selection/scroll state updates and `SclDrawScrollBar`
  calls unchanged. The external scroll bar stays visible/hidden and driven as
  before.
- Contract tests:
  - pin that `PSDrawMainList` copies `listBounds` to `eraseBounds`, expands
    it 1 px per visible side using `WinGetDisplayExtent` and origin/edge
    guards, and calls `WinGetClip`, `WinEraseRectangle(&eraseBounds, 0)`,
    `WinSetClip(&listBounds)`, `LstDrawList`, and restore `WinSetClip` in that
    order, and that the Left-exit path uses `PSDrawMainList` rather than a
    bare `LstDrawList`;
  - keep the existing layout/guideline/navigation tests unchanged except for
    that updated Left-exit draw assertion.
- No changes to `src/app.rcp` or resource IDs. No changes to the canonical
  system specification beyond an as-built note if the project's documentation
  convention calls for one; release/version files are not touched on this
  branch.

## What is left to the builder

- Confirm on POSE64 and hardware that erasing the 1-pixel-expanded border
  rectangle before clipping the draw to the exact list bounds hides the frame
  without clipping row text or selection highlights, and that the external
  scroll bar, pen selection, and 5-way navigation still work. Hardware
  verification remains pending until performed.
- Decide whether the contract test belongs in
  `tools/test_guidelines_contract.py` or `tools/test_scroll_contract.py`
  following the existing test organization.

## Verification

- `make test`
- `make sync-test`
- `python3 tools/check_layout.py`
- clean `make build` (native toolchain or pinned Docker per `RELEASING.md`)
- POSE64 screenshot with more than 11 notes: no list border, external scroll
  bar and scroll-bar arrows remain visible and functional; clicking a row and
  5-way navigation still work.
- Tungsten E physical verification of the same before release.

## Out of scope / follow-up

- **Remove the list's built-in up/down scroll-indicator arrows** in a separate
  session/design. PilRC 3.2 has no `LIST` resource attribute for
  `hasScrollBar`, and the C struct bit is blocked by F-14/build-contract tests.
  Future options include an explicit architecture exception for that bit or a
  custom-drawn/table replacement, with emulator/hardware verification.
