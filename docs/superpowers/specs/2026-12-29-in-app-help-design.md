# In-App Help Design

**Date:** 2026-12-29
**Status:** Approved
**Branch:** `feat/in-app-help`
**Affected systems:** `src/app.rcp` resources/forms/menus, `src/lifecycle.c`
menu handling, `tools/check_layout.py`, layout/help contract tests,
canonical system specification and guidelines checklist. No database/schema,
sync, preferences, navigation-state, or 5-way focus changes.

## Intent

PalmSid has no built-in explanation of its screens, controls, or 5-way
navigation. A new user has to discover the main list, note editor, link
creation workflow, link pickers, and hardware-key behavior by trial and
error.

Add short, task-focused help that is always available on the device and
follows Palm OS conventions:

- an overview Help page reachable from **Options > Help** that explains what
  each screen does and how to do the basic tasks, including 5-way use;
- short native Tips dialogs on the two modal list pickers, opened from the
  standard system **i** button in their title bars.

The help is a few screens of plain text, not a manual. On Palm OS, the
overview is a system-drawn scrollable help dialog and the modal tips are
system-drawn Tips dialogs; both come from `tSTR` string resources. No custom
help form, formatting, or hand-drawn title-bar control is added.

## Goals

- Add **Options > Help** to the shared application menu on `MainForm` and
  `NoteForm`, opening one native scrollable Help dialog with a Done button.
- Add native **i** Tips buttons to `LinkForm` and `InsertLinkForm` describing
  each dialog's stylus and 5-way operation.
- Cover the overview content in plain language: main list, note screen,
  menus, creating and following links, the Links and Insert Link dialogs,
  Options/About, and 5-way controls on each screen.
- Keep the copy short and unambiguous: imperative sentences, exact visible
  control names, no internal terminology, plain Palm-safe characters, and a
  total help-text budget of at most 4,096 bytes (target roughly 2-3 KB).
- Preserve all existing behavior and data: no change to the database,
  preferences, note editing, link workflow, focus/navigation logic, or
  form object coordinates (apart from the title-bar cleanup described
  below).
- Pin the resource, menu, modal-tips, and copy rules with automated contract
  and layout tests, and keep `make check` green.

## Non-goals and anti-goals

- No dedicated custom Help form, topic list, multi-page help browser, or
  custom scrolling/5-way handler for help; use native `FrmHelp` and native
  modal Tips dialogs.
- No custom info icons on `MainForm` or `NoteForm` title bars.
- No Tips on `AboutForm`; the guidelines exclude About dialogs from Tips.
- No external e-reader documentation (eReader/PalmReader, Plucker, PilotMD)
  and no second copy of the help text in this change. The same text can be
  exported later as a separate decision if a longer user manual is written.
- No changes to 5-way focus order, link-cursor behavior, menu shortcuts other
  than adding the new Help shortcut, or the About dialog.
- No changes to `LinkForm`/`InsertLinkForm` list/button geometry or to
  `MainForm`/`NoteForm` layout.
- No localization system or non-English versions; the copy is English,
  matching the rest of the app.

## Constraints

- PalmSid targets Palm OS 3.5 (68k PRC, 160x160, system fonts only) and builds
  with PilRC 3.2 and SDK 5r3. Current PRC size is about 35 KB.
- `FrmHelp(UInt16 helpMsgId)` displays a modal system dialog with a Done
  button and vertical scrolling when the referenced `tSTR` resource is longer
  than the screen (API Reference, `FrmHelp`; Developing Palm OS 3.0 Apps
  Pt 1). It has system-determined geometry and title and supports no custom
  formatting.
- Native Tips dialogs are created by the system for **modal** forms with a
  `helpRscId`. In PilRC, a form gets the `HELPID <string-id>` attribute.
  Tapping the system-drawn **i** in the modal title bar opens the Tips dialog;
  `FrmHandleEvent` tracks the help-icon tap and displays it (API Reference,
  `FrmHandleEvent` and `FormType.helpRscId`). Guidelines: "Tips dialogs are
  displayed by modal forms when the user taps the 'i' button in the corner of
  the modal form"; a bulleted list using the Palm bullet character (`0x95`)
  is the expected formatting.
- A platform check on POSE64 (Palm IIIx, Palm OS 4.1) established that
  `HELPID` on a full-screen form **without** the `MODAL` attribute does not
  draw the system **i** icon. Adding `MODAL` to the picker form draws the
  native modal title bar/frame with the **i** at the top right, and tapping
  it opens the system Tips dialog titled "Tips" with Done and scroll
  controls. Therefore `LinkForm` and `InsertLinkForm` must be declared
  `MODAL`, which changes their title-bar/frame presentation but not their
  list or button positions.
- `InsertLinkForm` currently has `GRAFFITISTATEINDICATOR AT (146 3)` in the
  title band, even though it has no editable text field. In a modal form that
  indicator would collide with the native title-bar **i**; it is removed as
  part of this change. `LinkForm` has no Graffiti indicator. All remaining
  objects in both forms are already at `y >= 16`, so the existing modal
  title-band layout rule is satisfied.
- `tools/check_layout.py` currently rejects `HELPID` lines inside a `FORM`
  block and has no parser for `tSTR` help references. It must learn the
  modal-only `HELPID` attribute and validate that the referenced `STRING`
  resource exists in `app.rcp`.
- The Options menu is part of the shared `AppMenu` used by `MainForm` and
  `NoteForm`. Modal picker forms have no menu bar, which is why their help
  lives behind the title-bar **i** instead.
- Help text lives in string resources and is always present in the PRC. A few
  screens of text is roughly 2-4 KB on a 35 KB app, a tiny fraction of a 2 MB
  device's storage; installing a separate e-reader application just to read a
  removable copy would cost far more memory than the embedded text.

## Approaches considered

1. **Native overview + native modal tips (chosen).** One `FrmHelp` overview
   string opened from Options > Help on the main/note forms, plus `HELPID`
   string resources on the two modal list pickers (with their forms marked
   `MODAL` so the system **i** appears). Least custom code, standard Palm OS
   help/tips presentation, native scrolling and Done handling, tiny resource
   footprint; trade-off is one longer scrollable overview and no
   context-specific help on the full-screen main/note forms beyond the menu
   entry.
2. **Topic list plus topic pages.** A custom Help form listing topics, each
   opening a page. Faster jump to a topic on a small screen, but adds a form,
   focus/list handling, more tests, and more copy and UI to maintain.
   Rejected as unnecessary for a short help set.
3. **Custom info icons on `MainForm`/`NoteForm` title bars.** Place an
   **i** icon on every screen. Rejected: Palm OS has no native info button on
   modeless full-screen forms, the title bars already hold the category
   trigger/selector, and this would require custom drawing and hit-testing.
4. **External Palm reader document instead of embedded help.** Removable and
   potentially longer, but requires another reader app installed and is not
   available in context inside PalmSid. Rejected as the primary solution and
   as a memory optimization: the embedded text is only a few kilobytes and a
   reader application costs much more.

## Behavior

### Overview Help (MainForm and NoteForm)

- Add `Help` as the first item of the shared Options pulldown, followed by a
  separator and the existing `About PalmSid` item:
  `MENUITEM "Help" ID MenuHelp "H"`. `H` is unused by existing menu shortcuts;
  layout checks enforce shortcut uniqueness.
- In `PSAppHandleEvent`, handle `MenuHelp` by calling
  `FrmHelp(HelpOverviewText)` and returning true. No form is created, saved,
  or restored by application code; `FrmHelp` owns the system dialog and
  returns to the previously active form when Done is tapped.
- Help must be reachable from both forms and must preserve unsaved note edits,
  field focus/scroll position, list selection/top item, and navigation state
  after closing. Opening it must not commit, clear, or navigate the note.
- The Help entry is visible only where the shared menu bar exists (`MainForm`
  and `NoteForm`); modal pickers use their own **i** button instead.

### Modal Tips (LinkForm and InsertLinkForm)

- Mark `LinkForm` and `InsertLinkForm` `MODAL` and give each a `HELPID`
  pointing at its own string resource:
  - `LinkForm`: `HELPID HelpLinkTips`
  - `InsertLinkForm`: `HELPID HelpInsertLinkTips`
- Remove `GRAFFITISTATEINDICATOR AT (146 3)` from `InsertLinkForm` (it has
  no editable text field and would overlap the system title-bar **i**).
- Keep the picker forms' `(0,0,160,160)` geometry, list coordinates, button
  coordinates, and `fnav` resources unchanged. The system draws the modal
  title bar/frame and **i**; `FrmDoDialog`/`FrmHandleEvent` handle the **i**
  tap. Do not add help handling to `PSModalListDialogHandleEvent`; it already
  returns false for non-navigation events so the system can handle the icon.
- Opening and closing a tip must leave the picker open with the same list
  selection, top item, and browse/selection mode; no picker action (Insert,
  Open, Cancel) is triggered by tapping the **i** or dismissing Tips.
- `AboutForm` remains unchanged and has no `HELPID`. `MainForm` and
  `NoteForm` have no `HELPID` (modeless forms).

### Help content scope and copy rules

The overview must cover, in compact sections with exact visible labels:

- **Main list:** tap a note to open it; tap the category name to filter;
  `New` creates a note; the Note/Edit/Options menus exist (New Link, Insert
  Link, Delete Note; standard editing; Help and About).
- **Note screen:** tap title or body to edit; `Done` saves and returns to the
  list; `Back` returns to the previous note; `Link` opens the link at the
  cursor/selection, the only link, or a list of links; following a link to a
  missing note offers to create it.
- **Links:** typing `[[Note Title]]`; `New Link [[]]` wraps selected text in
  `[[ ]]` or inserts an empty link at the cursor; `Insert Link` inserts a
  link to an existing note at the cursor.
- **Links and Insert Link dialogs:** tap a note then `Open`/`Insert`; with
  5-way, Up/Down page the list, Center enters selection, Up/Down choose,
  Center again accepts; Left clears the selection first, then cancels;
  a dialog with an **i** in its title bar has a short tip.
- **5-way on the main list:** Left leaves the list selection (a safe no-op
  when no list is selected); Up/Down page; Center selects the list; Up/Down
  choose; Center opens.
- **5-way on a note:** Up/Down scroll; Center enters the body; with links
  Up/Down choose a link and Center opens it; without links Center edits;
  tapping the body edits with the stylus; with a control selected, arrows
  move between controls and Center activates it; when no control is selected,
  Left acts as Back (or Done when there is no previous note).

Copy rules:

- Plain imperative sentences; one action per bullet/line; use the exact
  on-screen labels (`New`, `Done`, `Link`, `Back`, `Open`, `Insert`,
  `New Link [[]]`, `Insert Link`, `Center`, `Left`, `Up/Down`).
- Say "tap" for stylus and "press" for hardware buttons; do not use internal
  terms such as "app focus", "object focus", "fnav", "link cursor", or
  "modal".
- Do not promise behavior the app does not implement (for example, tapping a
  link text does not follow it; `Link` and Center do).
- Use plain ASCII plus the Palm bullet character if bullets are used; no
  typographic quotes, dashes, or ellipses. Separate sections with blank
  lines; let the system word-wrap lines.
- Overview target ~1.5 KB; each modal tip ~150-300 bytes; total all three
  help strings at most 4,096 raw bytes. Every string must be non-empty.

### Draft copy

The exact final wording may be tightened during emulator/hardware review
without changing the required scope or behavior. Starting draft:

```text
PalmSid Help

MAIN LIST
Tap a note to open it.
Tap the category name at top right to filter the list.
Tap New to create a note.
Note menu: New Link, Insert Link, Delete Note.
Edit menu: Undo, Cut, Copy, Paste, Select All.
Options menu: Help, About PalmSid.

5-WAY ON THE MAIN LIST
Press Left to leave the list selection. If none is selected, this does nothing.
Up/Down page through the list.
Press Center, choose a note with Up/Down, press Center to open it.

NOTE SCREEN
Tap the title or body to edit.
Done saves and returns to the list.
Back returns to the previous note.
Link opens the link at the cursor, the only link, or a list of links.
If a linked note does not exist, PalmSid asks to create it.

5-WAY ON A NOTE
Up/Down scroll the note.
Press Center to work in the body. With links, Up/Down choose a link and
Center opens it. Without links, Center edits the body.
Tap the body to edit with the stylus.
With a control selected, arrows move between controls and Center activates
it. When no control is selected, Left goes Back, or Done if there is no
previous note.

LINKS
Type [[Note Title]] in the body to make a link.
Note > New Link [[]] wraps selected text in [[ ]], or inserts an empty
link at the cursor.
Note > Insert Link inserts a link to an existing note at the cursor.

LINK AND INSERT LINK DIALOGS
Tap a note, then Open or Insert.
With 5-way: Up/Down page the list. Press Center, choose with Up/Down, press
Center again to Open or Insert.
Left clears the selection; press Left again to cancel.
A dialog with an i in the title bar has a short tip.
```

`HelpLinkTips`:

```text
Links

Choose a link from this note, then tap Open.

With 5-way: Up/Down page the list. Press Center, choose with Up/Down, press
Center again to open.

Left clears the selection; press Left again to cancel.
```

`HelpInsertLinkTips`:

```text
Insert Link

Choose a note to link to, then tap Insert.

With 5-way: Up/Down page the list. Press Center, choose with Up/Down, press
Center again to insert.

Left clears the selection; press Left again to cancel.
```

### Resource and code shape

- `src/app.rcp`:
  - Add `MENUITEM "Help" ID MenuHelp "H"` to the Options pulldown, then a
    separator, then the existing About item.
  - Define `STRING ID HelpOverviewText`, `STRING ID HelpLinkTips`, and
    `STRING ID HelpInsertLinkTips` (resource IDs are allocated by PilRC into
    the generated `out/resource_ids.h`; no `nav_ids.h` change is expected).
  - Add `MODAL` and `HELPID` to `LinkForm` and `InsertLinkForm`; remove
    `InsertLinkForm`'s Graffiti state indicator.
- `src/lifecycle.c`:
  - Add `case MenuHelp: FrmHelp(HelpOverviewText); return true;` to the
    existing menu-event switch in `PSAppHandleEvent`. No new C module or
    header is needed.
- `tools/check_layout.py`:
  - Accept `HELPID <name>` lines at form-attribute position (before `BEGIN`),
    store the referenced ID on the form, and reject `HELPID` on non-`MODAL`
    forms or references to undefined `STRING ID` resources.
  - Add parsing of top-level `STRING ID <name>` declarations as needed for
    validation. Keep all existing geometry/overlap/shortcut checks intact.
- Tests:
  - Extend `tools/test_check_layout.py` with accepted/rejected `HELPID`
    cases (modal with defined string; modeless; unknown string; after BEGIN).
  - Add help contract tests (in a dedicated `tools/test_help_contract.py` or
    the guidelines suite) pinning: Options > Help item and unique shortcut;
    `MenuHelp` -> `FrmHelp(HelpOverviewText)`; modal `HELPID` attributes on
    `LinkForm`/`InsertLinkForm`; no `HELPID` on `MainForm`/`NoteForm`/
    `AboutForm`; no Graffiti indicator on `InsertLinkForm`; defined,
    non-empty help strings; total size <= 4,096 bytes; required coverage
    keywords and prohibited internal jargon/unsupported claims where
    practical.
- Documentation:
  - Update the canonical system specification (resource/IDs, form
    layout/attributes, lifecycle menu handling, layout-checker description,
    help strings).
  - In `docs/reviews/palmos-guidelines-checklist.md`, add help/tips
    conformance entries (Tips dialogs on modal forms, Help through
    Options/FrmHelp, About excluded from tips) and update existing rows
    affected by this change: C3 (Graffiti indicator remains only on
    `NoteForm`; removed from `InsertLinkForm`), C4 (include the new `H`
    Help shortcut), and B1/B7 (`LinkForm`/`InsertLinkForm` are `MODAL`
    forms with `HELPID` tips).
  - Add help checks to `docs/releasing/physical-test-checklist.md` if it has
    a suitable UI/options section.

## What is left to the builder

- Confirm PilRC string syntax for line breaks/bullets (`\n` escapes or
  equivalent) with zero warnings, and verify the rendered native dialogs
  show the section breaks and bullets cleanly; adjust the draft copy only
  for readability/fit while preserving scope and the byte budget.
- Confirm the `MODAL` conversion of `LinkForm`/`InsertLinkForm` renders the
  native title bar/frame and **i** cleanly on 160x160, with buttons not
  clipped, and that removing the Insert Link Graffiti indicator leaves no
  layout/redraw artifacts.
- Choose exact placement of the contract tests and exact test names; update
  existing tests that pin `LinkForm`/`InsertLinkForm` attributes or the
  `InsertLinkForm` Graffiti indicator without weakening unrelated checks.
- Record measured `tSTR` sizes and PRC size delta in the implementation
  notes/spec.

## Verification

- `make test`, `make sync-test`, `python3 tools/check_layout.py`, and a clean
  `make build` (native toolchain; verify pinned Docker SDK 3.5 build before
  release per `AGENTS.md`) all pass with zero PilRC warnings.
- Layout/contract tests pass and fail appropriately for a modeless `HELPID`
  or undefined help string.
- POSE64 (with available ROM; at minimum the Palm IIIx OS 4.1 session, and
  the Palm OS 3.5 ROM when available) and physical Tungsten E:
  - Options > Help opens the native scrollable Help dialog from both the main
    list and a note screen; the text scrolls to the end and is readable; Done
    closes it and the previous screen redraws with no state lost.
  - Opening Help from a note with unsaved edits and returning preserves the
    title/body, cursor/scroll position, and object focus; list selection and
    top item are unchanged on return from the main list.
  - Opening Help from a note reached through a link or Back history and
    closing it preserves navigation history: pressing Back still returns to
    the previous note, and opening/closing Help does not commit, clear, or
    navigate the note.
  - The **i** appears in the title bars of both Link and Insert Link dialogs;
    tapping it opens the system Tips dialog with the correct text; Done
    closes Tips back to the picker with the same selection, scroll top, and
    browse/selection mode; the picker's Open/Insert/Cancel state is
    unaffected.
  - 5-way behavior on the picker dialogs (browse paging, Center selection,
    Up/Down choice, Center accept, Left back-out then cancel) is unchanged
    after adding `MODAL`/`HELPID`.
  - Native Help/Tips dialogs scroll and dismiss with the available hardware
    controls on the Tungsten E (or via the system-drawn scroll controls and
    Done); no app-side 5-way handler is added for them.
  - About still opens from Options > About and has no Tips **i**.
- Record the built PRC size delta and confirm total help text stays within
  the 4,096-byte budget.
