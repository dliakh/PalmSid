# Palm OS Guidelines Conformance Checklist

Audits PalmSid (device app + internals) against the official Palm OS
design guidelines. Status legend:

- `PASS` — verified conformant (evidence cited)
- `FAIL` — non-conformant (evidence cited)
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

## A. Fitting In — launcher integration (UI Guidelines ch. 2)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| A1 | App launches quickly; no heavy work at launch | static | `PASS` | `lifecycle.c` `PSStartApplication` only opens DB and resets state |
| A2 | No Exit command or Exit menu item; user exits via Home/icon | static | `PASS` | `app.rcp` menus contain only Note + Edit pulldowns |
| A3 | Version string in resource file, format `major.minor` (shown in Launcher Info) | static | `CHECK` | `VERSION` = `0.4.0` (three components; guideline format is two). Verify what Launcher Info displays on emulator |
| A4 | Default application category set in app resource | static | `CHECK` | `CATEGORIES ID 1000 "Unfiled"` exists in `app.rcp`; confirm launcher category assignment for the PRC (build-prc app info) |
| A5 | Application icon supplied | emulator | `CHECK` | Confirm icon appears in Launcher at 160×160 |
| A6 | App name/title conventions ("PalmSid") | static | `PASS` | Title bar `TITLE "PalmSid"` in `app.rcp` |

## B. Forms and dialogs (UI Guidelines ch. 3)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| B1 | Use modal forms sparingly; standard picker pattern for choices | static | `PASS` | `LinkForm`/`InsertLinkForm` follow the list+OK/Cancel picker pattern |
| B2 | All alerts use system alert resources (INFO/QUESTION/… styles), not custom dialogs | static | `PASS` | All 19 alerts in `app.rcp` are `ALERT … INFORMATION/…` invoked via `FrmAlert`/`FrmCustomAlert`; no hand-rolled dialogs found in `src/` |
| B3 | Confirm destructive actions | static | `PASS` | `AlertDeleteConfirm` checked before delete in `mainform.c` and `noteform.c` |
| B4 | About dialog: standard About box, title "About <app>", 156×156 at (2,2), centered OK, no Cancel, contains copyright/version; accessible from Options menu on main form | static | `FAIL` (candidate) | `AlertAbout` is a one-line INFORMATION alert in the **Note** menu, not the **Options** menu, and lacks copyright/version per UI Guidelines ch. 3 "About Dialogs" (p. 67). Decide: adopt standard About dialog or document deliberate deviation |
| B5 | No progress dialogs shown more than a few seconds | static | `PASS` | No progress dialogs used; operations are record-sized |
| B6 | Set field focus when a data-entry form appears | static | `PASS` | `FrmSetFocus` called in `noteform.c` (×4), `notesession.c` |
| B7 | Buttons at bottom of form left-aligned | static | `CHECK` | `NoteForm` buttons at x=2/52/102 (left-aligned ✓); `LinkForm` (x=18/90) and `InsertLinkForm` (x=18/88) look centered — check against "Left-Align Buttons at the Bottom of the Form" (p. 79) |

## C. Executing commands — menus (UI Guidelines ch. 4)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| C1 | Edit menu (Undo/Cut/Copy/Paste/Select All) required when a form has text fields | static | `PASS` | `AppMenu` Edit pulldown in `app.rcp`; handled in `lifecycle.c` `PSAppHandleEvent` |
| C2 | Shift indicator behavior respected (auto-shift for editable fields) | static | `CHECK` | No explicit auto-shift attribute found in `app.rcp` or code; verify Graffiti auto-shift fires in title/body fields on emulator ("Enable Auto-Shifting for Most Text Fields") |
| C3 | Graffiti state indicator shown on forms with editable fields | static | `PASS` | `GRAFFITISTATEINDICATOR` in `NoteForm` and `InsertLinkForm` |
| C4 | Menu commands not duplicated across menus; standard shortcuts used | static | `CHECK` | Shortcuts present ("P", "L", "D", "A", "U", "X", "C", "V", "S"); verify none collide with system conventions on emulator |
| C5 | Selector/popup trigger for category uses standard right-side pattern | static | `PASS` | `POPUTRIGGER … RIGHTANCHOR` + hidden list in `MainForm`; `SELECTORTRIGGER RIGHTANCHOR` in `NoteForm` |

## D. Displaying information — lists and fields (UI Guidelines ch. 5–6)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| D1 | Use system list control for note lists (not hand-drawn rows) | static | `PASS` | `LIST` controls `MainNoteList`, `LinkList`, `InsertLinkList` |
| D2 | Choose lists over tables where appropriate | static | `PASS` | Single-column title lists; no tables used |
| D3 | System fonts used for text | static | `CHECK` | No `FldSetFont`/custom fonts in `src/`; confirm no non-system font resources in PRC |
| D4 | Non-editable count field labeled clearly / no overcrowding | emulator | `CHECK` | `MainCountField` NONEDITABLE at bottom; visual check on emulator |

## E. Scrolling (UI Guidelines ch. 7)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| E1 | Scroll element (bar or buttons) always visible when scrollable | static | `PASS` | `MainListScrollBar`, `NoteBodyScrollBar` in `app.rcp` |
| E2 | Scroll buttons track stylus during thumb drags | static | `PASS` | `SclHandleEvent` re-entry on repeat events (`mainform.c:332`, `noteform.c:452`); covered by `tools/test_scroll_contract.py` |
| E3 | Scroll to always show a full screenful at end of data | static | `CHECK` | Verify scroll clamping logic in `engine.c`/list code against "Always Show a Screenful of Information" |
| E4 | Scrollbar hidden when content fits; arrows/track work on long notes | static | `PASS` | v0.2.4 CHANGELOG; line-based body scrolling; `tools/test_scroll_contract.py` |
| E5 | Hardware Up/Down/Page Up/Page Down keys scroll | static | `PASS` | `keyDownEvent` handling for `vchrPageUp/Down`, `chrUp/DownArrow` in `mainform.c:302`, `noteform.c:413` |
| E6 | Never rely solely on hard keys — visible scroll element required | static | `PASS` | See E1 |

## F. Internals — system integration (API Reference / Companion)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| F1 | Event loop order: `EvtGetEvent` → `SysHandleEvent` → `MenuHandleEvent` → app handler → `FrmDispatchEvent` | static | `PASS` | `lifecycle.c` `PSEventLoop` follows exactly this chain |
| F2 | Loop terminates on `appStopEvent`; state saved/closed on stop | static | `PASS` | `while (event.eType != appStopEvent)`; `PSStopApplication` closes forms/DB |
| F3 | Global Find: handle `sysAppLaunchCmdFind`; prefix-only, case-insensitive, per-word matching; report matches via `FindSaveMatch` | static | `PASS` | `lifecycle.c` `PSSearch`/`PSSearchVisit` use `FindDrawHeader`/`FindSaveMatch`/`FindGetLineBounds`; `find.c` `PSFindWordInField` requires word-start boundary + case-folded prefix compare (matches guideline example: "the" matches "Then", not "Lathe") |
| F4 | Find cooperates with system: checks `EvtSysEventAvail`, sets `more` flag | static | `PASS` | `PSSearchVisit` checks `EvtSysEventAvail(true)` every 16 records |
| F5 | GoTo: handle `sysAppLaunchCmdGoTo` (both launch modes), restore record + match position | static | `PASS` | `lifecycle.c` `PSGoToRecord` handles NewGlobals and warm-launch, validates dbID/cardNo/uniqueID, replays `frmGotoEvent` with match fields |
| F6 | Private records excluded from Find | static | `N/A` | PalmSid has no private-record concept |
| F7 | App info block: creator `PlmS`, unique type, version, app flags | static | `CHECK` | `APP_CREATOR := PlmS` in Makefile; verify type/version bytes in built PRC (`build-prc` invocation) |
| F8 | Database access via Dm\* APIs with proper error handling | static | `CHECK` | `db.c` uses Dm\*; audit error paths and `MemPtr` lifecycle (Companion ch. on memory) |
| F9 | `appEnterAppPauseEvent` / security handled by system, app doesn't block it | static | `CHECK` | No custom handling found; confirm no modal loops bypass `SysHandleEvent` |
| F10 | Beaming of records works or is deliberately unsupported | emulator | `CHECK` | Custom binary record format — test beam of a note between devices; document decision if broken |
| F11 | Memory: no leaks across launch/stop cycles; heap checked in emulator debug build | emulator | `CHECK` | Run with MemTune/palm-dlmalloc debug if available |
| F12 | Worldwide compatibility (character encoding) | static | `CHECK` | ASCII-only folding in `find.c`; Palm CP1252 issue already tracked in `docs/plans/2026-12-22-palm-codepage-encoding-future-milestone.md` |

## G. Design principles (Zen of Palm / UI Guidelines ch. 1)

| # | Rule | Method | Status | Evidence / notes |
|---|---|---|---|---|
| G1 | Fast and simple; single-purpose | static | `PASS` | Note-taking only; ~3,400 lines C total |
| G2 | Don't overcrowd the screen | emulator | `CHECK` | Visual pass on emulator |
| G3 | Don't duplicate desktop concepts; integrate with HotSync | static | `PASS` | PDB + Obsidian two-way sync is the desktop bridge |
| G4 | Respect user preferences (date/number formats) | static | `N/A` | App displays no dates/times/numbers requiring format prefs |
| G5 | Allow system messages (beep, alerts) | static | `CHECK` | Confirm `VolBeep`/`SysFdmDrawIt`-style usage or absence of suppression; low risk |

## Verification plan

1. **Static pass** (this doc): resolve every `CHECK` by reading
   `src/`, `app.rcp`, and the built PRC. Each resolved rule gets evidence
   (file:line) and a verdict.
2. **Contract tests**: convert the mechanically checkable subset (F1 event
   chain, B2 alerts-via-FrmAlert, C1 Edit menu, E2 scrollbar re-entry, F3
   Find prefix semantics) into `tools/test_guidelines_contract.py`,
   following the existing `tools/test_*_contract.py` pattern.
3. **Emulator pass**: `make emulate ROM_IMAGE=...`; walk A3/A4/A5, B4/B7,
   C2/C4, D4, E3, F10/F11; capture screenshots as evidence.
4. **Report**: copy this checklist into a dated conformance report under
   `docs/reviews/` with final verdicts; file issues for each `FAIL` or
   document deliberate deviations with rationale.

## Preliminary findings

- **B4 (About dialog)** — the only likely `FAIL`: non-standard About box in
  a non-standard menu location. Cheapest fix: standard 156×156 About form
  reachable from an Options menu, or a documented deviation.
- **A3 (version string)** — `0.4.0` doesn't match the `major.minor`
  guideline format; confirm what the Launcher shows before deciding.
- Everything integration-critical (event chain, Find, GoTo, menus,
  scrolling, alerts, destructive-action confirmation) already looks
  conformant — the app follows the platform conventions closely.