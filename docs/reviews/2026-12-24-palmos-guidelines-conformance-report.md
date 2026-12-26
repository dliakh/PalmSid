# Palm OS Guidelines Conformance Report — 2026-12-24

**Project:** PalmSid v0.4.0 (Palm OS 3.5 note-taking app + Obsidian sync)
**Audit scope:** device app UI and internals vs official PalmSource guidelines
**Checklist:** [`palmos-guidelines-checklist.md`](palmos-guidelines-checklist.md) (46 rules, sections A–G)
**Branch:** `docs/palmos-guidelines-checklist`

## Method

1. Fetched the authoritative PalmSource documents (UI Guidelines 2003,
   Zen of Palm 2003, Programmers Companion Vol 1 2004, API Reference 68K
   2004, Developing Palm OS 3.0 Applications Pt 1–3 1998) from
   `github.com/discatte/palm-development-docs` into
   `docs/reference/palmos-guidelines/` (gitignored — copyrighted).
2. Derived a 46-rule checklist, each rule tagged `static` or `emulator`
   (A7 was added on 2026-12-25 from a user report — see *Open items*).
3. Resolved every static rule by reading `src/`, `app.rcp`, the Makefile,
   and the **built artifacts** (`out/`), including binary-level verification
   of compiled resources (`tFRM`, `tAIS`, `tver`, `Talt`).
4. Built in the pinned CI toolchain image
   (`tomari/prc-tools-remix`, `PALMOS_SDK=/opt/palmdev/sdk-3.5`) — the
   native m68k toolchain is not installed on the audit machine.
5. Ran a controlled PilRC experiment to establish ground truth for field
   attribute bits (see C2 below).
6. Pinned mechanically checkable rules as contract tests in
   `tools/test_guidelines_contract.py` (31 tests as of v0.6.0).
7. Emulator pass on 2026-12-25: POSE64 0.9.1 with a Palm III Palm OS 3.5
   ROM (160×160 monochrome), driven over the ReControl TCP protocol
   (`screenshot`, `ui`, `tap`, `install`, `launch`). Walked D4, F10, F11,
   G2 and visually confirmed A5 and B4. Screenshots in
   `docs/reviews/screenshots/`.

**Emulator pass performed:** see step 7. No rule is left `CHECK`.

## Results

| Section | Rules | PASS | FIXED | FAIL (open) | CHECK | N/A |
|---|---|---|---|---|---|---|
| A. Fitting In | 7 | 4 | 3 (A3, A5, A7) | 0 | 0 | 0 |
| B. Forms/dialogs | 7 | 6 | 1 (B4) | 0 | 0 | 0 |
| C. Menus/commands | 5 | 4 | 1 (C2) | 0 | 0 | 0 |
| D. Lists/fields | 4 | 4 | 0 | 0 | 0 | 0 |
| E. Scrolling | 6 | 6 | 0 | 0 | 0 | 0 |
| F. Internals | 12 | 11 | 0 | 0 | 0 | 1 (F6) |
| G. Design principles | 5 | 4 | 0 | 0 | 0 | 1 (G4) |
| **Total** | **46** | **39** | **5** | **0** | **0** | **2** |

*(F9 reworded during the audit — see below.)*

## Defects found and fixed on this branch

### A3 — Version string resource had the wrong ID (FIXED)

*Rule:* "The Launcher displays a version string from each application's
**tver resource, ID 1000**. This short string (usually 3 to 6 characters)
is displayed in the 'Info' dialog." — Developing Palm OS 3.0 Applications
Pt 2 (1998), "Application Launcher", p. 71.

*Defect:* `Makefile` generated `VERSION ID 1 "0.4.0"` → `tver0001.bin`.
The Launcher looks for ID 1000, so PalmSid's version would never appear in
the Info dialog.

*Fix:* `Makefile` now emits `VERSION ID 1000`. Rebuild verified:
`tver03e8.bin` (0x03E8 = 1000) packed into `PalmSid.prc`. String length 5
✓ within 3–6. Pinned by
`tools/test_guidelines_contract.py::test_version_resource_uses_launcher_id_1000`.

*Note:* a stale `out/version.rcp` survives a Makefile-only change because
`make` tracks the `VERSION` file, not the recipe — delete `out/version.rcp`
(or `make clean`) when changing the recipe.

### C2 — Graffiti auto-shift disabled in both editable fields (FIXED)

*Rule:* "Turn on the auto-shift attribute for all editable text fields
unless the field should not accept any uppercase letters." — UI Guidelines
(2003), p. 132, "Enable Auto-Shifting for Most Text Fields".

*Defect:* neither `NoteTitleField` nor `NoteBodyField` had the autoShift
attribute; no code set field attributes either. Graffiti auto-capitalization
would not work while writing notes.

*Verification method:* the PilRC v1.3 manual documents no auto-shift
keyword, so a controlled experiment was run with the toolchain's PilRC
v3.2: two identical forms, one field with `AUTOSHIFT`, one without. The
keyword is accepted by v3.2 and flips exactly bit 0x08 of the field's
attribute byte pair in the compiled `tFRM`. Pre-fix PalmSid fields decoded
as `b2 00` (title) / `a2 04` (body) — bit absent; control with `AUTOSHIFT`
decoded `a2 0c`. (Cross-checks: bit 0x10 = singleLine, 0x04 = hasScrollBar.)

*Fix:* `AUTOSHIFT` added to both editable `FIELD` lines (`app.rcp:50-51`).
Rebuild verified `b2 08` / `a2 0c`. `MainCountField` is NONEDITABLE →
exempt per the rule. Pinned by
`test_editable_fields_enable_autoshift`.

### A5 — No application icon (FIXED)

*Rule:* "A large icon of type tAIB, with an ID of 1000 … 22 × 22 pixels …
A smaller icon, also of type tAIB, with an ID of 1001 … 15 × 9 pixels" —
Programmer's Companion Vol 1, "Application Launcher".

*Defect:* `app.rcp` had no icon section and the build produced no `tAIB`
resources, so the Launcher showed a generic icon.

*Fix:* `ICONFAMILYEX` and `SMALLICONFAMILYEX` blocks in `app.rcp` embed
the 1-bit artwork from `resources/icons/` (`icon_lg_1bpp`, `icon_sm_1bpp`),
generated by `tools/generate_palmsid_icons.py`. Rebuild verified in
`PalmSid.prc`: `tAIB` ID 1000 = 22×22, rowBytes 4, pixelSize 1, version 1;
`tAIB` ID 1001 = 15×9, rowBytes 2.

*Toolchain note:* PilRC v3.2 as shipped in the pinned image mis-reads
`BITMAPINFOHEADER` on 64-bit hosts (`long biWidth/biHeight` in a packed
struct) and rejects every BMP with "Bitmap not monochrome, 16, 256, 16bit,
24bit or 32bit color". The same defect is fixed upstream in MacPorts
`palm/pilrc/files/64bit.diff`. Worked around by feeding PilRC the netpbm
`.pbm` form of the same pixels (its PBM reader is text-based and immune);
the `.bmp` artwork is kept and a test pins that both encodings agree.

### B4 — About is not the standard About box (FIXED)

*Rule:* UI Guidelines ch. 3 "About Dialogs" (p. 67, Table 3.6): standard
156×156 About box at (2,2), title "About <app>", copyright + version,
centered OK, no Cancel, reachable from the **Options** menu.

*Defect:* `AlertAbout` was a one-line INFORMATION alert raised from the
**Note** pulldown.

*Fix:* `AboutForm AT (2 2 156 156)` with title "About PalmSid", version,
licence (CC0 1.0) and support fields, and a single centered OK button at
(51,136,54,13) — no Cancel. `AlertAbout` removed (17 `Talt` resources now);
`PSShowAboutDialog` uses the `FrmInitForm`/`FrmDoDialog`/`FrmDeleteForm`
pattern and reactivates the previously active form; the command moved to a
new **Options** pulldown. The version line is read at runtime from the same `tver` ID 1000
resource the Launcher shows (`PS_TVER_ID`), so the two cannot diverge.
`tools/check_layout.py` gained an explicit dialog geometry table
(`DIALOG_FORM_RECTS`) rather than relaxing the full-screen rule.

### F11 — Crash on app switch after viewing About (FIXED)

*Found by:* the 2026-12-25 emulator pass. After opening and dismissing the
About dialog, switching to the Launcher raised
`SysFatalAlert "MemoryMgrNew.c, Line:3970, Invalid handle"` while the OS
called `MemHandleLock`, and the device stayed `blocked_on_ui`.

*Cause:* `PSBuildAboutVersion` read the version with `DmGetResource` and
released the handle with `MemHandleFree`. API Reference, `DmGetResource`:
"The application should call DmReleaseResource() as soon as it finishes
accessing the resource data." Freeing the resource chunk corrupted the
app's resource database, which the OS touched on the next app switch.

*Fix:* `DmReleaseResource(versionH)` (`lifecycle.c`). Re-tested on the
emulator: About → OK → Launcher now stays `running`; ten launch/stop
cycles produce no alert and the same main-form screen CRC (`718b1e29`).
Pinned by `tools/test_guidelines_contract.py::ResourceHandleContractTests`
(every `DmGetResource` user must call `DmReleaseResource` and must not
call `MemHandleFree`).

## Open items

**A7** — app state persistence — was open at audit time and was implemented/fixed in v0.6.0 (preferences, flush/restore, `FrmSaveAllForms`, `sysAppLaunchCmdSaveData`, fresh-note cleanup, cursor/history persistence; host/contract tests plus physical testing).

Guideline basis: UI Guidelines ch. 2 pp. 39–40 ("return to the place the
user exited last"; "If the user has been editing data, save the data before
the user exits the form") and ch. 3 pp. 47–48 ("restore the edit form and
restore the record"; validate only on Done); Programmer's Companion ch. 2
pp. 28–29 (stop routine saves state); API Reference `sysAppLaunchCmdSaveData`.

Research, design sketch and acceptance tests:
[`docs/plans/2026-12-25-app-state-persistence.md`](../plans/2026-12-25-app-state-persistence.md).

Everything is closed: 39 `PASS`, 5 `FIXED` (A3, C2, A5, B4, A7), 2 `N/A`.
The 2026-12-25 emulator pass closed D4, F10, F11 and G2 and visually
confirmed the A5 Launcher icon and the B4 About dialog.

## Documented deviations (PASS with notes)

- **B7 button placement:** all button rows sit at the bottom edge ✓; the
  modeless `NoteForm` is left-aligned at x=2 (guideline pixel 1 — 1 px
  inset, cosmetic); modal `LinkForm`/`InsertLinkForm` use symmetric 18 px
  margins vs the 4 px guidance (Fig 4.6, p. 79) — the rule's intent
  (borders must not blend with form borders) is satisfied.
- **F9 wording corrected:** the original rule referenced
  `appEnterAppPauseEvent`, which does not exist in the Palm OS 3.5-era API
  (API Reference checked; only `SndStreamPause` exists). The substantive
  rule — standard event chain, no blocking, OS-dispatched modal dialogs,
  documented `launchChr` enqueue pattern — is met (F1/F2, `noteform.c:429`/
  `:546`, Pt 2 Listing 1.13).
- **F12 encoding:** ASCII-only case folding in `find.c`; full CP1252/
  worldwide support is a tracked future milestone
  (`docs/plans/2026-12-22-palm-codepage-encoding-future-milestone.md`).

## Verified-strength highlights

- **Event chain** exactly per API Reference (`PSEventLoop`), terminates on
  `appStopEvent`; pinned by contract test.
- **Global Find/GoTo** fully implemented with system cooperation
  (`EvtSysEventAvail` polling, `more` flag, prefix-only case-folded
  word-boundary matching, both GoTo launch modes).
- **All 17 alerts** are system `Talt` alert resources with correct
  icon-class words (0/1/3), raised only via `FrmAlert`/`FrmCustomAlert`
  with resource-defined IDs; destructive actions confirmed.
- **Memory discipline** in `db.c`: lock/unlock paired and NULL-checked,
  `MemHandleFree` on every error path, `Dm*` errors propagated; resource
  handles released with `DmReleaseResource` (`lifecycle.c`).
- **Emulator pass (2026-12-25)**: POSE64 0.9.1 + Palm III Palm OS 3.5
  ROM. Launcher shows the generated 22×22 icon (exact 484/484 pixel
  match), About is the standard 156×156 dialog with the live `tver`
  version, list/note forms lay out cleanly, ten launch/stop cycles are
  stable. Screenshots in `docs/reviews/screenshots/`.
- **Scrolling**: full-screenful clamping (`count - visible`), scrollbar
  repeat tracking, hardware-key scrolling, hidden-when-fits — all covered
  by `tools/test_scroll_contract.py` + the new contract test.

## Recommended next steps

1. Merge/rebase this branch onto `master` (v0.5.0) and open the PR.
2. A7 (app state persistence) was implemented in v0.6.0 — see
   `docs/plans/2026-12-25-app-state-persistence.md` and
   `docs/superpowers/plans/2026-12-25-app-state-persistence.md`.
3. Optional: add beaming for individual notes (F10 is currently a
documented limitation), and CP1252/worldwide encoding (F12).