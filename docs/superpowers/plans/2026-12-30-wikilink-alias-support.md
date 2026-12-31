# Wikilink Alias Support Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make every PalmSid wikilink entry point resolve `[[target|alias]]` (and Obsidian's table-escaped `[[target\|alias]]`) to `target` while keeping the raw body text and full link span unchanged, and release the result as v0.9.0.

**Architecture:** One internal helper in `src/engine.c` extracts the target slice before the first `|` (dropping one table-escape backslash) and feeds the existing trim/validate pipeline at every link API. The UI adds non-blocking title warnings and Insert Link filtering without changing title storage, sync, or PDB schema. Docs, help copy, contract tests, the physical checklist, and the v0.9.0 release prep are updated through the existing gates.

**Tech Stack:** Palm OS 3.5 (68k PRC, C89), PilRC 3.2, Palm OS SDK 5r3, Python 3 standard-library tests.

**Spec:** `docs/superpowers/specs/2026-12-30-wikilink-alias-support-design.md`

## Global Constraints

- Target Palm OS 3.5, 160x160, 68k PRC, C89, 4,096-byte note body, 80-character title limit (`PS_TITLE_MAX`); keep `make build` free of PilRC warnings (warnings are fatal).
- No database/PDB schema, sync-format, sync code, title-storage, filename-mapping, or vault changes; never rewrite or normalize note bodies.
- Every link-parsing entry point in `src/engine.c` must use the same target-extraction rule; the first `|` separates the target, target whitespace is trimmed, one backslash immediately before that `|` is excluded as the table escape, earlier backslashes remain, and no pipe means the whole interior is the target.
- The `PS_TITLE_MAX` cap and truncation apply to the extracted target, not the combined `target|alias` text; an empty target is invalid; spans still cover the whole `[[target|alias]]` token.
- Titles may contain any printable character including `|`; never reject or rewrite a title. Warn non-blockingly (`AlertTitleUnlinkable`) only on interactive saves via `PSSaveCurrent` (Done/Back/Link), not background `PSFlushActiveNote` auto-saves, when the saved title contains `# ^ [ ] |`; `PSEngValidateLinkSelection` rejects selections containing `# ^ [ ]` or an empty target before `|`, while accepting `|` alias selections such as `A|b`; Insert Link skips titles containing `# ^ [ ] |` and shows `AlertNoLinkableNotes` when none remain instead of an empty picker.
- No sync/ code changes and no public engine API additions unless a contract test requires one.
- Commit only explicit paths; never stage machine-local untracked files (`handoff.md`, `.bak`, review files).
- Full gate before merge/tag: `make test`, `make sync-test`, `python3 tools/check_layout.py`, device build (`make build` natively or with the pinned Docker image), and Tungsten E physical testing; do not merge the release PR or push a tag before physical testing and explicit developer approval.

## File Structure

- `src/engine.c` — internal `PSEngExtractLinkTarget` helper; all five link target extraction call sites and `PSEngValidateLinkSelection` rejection of `# ^ [ ]` with empty-target/alias handling.
- `tests/host/test_engine.c` — host C coverage for alias resolution, spans, picker dedup, selection boundaries, escapes, nested-bracket aliases, limits, and selection validation.
- `src/app.rcp` — two new alert resources and updated `HelpOverviewText` LINKS copy.
- `src/notesession.c` — shared unsafe-title-character check (`PSWikilinkUnsafeTitle`) and non-blocking warning in `PSSaveCurrent`.
- `src/notesession.h` — declaration of the internal `PSWikilinkUnsafeTitle` helper.
- `src/noteform.c` — Insert Link filters out titles containing `# ^ [ ] |` using `PSWikilinkUnsafeTitle`.
- `tools/test_wikilink_alias_contract.py` (new) — UI contract tests for title warning and Insert Link filtering/alerts.
- `tools/test_help_contract.py`, `tools/test_docs_contract.py`, `tools/test_changelog.py` — update deliberate copy/docs/release contracts.
- `README.md`, `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`, `docs/releasing/physical-test-checklist.md` — user/spec/test documentation.
- `VERSION`, `CHANGELOG.md`, `docs/releasing/RELEASE_NOTES.md` — v0.9.0 release prep on `release/v0.9.0`.

## Review Focus

- Alias text containing a line break or nested `[[` must not make the token a link; existing scanner rules stay unchanged (pinned in Task 1).
- An empty or whitespace/backslash-only target before the pipe (`[[|alias]]`, `[[ \|alias]]`, `[[\|alias]]`) must be invalid/skipped, never a note titled with the alias or backslash (pinned in Task 1).
- Selections wholly inside the alias and selections crossing the closing brackets must resolve/skip consistently in `PSEngLinkSpanAtSelection` (pinned in Task 1).
- Saving a title containing `# ^ [ ] |` must still persist the title and only show a non-blocking warning after a successful interactive save via `PSSaveCurrent` (Done/Back/Link); background `PSFlushActiveNote` auto-saves stay alert-free (pinned by Task 2 contract tests and physical checklist).
- Insert Link with only unaddressable titles (containing `# ^ [ ] |`, or all titles filtered) must show the explanatory alert instead of an empty picker, while those titles remain valid/loadable (pinned in Task 2).
- New Link selections containing any of `# ^ [ ]` or an empty target before `|` are rejected with `AlertInvalidLink`; selections such as `A|b` are accepted and target `A` as an alias, while titles with pipe/other characters remain valid/loadable (pinned in Task 1).

---

### Task 1: Shared alias target extraction in the engine

**Files:**
- Modify: `src/engine.c`
- Test: `tests/host/test_engine.c`

**Interfaces:**
- Consumes: existing `PSEngTrimCopy`, `PSEngFindClosing`, `PSEngValidateTitle`, and `PS_TITLE_MAX`.
- Produces: internal `static UInt16 PSEngExtractLinkTarget(const Char *raw, UInt16 rawLen, Char *targetBuf, UInt16 targetCap)` in `src/engine.c` (returns the trimmed/copied target length, same contract as `PSEngTrimCopy`); `PSEngValidateLinkSelection` returns `PS_ERR_INVALID_LINK` when the selection contains any of `# ^ [ ]` or its extracted target before the first `|` is empty; `|` is accepted as alias syntax.

#### RED

- [ ] **Step 1: Add failing host tests for all alias behavior**

In `tests/host/test_engine.c`, add these test functions after `test_links` (or near related link tests):

```c
static void test_link_alias_resolution(void)
{
    const Char *body = "See [[link|Al]] end";
    Char target[PS_TITLE_MAX + 1];

    assert(PSEngLinkAtPosition(body, 6, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition(body, 9, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition(body, 10, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition(body, 11, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition(body, 13, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition(body, 14, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkAtPosition(body, 4, target, sizeof(target)) == PS_ERR_NO_LINK);

    assert(PSEngLinkAtPosition("[[ link |Al]]", 3, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition("[[link|]]", 3, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition("[[link|a|b]]", 8, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition("[[|alias]]", 3, target, sizeof(target)) == PS_ERR_INVALID_LINK);
    assert(PSEngLinkAtPosition("[[   |alias]]", 4, target, sizeof(target)) == PS_ERR_INVALID_LINK);

    assert(PSEngLinkAtPosition("[[Note\\|Alias]]", 3, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Note") == 0);
    assert(PSEngLinkAtPosition("[[Note\\\\|Alias]]", 3, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Note\\") == 0);
    assert(PSEngLinkAtPosition("[[Note\\]]", 3, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Note\\") == 0);
    assert(PSEngLinkAtPosition("[[\\|Alias]]", 2, target, sizeof(target)) == PS_ERR_INVALID_LINK);
}

static void test_link_alias_spans_and_picker(void)
{
    const Char *body = "See [[Alice|Al]] end";
    PSLinkSpan spans[4];
    Char links[PS_MAX_LINKS][PS_TITLE_MAX + 1];
    Char target[PS_TITLE_MAX + 1];
    UInt16 count;

    assert(PSEngCollectLinkSpans(body, spans, 4) == 1);
    assert(spans[0].start == 4 && spans[0].end == 16);
    assert(PSEngLinkSpanTarget(body, &spans[0], target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Alice") == 0);

    assert(PSEngCollectLinkSpans("[[|alias]] [[Alice|Al]]", spans, 4) == 1);
    assert(spans[0].start == 11 && spans[0].end == 23);
    assert(PSEngCollectLinkSpans("[[Alice|a\nb]]", spans, 4) == 0);
    assert(PSEngCollectLinkSpans("[[a\nb|alias]]", spans, 4) == 0);
    assert(PSEngCollectLinkSpans("[[Alice|a[[b]]", spans, 4) == 1);
    assert(spans[0].start == 9 && spans[0].end == 14);
    assert(PSEngCollectLinkSpans("[[Alice[[b|Al]]", spans, 4) == 1);
    assert(spans[0].start == 7 && spans[0].end == 15);

    count = PSEngCollectLinks("[[Alice|Al]] [[Alice|A.]] [[Bob|B]]", links, PS_MAX_LINKS);
    assert(count == 2);
    assert(StrCompare(links[0], "Alice") == 0);
    assert(StrCompare(links[1], "Bob") == 0);
    count = PSEngCollectLinks("[[|alias]] [[Alice|Al]]", links, PS_MAX_LINKS);
    assert(count == 1);
    assert(StrCompare(links[0], "Alice") == 0);
    count = PSEngCollectLinks("[[ link |Al]] [[LINK|Other]]", links, PS_MAX_LINKS);
    assert(count == 1);
    assert(StrCompare(links[0], "link") == 0);
}

static void test_link_alias_selection(void)
{
    const Char *body = "See [[link|Al]] end";
    Char target[PS_TITLE_MAX + 1];

    assert(PSEngLinkSpanAtSelection(body, 6, 10, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkSpanAtSelection(body, 11, 13, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkSpanAtSelection(body, 6, 13, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkSpanAtSelection(body, 4, 15, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkSpanAtSelection(body, 4, 16, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkSpanAtSelection(body, 11, 11, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkSpanAtSelection("[[|alias]]", 3, 4, target, sizeof(target)) != errNone);
    assert(PSEngLinkSpanAtSelection("[[Note\\|Alias]]", 8, 13, target,
            sizeof(target)) == errNone);
    assert(StrCompare(target, "Note") == 0);
}

static void test_link_alias_limits_and_titles(void)
{
    Char body[PS_TITLE_MAX + 120];
    Char over[PS_TITLE_MAX + 20];
    Char target[PS_TITLE_MAX + 1];
    Char links[PS_MAX_LINKS][PS_TITLE_MAX + 1];
    UInt16 index;

    body[0] = '[';
    body[1] = '[';
    for (index = 0; index < PS_TITLE_MAX; index++) {
        body[index + 2] = 'x';
    }
    body[PS_TITLE_MAX + 2] = '|';
    for (index = 0; index < 100; index++) {
        body[PS_TITLE_MAX + 3 + index] = 'a';
    }
    body[PS_TITLE_MAX + 103] = ']';
    body[PS_TITLE_MAX + 104] = ']';
    body[PS_TITLE_MAX + 105] = '\0';
    assert(PSEngLinkAtPosition(body, 10, target, sizeof(target)) == errNone);
    assert(StrLen(target) == PS_TITLE_MAX);
    assert(PSEngCollectLinks(body, links, PS_MAX_LINKS) == 1);
    assert(StrLen(links[0]) == PS_TITLE_MAX);

    over[0] = '[';
    over[1] = '[';
    for (index = 0; index < PS_TITLE_MAX + 1; index++) {
        over[index + 2] = 'y';
    }
    over[PS_TITLE_MAX + 3] = '|';
    over[PS_TITLE_MAX + 4] = 'z';
    over[PS_TITLE_MAX + 5] = ']';
    over[PS_TITLE_MAX + 6] = ']';
    over[PS_TITLE_MAX + 7] = '\0';
    assert(PSEngLinkAtPosition(over, 10, target, sizeof(target)) == errNone);
    assert(StrLen(target) == PS_TITLE_MAX);

    assert(PSEngValidateTitle("A|B#C^D[E]") == errNone);
    assert(PSEngValidateLinkSelection("a|b", 0, 1) == errNone);
    assert(PSEngValidateLinkSelection("a|b", 0, 3) == errNone);
    assert(PSEngValidateLinkSelection("a|", 0, 2) == errNone);
    assert(PSEngValidateLinkSelection(" a | b ", 0, 7) == errNone);
    assert(PSEngValidateLinkSelection("|b", 0, 2) == PS_ERR_INVALID_LINK);
    assert(PSEngValidateLinkSelection("   |b", 0, 5) == PS_ERR_INVALID_LINK);
    assert(PSEngValidateLinkSelection("a#b", 0, 3) == PS_ERR_INVALID_LINK);
    assert(PSEngValidateLinkSelection("a^b", 0, 3) == PS_ERR_INVALID_LINK);
    assert(PSEngValidateLinkSelection("a[b", 0, 3) == PS_ERR_INVALID_LINK);
    assert(PSEngValidateLinkSelection("a]b", 0, 3) == PS_ERR_INVALID_LINK);
    assert(PSEngValidateLinkSelection("a#b", 0, 1) == errNone);
}
```

Add calls to `main()`: `test_link_alias_resolution();`, `test_link_alias_spans_and_picker();`, `test_link_alias_selection();`, `test_link_alias_limits_and_titles();`.

- [ ] **Step 2: Run the engine tests and verify they fail**

Run: `make out/test_engine && ./out/test_engine tests/contract/canonical_cases.tsv`
Expected: FAIL/assertion on the first alias assertion because the whole `link|Al` is currently trimmed as the target.

#### GREEN

- [ ] **Step 3: Implement shared target extraction and use it at every link API**

In `src/engine.c` add before the link APIs:

```c
static UInt16 PSEngExtractLinkTarget(const Char *raw, UInt16 rawLen,
    Char *targetBuf, UInt16 targetCap)
```

Implementation rules:
- Scan `raw[0..rawLen)` for the first `|`.
- If found at `pipeIndex`, set `targetLen = pipeIndex`; if `targetLen > 0 && raw[targetLen - 1] == '\\'`, decrement `targetLen` by one (only that one backslash is the table escape; earlier backslashes remain). If no pipe, `targetLen = rawLen` with no backslash stripping.
- Return `PSEngTrimCopy(raw, targetLen, targetBuf, targetCap)`.

Replace the interior `PSEngTrimCopy` calls with `PSEngExtractLinkTarget` in:
- `PSEngLinkAtPosition` (`raw = body + start + 2`, `rawLen = end - start - 2`)
- `PSEngLinkSpanTarget` (`raw = body + spanP->start + 2`, `rawLen = spanP->end - spanP->start - 4`)
- `PSEngCollectLinks` (extract into `links[count]`, then canonicalize/dedupe as today)
- `PSEngCollectLinkSpans` (extract into `target`, then validate/title and store the full token span)
- `PSEngLinkSpanAtSelection` (extract/validate into `target`, then call `PSEngLinkSpanTarget` as today)

In `PSEngValidateLinkSelection`, after bounds/empty/line-break checks and before/while copying the slice, scan `text[start..end)` for `#`, `^`, `[`, or `]` and return `PS_ERR_INVALID_LINK` if any is found. Extract the target via `PSEngExtractLinkTarget` (so `|` is accepted as alias syntax), return `PS_ERR_INVALID_LINK` when the extracted target is empty, and validate it with `PSEngValidateTitle`. Keep empty selection valid and keep title length/validation behavior unchanged.

- [ ] **Step 4: Run the engine tests and verify they pass**

Run: `make out/test_engine && ./out/test_engine tests/contract/canonical_cases.tsv`
Expected: PASS (`engine tests passed`).

#### REFACTOR

- [ ] **Step 5: Check call-site consistency and re-run**

Confirm no link entry point still trims the whole `[[...]]` interior directly, that spans still store `{index, end + 2}` (including alias text), and that `PSEngValidateLinkSelection` guards all four unaddressable characters (`# ^ [ ]`) while allowing `|` alias selections and rejecting empty targets. Re-run `make out/test_engine && ./out/test_engine tests/contract/canonical_cases.tsv`; expect PASS.

- [ ] **Step 6: Commit**

```bash
git add src/engine.c tests/host/test_engine.c
git commit -m "fix(engine): resolve wikilink alias targets"
```

---

### Task 2: Non-blocking title warning and Insert Link filtering

**Files:**
- Modify: `src/app.rcp`
- Modify: `src/notesession.c`
- Modify: `src/notesession.h`
- Modify: `src/noteform.c`
- Create: `tools/test_wikilink_alias_contract.py`

**Interfaces:**
- Consumes: `PSSaveCurrent` (`notesession.c`), `PSInsertLinkMenu` (`noteform.c`), existing `FrmAlert` APIs, and `AlertInvalidLink` behavior.
- Produces: `Boolean PSWikilinkUnsafeTitle(const Char *title)` in `notesession.c` and declared in `notesession.h`; alerts `AlertTitleUnlinkable` (WARNING) and `AlertNoLinkableNotes` (INFORMATION) in `src/app.rcp`; `PSSaveCurrent` warns after a successful interactive save when the title contains `# ^ [ ] |`; `PSInsertLinkMenu` skips titles containing `# ^ [ ] |` using `PSWikilinkUnsafeTitle` and shows `AlertNoLinkableNotes` when the filtered count is zero.

#### RED

- [ ] **Step 1: Add failing UI contract tests**

Create `tools/test_wikilink_alias_contract.py`:

```python
"""Contract tests for wikilink alias title warning and Insert Link filtering."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NOTESESSION = ROOT / "src" / "notesession.c"
NOTEFORM = ROOT / "src" / "noteform.c"
RCP = ROOT / "src" / "app.rcp"


def strip_comments(text):
    return re.sub(r"/\*.*?\*/", "", text, flags=re.S)


def function_body(path, name):
    text = strip_comments(path.read_text(encoding="utf-8"))
    pattern = (
        r"(?:^|\n)\s*(?:static\s+)?[A-Za-z_][A-Za-z0-9_ \t*]*\b"
        + re.escape(name)
        + r"\s*\([^;{]*\)\s*\{"
    )
    match = re.search(pattern, text)
    if match is None:
        raise AssertionError("function %s not found in %s" % (name, path.name))
    start = match.end() - 1
    depth = 0
    for index in range(start, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[start : index + 1]
    raise AssertionError("unterminated function %s in %s" % (name, path.name))


def alert_body(name):
    text = strip_comments(RCP.read_text(encoding="utf-8"))
    match = re.search(
        r"ALERT\s+ID\s+%s\s*\n\s*(\w+)\s*\n\s*BEGIN(.*?)\nEND" % re.escape(name),
        text,
        re.S,
    )
    if match is None:
        raise AssertionError("alert %s not found" % name)
    return match.group(1), match.group(2)


class WikilinkAliasContractTests(unittest.TestCase):
    def test_title_warning_checks_all_unaddressable_characters(self):
        body = function_body(NOTESESSION, "PSWikilinkUnsafeTitle")
        for char in ("'#'", "'^'", "'['", "']'", "'|'"):
            self.assertIn(char, body)

    def test_save_current_warns_after_successful_save(self):
        body = function_body(NOTESESSION, "PSSaveCurrent")
        self.assertIn("PSWikilinkUnsafeTitle(", body)
        self.assertIn("FrmAlert(AlertTitleUnlinkable)", body)
        save = body.find("PSDBSaveNote(")
        alert = body.find("FrmAlert(AlertTitleUnlinkable)")
        self.assertGreaterEqual(save, 0)
        self.assertGreater(alert, save, "warning must follow successful save")
        self.assertIn("return err;", body)

    def test_background_flush_does_not_show_title_warning(self):
        body = function_body(NOTESESSION, "PSFlushActiveNote")
        self.assertNotIn("AlertTitleUnlinkable", body)
        self.assertNotIn("PSWikilinkUnsafeTitle(", body)

    def test_title_warning_alert_is_warning_with_ok_button(self):
        style, body = alert_body("AlertTitleUnlinkable")
        self.assertEqual(style, "WARNING")
        self.assertIn("# ^ [ ] |", body)
        self.assertIn('BUTTONS "OK"', body)

    def test_insert_link_skips_unaddressable_titles(self):
        body = function_body(NOTEFORM, "PSInsertLinkMenu")
        self.assertIn("PSWikilinkUnsafeTitle(title)", body)
        self.assertIn("continue;", body)
        self.assertIn("FrmAlert(AlertNoNotes)", body)
        self.assertIn("FrmAlert(AlertNoLinkableNotes)", body)
        filter_pos = body.find("PSWikilinkUnsafeTitle(title)")
        alert_pos = body.find("FrmAlert(AlertNoLinkableNotes)")
        form_pos = body.find("FrmInitForm(InsertLinkForm)")
        self.assertGreaterEqual(filter_pos, 0)
        self.assertGreater(alert_pos, filter_pos)
        self.assertLess(alert_pos, form_pos)
        self.assertLess(body.find("FrmAlert(AlertNoNotes)"), filter_pos)

    def test_no_linkable_notes_alert_explains_unaddressable_filter(self):
        style, body = alert_body("AlertNoLinkableNotes")
        self.assertEqual(style, "INFORMATION")
        self.assertIn("titles containing # ^ [ ] |", body)
        self.assertIn('BUTTONS "OK"', body)


if __name__ == "__main__":
    unittest.main()
```

- [ ] **Step 2: Run the new contract tests and verify they fail**

Run: `python3 -m unittest discover -s tools -p 'test_wikilink_alias_contract.py' -v`
Expected: FAIL — `PSWikilinkUnsafeTitle` and the new alerts/checks do not exist yet.

#### GREEN

- [ ] **Step 3: Add the two alert resources**

In `src/app.rcp`, add after `AlertNoNotes` (or alongside the other INFORMATION/ERROR alerts):

```pilrc
ALERT ID AlertTitleUnlinkable
WARNING
BEGIN
  MESSAGE "Title contains # ^ [ ] | so wikilinks cannot open it. The title was saved."
  BUTTONS "OK"
END

ALERT ID AlertNoLinkableNotes
INFORMATION
BEGIN
  MESSAGE "No linkable notes: titles containing # ^ [ ] | are skipped."
  BUTTONS "OK"
END
```

Neither alert maps from `PSAlertForError`; they are direct `FrmAlert` UI warnings/info only.

- [ ] **Step 4: Warn non-blockingly on saving unsafe title characters**

In `src/notesession.c`, add a helper before `PSSaveCurrent`, and declare it in `src/notesession.h` so `noteform.c` shares the same rule:

```c
Boolean PSWikilinkUnsafeTitle(const Char *title)
```

It returns true when any character in `title` is `#`, `^`, `[`, `]`, or `|`; it returns false for NULL/empty/no match. Use a C89 index loop (declare locals at top).

In `PSSaveCurrent`, inside the `if (err == errNone)` success block after state updates, call:

```c
if (PSWikilinkUnsafeTitle(gNewTitle)) {
    FrmAlert(AlertTitleUnlinkable);
}
```

Keep `return err;` so the save still succeeds and the title is never rejected or rewritten. Do not add this alert to background `PSFlushActiveNote`/app-switch paths.

- [ ] **Step 5: Filter unaddressable titles from Insert Link**

In `PSInsertLinkMenu` (`src/noteform.c`), after `PSDBGetTitle` succeeds and before copying the title into `titles`/incrementing `count`, skip titles that wikilinks cannot address:

```c
if (PSWikilinkUnsafeTitle(title)) {
    continue;
}
```

Keep the initial `total == 0` check and its `AlertNoNotes`. Change the post-loop `count == 0` check to show `FrmAlert(AlertNoLinkableNotes)` instead of `AlertNoNotes`, and return before `FrmInitForm(InsertLinkForm)`.

- [ ] **Step 6: Run contract tests and full host suite**

Run: `python3 -m unittest discover -s tools -p 'test_wikilink_alias_contract.py' -v`
Expected: PASS.
Run: `make test`
Expected: all host C and Python contract tests PASS.

#### REFACTOR

- [ ] **Step 7: Check helper placement and re-run**

Confirm the shared unsafe-title helper is declared only in internal `notesession.h` (no new public engine API) and used by both `PSSaveCurrent` and `PSInsertLinkMenu` so the five-character set (`# ^ [ ] |`) is defined once; the warning appears only in `PSSaveCurrent` and not in `PSFlushActiveNote`; Insert Link still handles `total == 0`, `count == 0`, memory cleanup, and max-char guards. Re-run `python3 -m unittest discover -s tools -p 'test_wikilink_alias_contract.py' -v` and `make test`; expect PASS.

- [ ] **Step 8: Commit**

```bash
git add src/app.rcp src/notesession.c src/notesession.h src/noteform.c tools/test_wikilink_alias_contract.py
git commit -m "feat(ui): warn on unlinkable titles and filter Insert Link"
```

---

### Task 3: Update help copy, README, canonical spec, checklist, and docs contracts

**Files:**
- Modify: `src/app.rcp`
- Modify: `README.md`
- Modify: `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`
- Modify: `docs/releasing/physical-test-checklist.md`
- Modify: `tools/test_help_contract.py`
- Modify: `tools/test_docs_contract.py`

**Interfaces:**
- Consumes: behavior/alerts from Tasks 1–2 (`AlertTitleUnlinkable`, `AlertNoLinkableNotes`, alias target rule) and existing help/docs contract helpers.
- Produces: updated `HelpOverviewText` LINKS copy, README bullet, canonical system-spec §5 flows/§6.6/alert table, physical checklist alias items, and docs contract tests pinning deliberate copy/behavior.

#### RED

- [ ] **Step 1: Add failing docs/help contract tests**

In `tools/test_help_contract.py`, add these tokens to `OVERVIEW_TOKENS`:

```python
    "[[Note Title|alternative text]]", "links to Note Title",
```

In `tools/test_docs_contract.py`:
- Add `README = ROOT / "README.md"`.
- Add:

```python
class ReadmeWikilinkDocsContractTests(unittest.TestCase):
    def test_readme_documents_alias_escape_and_title_chars(self):
        text = README.read_text(encoding="utf-8").lower()
        for phrase in (
            "[[note title|alternative text]]",
            "table-escaped",
            "\\|",
            "remain valid",
            "cannot be wikilink targets",
        ):
            self.assertIn(phrase, text)
```

- Add to `SystemSpecContractTests`:

```python
    def test_system_spec_documents_wikilink_alias_support(self):
        text = SYSTEM_SPEC.read_text(encoding="utf-8").lower()
        for phrase in (
            "alias",
            "first `|`",
            "table-escaped",
            "alerttitleunlinkable",
            "alertnolinkablenotes",
            "insert link",
            "no unaddressable title characters (`# ^ [ ]`)",
            "skipping titles containing `# ^ [ ] |`",
            "auto-saves do not alert",
        ):
            self.assertIn(phrase, text)
```

- Add to `ChecklistDocsContractTests`:

```python
    def test_checklist_covers_wikilink_aliases(self):
        text = "\n".join(self.unchecked).lower()
        for phrase in (
            "alias links",
            "5-way",
            "selection",
            "picker",
            "when the target note is missing",
            "raw `[[target|alternative text]]`",
            "sync round-trip",
            "table-escaped",
            "non-blocking warning",
            "still saves the title unchanged",
            "app-switch auto-save",
            "titles containing `#`, `^`, `[`, `]`, or `|`",
        ):
            self.assertIn(phrase, text)
```

Run: `python3 -m unittest discover -s tools -p 'test_docs_contract.py' -v` and `python3 -m unittest discover -s tools -p 'test_help_contract.py' -v`
Expected: FAIL — help/README/spec/checklist do not yet contain the alias wording.

#### GREEN

- [ ] **Step 2: Update help copy in `src/app.rcp`**

In the `LINKS` section of `HelpOverviewText`, after `Type [[Note Title]] in the body to make a link.` add:

```text
[[Note Title|alternative text]] links to Note Title and keeps the alternative text.
```

Keep it in the same single `STRING ID HelpOverviewText` line and keep total help text within the existing 4,096-byte contract. Do not add backslash escapes or internal jargon.

- [ ] **Step 3: Update README wikilink bullet**

Replace the current `[[Note Title]]` feature bullet with:

```markdown
- `[[Note Title]]` links, Obsidian-style `[[Note Title|alternative text]]` aliases (including table-escaped `[[Note Title\|alternative text]]`), a link picker, and a 16-level navigation history; titles containing `#`, `^`, `[`, `]`, or `|` remain valid but cannot be wikilink targets
```

- [ ] **Step 4: Update canonical system specification**

In `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`:
- In §6.6 add a bullet documenting internal `PSEngExtractLinkTarget`: target is the interior before the **first `|`** (or whole interior when no pipe), and a single `\` immediately before that pipe is Obsidian's **table-escaped** pipe and is excluded while earlier backslashes remain; existing trim and `PS_TITLE_MAX` truncation apply to the extracted target; empty target is invalid; spans still cover the whole token; all five link APIs use this helper.
- Update the `PSEngLinkAtPosition`, `PSEngLinkSpanTarget`, `PSEngCollectLinks`, `PSEngCollectLinkSpans`, and `PSEngLinkSpanAtSelection` bullets to say they resolve/validate the extracted target, and `PSEngCollectLinks` dedupes resolved targets by canonical title.
- Update `PSEngValidateLinkSelection`: rejects a selection containing any unaddressable title character (`# ^ [ ]`) or an empty target before the first `|` with `PS_ERR_INVALID_LINK`, while accepting `|` alias selections such as `A|b`; note titles may contain `|` and `# ^ [ ]`, `PSInsertLinkMenu` skips titles containing `# ^ [ ] |` and shows `AlertNoLinkableNotes` when no titles remain after filtering, and `PSSaveCurrent` shows non-blocking `AlertTitleUnlinkable` when a saved title contains `# ^ [ ] |` (interactive saves only; background `PSFlushActiveNote` auto-saves do not alert).
- Update §5 flow descriptions so they match the new behavior:
  - `PSSaveCurrent`: on success also shows non-blocking `AlertTitleUnlinkable` for titles containing `# ^ [ ] |`, while background `PSFlushActiveNote` auto-saves do not alert.
  - New Link (`PSInsertLinkPlaceholder`): selection validation also rejects unaddressable title characters (`# ^ [ ]`) and empty alias targets before `|`, while accepting `A|b`; the bullet must contain the exact phrase "no unaddressable title characters (`# ^ [ ]`)".
  - Insert Link (`PSInsertLinkMenu`): bullet must say it collects non-error titles in sorted DB order, "skipping titles containing `# ^ [ ] |`", and that a filtered-to-zero count shows `AlertNoLinkableNotes` (keeping `AlertNoNotes` for an empty database).
- Add rows to the §3.3 alerts table:
  - `AlertTitleUnlinkable` | `WARNING` | `Title contains # ^ [ ] | so wikilinks cannot open it. The title was saved.`
  - `AlertNoLinkableNotes` | `INFORMATION` | `No linkable notes: titles containing # ^ [ ] | are skipped.`
  (Escape the `|` characters inside Markdown table cells as `\|`.)
- In the help overview documentation mention the LINKS copy documents `[[Note Title|alternative text]]` linking to `Note Title` and keeping the alternative text.

- [ ] **Step 5: Add physical checklist items**

In `docs/releasing/physical-test-checklist.md`, add a new section after `## Links and 5-way navigation` (before `## Help and tips`):

```markdown
## Wikilink aliases

- [ ] Alias links (`[[Target|alternative text]]`) open Target via the Link button with the cursor or a selection in the target or alias, via 5-way link-cursor mode (the whole token is highlighted), and via the Link picker (resolved target only; alias variants deduplicate); when the target note is missing, PalmSid prompts to create `Target` rather than `Target|alternative text`, and the raw `[[Target|alternative text]]` text survives editing and a sync round-trip unchanged.
- [ ] Table-escaped alias links (`[[Note\|Alias]]`) resolve and open `Note`; a plain `[[Note\]]` link with no pipe keeps the backslash in its target.
- [ ] Saving a note whose title contains `#`, `^`, `[`, `]`, or `|` shows the non-blocking warning alert and still saves the title unchanged; the warning does not rewrite or reject the title, appears on Done/Back/Link saves, and does not appear during a background app-switch auto-save.
- [ ] Note → Insert Link lists no titles containing `#`, `^`, `[`, `]`, or `|`; when no selectable titles remain it shows the explanatory alert instead of an empty picker.
```

- [ ] **Step 6: Run docs/help/contract tests and layout check**

Run: `python3 -m unittest discover -s tools -p 'test_docs_contract.py' -v`
Expected: PASS.
Run: `python3 -m unittest discover -s tools -p 'test_help_contract.py' -v`
Expected: PASS.
Run: `python3 tools/check_layout.py`
Expected: layout passes with all forms within 160x160 and no resource overlaps.

#### REFACTOR

- [ ] **Step 7: Check copy consistency and re-run**

Confirm help copy, README, system spec (§5, §6.6, alert table), checklist, and Task 2 alert messages use the same names and character set (`AlertTitleUnlinkable`, `AlertNoLinkableNotes`, `[[Note Title|alternative text]]`, `\|`, `# ^ [ ] |`). Re-run the two test modules and `python3 tools/check_layout.py`; expect PASS.

- [ ] **Step 8: Commit**

```bash
git add src/app.rcp README.md docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md docs/releasing/physical-test-checklist.md tools/test_help_contract.py tools/test_docs_contract.py
git commit -m "docs: document wikilink alias support"
```

---

### Task 4: Release v0.9.0 preparation and gate

**Files:**
- Modify: `VERSION`
- Modify: `CHANGELOG.md`
- Modify: `docs/releasing/RELEASE_NOTES.md`
- Modify: `tools/test_changelog.py`
- Modify: `tools/test_docs_contract.py`
- Modify: `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md` (status line)

**Interfaces:**
- Consumes: merged implementation from Tasks 1–3 on `master`.
- Produces: `release/v0.9.0` branch with version/changelog/release notes/test pins synchronized, built untagged candidate for physical testing, and release-gate handoff (no merge/tag before approval).

#### RED

- [ ] **Step 1: Update release contract tests for v0.9.0**

In `tools/test_changelog.py`:
- Change `test_version_is_planned_release` expected value to `"0.9.0"`.
- In `test_changelog_has_baseline_and_release_sections`, add `self.assertIn("## [0.9.0] - 2026-12-30", text)` and keep existing section checks.
- Add:

```python
    def test_changelog_covers_v0_9_0_wikilink_alias_work(self):
        text = CHANGELOG.read_text(encoding="utf-8").lower()
        for phrase in (
            "wikilink alias",
            "alternative text",
            "table-escaped",
            "alerttitleunlinkable",
            "alertnolinkablenotes",
            "insert link",
            "no sync behavior changed",
        ):
            self.assertIn(phrase, text)
```

In `tools/test_docs_contract.py`, replace the v0.8.0 release-notes test with:

```python
    def test_release_notes_describe_v0_9_0_wikilink_alias_release(self):
        notes = RELEASE_NOTES.read_text(encoding="utf-8").lower()
        self.assertIn("# palmsid v0.9.0 release notes", notes)
        for phrase in (
            "wikilink alias",
            "alternative text",
            "table-escaped",
            "alerttitleunlinkable",
            "alertnolinkablenotes",
            "insert link",
            "no pdb schema or sync behavior changed",
        ):
            self.assertIn(phrase, notes)
```

Keep the known-issues release-notes test (it still requires `known issues deliberately deferred`, both backlog observations, and the backlog path).

Run: `python3 -m unittest discover -s tools -p 'test_changelog.py' -v` and `python3 -m unittest discover -s tools -p 'test_docs_contract.py' -v`
Expected: FAIL — VERSION/changelog/notes still describe 0.8.0.

#### GREEN

- [ ] **Step 2: Prepare release metadata on `release/v0.9.0`**

Precondition: Tasks 1–3 are merged into `master` through a reviewed GitHub PR from `fix/wikilink-alias`. Create and publish the release branch:

```bash
git switch master && git pull --ff-only
git switch -c release/v0.9.0
git push -u origin release/v0.9.0
```

Then:
- Set `VERSION` to `0.9.0`.
- Prepend a `## [0.9.0] - 2026-12-30` section to `CHANGELOG.md` with Added/Fixed/Changed/Known issues content covering alias resolution for all link paths, raw body preservation, table-escaped `\|` links, `AlertTitleUnlinkable` on interactive saves, `AlertNoLinkableNotes`/Insert Link filtering of titles containing `# ^ [ ] |`, New Link rejection of `# ^ [ ]` with `|` alias selection support, docs/help/physical coverage, and explicitly stating no PDB schema or sync behavior changed.
- Rewrite `docs/releasing/RELEASE_NOTES.md` for `# PalmSid v0.9.0 Release Notes` with the same highlights, compatibility statement, and the existing "Known issues deliberately deferred from this release" section preserving the two backlog observations and link to `docs/plans/2026-12-26-post-v0.6-backlog.md` (update any v0.8.0 references in the known-issues bullets to v0.9.0).
- Update the status line in `docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md` to the v0.9.0 as-built specification.
- Keep `Makefile` version ID 1000 and `.github/workflows/release.yml` unchanged (the ID is not changing).

- [ ] **Step 3: Run release-contract tests**

Run: `python3 -m unittest discover -s tools -p 'test_changelog.py' -v` and `python3 -m unittest discover -s tools -p 'test_docs_contract.py' -v`
Expected: PASS.

- [ ] **Step 4: Run full verification and build the untagged candidate**

Run:
```bash
make test
make sync-test
python3 tools/check_layout.py
make clean && make build
grep -F 'VERSION ID 1000 "0.9.0"' out/version.rcp
test -f out/PalmSid.prc
```
If the native SDK is unavailable, use the pinned Docker SDK 3.5 build command in `RELEASING.md` (and restore `out/` ownership). Expected: all tests PASS, layout passes, clean build with zero PilRC warnings, version resource matches `0.9.0`, and `out/PalmSid.prc` exists.

- [ ] **Step 5: Commit and push release prep**

```bash
git add VERSION CHANGELOG.md docs/releasing/RELEASE_NOTES.md tools/test_changelog.py tools/test_docs_contract.py docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md
git commit -m "chore(release): prepare v0.9.0"
git push
```

- [ ] **Step 6: Physical testing gate (Tungsten E)**

Install the untagged `out/PalmSid.prc` on the Tungsten E and run `docs/releasing/physical-test-checklist.md`, including the new `## Wikilink aliases` items. Do not mark items passed unless actually executed. Do not merge the release PR or push any tag yet. Record failures and fix forward on `release/v0.9.0`, rebuilding and re-running affected checks.

- [ ] **Step 7: Post-approval release actions**

After explicit developer approval and confirming `master` has not moved incompatibly: merge the release PR on GitHub, delete the remote release branch, update local `master`, verify `master`'s tree matches the tested commit tree, create and push annotated tag `v0.9.0` on the tested commit per `RELEASING.md`, and verify the GitHub release publishes `PalmSid.prc`, `PalmSid.prc.sha256`, and the `palmsid_sync` wheel/sdist assets.
