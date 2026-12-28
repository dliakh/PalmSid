# Future Milestone: Left-Button Back Navigation from Link Cursor

**Date:** 2026-12-24  
**Status:** Superseded by 2026-12-27-5-way-focus-alignment-design.md  
**Target:** Separate follow-up branch after `feat/5-way-link-cursor-ux`; next minor release candidate  
**Affected Systems:** Palm OS app navigation handlers, spec/contract tests, manual Tungsten E verification.

## Summary

Give the 5-way **Left** button a back-navigation role on the note screen. In
link-cursor mode, Left should walk back through the existing link-follow
history one note at a time. When there are no resolvable history entries left,
Left should leave the note and return to the note list (`MainForm`) instead of
being a no-op.

This is a separate milestone: the current link-cursor UX leaves Left/Right
unassigned no-ops so the working 5-way build stays stable.

**Superseded note:** Left in object focus/link-cursor mode is now focus-mode
exit, not history back, per `docs/superpowers/specs/2026-12-27-5-way-focus-alignment-design.md`.
Any future history-back behavior needs a new design that reconciles with this
focus-mode model. The proposal below is retained as historical context only.

**App-focus update:** Non-focus (app-focus) Left Back/Done behavior on `NoteForm` is specified in `docs/superpowers/specs/2026-12-28-note-left-back-done-design.md`. Object-focus/link-cursor Left remains focus-mode exit.

## Motivation

On narrow 160px screens the user often navigates link chains (`A -> B -> C`)
with the 5-way button. The existing 16-level back stack is reachable only via
the on-screen Back button; a natural use of Left is to unwind links without
switching to the stylus, and to return to the note list when the chain is
exhausted.

## Proposed Behavior

- In link-cursor mode (and only there initially), Left invokes back:
  - If `PSNavPop` yields a resolvable title, commit the current note and load
    that note in `NoteForm` (same semantics as existing `PSGoBack`:
    `PSCommitCurrentNote` before popping/loading; preserve current note edits).
  - If the history stack is empty or no stored entry resolves, save/commit the
    current note as `Done` does and return to `MainForm` (`PSNavReset` +
    `FrmGotoForm(MainForm)`), keeping the existing main-list selection/focus
    behavior.
  - Show the existing error alert on save/commit failure and stay on the
    note.
- Right remains unassigned (no forward stack is planned).
- Outside link-cursor mode, Left keeps its existing `fnav` horizontal focus
  movement behavior (e.g. bottom-row Done/Link/Back and Up/Down content area).
- Do not overload hardware application buttons (`vchrHard1`..`vchrHard4`).
- Keep Stylus/Back-button workflows unchanged: the existing Back button still
  uses `PSGoBack`; decide explicitly whether Back's empty-stack behavior
  should also return to `MainForm` or stay unchanged before implementing.

## Implementation Notes / Decisions to Confirm

- Decide whether Left's back action should also apply when the body field is
  focused in object-focus mode but link-cursor mode is inactive, or strictly
  only while link-cursor mode is active (recommended: link-cursor mode first).
- Reuse `PSGoBack`/`PSCommitCurrentNote` rather than duplicating save/history
  logic; factor a helper that returns whether a history note was loaded and
  lets the caller choose the empty-stack branch (`MainForm`).
- Preserve or reset link-cursor/focus state consistently when loading a
  previous note or leaving to `MainForm`; existing rules say link-cursor state
  clears after navigation and on Done/Back.
- Confirm the new history-note load path keeps the focus behavior established
  in the 5-way work (no extra Center press after navigation, cursor visibility
  consistent with fresh note open).

## Verification

- Host tests for any extracted pure history/back decision helper.
- Contract tests for Left routing in link-cursor mode (history vs empty stack),
  no Left/Right link-selection regression, and `PSCommitCurrentNote` ordering
  before pop/load/goto.
- `make check` green.
- Manual Tungsten E verification: link chain back steps, empty-stack return to
  note list, save preservation, and no hardware application button capture.
