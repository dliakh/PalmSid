# About Dialog Polish Design

**Date:** 2026-12-27
**Status:** Draft for pushback
**Target:** Post-v0.6 UI/UX batch; ships in one release together with
`2026-12-27-5-way-focus-alignment-design.md`
**Backlog items:** 1 (About dialog icon polish) and 2 (About dialog title
styling polish) in `docs/plans/2026-12-26-post-v0.6-backlog.md`.
**Affected Systems:** `AboutForm` and bitmap resources in `src/app.rcp`,
`src/lifecycle.c` only if needed, `resources/icons/`, layout/guideline
contract tests, canonical system spec/release docs. No DB/PDB schema, sync,
preferences, or navigation state changes.

## Intent

Bring the PalmSid About dialog closer to native Palm OS dialog presentation,
resolving the two deferred About-dialog polish items:

- Give the About dialog a native **modal dialog title** instead of the current
  tab-like modeless form title.
- Show a small PalmSid product icon (the launcher's gem-in-circle badge) inside
  the dialog.

The dialog must keep the standard Palm OS About-box geometry from UI Guidelines
ch. 3 / Table 3.6: 156×156 at `(2,2)`, title `"About PalmSid"`, copyright,
version, license/support information, centered OK button, and no Cancel.

## Goals

- `AboutForm` is marked as a modal dialog form so Palm OS draws its native
  modal title bar/frame (including the standard 2-pixel dialog border) rather
  than the modeless tab-like title observed in physical testing.
- Add the existing monochrome 1-bit gem-in-circle badge artwork to the dialog
  as a form bitmap, positioned without overlapping the title bar, text fields,
  or OK button, staying inside the 156×156 form bounds.
- Keep all content/lifecycle behavior unchanged: `Options -> About PalmSid`,
  `FrmInitForm`/`FrmDoDialog`/`FrmDeleteForm`, runtime `tver` ID 1000 version
  string, license/support text, centered OK button, no Cancel, previous-form
  restore/redraw after close.
- Update layout/guideline contract tests deliberately to pin the new modal
  attribute and icon/layout without weakening the standard About requirements.
- Verify the result on the POSE64 emulator and the target Tungsten E hardware
  (colour/1-bit presentation, title-bar appearance, layout bounds).

## Non-goals and anti-goals

- No change to the About dialog's 156×156 at `(2,2)` standard geometry, title
  text, button placement/behavior, menu entry, or version-resource behavior.
- No custom-drawn title bar, custom frame, or hand-rolled About form in
  `lifecycle.c`; use native form attributes/resources.
- No new colour/high-density icon variant required inside the form; the form
  uses monochrome 1-bit form bitmap. (Launcher icon family resources stay
  unchanged unless an asset must be generated for the form; in that case keep
  the Launcher icon behavior and tests unchanged.)
- No changes to sync, database schema, preferences, or 5-way focus behavior.
- Do not weaken existing contract tests that enforce the standard About box;
  change only assertions that intentionally move with this polish.

## Constraints

- Palm OS UI Guidelines: modal forms have a different title-bar style and a
  2-pixel border; About dialogs are 156×156 at `(2,2)` with title
  `"About <application>"`, centered OK, no Cancel, copyright/version/terms.
- PilRC 3.2 supports `FORM` attributes including `MODAL` and `SAVEBEHIND`
  (verified in the installed PilRC token set); the current `AboutForm` is a
  plain `FORM` with only `TITLE`.
- The current About screenshot (`docs/reviews/screenshots/2026-12-25-about-dialog.png`)
  shows the title drawn as an inverse-video tab at the top-left, consistent
  with a modeless form rather than a native modal dialog.
- Form dimensions leave limited vertical room: currently version field at
  `y=28`, copyright at `y=48`, support at `y=84`, OK button at `y=136`
  (height 13), inside a 156-high form with a title bar (~13 px).
- Resource build/layout checks: `python3 tools/check_layout.py` checks dialog
  form rects (`AboutForm` is in `DIALOG_FORM_RECTS`); contract tests in
  `tools/test_guidelines_contract.py` pin About geometry/title/OK/no-Cancel and
  lifecycle modal behavior. `tools/check_layout.py` currently rejects form
  attribute lines such as `MODAL` and has no `FORMBITMAP` object parser, so
  updating it and `tools/test_check_layout.py` is required, not optional:
  accept `MODAL`/`SAVEBEHIND` form attributes and parse
  `FORMBITMAP AT (x y) BITMAP <bitmap-id>` lines, resolving `<bitmap-id>`
  through the top-level `BITMAP` resource to its source file for dimensions so
  the badge participates in bounds/overlap checks. If the form bitmap
  introduces a new resource ID or file, update `src/nav_ids.h`/resource IDs and
  Makefile resource dependencies as needed; keep PilRC warning-free.
- Existing 1-bit badge source: `resources/icons/icon_lg_1bpp.pbm` (22×22) and
  `resources/icons/icon_sm_1bpp.pbm` (15×9); the launcher icon generator is
  `tools/generate_palmsid_icons.py` and the Makefile tracks `ICON_SOURCES`.

## Approaches considered

1. **Native modal form attributes + embedded 1-bit form bitmap (chosen).**
   Add `MODAL` (and `SAVEBEHIND` only if required) to `AboutForm` in
   `src/app.rcp`, and include the gem-in-circle 1-bit badge as a `BITMAP` in
   the form, repositioning the fields/button within the unchanged 156×156
   bounds. Minimal code, uses OS-native modal title/frame rendering and PilRC
   bitmap resources, keeps lifecycle logic untouched. Verify title/border
   appearance on POSE64 and Tungsten E; if `MODAL` alone does not produce the
   native title-bar style, try `SAVEBEHIND`/other PilRC form attributes while
   keeping standard geometry; do not fall back to custom drawing without a new
   design decision.
2. **Custom-drawn title/icon in `lifecycle.c`.** Draw a custom header or icon
   after `FrmDrawForm` and intercept drawing. Avoids resource-layout work but
   bypasses native modal styling, duplicates OS chrome, and risks redraw
   artifacts; rejected.
3. **Icon-only polish, leave title as is.** Adds the icon without fixing the
   tab-like title; fails backlog item 2; rejected.

## Behavior / layout

- `AboutForm` remains `AT (2 2 156 156)`, `TITLE "About PalmSid"`, with
  `MODAL` (and `SAVEBEHIND` if needed for native modal presentation). Keep
  standard fields/button IDs (`AboutVersionField`, `AboutCopyrightField`,
  `AboutSupportField`, `AboutOkButton`), single centered OK button at the
  bottom, no Cancel.
- Add a form bitmap using the 1-bit gem-in-circle badge artwork (from the
  existing launcher icon source or a generator-produced form-sized 1-bit
  variant) inside the content area. Proposed visual arrangement (exact pixel
  coordinates left to the builder within the constraints below):

  ```
  [       About PalmSid       ]  <- native modal title bar
        (gem-in-circle badge)
            Version <tver>
     CC0 1.0 Universal ...
         github.com/...
              [ OK ]
  ```

  Keep the badge horizontally centered near the top of the dialog content,
  with the version/copyright/support fields below it and the OK button still
  centered near the bottom; all controls must stay inside the 156×156 form and
  within the 2-pixel border, with no overlaps. If a left-aligned badge with
  version beside it reads better on 160px, the builder may choose it as long
  as the constraints and contract tests hold.
- Do not add a Graffiti shift indicator or change the form's menu/help
  behavior. Keep the lifecycle code's setting/drawing of the three fields and
  modal restore/redraw sequence unchanged unless required by the new layout.
- On the Tungsten E's colour/density display, the 1-bit badge must render
  cleanly (verify bitmap size/position; no colour variant assumed).
- Update `tools/check_layout.py` and its tests in `tools/test_check_layout.py`
  to accept `MODAL`/`SAVEBEHIND` form attributes and parse
  `FORMBITMAP AT (x y) BITMAP <bitmap-id>` lines. PilRC declares each form
  bitmap as a top-level `BITMAP ID <bitmap-id> "<path>"` resource because
  `FORMBITMAP` itself carries no width/height; resolve the bitmap ID to its
  source file, read the dimensions, and include the badge rectangle in the
  standard bounds/overlap checks.
- Update `tools/test_guidelines_contract.py` to pin the modal form attribute
  and presence of the badge bitmap while retaining the standard About
  geometry/title/OK/no-Cancel/pulldown/lifecycle assertions.

## What is left to the builder

- Exact PilRC syntax/placement for the form bitmap and mod form attributes
  (including whether to reuse `icon_lg_1bpp.pbm` directly or add a generated
  form-sized 1-bit asset/resource ID and Makefile dependency; keep resource IDs
  and `tools/test_fnav_contract.py`/guideline tests consistent).
- Exact pixel coordinates for the badge/fields/OK button that satisfy bounds,
  2-pixel border, readability, and layout-checker rules; capture/verify the
  emulator screenshot.
- Whether `SAVEBEHIND` is needed in addition to `MODAL` for native title/frame
  presentation and whether it changes the existing previous-form
  restore/redraw behavior; preserve the existing post-close redraw contract.
- Updates to canonical system spec/checklist/known-issues/release notes when
  the implementation is prepared.

## Verification

- `make test`, `make sync-test`, `python3 tools/check_layout.py`, clean
  `make build` (native or pinned Docker per `RELEASING.md`).
- Contract tests for `AboutForm` modal attribute, badge bitmap presence/bounds,
  standard geometry/title/OK/no-Cancel, Options-menu About command, and
  lifecycle modal/restore/redraw behavior. The standard About assertions must
  pin `AboutOkButton` at `(51 136 54 13)` (horizontally centered in the 156 px
  form) and assert the badge and text fields stay below the modal title bar and
  inside the 2-pixel border, so the reworked layout cannot move the OK button
  or overlap the title bar without failing a test.
- POSE64 screenshot comparison: About title renders in native modal style
  (no tab-like modeless title), badge and text are legible and non-overlapping,
  previous form redraws cleanly after OK.
- Tungsten E physical verification: modal title/frame appearance compared with
  native dialogs, 1-bit badge legibility/colour presentation, layout/OK button,
  About reachable from MainForm and NoteForm, no redraw artifacts.
- Ship in the same single release as the 5-way focus alignment; update known
  issues/backlog/release notes accordingly.
