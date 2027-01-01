# Insert Link category selector — design

## Intent and why

The Insert Link dialog currently lists every linkable note in the database.
Users with notes spread across categories want the picker to start on the
current note's category and let them switch categories without leaving the
dialog, so the list stays short and relevant while inserting a wikilink.

## Goals

- Add a category pop-up list to `InsertLinkForm`, below `InsertLinkList` and
  above the Insert/Cancel buttons, aligned to the right side of the form.
- On open, default the pop-up to the current note's category (`gNoteCategory`,
  normalized with `PSDBCategoryOrUnfiled`) and show only linkable notes in that
  category.
- Changing the category immediately refreshes the list to linkable notes in the
  selected category; "All" shows every linkable note (matching the note list's
  category control, including category editing through the system picker).
- When the selected category has no linkable notes, keep the dialog open with
  an empty list so the user can switch categories. Keep `AlertNoNotes` for an
  empty database and `AlertNoLinkableNotes` when no note in any category is
  linkable (both before the dialog opens, as today).
- Keep all existing 5-way browse/selection behavior unchanged: the category
  pop-up is stylus-operated, like the Insert and Cancel buttons.

## Non-goals / anti-goals

- No database/PDB schema or sync behavior changes.
- No change to `LinkForm` (the links-in-this-note dialog), note categories,
  wikilink syntax, or the main form category pop-up.
- No 5-way key assigned to open the category picker; do not change Right's
  no-op or Left's cancel behavior in the modal list handler.
- Do not block valid data; unlinkable titles remain skipped as today.

## Constraints and guideline findings

- Palm OS UI Guidelines place the category pop-up list in the title bar of the
  **base** form, prefer title-bar controls to be informational, and prefer
  commonly accessed controls near the bottom of the screen. `InsertLinkForm` is
  a modal picker whose title bar already carries the native help **i** button
  (`HELPID HelpInsertLinkTips`). Placing the pop-up below the list, right
  aligned, above the buttons is guideline-consistent.
- Because the control filters the list rather than changing a record's
  category, it is a category pop-up list (`POPUPTRIGGER` + `POPUPLIST` +
  `NONUSABLE` list), not a `SELECTORTRIGGER`.
- The list control must leave room for the category row without moving the
  bottom buttons. Keep `MODAL`, the full-screen form rect, and the existing
  Insert/Cancel button rects unchanged.
- PilRC warnings are fatal; resource IDs for navigation-referenced objects stay
  explicit in `src/nav_ids.h`.
- The hidden `NONUSABLE` category list sits over its popup trigger, as Palm OS
  popup lists do. `tools/check_layout.py` currently rejects every overlap, so
  allow overlap only for a `POPUPTRIGGER` and the list named by its `POPUPLIST`
  pairing, leaving all other overlap checks strict.

## Approaches considered

- **Stylus-only category pop-up (chosen).** Matches the dialog's existing
  5-way model (buttons are outside the key cycle) and keeps the pinned 5-way
  behavior, help text, and physical checks stable. The trade-off is that a
  5-way-only user cannot change the filter without the stylus.
- **Right opens the category picker in browse mode.** Gives 5-way users access
  but changes documented key behavior and requires verifying how the system
  category picker behaves under the rocker on the Tungsten E.
- **Up/Down moves focus to the category trigger.** Dropped: it conflicts with
  the existing browse paging and selection-mode stepping model.

## Form and resources

`src/app.rcp` — `InsertLinkForm` keeps its outer geometry, `MODAL`, `HELPID`,
title, and buttons:

- `LIST ID InsertLinkList AT (4 16 152 110) VISIBLEITEMS 10` (10 rows at the
  11px standard list row pitch; physical testing showed a 9-row/108px list
  left 9px of unused height inside the list box plus the 4px gap, making the
  space above the category pop-up look too large. Ten rows/110px fills the
  box exactly and keeps the original 10 visible rows.)
- `POPUPTRIGGER "Unfiled" ID InsertLinkCategoryTrigger AT (160 128 0 13)`
  `RIGHTANCHOR` (the trigger control auto-sizes to its label text leftward
  from the right edge; `CategorySetTriggerLabel` resizes it, so a fixed
  72-px trigger without `RIGHTANCHOR` shrank to the label width and stayed
  left-anchored at `x=86`. Right-anchoring at `x=160` keeps the trigger flush
  right, 2px below the list's bottom edge at 126 and 5px above the buttons;
  no label — the category name and placement make it clear, matching the
  title-bar category controls)
- `LIST ID InsertLinkCategoryList AT (88 128 72 1) VISIBLEITEMS 1 NONUSABLE`
  (72px wide, right edge at 160, aligned with the right-anchored trigger)
- `POPUPLIST ID InsertLinkCategoryTrigger InsertLinkCategoryList`
- Unchanged: `InsertLinkSelectButton` at `(18 146 54 13)`,
  `InsertLinkCancelButton` at `(88 146 54 13)`.

`src/nav_ids.h` / `NAVIGATION ID InsertLinkForm`:

- Add `#define InsertLinkCategoryTrigger 1121` (next free after 1120).
- `NAVIGATION` keeps `INITIALOBJECTID InsertLinkList` and starts app-focus;
  rows become `InsertLinkList`, `InsertLinkCategoryTrigger`, then the
  Insert/Cancel button row. The trigger is represented in the map in visual
  order but is not part of the 5-way key cycle.

## Behavior and code structure

`src/noteform.c` owns the dialog state because the form handler has no context
parameter; use file-static dialog state (title buffer, choice pointer array,
record-index scratch, total capacity, filtered count, selected category,
category-name buffer) reset on open and freed after `FrmDoDialog` on every
return path.

- **Collection:** reuse `PSDBCollectTitles(category, titles, PS_TITLE_MAX + 1,
  indices, total, &skipped)` for category filtering and DB order, then compact
  in place to `choices`, skipping titles where `PSWikilinkUnsafeTitle(title)`
  is true. A helper fills the filtered choices for a category and returns the
  count.
- **Open (`PSInsertLinkMenu`):**
  - Preserve the upfront database checks: `total == 0` → `AlertNoNotes`;
    linkable count across `dmAllCategories` is 0 → `AlertNoLinkableNotes`;
    return before opening the dialog.
  - After `FrmInitForm(InsertLinkForm)`, initialize the category to
    `PSDBCategoryOrUnfiled(gNoteCategory)`, set the trigger label with
    `PSSetCategoryTriggerLabel`, fill the list for that category, set list
    choices/count, selection `-1`, top `0`.
  - Call `PSModalListDialogSetup(dialogP)`, then install a thin
    `InsertLinkForm` handler in `noteform.c` that handles
    `ctlSelectEvent` for `InsertLinkCategoryTrigger` and forwards all other
    events to `PSModalListDialogHandleEvent`.
- **Category change (Insert Link wrapper handler):**
  - Call `PSDBSelectCategory(formP, InsertLinkCategoryTrigger,
    InsertLinkCategoryList, true, &category, categoryName, 1,
    categoryDefaultEditCategoryString)` (same "All" + Edit Categories behavior
    as `MainForm`). Normalize an invalid non-All result to `dmAllCategories`.
  - If edited or changed, store the category, update the trigger label with
    `PSSetCategoryTriggerLabel`, rebuild choices for the category, set list
    choices/count, selection `-1`, top `0`, and redraw the list.
  - Before refilling, reset the shared modal-list navigation state through a
    new `modallist.c/h` helper (e.g. `PSModalListDialogReset(formP)`): exit
    selection mode if active, release list focus, and reset tracked
    `sTopItem` to 0. Redraw the list; `modallist.c` keeps owning 5-way keys.
  - When the filtered count is 0, the list is empty; Insert with no valid
    selection returns without inserting (existing acceptance guard).
- **Result:** accept `InsertLinkSelectButton` or `InsertLinkList` only with a
  valid selection in the current filtered count, build `[[title]]` from
  `choices[selection]`, and keep the existing fit/insert/focus logic.
- **5-way:** `PSModalListDialogHandleEvent` behavior is unchanged; only the new
  reset helper is added for category refreshes.

## Post-physical-testing fixes

- **Spacing above the category pop-up:** standard list rows are 11px, so the
  original 9-row/108px `InsertLinkList` left 9px of unused height inside the
  list box plus the 4px gap. The list is now 10 rows/110px (`(4,16,152,110)`),
  filling the box exactly and leaving 2px below it before the trigger at
  `y=128`.
- **Right alignment of the category pop-up:** the trigger is right-anchored
  (`POPUPTRIGGER ... AT (160 128 0 13) RIGHTANCHOR`) so its auto-sized label
  stays flush with the right edge, and the hidden category list is at
  `(88,128,72,1)` with its right edge at 160. This replaces the earlier
  fixed `(86,128,72,13)` trigger, which `CategorySetTriggerLabel` shrank to
  the label width while keeping it anchored at `x=86`.
- **Leftover dialog pixels on `NoteForm`:** closing the full-screen modal
  picker deleted it without restoring and redrawing `NoteForm`, leaving pieces
  of the dialog text on the note form. Both `InsertLinkForm` and `LinkForm`
  share this close path; after `FrmDeleteForm`, restore the `NoteForm` active
  form and call `FrmUpdateForm(FrmGetFormId(NoteForm), frmRedrawUpdateCode)`
  (matching `PSShowAboutDialog`) before continuing insertion/link-follow
  logic. No change to insertion, categories, or 5-way behavior.

## Help and documentation

- Update `HelpInsertLinkTips` to mention the category pop-up below the list
  (defaults to this note's category; tap to switch) while keeping the 5-way
  text unchanged. Update `HelpOverviewText`'s Insert Link description briefly.
- Update `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`
  (IDs, `InsertLinkForm` geometry, `PSInsertLinkMenu` behavior, modal-list
  reset helper, help string sizes/budget).
- Update `docs/releasing/physical-test-checklist.md` with physical checks for
  default category, category switching, empty-category dialog, "All", and the
  unchanged 5-way behavior; update
  `docs/reviews/palmos-guidelines-checklist.md` with placement rationale.
- Do not bump `VERSION`, update `CHANGELOG.md`, or edit release notes (release
  prep does that).

## Contracts and tests to update deliberately

- `tools/test_fnav_contract.py`: add `InsertLinkCategoryTrigger` 1121 and the
  new row in `InsertLinkForm` order.
- `tools/check_layout.py` / `tools/test_check_layout.py`: pin
  `InsertLinkList` at `(4,16,152,110)` with 10 visible rows; add checks that
  `InsertLinkCategoryTrigger` is right-aligned below the list and above the
  bottom-bar buttons, is paired with `InsertLinkCategoryList` via `POPUPLIST`,
  and that the category list is `NONUSABLE`; allow overlap only between a
  `POPUPTRIGGER` and the list named by its `POPUPLIST` pairing (add a
  `test_check_layout.py` test pinning that exemption).
- `tools/test_wikilink_alias_contract.py` (and any other Insert Link contract):
  keep the intent — unsafe titles skipped, `AlertNoNotes` for empty DB,
  `AlertNoLinkableNotes` before the dialog when nothing anywhere is linkable —
  updating assertions to the new helper/function shape.
- `tools/test_modallist_contract.py`: add coverage for the reset helper and
  that Insert Link's wrapper forwards to the shared handler.
- New contract tests (e.g. `tools/test_insert_link_category_contract.py`) for:
  default to `gNoteCategory`/`PSDBCategoryOrUnfiled` on open, `showAll` true,
  list updates on category change with selection cleared and top reset,
  empty category keeps the dialog open, 5-way handler delegates unchanged,
  and help text mentions the category control.
- `tools/test_help_contract.py` / `tools/test_docs_contract.py`: update for
  the new tips/overview wording and system-spec/checklist entries.
- Add contract coverage that both modal link dialogs restore `NoteForm` to
  active and request `FrmUpdateForm(..., frmRedrawUpdateCode)` after
  `FrmDeleteForm`, in addition to the layout pin for the 10-row/110px
  `InsertLinkList`.

## Left to the builder

- Exact wording for the help text and physical checklist items, and exact
  spec prose.
- Whether the category reset helper name/location in `modallist.h` is
  `PSModalListDialogReset` or a similarly scoped name, and its contract test
  assertions.
- Precise `0`-row redraw behavior for the empty list on device, verified by
  build, layout check, and physical testing.
