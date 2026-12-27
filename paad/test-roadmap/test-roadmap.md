## Decisions

**Production code is never changed.** This roadmap only adds or edits tests.
A test that exposes a bug pins the current behaviour and the bug goes to the
findings log — it is never fixed here. When the developer later fixes it, that
test fails, and that failure is the signal.

- **Test framework / runner:** keep the repo's existing runners — C host test
  binaries compiled by the `Makefile` and Python tests through the standard
  library's `unittest`. `pytest` and `coverage.py` are not installed and are
  deliberately not added.
- **Suite strategy:** risk-first. Uncovered data-integrity and sync-safety
  behaviour comes first, then tooling/release guards and host-test
  strengthening, then the icon generator.
- **Phase order:** by harm a missing test lets through, not by directory or
  tier. Each phase states its tier explicitly.
- **Weak tests found by grading:** targeted repair. Fix tests that are dead,
  tautological, assertion-free, or over-mocked, and repair vacuously passing
  contract checks. Leave the 107 snapshot-only source-inspection contract
  tests in place as documented test debt (see
  `paad/test-roadmap/test-suite-analysis.md`); replacing them requires host UI
  fakes and production seams, which is deferred.
- **Test organization (detected, not chosen):** `tests/host/*.c` binaries are
  built by Makefile targets; `tools/test_*.py` and `sync/test_*.py` are
  discovered by `unittest discover -s <dir> -p 'test_*.py'`. End-to-end tests
  use the filename marker `test_*_e2e.py` inside `sync/`. New host test files
  and Makefile changes are avoided; existing host test files are strengthened
  in place.
- **Scope note:** the active
  `docs/superpowers/specs/2026-12-27-5-way-focus-alignment-design.md` and
  `docs/superpowers/plans/2026-12-27-5-way-focus-alignment.md` already define
  their own implementation test tasks. This roadmap does not duplicate tests
  for not-yet-implemented feature behaviour; it covers existing-suite gaps and
  weak tests on the current branch.
- **Findings log:** one production-code finding, F1 (overlong wiki-link targets
  silently truncated in `src/engine.c`), is recorded in
  `paad/test-roadmap/test-roadmap-findings.md` and pinned by Phase 10.

Tiers (run | coverage):

- unit: `make test` | C: `make -B HOST_CC="cc --coverage" test && gcov alerts.gcno db.gcno engine.gcno find.gcno navigation.gcno navstate.gcno linkcursor.gcno navinput.gcno appstate.gcno`; tooling Python: `python3 -m trace --count --missing --coverdir=/tmp/ps-cov-tools --module unittest discover -s tools -p 'test_*.py'`
- integration: `make sync-test` | `python3 -m trace --count --missing --coverdir=/tmp/ps-cov-sync --module unittest discover -s sync -p 'test_*.py'`
- e2e: `python3 -m unittest discover -s sync -p 'test_*_e2e.py'` | `python3 -m trace --count --missing --coverdir=/tmp/ps-cov-e2e --module unittest discover -s sync -p 'test_*_e2e.py'`

Coverage was used only to find code with no test at all; a covered line is
never evidence that a test is good. `gcov` and Python's standard-library
`trace` module were verified on this machine; `coverage.py` is absent.
`make sync-test` discovers every `sync/test_*.py`, so it also runs the e2e
marker files; the e2e command selects only those files.

Because every test double and fixture must be classified, the full ledger is in
`paad/test-roadmap/test-suite-analysis.md`. In plain words: a *boundary* stand-in
replaces a genuine external program or OS edge; a *scaffold* stand-in exists
only because the code is hard to test as written and names the refactor that
would retire it; *data* is constructed input that is permanently correct.

## Phase 1: Activate the five dead sync tests

Tier:     integration
Catches:  state and PDB diverging after a sync; both-sides-changed sync
          losing the desktop note or failing to save the Palm conflict; a
          truncated note losing its full vault body after repeated Palm
          edits; a missing PDB with prior state not raising `SyncError`; a
          no-change sync rewriting the PDB or losing state/body consistency.
Produces: sync/test_sync.py
Branch:   feat/5-way-focus-alignment
Landed:   2026-12-27 05def1b (drop a state transition; negate a condition x3; flip a comparison)

The five module-level `test_*` functions at the bottom of `sync/test_sync.py`
are never collected by `unittest` (they also reference an undefined `self` and
call the `sync` module). Rewrite them as real methods on `SyncTests` using the
existing helpers, replace the reserved `All` category fixtures with a valid
category, and assert concrete outcomes: state keys and hashes match the
readable PDB notes; the conflict markdown file is present and state keeps the
desktop digest; the full long vault body survives repeated Palm edits; missing
PDB with state raises `SyncError` without touching the vault; and a second
no-change sync leaves PDB bytes/mtime unchanged. De-duplicate any case already
covered by a collected test by strengthening it to the missing assertion.

Doubles touched: temporary vault, PDB and state files — `data`.

## Phase 2: Sync-state manifest validation and round-trip

Tier:     integration
Catches: `load_state` accepting corrupt JSON, an unsupported version, a
          non-object `notes` field, a non-object per-note entry, or a
          non-object `pdb` field instead of raising the specific `SyncError`;
          a missing state file not producing an empty manifest; a valid
          manifest not surviving save/load round-trip.
Produces: sync/test_state.py
Branch:   feat/5-way-focus-alignment
Landed:

Add collected tests for every rejection branch of
`sync/palmsid_state.py:load_state`, asserting the exact `SyncError` message and
that the state file bytes are unchanged. Assert that a missing file returns
`{"version": 1, "notes": {}}`, that `save_state` followed by `load_state`
preserves an arbitrary valid manifest and its formatting invariants, and that
`empty_state` returns the versioned empty structure.

Doubles touched: temporary state files — `data`.

## Phase 3: PDB validation, packing and truncation boundaries

Tier:     integration
Catches: `validate_title`/`validate_body`/`validate_category` accepting NUL
          bytes, a title with no usable characters, or an empty/reserved
          (`All`)/overlong category; `Note.validate` and `Note.packed`
          accepting invalid title or body; `read_exact` silently slicing a
          negative offset or overrun; `truncate_body` mishandling a NUL body
          or the exact `BODY_MAX` boundary.
Produces: sync/test_pdb_codec.py
Branch:   feat/5-way-focus-alignment
Landed:

Call the public codec functions directly and assert exact errors and boundary
values: 80-byte title accepted / 81 rejected; 15-byte category accepted / 16
rejected; NUL in title/body rejected with the specific message; whitespace-only
or control-only title rejected as having no usable characters; reserved `All`
and empty category rejected; `Note.packed` rejects invalid title/body and
round-trips a valid note; `read_exact` rejects negative offset and
offset+size past the end; `truncate_body` accepts exactly `BODY_MAX` bytes,
marks one byte over, and rejects embedded NUL. Assertions pin exact returned
values and `SyncError` strings, not merely that an exception occurred.

Doubles touched: hand-built notes, strings and packed bytes — `data`.

## Phase 4: PDB container parsing and category/record-ID allocation

Tier:     integration
Catches: `read_pdb` accepting unsupported record-list layout, invalid record
          offsets, a legacy database carrying an AppInfo block, a truncated
          AppInfo block, or an invalid record length; a deleted record being
          read as a live note; `build_category_table` keeping duplicate or
          reserved labels, accepting an invalid/overlong note category, or
          silently running out of category slots; `build_app_info` assigning
          duplicate or wrapped category unique IDs; `allocate_record_ids`
          wrapping a UID to zero or duplicating an existing UID.
Produces: sync/test_pdb_layout.py
Branch:   feat/5-way-focus-alignment
Landed:

Construct valid PDB bytes with the production writer (or hand-built
header/AppInfo/record tables), mutate one field per case, and assert the exact
`SyncError` for: nonzero next-record-list/sort-info id, out-of-order/out-of-file
record offset, legacy header with AppInfo id, AppInfo id past end of file,
zero-length/aligned record range, and a deleted record being skipped (with its
metadata absent). Directly test `build_category_table` for duplicate/reserved
existing labels, invalid/overlong note categories, and a full 16-slot table;
test `build_app_info` for filling empty slots without reusing existing unique
IDs and for the 255→128 wraparound; test `allocate_record_ids` at 0xFFFFFF
wraparound and against colliding existing UIDs, asserting exact assigned IDs and
returned next seed.

Doubles touched: hand-built PDB bytes, AppInfo blocks and metadata tables —
`data`.

## Phase 5: Tombstone-only state preservation

Tier:     integration
Catches: a state entry carrying a tombstone with no live note on either side
          being dropped from the next state manifest, which can resurrect a
          deleted note or lose its tombstone tracking; a revived note keeping
          stale tombstone/baseline data instead of being treated as new.
Produces: sync/test_sync_tombstones.py
Branch:   feat/5-way-focus-alignment
Landed:

Seed a state manifest with a tombstone entry whose key is absent from both the
vault and the PDB; run `sync.sync` and assert the tombstone entry is preserved
field-for-field in the saved state, no vault note or trash artifact is created,
and the PDB bytes are unchanged. Add a second case where a note for a tombstoned
key reappears in the vault: assert it is imported as a live note and the
tombstone baseline is ignored. Assert the exact resulting state entries and
counts.

Doubles touched: temporary vault, PDB and state files — `data`.

## Phase 6: Vault write safety, trash cleanup and real temp-symlink tests

Tier:     integration
Catches: hidden directories such as `.trash` being scanned as vault notes;
          `source_text_for_note` raising on a missing or escaping path instead
          of returning `None`; a trash label escaping the trash directory; a
          trash creation error raising the raw `OSError` or incrementing
          `trash_writes`; a trash fdopen failure leaking the fd or leaving the
          partial file; `atomic_write` collision exhaustion, non-EEXIST open
          errors, or failed replace not raising `SyncError`/cleaning the temp
          file; the three pre-planted temp-symlink tests passing without ever
          creating the temporary filename the writer actually uses.
Produces: sync/test_vault.py, sync/test_sync.py
Branch:   feat/5-way-focus-alignment
Landed:

Add vault tests for `scan_vault` skipping a `.trash/PalmSid/*.md` note,
`source_text_for_note` returning `None` for no filename and for an escaping
symlink, and `write_trash_artifact` raising `SyncError("unsafe trash path...")`
for a `../` label and converting a non-EEXIST/ELOOP `os.open` failure into the
specific `SyncError` with `trash_writes == 0`. Exercise `write_trash_artifact`
with `os.fdopen` raising to assert the fd is closed and the partial file is
unlinked (currently that test targets `write_vault_note`/`atomic_write`
instead). Test `atomic_write` with `os.urandom` fixed plus `os.open`
raising `EEXIST`/`ELOOP` 16 times (name-collision `SyncError`), raising `EACCES`
(specific `SyncError`), and with `os.replace` raising (target untouched and temp
file removed). Fix the three pre-planted temporary-symlink tests in
`sync/test_sync.py` and `sync/test_vault.py` by patching the random hex source to
create the exact `.palmsid-tmp` symlink the writer tries first, then assert the
outside target is unchanged and a new temp name succeeds.

Doubles touched: temporary vaults, symlinks and trash files — `data`;
mocked time/os.urandom/os.open/os.fdopen/os.replace — `boundary` (OS and
randomness edge).

## Phase 7: Device wrapper error paths and real sync failure behavior

Tier:     integration
Catches: the device wrapper ignoring a failed or missing pilot-xfer fetch, a
          failed install, or a missing fetched database and still reporting
          success or overwriting the existing PDB; swallowing pilot-xfer
          output; the fake sync stand-ins letting wrapper failure behavior pass
          without running real sync; missing error/ok run-log entries or
          forwarded custom state/run-id values.
Produces: sync/test_sync_wrapper.py
Branch:   feat/5-way-focus-alignment
Landed:

Extend the fake `pilot-xfer` boundary script to print distinctive output and to
simulate fetch failure, install failure, and a missing fetched file. Add cases
asserting nonzero exit, unchanged existing PDB, the specific error log event,
and that pilot output appears in combined stdout/stderr. Cover missing
`pilot-xfer` on PATH and `--port` forwarding. Replace the FAKE_SYNC and
FAKE_FAILING_SYNC test-only scripts with the real in-process `palmsid_sync` path
(seed backup/vault files with real PDB/state data), asserting resulting custom
state path, shared run-id log events, PDB content changes on success, and
preservation on a real sync failure; keep only the external pilot-xfer script
as a permanent boundary double.

Doubles touched: fake `pilot-xfer` executable and PATH/env overrides —
`boundary`; temporary vault/backup/PDB/state/log files — `data`. The FAKE_SYNC
and FAKE_FAILING_SYNC `scaffold` doubles are retired by this phase.

## Phase 8: Sync CLI subprocess end-to-end round trip

Tier:     e2e
Catches: the real `sync/palmsid_sync.py` entry point exiting zero while writing
          no PDB or state, reporting success after losing a note body, or
          producing state that no longer matches the vault after an edit; CLI
          error paths returning success.
Produces: sync/test_cli_e2e.py
Branch:   feat/5-way-focus-alignment
Landed:

Drive `python3 sync/palmsid_sync.py --vault ... --pdb ... --state ...` as a
subprocess against a temporary vault seeded from a valid canonical-case-style
note, twice: first import, then after a body edit. Assert the exact exit code,
printed counts, the resulting PDB notes via `read_pdb`, state hashes/digests,
and vault file contents. Add a failure invocation (missing vault or malformed
state) asserting nonzero exit and no partial writes. No in-process mocks; the
subprocess is exercised for real.

Doubles touched: temporary vault/PDB/state files and canonical fixture input —
`data`; subprocess execution is real, not mocked.

## Phase 9: Host test strengthening

Tier:     unit
Catches: legacy DB migration skipping record-attribute/AppInfo-dirty checks;
          a search visitor leaking an open search database while reporting
          success; database identity returning wrong/zero values; find record
          matching always reporting position 0; navigation history corruption
          beyond the first popped entry; the other assertion-free, tautological
          and over-mocked host verdicts listed in the analysis.
Produces: tests/host/test_db.c, tests/host/test_find.c,
          tests/host/test_navstate.c, tests/host/test_navigation.c,
          tests/host/test_engine.c
Branch:   feat/5-way-focus-alignment
Landed:

Strengthen every weak host verdict in the host section of
`paad/test-roadmap/test-suite-analysis.md` in place, without changing the
Makefile. Assert exact identity values, migrated record attributes and header
flags; assert the search database open/close state observable through the
`fake_dm` boundary; assert concrete non-zero match positions and full history
contents after repeated pops; make navigation recorder fakes record and assert
the target/confirm/create/pushed-title arguments they currently ignore. Keep
existing behavior pinned; do not fix production code.

Doubles touched: existing `fake_dm`/`PalmOS.h` boundary shims and per-test
recorder globals/fixtures — `boundary`, `data`, and the existing
`PSDBFindByTitle` `scaffold` stubs (retirement deferred; see analysis).

## Phase 10: Characterize overlong wiki-link target truncation

Tier:     unit
Catches: any change in the current overlong-link behaviour that F1 records —
          81-character `[[...]]` targets being truncated to their first 80
          characters and accepted by the link parser/follower APIs.
Produces: tests/host/test_engine.c
Branch:   feat/5-way-focus-alignment
Landed:

Add host tests pinning F1's current behavior for 81-character link targets
across `PSEngCollectLinks`, `PSEngCollectLinkSpans`, `PSEngLinkAtPosition`,
`PSEngLinkSpanTarget`, and `PSEngLinkSpanAtSelection`: assert each accepts the
link and returns exactly the first 80 characters (and the 80-character boundary
itself is accepted unchanged). These tests lock in the current truncation;
when F1 is fixed to reject overlong targets, they should go red and be
deliberately updated. See `paad/test-roadmap/test-roadmap-findings.md` F1.

Doubles touched: host Palm runtime string shims and literal link strings —
`boundary`, `data`.

## Phase 11: Tooling layout validator comment, error and negative cases

Tier:     unit
Catches: the C comment stripper treating `//` or `/*` inside quoted header
          strings as comments or mishandling escaped quotes; the integer
          expression parser accepting booleans/syntax errors or rejecting
          unary operators; malformed form geometry accepted; missing-object
          failures unreported; broken resource layouts (off-screen, overlap,
          bottom margin, missing forms, duplicate menu shortcuts, wrong
          geometry/MAXCHARS/VISIBLEITEMS) passing the build gate.
Produces: tools/test_check_layout.py
Branch:   feat/5-way-focus-alignment
Landed:

Extend the existing tests for the uncovered branches of
`tools/check_layout.py`: `_strip_c_comments` with quotes containing comment
markers and escaped quotes; `_parse_integer_expression` with unary `+`/`-`/`~`,
bad syntax, boolean literals and unknown nodes; `parse_forms` with bad FORM
geometry; `find_object`/`require` failure messages; and table-driven negative
`app.rcp`/`app.h` fixtures asserting the specific `SystemExit` message for each
`check_form`/`check_main`/`check_note`/`check_menus` invariant (offscreen,
empty rect, bottom margin, overlap, wrong form rect, missing NONUSABLE/
POPUPLIST, scrollbar/button/separator/MAXCHARS, missing required form, duplicate
shortcut, missing MenuNewLinkPlaceholder). Strengthen the current valid-repo
test so it asserts the successful call returns and pair it with negative cases
proving the checks actually execute.

Doubles touched: temporary repo trees and inline resource/header text — `data`;
existing `mock.patch.object(check_layout, "__file__")` `scaffold` remains
(test debt; retire by parameterizing `main(root)` only if production code is
later changed deliberately).

## Phase 12: Tooling SDK discovery real-directory and CLI tests

Tier:     unit
Catches: SDK discovery skipping a provider or changing precedence; an invalid
          directory being accepted as an SDK; `palmdev-prep` or compiler output
          parsing failing/wrapping incorrectly; subprocess failure paths
          producing a false SDK; `_which` PATH fallback wrong; CLI accepting
          bad arguments or exiting zero without an SDK.
Produces: tools/test_find_palmos_sdk.py
Branch:   feat/5-way-focus-alignment
Landed:

Replace the same-module mocks of `is_sdk` and the discovery providers with real
temporary SDK directory trees (`include/PalmOS.h` + `lib/m68k-palmos-coff`):
test valid/invalid compiler roots, known-dir fallback ignoring non-`sdk-*`
entries, `palmdev-prep` precedence with both valid and invalid configured
paths, compiler search-list parsing including non-search lines, and provider
failure/empty results. Use a fake executable boundary double for the external
`palmdev-prep`/compiler commands. Test `_which`'s PATH fallback and CLI
`main([...])` for `--cc`, invalid arguments (`SystemExit` with usage), found
SDK (prints absolute path, returns 0), and not found (returns 1).

Doubles touched: temporary SDK directories — `data`; fake external compiler and
`palmdev-prep` commands / `shutil.which` — `boundary`.

## Phase 13: Release workflow guard tests

Tier:     unit
Catches: the release workflow publishing without running the test job or
          requiring it (`needs: test`), tagging a mismatched VERSION, dropping
          the launcher `tver` ID 1000 check, omitting the PRC checksum, or
          dropping the Python package smoke install while the current
          substring tests stay green.
Produces: tools/test_release_workflow.py
Branch:   feat/5-way-focus-alignment
Landed:

Strengthen the workflow contract tests so each assertion is scoped to the
relevant job/step block rather than satisfied by any matching text earlier in
the file: assert the test job runs `make test`, `make sync-test`, and
`python3 tools/check_layout.py`; assert the release job has `needs: test` and
tag trigger `v*`; assert the tag/VERSION guard compares `VERSION` with the tag,
the VERSION resource ID 1000 check, checksum generation and upload of both PRC
and checksum; and assert the wheel/sdist smoke install steps remain. Add a
negative self-check (mutated workflow fixture) proving the section parser fails
when a required job/step is absent.

Doubles touched: workflow text and the existing source-inspector helpers —
`scaffold` test debt; mutate a temp copy for negative cases (`data`).

## Phase 14: Repair vacuously passing tooling contract checks

Tier:     unit
Catches: contract tests that pass when the expected function or branch text
          disappears (empty source slices or token scans) or when a guard
          expression is inverted, silently letting forbidden app-global access
          or broken guards through.
Produces: tools/test_find_db_contract.py and the other
          `tools/test_*_contract.py` files named by the assertion-free and
          happy-path verdicts in the tooling sections of
          `paad/test-roadmap/test-suite-analysis.md`
Branch:   feat/5-way-focus-alignment
Landed:

Fix the assertion-free and happy-path-only verdicts not covered by Phases
11–13. For `tools/test_find_db_contract.py`, assert the Find/GoTo branch
markers are found before slicing and assert the complete yield predicate (or
delete the duplicate token check in favor of the existing compiled host test);
ensure forbidden-token scans fail if the target function/branch is missing.
Apply the same repair to the listed assertion-free/happy-path contract tests,
asserting exact expressions or using compiled host tests where behavior already
exists. Do not attempt the 107 snapshot-only source-inspection verdicts here;
they stay recorded as deferred `scaffold` debt.

Doubles touched: source-text extractors/micro-parsers — existing `scaffold`
test debt, unchanged in scope.

## Phase 15: Icon generator file-encoder tests

Tier:     unit
Catches: PBM/BMP/PPM writer regressions producing wrong headers, pixel order,
row padding, or palette values, or `main` failing to write all six icon files,
while the committed-asset checks still compare only the generator grids.
Produces: tools/test_generate_palmsid_icons.py
Branch:   feat/5-way-focus-alignment
Landed:

Test `write_pbm`, `write_1bpp_bmp`, `write_ppm`, and `main` into temporary
directories: assert exact P1/P6 text headers and pixel encoding, BMP header
fields/row order/palette, colour palette bytes, row-width assertion failure, and
that `main` writes all six expected files with non-empty content (patch the
module output directory for the call). Do not regenerate or modify committed
icon assets.

Doubles touched: temporary output directories and small ASCII/colour grids —
`data`; patched output-dir global for `main` — `scaffold` (retire by adding an
output-directory parameter to `main` only if production code is later changed
deliberately).

## End-of-suite note

Before merging the accumulated test branch, run `make test`, `make sync-test`,
the three tier commands above, and ask for a fresh code review of the
accumulated test changes.
