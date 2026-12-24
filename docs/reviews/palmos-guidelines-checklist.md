# Palm OS Guidelines Conformance Checklist

Audits PalmSid (device app + internals) against the official Palm OS
design guidelines. Status legend:

- `PASS` — verified conformant (evidence cited)
- `FAIL` — non-conformant, open (evidence cited)
- `FIXED` — `FAIL` found during the audit; fix applied and verified on
  this branch (see `docs/reviews/2026-12-24-palmos-guidelines-conformance-report.md`)
- `CHECK` — not yet verified; method noted
- `N/A` — rule does not apply to PalmSid

## Sources

Authoritative documents (copyright PalmSource; kept locally under
`docs/reference/palmos-guidelines/`, gitignored):

| Doc | Year | Used for |
|---|---|---|
| Palm OS User Interface Guidelines | 2003 | UI rules (chapters: Fitting In, Forms, Executing Commands, Presenting Options, Displaying Information, Scrolling) |
| Zen of Palm: Designing Products for Palm OS | 2003 | Design principles |
| Developing Palm OS 3.0 Applications, Pt 1–3 | 1998 | Era-appropriate API practices (target is OS 3.5) |
| Palm OS Programmers Companion, Vol 1 | 2004 | Programming practices |
| Palm OS API Reference (68K) | 2004 | Hard API requirements (Find, GoTo, event chain) |

Verification methods: **static** = code/resource inspection (can become a
contract test in `tools/`); **emulator** = manual run via `make emulate`.

Static pass completed 2026-12-24. Emulator pass still blocked (no
`pose64`/ROM on this machine — see report for options).

## A. Fitting In — launcher integration (UI Guidelines ch. 2)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| A1 | App launches quickly; no heavy work at launch | static | `PASS` | `lifecycle.c` `PSStartApplication` only opens DB and resets state |
| A2 | No Exit command or Exit menu item; user exits via Home/icon | static | `PASS` | `app.rcp` menus contain only Note + Edit pulldowns; pinned by `tools/test_guidelines_contract.py` |
| A3 | Version string resource: `tver` **ID 1000**, 3–6 chars, shown in Launcher Info | static | `FIXED` | Dev. Palm OS 3.0 Pt 2 ("Application Launcher", p. 71): "The Launcher displays a version string from each application's tver resource, ID 1000." `Makefile` emitted `VERSION ID 1` → Launcher would never show the version. Fixed to `ID 1000`; rebuild produces `tver03e8.bin`. String `0.4.0` = 5 chars ✓ (within 3–6). Pinned by contract test |
| A4 | Default application category set in app resource | static | `PASS` | `CATEGORIES ID 1000 "Unfiled"` (`app.rcp:1`) → `tAIS03e8.bin` = 23 bytes = 16 NUL-terminated strings with "Unfiled" first — matches the 16-entry string-list requirement for `CategoryInitialize` (`db.c:305`). Install-time launcher category defaults to Unfiled |
| A5 | Application icon supplied (icon family + `tAIB` ID 1001 for Launcher list mode) | static | `FAIL` (open) | No icon at all: no `ICON`/`ICONFAMILY`/`SMALLICON` section in `app.rcp` (PilRC v3.2 supports these keywords — verified in the compiler's token table), no icon-family or `tAIB` resources in `out/` (Pt 2 p. 70–71: list-mode icon = `tAIB` ID 1001). The 18 `Talt*` files in `out/` are **alerts**, not icons. Launcher shows a generic icon. Needs icon artwork — open issue |
| A6 | App name/title conventions ("PalmSid") | static | `PASS` | Title bar `TITLE "PalmSid"` in `app.rcp` |

## B. Forms and dialogs (UI Guidelines ch. 3)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| B1 | Use modal forms sparingly; standard picker pattern for choices | static | `PASS` | `LinkForm`/`InsertLinkForm` follow the list+OK/Cancel picker pattern |
| B2 | All alerts use system alert resources (INFO/QUESTION/… styles), not custom dialogs | static | `PASS` | 18 `ALERT` blocks in `app.rcp` compile to 18 `Talt` resources (`Talt26d7–26e8`) — API Reference: "Alert dialog— Alert Resource (Talt)". Icon-class words verified: 0=INFORMATION, 1=CONFIRMATION, 3=ERROR; button counts match declarations; every raise site uses `FrmAlert`/`FrmCustomAlert` with a resource-defined ID; `alerts.c` maps `Err` → alert. No hand-rolled dialogs. Pinned by contract test |
| B3 | Confirm destructive actions | static | `PASS` | `AlertDeleteConfirm` checked before delete in `mainform.c:252` and `noteform.c:253` |
| B4 | About dialog: standard About box, title "About <app>", 156×156 at (2,2), centered OK, no Cancel, contains copyright/version; accessible from Options menu on main form | static | `FAIL` (open — decision needed) | `AlertAbout` is a one-line INFORMATION alert ("PalmSid - wikilink notes for Palm OS.") raised via `FrmAlert` (`lifecycle.c:48`) from the **Note** menu, not the **Options** menu; no copyright/version per UI Guidelines ch. 3 "About Dialogs" (p. 67). Decide: adopt standard About dialog or document deliberate deviation |
| B5 | No progress dialogs shown more than a few seconds | static | `PASS` | No progress dialogs used; operations are record-sized |
| B6 | Set field focus when a data-entry form appears | static | `PASS` | `FrmSetFocus` called in `noteform.c` (×4), `notesession.c` |
| B7 | Buttons at bottom of form; modeless → left edge; modal → ≥4 px clearance | static | `PASS` (deviation noted) | All button rows at the bottom (`y=146 h=13` → bottom edge 159) ✓. `NoteForm` (modeless) left-aligned at x=2 (spec pixel 1; 1 px inset — cosmetic). `LinkForm`/`InsertLinkForm` are modal (`FrmDoDialog`, `noteform.c:308`/`:210`) with symmetric 18 px margins vs the 4 px guidance (Fig 4.6, p. 79) — intent (borders can't blend) met, exact spec not. Widths 42/52/54 ≥ 36 px recommended ✓ |

## C. Executing commands — menus (UI Guidelines ch. 4)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| C1 | Edit menu (Undo/Cut/Copy/Paste/Select All) required when a form has text fields | static | `PASS` | `AppMenu` Edit pulldown in `app.rcp`; handled in `lifecycle.c` `PSAppHandleEvent`; pinned by contract test |
| C2 | Auto-shift enabled for editable text fields | static | `FIXED` | UI Guidelines p. 132 "Enable Auto-Shifting for Most Text Fields". Controlled PilRC v3.2 experiment: the `AUTOSHIFT` keyword (undocumented in the PilRC v1.3 manual; present in v3.2) sets bit 0x08 of the field attribute byte. Pre-fix: `NoteTitleField`=`b2 00`, `NoteBodyField`=`a2 04` → auto-shift **off** (no Graffiti auto-capitalization). Fixed: `AUTOSHIFT` added to both editable fields (`app.rcp:46-47`); rebuild verifies `b2 08`/`a2 0c`. `MainCountField` is NONEDITABLE → exempt. Pinned by contract test |
| C3 | Graffiti state indicator shown on forms with editable fields | static | `PASS` | `GRAFFITISTATEINDICATOR` in `NoteForm` and `InsertLinkForm` |
| C4 | Menu commands not duplicated across menus; standard shortcuts used | static | `PASS` | Shortcuts P/L/D/A (Note) + U/X/C/V/S (Edit) all unique; U/X/C/V/S match the standard Palm edit set; no cross-menu duplication |
| C5 | Selector/popup trigger for category uses standard right-side pattern | static | `PASS` | `POPUTRIGGER … RIGHTANCHOR` + hidden list in `MainForm`; `SELECTORTRIGGER RIGHTANCHOR` in `NoteForm` |

## D. Displaying information — lists and fields (UI Guidelines ch. 5–6)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| D1 | Use system list control for note lists (not hand-drawn rows) | static | `PASS` | `LIST` controls `MainNoteList`, `LinkList`, `InsertLinkList` |
| D2 | Choose lists over tables where appropriate | static | `PASS` | Single-column title lists; no tables used |
| D3 | System fonts used for text | static | `PASS` | `out/pilrc.log` is exhaustive (tAIS, MBAR, 4×tFRM, 18×Talt, tver): no font resources; no `FldSetFont`/custom-font usage in `src/` → system fonts only |
| D4 | Non-editable count field labeled clearly / no overcrowding | emulator | `CHECK` | `MainCountField` NONEDITABLE at bottom; visual check on emulator |

## E. Scrolling (UI Guidelines ch. 7)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| E1 | Scroll element (bar or buttons) always visible when scrollable | static | `PASS` | `MainListScrollBar`, `NoteBodyScrollBar` in `app.rcp` |
| E2 | Scroll buttons track stylus during thumb drags | static | `PASS` | `SclHandleEvent` re-entry on repeat events (`mainform.c:332`, `noteform.c:452`); covered by `tools/test_scroll_contract.py` |
| E3 | Scroll to always show a full screenful at end of data | static | `PASS` | `PSMainMaxTop` (`mainform.c:35`) returns `gListCount - visible`, so the top item clamps such that the last screenful is always full; `SclSetScrollBar(bar, top, 0, count-visible, visible)` is the standard convention. Pinned by contract test |
| E4 | Scrollbar hidden when content fits; arrows/track work on long notes | static | `PASS` | v0.2.4 CHANGELOG; line-based body scrolling; `tools/test_scroll_contract.py` |
| E5 | Hardware Up/Down/Page Up/Page Down keys scroll | static | `PASS` | `keyDownEvent` handling for `vchrPageUp/Down`, `chrUp/DownArrow` in `mainform.c:302`, `noteform.c:413` |
| E6 | Never rely solely on hard keys — visible scroll element required | static | `PASS` | See E1 |

## F. Internals — system integration (API Reference / Companion)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| F1 | Event loop order: `EvtGetEvent` → `SysHandleEvent` → `MenuHandleEvent` → app handler → `FrmDispatchEvent` | static | `PASS` | `lifecycle.c` `PSEventLoop` follows exactly this chain; pinned by contract test |
| F2 | Loop terminates on `appStopEvent`; state saved/closed on stop | static | `PASS` | `while (event.eType != appStopEvent)`; `PSStopApplication` closes forms/DB; pinned by contract test |
| F3 | Global Find: handle `sysAppLaunchCmdFind`; prefix-only, case-insensitive, per-word matching; report matches via `FindSaveMatch` | static | `PASS` | `lifecycle.c` `PSSearch`/`PSSearchVisit` use `FindDrawHeader`/`FindSaveMatch`/`FindGetLineBounds`; `find.c` `PSFindWordInField` requires word-start boundary + case-folded prefix compare (matches guideline example: "the" matches "Then", not "Lathe") |
| F4 | Find cooperates with system: checks `EvtSysEventAvail`, sets `more` flag | static | `PASS` | `PSSearchVisit` checks `EvtSysEventAvail(true)` every 16 records |
| F5 | GoTo: handle `sysAppLaunchCmdGoTo` (both launch modes), restore record + match position | static | `PASS` | `lifecycle.c` `PSGoToRecord` handles NewGlobals and warm-launch, validates dbID/cardNo/uniqueID, replays `frmGotoEvent` with match fields |
| F6 | Private records excluded from Find | static | `N/A` | PalmSid has no private-record concept |
| F7 | App info block: creator `PlmS`, unique type, version, app flags | static | `PASS` | `APP_CREATOR := PlmS` (valid 4-char) in Makefile, pinned by contract test; `tAIS` 16-entry string list ✓ (A4); DB header version = `PS_DB_SCHEMA_CURRENT` via `DmSetDatabaseInfo` (`db.c:325-327`) — correct schema-version usage; user-visible version via `tver` ID 1000 (fixed, see A3) |
| F8 | Database access via Dm\* APIs with proper error handling | static | `PASS` | `db.c`: `MemHandleLock`/`Unlock` paired and NULL-checked (`PSDBWriteRecord`, `db.c:36-63`); `MemHandleFree` on every error path (`db.c:300`, `:320`, `:329`); `Dm*` errors propagated to callers; category app-info handle released |
| F9 | App doesn't block system events; modal dialogs use standard dispatch | static | `PASS` (wording corrected) | Original wording referenced `appEnterAppPauseEvent`, which **does not exist** in the Palm OS 3.5-era API (API Reference checked — only `SndStreamPause`). Real rule: standard event chain (F1), loop exits on `appStopEvent` (F2); modal dialogs via `FrmDoDialog` (OS-dispatched, `noteform.c:210`/`:308`); `EvtAddEventToQueue` used only to enqueue `launchChr` — the documented pattern (Pt 2, Listing 1.13). No custom event loops |
| F10 | Beaming of records works or is deliberately unsupported | emulator | `CHECK` | Custom binary record format — test beam of a note between devices; document decision if broken |
| F11 | Memory: no leaks across launch/stop cycles; heap checked in emulator debug build | emulator | `CHECK` | Run with MemTune/palm-dlmalloc debug if available |
| F12 | Worldwide compatibility (character encoding) | static | `PASS` (documented deviation) | `find.c` does ASCII-only case folding; full CP1252/worldwide support is a tracked future milestone (`docs/plans/2026-12-22-palm-codepage-encoding-future-milestone.md`) |

## G. Design principles (Zen of Palm / UI Guidelines ch. 1)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| G1 | Fast and simple; single-purpose | static | `PASS` | Note-taking only; ~3,400 lines C total |
| G2 | Don't overcrowd the screen | emulator | `CHECK` | Visual pass on emulator |
| G3 | Don't duplicate desktop concepts; integrate with HotSync | static | `PASS` | PDB + Obsidian two-way sync is the desktop bridge |
| G4 | Respect user preferences (date/number formats) | static | `N/A` | App displays no dates/times/numbers requiring format prefs |
| G5 | Allow system messages (beep, alerts) | static | `PASS` | Nothing suppresses system feedback; no `VolBeep` usage (guidelines do not require beeps); alerts provide confirmations |

## Verification plan

1. **Static pass** (this doc): ✅ complete 2026-12-24 — every `CHECK`
   resolved by reading `src/`, `app.rcp`, the build output, and the
   reference docs. Two defects found and fixed (A3, C2); two open (A5, B4).
2. **Contract tests**: ✅ `tools/test_guidelines_contract.py` pins F1/F2
   (event chain), B2 (alerts-via-system-resources), C1 (Edit menu), A2
   (no Exit), A3 (tver ID 1000), C2 (AUTOSHIFT on editable fields), E3
   (full-screenful clamping), F7 (creator code). 9 tests, all passing.
3. **Emulator pass**: outstanding — `make emulate ROM_IMAGE=...`; walk
   A5 (visual), B4, D4, F10/F11, G2; capture screenshots as evidence.
   Blocked on this machine: no `pose64` and no ROM image (proprietary
   dumps). Options in the conformance report.
4. **Report**: ✅ `docs/reviews/2026-12-24-palmos-guidelines-conformance-report.md`.

## Findings summary

- **A3 — tver resource ID** (FIXED): Makefile emitted `VERSION ID 1`; the
  Launcher reads ID 1000. One-line fix applied + contract test.
- **C2 — Graffiti auto-shift** (FIXED): editable fields lacked the
  autoShift attribute bit; `AUTOSHIFT` added to both. Verified in rebuilt
  binaries + contract test.
- **A5 — no application icon** (OPEN): needs icon artwork (`ICON`/
  `ICONFAMILY` + `tAIB` 1001). Launcher currently shows a generic icon.
- **B4 — non-standard About** (OPEN, decision): one-line alert in the Note
  menu vs the standard About box from an Options menu. Adopt or document.
- **B7 — button margins** (PASS, deviation noted): 1 px inset on the
  modeless form; 18 px (vs 4 px guidance) symmetric margins on modal forms.
- Everything integration-critical (event chain, Find, GoTo, menus,
  scrolling, alerts, destructive-action confirmation, memory discipline)
  is conformant — the app follows the platform conventions closely.