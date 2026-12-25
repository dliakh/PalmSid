# New Link Selection Wrap Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the `New Link` menu command wrap selected text in `[[...]]` while keeping the inner text selected, make the Link button follow a selection inside a wikilink, and keep 5-way link-cursor mode isolated.

**Architecture:** Add pure engine helpers (`PSEngNewLinkText`, `PSEngValidateLinkSelection`, `PSEngLinkSpanAtSelection`) with host tests; update `PSInsertLinkPlaceholder` to wrap/validate/select, add a selection-preserving focus helper, and make `PSHandleLinkButton` resolve the selection before the existing insertion-point fallback. Existing `sLinkCursor`/`sObjectFocus` state is untouched by New Link.

**Tech Stack:** C89 (68k Palm OS 3.5-compatible, SDK 5r3 headers), GNU make, host C tests, Python `unittest` contract tests, POSE64 emulator.

**Spec:** `docs/superpowers/specs/2026-12-25-v0.6-release-design.md` (New Link details)

## Global Constraints

- Palm OS 3.5 remains the minimum runtime; keep the SDK 3.5-compatible build working. PilRC warnings are fatal.
- No new menu item, no link-parser/syntax changes, no changes to link-cursor stepping or Left/Right behavior.
- For a non-empty selection, the selected target must pass `PSEngValidateTitle` (non-empty, <= `PS_TITLE_MAX`) and must not contain `\r` or `\n` (the link-span parser stops at line breaks); invalid target shows `AlertInvalidLink` and leaves the field unchanged. Existing `AlertInsertFailed` remains the max-character failure alert.
- After wrapping, the inner selected text stays selected (`start+2` .. `start+2+len`); empty selection keeps `[[]]` with cursor at `start+2`.
- New Link does not activate/modify 5-way link-cursor state or object focus (it only deactivates an already-active link cursor as today, before editing).
- Host test recipes use `$(HOST_CC)` with `-std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc`.
- Do not commit untracked machine-local files.

## Review Focus

- Selection including the whole `[[...]]` link and selection strictly inside the target both resolve to the same target.
- Selection of whitespace-only, > `PS_TITLE_MAX`, or multi-line text does not destroy the field; `AlertInvalidLink` is shown and the field is unchanged.
- Selection spanning two links or random non-link text falls back to the existing insertion-point/picker behavior without crashing.
- Replacing a selection near `FldGetMaxChars` keeps the existing max-char guard and never truncates the field.
- Wrapped selection + pressing 5-way Up/Down/Center behaves exactly as before New Link (scrolling; Center enters link-cursor mode and clears highlight on deactivation).
- The `Note -> New Link` menu path still dispatches through the unchanged menu item ID and `PSInsertLinkPlaceholder` entry point.

---

### Task 1: Pure link-wrap, selection-validation, and selection-link engine helpers

**Requirement:** Spec New Link details / Session 3 — pure helpers with host tests for selection wrapping, empty selection, max-char/capacity edge cases, multi-line rejection, and selection-inside-link resolution.

**Files:**
- Modify: `src/engine.h`
- Modify: `src/engine.c`
- Test: `tests/host/test_engine.c`

**Interfaces:**
- Produces: `UInt16 PSEngNewLinkText(const Char *text, UInt16 start, UInt16 end, Char *outBuf, UInt16 outCap);`
  - If `text`/`outBuf` NULL, `outCap < 5`, `start > end`, `end > StrLen(text)`, or (`start < end` and `text[start:end]` contains `\r` or `\n`), return 0 without writing a partial result.
  - Output is `[[` + `text[start:end]` + `]]` when `start < end`, or `[[]]` when `start == end`; NUL-terminate and return output length. If `outputLen + 1 > outCap`, return 0 without writing a partial result.
- Produces: `Err PSEngValidateLinkSelection(const Char *text, UInt16 start, UInt16 end);`
  - If `text` NULL, `start > end`, or `end > StrLen(text)`, return `PS_ERR_BAD_TITLE`.
  - If `start == end` (empty selection), return `errNone`.
  - If `text[start:end]` contains `\r` or `\n`, return `PS_ERR_BAD_TITLE`.
  - Copy the slice into a bounded NUL-terminated buffer and return `PSEngValidateTitle` on it (non-empty canonical target, length <= `PS_TITLE_MAX`). Never modifies `text`.
- Produces: `Err PSEngLinkSpanAtSelection(const Char *body, UInt16 selStart, UInt16 selEnd, Char *targetBuf, UInt16 targetCap);`
  - If `selStart >= selEnd`, return `PS_ERR_NO_LINK`.
  - Collect valid link spans; find the span with `span.start <= selStart` and `selEnd <= span.end`; return `PSEngLinkSpanTarget(body, &span, targetBuf, targetCap)`. If none contains the selection, return `PS_ERR_NO_LINK`.

#### RED

- [ ] **Step 1: Add failing host tests**

Add to `tests/host/test_engine.c`:

```c
static void test_new_link_text(void)
{
    Char out[PS_BODY_MAX + 6];

    assert(PSEngNewLinkText("hello world", 0, 5, out, sizeof(out)) == 9);
    assert(StrCompare(out, "[[hello]]") == 0);
    assert(PSEngNewLinkText("hello world", 6, 11, out, sizeof(out)) == 9);
    assert(StrCompare(out, "[[world]]") == 0);
    assert(PSEngNewLinkText("hello", 2, 2, out, sizeof(out)) == 4);
    assert(StrCompare(out, "[[]]") == 0);
    assert(PSEngNewLinkText("a[b", 0, 3, out, sizeof(out)) == 7);
    assert(StrCompare(out, "[[a[b]]") == 0);
    assert(PSEngNewLinkText("line1\nline2", 0, 11, out, sizeof(out)) == 0);
    assert(PSEngNewLinkText("line1\rline2", 0, 11, out, sizeof(out)) == 0);
    assert(PSEngNewLinkText("abc", 0, 2, out, 6) == 0);
    assert(PSEngNewLinkText("abc", 2, 1, out, sizeof(out)) == 0);
    assert(PSEngNewLinkText("abc", 0, 4, out, sizeof(out)) == 0);
    assert(PSEngNewLinkText(NULL, 0, 1, out, sizeof(out)) == 0);
    assert(PSEngNewLinkText("abc", 0, 1, NULL, 8) == 0);
}

static void test_validate_link_selection(void)
{
    Char tooLong[PS_TITLE_MAX + 2];
    UInt16 index;

    assert(PSEngValidateLinkSelection("hello world", 0, 5) == errNone);
    assert(PSEngValidateLinkSelection("hello", 2, 2) == errNone);
    assert(PSEngValidateLinkSelection("   ", 0, 3) != errNone);
    assert(PSEngValidateLinkSelection("a\nb", 0, 3) != errNone);
    assert(PSEngValidateLinkSelection("a\rb", 0, 3) != errNone);
    assert(PSEngValidateLinkSelection(NULL, 0, 1) != errNone);
    assert(PSEngValidateLinkSelection("abc", 2, 1) != errNone);
    assert(PSEngValidateLinkSelection("abc", 0, 4) != errNone);
    for (index = 0; index < PS_TITLE_MAX + 1; index++) {
        tooLong[index] = 'x';
    }
    tooLong[PS_TITLE_MAX + 1] = '\0';
    assert(PSEngValidateLinkSelection(tooLong, 0, PS_TITLE_MAX + 1) != errNone);
}

static void test_link_span_at_selection(void)
{
    const Char *body = "See [[Alice]] and [[bob]]";
    Char target[PS_TITLE_MAX + 1];

    assert(PSEngLinkSpanAtSelection(body, 6, 11, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Alice") == 0);
    assert(PSEngLinkSpanAtSelection(body, 4, 13, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Alice") == 0);
    assert(PSEngLinkSpanAtSelection(body, 18, 23, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "bob") == 0);
    assert(PSEngLinkSpanAtSelection(body, 4, 13 + 5, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkSpanAtSelection(body, 10, 10, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkSpanAtSelection(body, 0, 3, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkSpanAtSelection("bad [[ ]]", 5, 6, target, sizeof(target)) != errNone);
}
```

Call all three from `main()`.

- [ ] **Step 2: Run the test and verify it fails**

Run: `make out/test_engine && ./out/test_engine tests/contract/canonical_cases.tsv`
Expected: compile/link failure because the helpers are missing.
If it passes unexpectedly: the helpers or tests already exist — stop and investigate.

#### GREEN

- [ ] **Step 3: Implement the helpers**

In `src/engine.c` implement `PSEngNewLinkText` with bounds/capacity/line-break checks and direct copy; implement `PSEngValidateLinkSelection` with slice bounds, line-break rejection, bounded copy, and `PSEngValidateTitle`; implement `PSEngLinkSpanAtSelection` using `PSEngCollectLinkSpans` and `PSEngLinkSpanTarget`. Add all three declarations to `src/engine.h`.

- [ ] **Step 4: Run the test and verify it passes**

Run: `make out/test_engine && ./out/test_engine tests/contract/canonical_cases.tsv`
Expected: `engine tests passed`.

#### REFACTOR

- [ ] **Step 5: Look for cleanup opportunities**

Look for: shared slice-bounds/line-break logic between `PSEngNewLinkText` and `PSEngValidateLinkSelection`; partial output on failure; duplicated capacity arithmetic; use existing `PS_TITLE_MAX`/error constants. Keep the helpers pure and free of Palm OS UI calls.
Run: `make out/test_engine && ./out/test_engine tests/contract/canonical_cases.tsv`
Expected: `engine tests passed`.

- [ ] **Step 6: Commit**

```bash
git add src/engine.h src/engine.c tests/host/test_engine.c
git commit -m "feat(links): add selection link helpers"
```

### Task 2: New Link selection focus, selection-aware Link button, and menu path

**Requirement:** Spec New Link details / Session 3 — wrap/replace the selection with validation and inner-text selection, keep 5-way state isolated, make the Link button follow a selected wikilink, and pin the menu path with a contract test.

**Files:**
- Modify: `src/noteform.c`
- Create: `tools/test_new_link_contract.py`

**Interfaces:**
- Consumes: `PSEngNewLinkText`, `PSEngValidateLinkSelection`, `PSEngLinkSpanAtSelection`, existing `PSReadField`, `PSFocusFieldAt`, `PSFollowLink`, `PSActiveField`.
- Produces: static `void PSFocusFieldSelection(FieldType *fieldP, UInt16 fieldID, UInt16 start, UInt16 end);` in `src/noteform.c`.

#### RED

- [ ] **Step 1: Add failing contract tests**

Create `tools/test_new_link_contract.py` using the same `strip_comments`/`function_body`/`case_section` helpers as `tools/test_link_lifecycle_contract.py`. Tests:

- `PSInsertLinkPlaceholder` calls `FldGetSelection`, `PSReadField`, `PSEngValidateLinkSelection`, `PSEngNewLinkText`, `FldInsert`, and `FldSetSelection` (through `PSFocusFieldSelection`); invalid-target path calls `FrmAlert(AlertInvalidLink)`; max-char path keeps `FrmAlert(AlertInsertFailed)`; function body does not assign `sLinkCursor`, `sObjectFocus`, or `sFocusedObject`.
- `PSFocusFieldSelection` exists, calls `FldSetSelection`, `FldDrawField`, and does not contain `sLinkCursor`/`sObjectFocus` assignments.
- `PSHandleLinkButton` calls `FldGetSelection` and `PSEngLinkSpanAtSelection` after `PSReadField` and before `PSEngLinkAtPosition`; its body still contains `PSFollowLink(target)` and the existing `LinkOpenButton`/`LinkList` picker path.
- Menu path pinned: `src/lifecycle.c` `PSAppHandleEvent` handles `MenuNewLinkPlaceholder` when `FrmGetActiveFormID() == NoteForm` and calls `PSInsertLinkPlaceholder()`; `src/app.rcp` still defines the `MenuNewLinkPlaceholder` menu item (unchanged menu ID/shortcut).
- Existing `tools/test_link_lifecycle_contract.py` expectations for deactivation before action remain satisfied.

Run: `python3 tools/test_new_link_contract.py`
Expected: FAIL (missing helpers/calls).

#### GREEN

- [ ] **Step 2: Implement `PSInsertLinkPlaceholder`**

In `src/noteform.c`:

- Keep the active-field lookup and the existing `sLinkCursor.active` deactivate-before-action behavior.
- Get selection with `FldGetSelection(fieldP, &start, &end)` and read the whole field into `gNewBody` via `PSReadField`.
- If `start < end`: call `PSEngValidateLinkSelection(gNewBody, start, end)`; on failure show `AlertInvalidLink` and return without editing (this rejects line breaks, whitespace-only, over-length, and other invalid titles).
- Compute `newLen = start < end ? (end - start) + 4 : 4`; keep the existing max-char check using `FldGetTextLength(fieldP) - (end - start) + newLen > FldGetMaxChars(fieldP)` with `AlertInsertFailed`.
- Allocate a temporary `MemPtr` of `newLen + 1`, fill it with `PSEngNewLinkText(gNewBody, start, end, insertP, newLen + 1)`; if allocation fails, the helper returns 0, or `FldInsert(fieldP, insertP, newLen)` fails, free and show `AlertInsertFailed`.
- Call `PSSyncFieldAfterEdit(fieldP, fieldID)`. If `start < end`, call `PSFocusFieldSelection(fieldP, fieldID, start + 2, start + 2 + (end - start))`; otherwise call `PSFocusFieldAt(fieldP, fieldID, start + 2)`.
- Add `PSFocusFieldSelection` beside `PSFocusFieldAt`: set active form/focus (`FrmSetActiveForm`, `PSSetNoteFocus`), `FldGrabFocus`, `InsPtEnable(true)`, `FldSetSelection`, `FldDrawField`; do not touch link-cursor/object-focus state.

- [ ] **Step 3: Implement selection-aware `PSHandleLinkButton`**

After the existing link-cursor deactivation and `PSReadField(bodyP, gNewBody, sizeof(gNewBody))`, read `FldGetSelection(bodyP, &selStart, &selEnd)`. If `selStart < selEnd` and `PSEngLinkSpanAtSelection(gNewBody, selStart, selEnd, target, sizeof(target)) == errNone`, call `PSFollowLink(target); return;`. Leave the existing insertion-point lookup (`PSEngLinkAtPosition`) and picker fallback unchanged.

- [ ] **Step 4: Run the contract test and full suite**

Run: `python3 tools/test_new_link_contract.py && python3 tools/test_link_lifecycle_contract.py && make test && make sync-test && python3 tools/check_layout.py`
Expected: all pass.

#### REFACTOR

- [ ] **Step 5: Look for cleanup opportunities**

Look for: duplicated focus setup between `PSFocusFieldAt` and `PSFocusFieldSelection`; repeated alert/free paths in `PSInsertLinkPlaceholder` (keep cleanup single-path); bounds/insertion math readability; verify no link-cursor/object-focus assignments were introduced.
Run: `python3 tools/test_new_link_contract.py && python3 tools/test_link_lifecycle_contract.py && make test && make sync-test && python3 tools/check_layout.py`
Expected: all pass.

- [ ] **Step 6: Commit**

```bash
git add src/noteform.c tools/test_new_link_contract.py
git commit -m "feat(links): wrap selected text and follow selected links"
```

### Task 3: Build and device/emulator verification

**Requirement:** Spec Verification / Session 3 — verify New Link behavior in a resource/device build and POSE64/device scenarios before merge.

**Files:** none (verification only; record findings in the session report/ledger).

- [ ] **Step 1: Build the PRC** with the pinned Docker build command.
Expected: exit 0, no PilRC warnings.

- [ ] **Step 2: Verify on POSE64/Palm III scenarios** (if available; otherwise the Session 6 Tungsten E pass covers them):
  - select text → Note → New Link: field becomes `[[text]]` with `text` still selected;
  - with that selection still active, tap Link: follows the target, or shows the existing create-note confirmation if absent;
  - select nothing → Note → New Link: inserts `[[]]` with cursor between brackets;
  - select text spanning a line break → Note → New Link: shows `AlertInvalidLink` and leaves the field unchanged;
  - Note → New Link menu path uses the unchanged menu item ID and dispatch;
  - while selected/wrapped, 5-way Up/Down scroll as before; Center on body enters existing link-cursor mode; tapping body exits it and clears the link-cursor highlight.

Expected: all scenarios match. If any fails, fix with a test and re-run before merging.

- [ ] **Step 3: Record verification**; no commit needed if no files changed.
