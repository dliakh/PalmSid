# Physical test checklist (Tungsten E)

Install the untagged release candidate `out/PalmSid.prc` on the developer's Tungsten E and run every applicable item. Extend this checklist whenever a release adds or changes user-visible behavior; step 5 of `RELEASING.md` re-runs the items affected by fixes made after physical testing.

## Install and app identity

- [ ] `PalmSid.prc` installs over the previous release without errors and launches from the Launcher.
- [ ] The Launcher's large and small PalmSid icons render correctly on the device palette and resolution, including the colour/hi-res family on the Tungsten E; the circular badge contains the gem glyph in both the 1-bit and colour variants.
- [ ] Launcher Info shows the release version (`X.Y.Z`, from the `tver` resource).
- [ ] Options → About PalmSid opens a standard 156×156 dialog with the native modal title bar/frame (not a tab-like modeless title), shows the release version and expected license/support text, and closing it returns to the form it was opened from (main list or note form) with that form fully redrawn and no About text/artifacts remaining.
- [ ] The About dialog shows the centered 1-bit gem-in-circle product badge above the text fields with no overlap, legible on the Tungsten E colour/density display, while the centered OK button and no-Cancel layout stay standard; reachable from both MainForm and NoteForm.

## Main form and app state

- [ ] Category selection survives an app switch (switch to another app and back).
- [ ] Main-list selection and scroll position survive an app switch.
- [ ] 5-way navigation: Up/Down moves the selection, Center activates, and the list scrolls to keep the selection visible.
- [ ] Main list two-mode 5-way: in object focus (row highlighted) Up/Down move the highlight and Center opens the selected note; Left exits to app focus, clears the row highlight while preserving the selected note and scroll position, and Up/Down then page-scroll without moving a highlight; Center re-enters object focus highlighting the remembered selected row if visible (otherwise the first visible row); holding Left does not repeat; Left on other main-form controls and non-5-way select/scroll-button behavior stay unchanged.
- [ ] With a non-All category selected on the main list, tapping New creates the note in that category (its note-form category trigger shows it and it appears in that category's filtered list); with All selected, New creates an Unfiled note.
- [ ] On the main note list, the list control renders without its 1-pixel rectangular border; rows fill the note area cleanly next to the external scroll bar, while selection highlighting, 5-way navigation, and scrolling are unchanged and Link/Insert Link dialog lists retain their borders.
- [ ] On the main list, the command toolbar (Graffiti shortcut stroke) shows a Delete Note button in the rightmost position (far right, not leftmost); tapping it shows the existing delete confirmation and Cancel leaves the selected note unchanged.

## Note editing and app state

- [ ] A new note with text survives an app switch and returns to the note form with the same text.
- [ ] An existing note edit survives an app switch and returns to the note form with the same note.
- [ ] A fresh note left empty (or with only the auto-generated `Untitled` title) is discarded on app switch; returning shows the main list with no leftover `Untitled` note.
- [ ] A fresh note with only whitespace in its body is kept across an app switch, changing only the category on an empty fresh note still discards it, and a pre-existing empty note is not deleted by the cleanup rule.
- [ ] A valid, unique title rename survives an app switch and is visible to global Find and sync before Done is tapped.
- [ ] Clearing a note's title survives an app switch as an empty title field until Done validates it; tapping Back or Link before fixing it shows the existing validation alert.
- [ ] Global Find sees text just typed in the open note.
- [ ] Global Find works in the active launch context (PalmSid already open; Find subcall has globals and reuses the open database) and in the inactive launch context (from the Launcher/another app; globals are unavailable, so PalmSid opens the database read-only and closes it), including early stop and missing-database paths, without duplicate-database or invalid-handle errors.
- [ ] Done validates a note with a duplicate or empty title as before.
- [ ] With the insertion point partway through a note body, switching to another app and back restores the same note with the body still focused and the insertion point at the same position (text unchanged).
- [ ] With the insertion point in the title field, switching to another app and back restores the same note with the title field focused and the title cursor at the same position (text unchanged).
- [ ] After a cursor-restored session, opening a different note normally from the main list or a link starts with body focus and the cursor at the start of the body rather than restoring stale title focus/cursor.
- [ ] In the note form, the command toolbar shows the field cut/copy/paste/undo buttons (where applicable) and a Delete Note button in the rightmost position (far right, not leftmost); tapping Delete shows the same confirmation as Note → Delete Note and Cancel leaves the note untouched.

## Links and 5-way navigation

- [ ] Selecting text and choosing Note → New Link wraps the selection in `[[...]]` with the selected text still selected.
- [ ] After wrapping a selection with Note → New Link, pressing Center enters link-cursor mode with the newly created link focused (not the first link in the note).
- [ ] With no selection, Note → New Link inserts `[[]]` with the cursor between the brackets; the max-char guard and failure alert still work.
- [ ] Note → Insert Link and LinkForm 5-way dialogs open in browse mode with no row selected or highlighted: Up/Down page-scroll without selecting a row; Center enters selection mode selecting the first visible row; Up/Down move the highlighted row with clamping and scrolling; Center or Right accepts the selection (Insert/Open) and closes the dialog; Left in selection mode exits to browse mode clearing the highlight while keeping scroll, and a second Left in browse mode cancels; `LinkForm` shares the same browse mode and selection mode behavior.
- [ ] Modal link dialogs: stylus taps still select rows and tap Insert/Open/Cancel normally; no 5-way focus ring/button focus moves to the Insert/Open/Cancel buttons; holding Left does not cascade from selection exit to cancel; empty-list/no-valid-selection steps and accepts are safe no-ops; hardware application buttons are unaffected.
- [ ] Insert Link starts on the current note's category; the category pop-up below the list switches the visible notes immediately (including All), an empty category keeps the dialog open with an empty list, Insert with no selection does nothing, and 5-way browse/selection behavior is unchanged (the category pop-up is stylus-only).
- [ ] Insert Link category edit/delete fallback: tap the category pop-up, open Edit Categories to delete the selected category or pick All, and confirm the trigger label and filtered list stay consistent; an invalid or deleted category falls back to All.
- [ ] Tapping the Link button with a selection inside a wikilink follows that link (or prompts to create the target note when missing).
- [ ] Selecting across a line break for New Link shows `AlertInvalidLink` and leaves the field unchanged.
- [ ] In a note in a non-Unfiled category, following a missing wikilink and confirming creation gives the new note the parent note's category (visible in its category trigger and in main-list category filtering); with the parent in Unfiled, the new note is Unfiled.
- [ ] Opening a Global Find result whose match is inside a wikilink highlights the match; pressing Center enters link-cursor mode on that containing link (not the first link in the note), and pressing Center again follows it.
- [ ] 5-way navigation in the note body: Up/Down scroll the text, Center enters link-cursor mode, Up/Down select links with auto-scroll, Center follows the selected link, and text selection/cursor editing is restored on exit.
- [ ] Note form Left exit (link cursor active): Left exits object focus from the body, clears link-cursor highlight, restores the original selection or insertion-point snapshot for the current note with clamped offsets, keeps note text unchanged, and re-establishes body-field focus/caret for continued editing without a second Center press; Right remains a no-op in link cursor mode.
- [ ] Note form Left exit (link cursor inactive): Left still exits body object focus and leaves the current selection/caret intact with body-field focus and caret usable for editing; holding Left ignores auto-repeat and does not trigger multiple back levels; Left on title/category/bottom buttons keeps existing focus movement.
- [ ] Note form app-focus Left (no focus ring): with navigation history containing a resolvable note (including stale entries above it), Left acts like Back and loads the previous note; after following a link with Center, one Left press returns to the previous note immediately; with empty or all-stale history, Left acts like Done (saves, clears history, returns to the main note list); holding Left does not repeat; Left in object focus/link-cursor mode and the on-screen Back button keep their existing behavior.
- [ ] Note form object focus with no active link cursor (note with zero links, or after link-cursor mode is deactivated): pressing Center does not stop Up/Down from scrolling the body; Up/Down scroll immediately even before pressing Left, and Left still exits object focus to app focus.
- [ ] Stylus selection and 5-way link-cursor mode do not interfere with each other.
- [ ] Navigate a link chain A → B → C, switch to another app and back: the note form returns to C with the same text, and tapping Back returns to B and then Back returns to A (navigation history preserved across the app switch).
- [ ] If a history note was deleted or renamed between sessions, Back skips it safely and loads the next resolvable note, or does nothing if none remain.
- [ ] Launching a note via global Find/GoTo (new-globals launch from another app) does not restore the previous session's navigation history: Back does not jump to a pre-launch note.
- [ ] `LinkForm` and `InsertLinkForm` open, accept input, and cancel/confirm as expected.

## Wikilink aliases

- [ ] Alias links (`[[Target|alternative text]]`) open Target via the Link button with the cursor or a selection in the target or alias, via 5-way link-cursor mode (the whole token is highlighted), and via the Link picker (resolved target only; alias variants deduplicate); when the target note is missing, PalmSid prompts to create `Target` rather than `Target|alternative text`, and the raw `[[Target|alternative text]]` text survives editing and a sync round-trip unchanged.
- [ ] Table-escaped alias links (`[[Note\|Alias]]`) resolve and open `Note`; a plain `[[Note\]]` link with no pipe keeps the backslash in its target.
- [ ] Editing and saving a note whose title contains `#`, `^`, `[`, `]`, or `|` shows the non-blocking warning alert and still saves the title unchanged; opening such a note without editing and pressing Done/Back/Link does not show the warning; the warning does not rewrite or reject the title and does not appear during a background app-switch auto-save.
- [ ] Note → Insert Link lists no titles containing `#`, `^`, `[`, `]`, or `|`; when no note anywhere in the database is linkable it shows the explanatory alert before opening the picker.
- [ ] Note → New Link on selected text `A|b` wraps it as `[[A|b]]` without `AlertInvalidLink`; following it targets `A` (Obsidian alias), while a selection such as `|b` is still rejected.

## Help and tips

- [ ] Options → Help opens the native scrollable Help dialog from both the main list and the note form; the text is readable, scrolls to the end, and Done closes it returning to the same screen cleanly redrawn.
- [ ] Opening Options → Help from a note with unsaved edits and closing it preserves the note title/body, field focus and cursor/scroll position; returning from Help on the main list preserves the list selection and top item.
- [ ] Opening Options → Help from a note reached through a link or Back history and closing it preserves navigation history: pressing Back still returns to the previous note, and opening/closing Help does not commit, clear, or navigate the note.
- [ ] LinkForm and InsertLinkForm show the native modal title bar/frame and the system **i** button; tapping **i** opens the Tips dialog with the matching tip text, and Done returns to the picker with the same list selection, top item, and browse/selection mode without triggering Open, Insert, or Cancel.
- [ ] 5-way browse/selection behavior on LinkForm and InsertLinkForm is unchanged after the modal conversion (Up/Down page, Center enter selection, Up/Down choose, Center accept, Left exit selection then cancel); About still has no Tips **i**.
- [ ] Native Help and Tips dialogs can be scrolled and dismissed with the available hardware controls on the Tungsten E (or with the system-drawn scroll controls and Done).

## Sync

- [ ] `palmsid-sync` round-trip against a test vault picks up new/edited titles and bodies and writes changes back to the device without data loss.
- [ ] A note with an unvalidated/invalid draft title left via app switch still syncs without blocking or corrupting the database.

## Regression notes

Record any failure with the release version, steps to reproduce, and whether it blocks the release. Fix blocking issues on the release branch, rebuild `out/PalmSid.prc`, re-run the full verification suite, and re-run the affected checklist items before requesting approval again.
