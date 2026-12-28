# NoteForm app-focus Left: Back or Done

**Date:** 2026-12-28
**Status:** Proposed

## Intent and why

On the note screen, the 5-way Left button currently does nothing in normal
application focus (no focus ring). Give it a hardware-back role: navigate to
the previous note when history allows, otherwise leave the note as the Done
button does. This lets the user unwind a link chain or close the note without
the stylus while keeping the existing 5-way focus model intact.

## Goals

- In `NoteForm` application focus (no object focus), a Left press without
  auto-repeat:
  - behaves exactly like the Back button when at least one navigation-history
    entry resolves to an existing note;
  - otherwise behaves exactly like tapping Done (save, reset history, return to
    `MainForm`).
- Reuse the existing Back/Done cleanup, save, error-alert, and main-list
  behavior rather than duplicating it.
- Keep object focus / link-cursor mode behavior unchanged: Left still exits
  object focus on the body, and Left/Right focus movement on other focused
  controls stays with the OS.

## Non-goals / anti-goals

- No change to object focus, link-cursor navigation, Right, the Back button's
  own empty/stale-stack behavior, Done, hardware application buttons, welcome,
  or non-5-way workflows.
- No DB/PDB schema, sync, or navigation-history format changes.
- Auto-repeat must not walk back through several notes or dismiss the note.

## Constraints

- Palm OS 3.5 / SDK 3.5-compatible C89; keep changes small and testable.
- History entries are resolved with the same `PSEngResolveLink` /
  `PSDBFindByTitle` semantics already used by `PSGoBack`; stale entries are
  skipped there and must not make Left take the Done path when a deeper entry
  is still resolvable.
- "Can go back" is a read-only check: it must not pop history or save the
  current note before the selected Back/Done action runs.

## Approaches

1. **Check first, then reuse the button action (chosen).** Add a non-mutating
   newest-first history peek and a "can go back" predicate that checks whether
   any entry resolves to an existing note. In `NoteForm` app focus, Left routes
   to the same Back path if true, otherwise to the same Done path. Trade-off: a
   small history accessor and shared control-activation helper, but one press
   reaches Done, stale entries are popped only by an actual Back, and save/alert
   behavior matches the buttons exactly.
2. **Try Back, then fall back to Done.** Rejected: `PSGoBack` commits and may
   alert before popping stale entries; falling back to Done could save or alert
   twice and mutates the stack during the check.

## Design

- **Read-only history peek and resolvability scan.** Expose a newest-first
  lookup on `navstate` without changing `PSNavPop` or `PSNavStateGet`
  contracts, and place the non-mutating "can go back" check in a host-testable
  module (`navstate`, or a pure helper in `navigation` with an injected
  resolver) so it can be exercised by host tests. For each peeked entry, resolve
  with the same `PSEngResolveLink` / `PSDBFindByTitle` semantics as `PSGoBack`;
  return true if any entry resolves. An empty stack or only stale entries
  returns false. The notesession predicate (`PSGoBackAvailable`) may remain as
  a thin wrapper over this check, or callers may use the host-testable check
  directly.
- **Left routing.** In `PSNoteFormHandleEvent`'s `keyDownEvent`, while
  `!sObjectFocus`, handle `PS_NAV_KEY_LEFT` explicitly before the existing
  app-focus swallow branch:
  - auto-repeat (`PSNavIsRepeat`) returns true without changing state;
  - otherwise dispatch the same action as selecting `NoteBackButton` when the
    predicate is true, or `NoteDoneCommand` when false.
- **Shared action path.** Extract the existing synthetic `ctlSelectEvent`
  dispatch used for focused controls into a helper and use it for both Center
  activation and the new Left routing, so the Back/Done cases in
  `PSNoteFormHandleEvent` remain the single source of truth for cleanup, link
  cursor/snapshot reset, save/commit, error handling, history reset, and form
  transition.
- **Unchanged paths.** Object-focus Left handling (body exit, link-cursor
  clear/restore, OS focus movement on other controls), Right, non-nav keys,
  and the Back/Done button handlers keep their current behavior.

## Testing and documentation

- Host tests cover the non-mutating newest-first history peek and "can go back"
  resolution behavior (including empty, all-stale, and mixed stale/resolvable
  stacks). In `tests/host/test_navstate.c` (which already links `engine.c`),
  make the `PSDBFindByTitle` stub programmable so those resolution cases run
  through the host-testable check.
- Contract tests pin app-focus Left routing (Back vs Done, repeat ignored,
  object-focus behavior unchanged), shared control-action dispatch, and
  read-only check ordering before the chosen action. Deliberately narrow
  `tools/test_rocker_contract.py`'s `test_keydown_routes_rocker_keys` so the
  new app-focus `!sObjectFocus` Left branch is exempted (or asserted
  separately) while the remaining object-focus Left/Right conditions still
  require `sLinkCursor.active`; either condition form (with or without
  `navEvent`) is acceptable for the new branch.
- Update the system specification's NoteForm 5-way section and the superseded
  Left-back future-milestone note to reference this design. Keep the existing
  `Superseded by 2026-12-27-5-way-focus-alignment-design.md` attribution line
  in the future-milestone note and append a cross-reference to this design for
  app-focus Left Back/Done behavior; optionally update the docs contract test
  to assert the new reference.
- Final verification follows the repository release gate: `make test`,
  `make sync-test`, `python3 tools/check_layout.py`, and the device build.
