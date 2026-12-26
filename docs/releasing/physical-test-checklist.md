# Physical test checklist (Tungsten E)

Install the untagged release candidate `out/PalmSid.prc` on the developer's Tungsten E and run every applicable item. Extend this checklist whenever a release adds or changes user-visible behavior; step 5 of `RELEASING.md` re-runs the items affected by fixes made after physical testing.

## Install and app identity

- [ ] `PalmSid.prc` installs over the previous release without errors and launches from the Launcher.
- [ ] The Launcher's large and small PalmSid icons render correctly on the device palette and resolution, including the colour/hi-res family on the Tungsten E.
- [ ] Launcher Info shows the release version (`X.Y.Z`, from the `tver` resource).
- [ ] Options → About PalmSid shows the release version and the expected license/support text, and closing it returns to the form it was opened from (main list or note form).

## Main form and app state

- [ ] Category selection survives an app switch (switch to another app and back).
- [ ] Main-list selection and scroll position survive an app switch.
- [ ] 5-way navigation: Up/Down moves the selection, Center activates, and the list scrolls to keep the selection visible.
- [ ] On the main list, the command toolbar (Graffiti shortcut stroke) shows a Delete Note button on the far right; tapping it shows the existing delete confirmation and Cancel leaves the selected note unchanged.

## Note editing and app state

- [ ] A new note with text survives an app switch and returns to the note form with the same text.
- [ ] An existing note edit survives an app switch and returns to the note form with the same note.
- [ ] A fresh note left empty (or with only the auto-generated `Untitled` title) is discarded on app switch; returning shows the main list with no leftover `Untitled` note.
- [ ] A fresh note with only whitespace in its body is kept across an app switch, changing only the category on an empty fresh note still discards it, and a pre-existing empty note is not deleted by the cleanup rule.
- [ ] A valid, unique title rename survives an app switch and is visible to global Find and sync before Done is tapped.
- [ ] Clearing a note's title survives an app switch as an empty title field until Done validates it; tapping Back or Link before fixing it shows the existing validation alert.
- [ ] Global Find sees text just typed in the open note.
- [ ] Done validates a note with a duplicate or empty title as before.
- [ ] In the note form, the command toolbar shows the field cut/copy/paste/undo buttons (where applicable) and a Delete Note button on the far right; tapping Delete shows the same confirmation as Note → Delete Note and Cancel leaves the note untouched.

## Links and 5-way navigation

- [ ] Selecting text and choosing Note → New Link wraps the selection in `[[...]]` with the selected text still selected.
- [ ] With no selection, Note → New Link inserts `[[]]` with the cursor between the brackets; the max-char guard and failure alert still work.
- [ ] Tapping the Link button with a selection inside a wikilink follows that link (or prompts to create the target note when missing).
- [ ] Selecting across a line break for New Link shows `AlertInvalidLink` and leaves the field unchanged.
- [ ] 5-way navigation in the note body: Up/Down scroll the text, Center enters link-cursor mode, Up/Down select links with auto-scroll, Center follows the selected link, and text selection/cursor editing is restored on exit.
- [ ] Stylus selection and 5-way link-cursor mode do not interfere with each other.
- [ ] `LinkForm` and `InsertLinkForm` open, accept input, and cancel/confirm as expected.

## Sync

- [ ] `palmsid-sync` round-trip against a test vault picks up new/edited titles and bodies and writes changes back to the device without data loss.
- [ ] A note with an unvalidated/invalid draft title left via app switch still syncs without blocking or corrupting the database.

## Regression notes

Record any failure with the release version, steps to reproduce, and whether it blocks the release. Fix blocking issues on the release branch, rebuild `out/PalmSid.prc`, re-run the full verification suite, and re-run the affected checklist items before requesting approval again.
