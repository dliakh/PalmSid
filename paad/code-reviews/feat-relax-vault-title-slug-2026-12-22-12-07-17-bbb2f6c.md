# Agentic Code Review: feat/relax-vault-title-slug

> **Historical snapshot (commit `bbb2f6c`).** This review predates later commits on
> `feat/relax-vault-title-slug` and is superseded by
> `feat-relax-vault-title-slug-2026-12-22-15-10-54-adb496a.md`. Findings, line counts,
> intent-document status, and backlog notes below reflect `bbb2f6c` only and are not
> kept up to date.

* **Date:** 2026-12-22 12:07:17
* **Model:** DeepSeek V4.1 Flash 1214
* **PAAD version:** 2.1.0
* **Branch:** feat/relax-vault-title-slug -> master
* **Commit:** bbb2f6c6913cd92d969413b581a40069e1b26482
* **Files changed:** 3 | **Lines changed:** +578 / -9
* **Diff size category:** Large

## Executive Summary

The branch delivers the intended filename-slug relaxation (`slugify_title` now preserves printable punctuation) with accompanying tests. In-scope, the Logic review found one boundary-case issue in `slugify_title`; another in-scope finding is security-related and is recorded in the security report. The highest-severity findings are in the security report; the remaining out-of-scope item is a scope-creep test-file addition noted below.

## Critical Issues

None found.

## Important Issues

1 security finding(s) written to paad/security/code-review-feat-relax-vault-title-slug-2026-12-22-12-07-17-bbb2f6c.md

## Suggestions

- [S1] `sync/palmsid_vault.py:139-142` — Truncating the slug after trimming can leave a trailing dot or space; truncate first, then re-strip and re-apply the `"note"` fallback (Bug class: Logic; Confidence: Medium; Found by: Logic & Correctness (`DeepSeek V4.1 Flash 1214`)).

## Out of Scope

> **Handoff instructions for any agent processing this report:** The findings below are
> pre-existing bugs that this branch did not cause or worsen. Do **not** assume they
> should be fixed on this branch, and do **not** assume they should be skipped.
> Instead, present them to the user **batched by tier**: one ask for all out-of-scope
> Critical findings, one ask for all Important, one for Suggestions. For each tier, the
> user decides which (if any) to address. When you fix an out-of-scope finding, remove
> its entry from the backlog that holds it by ID — `paad/code-reviews/backlog.md`, or
> `paad/security/backlog.md` when this is the security report.

### Out-of-Scope Critical

1 security finding(s) written to paad/security/code-review-feat-relax-vault-title-slug-2026-12-22-12-07-17-bbb2f6c.md

### Out-of-Scope Important

None found.

### Out-of-Scope Suggestions

1 security finding(s) written to paad/security/code-review-feat-relax-vault-title-slug-2026-12-22-12-07-17-bbb2f6c.md

## Out-of-Scope Additions

> **Handoff instructions for any agent processing this report:** The entries below are code this branch added that the spec did not promise. They may be legitimate "while I'm here" fixes for issues exposed by this work, or scope creep that should live in a separate PR. Do **not** assume they should stay on this branch, and do **not** assume they should be reverted. Present them to the user **as a single batched ask**: "These M additions weren't promised by the spec — keep, split into a separate PR, or revert?" The user decides per item.
>
> Out-of-scope additions are flagged for this PR only — they do not persist to either backlog.

### [OOSA1] New `sync/test_vault.py` adds broad test coverage beyond the spec-requested slugify cases

- **File:** `sync/test_vault.py:1`
- **Bug class:** Spec Compliance
- **Addition:** The branch adds a 520-line new `sync/test_vault.py`. The design spec's "Tests to add" section only requests specific `slugify_title` cases in this file (plus three sync round-trip/rename tests in `sync/test_sync.py`). Most of the file covers unrelated pre-existing behavior: frontmatter parsing/rendering, `safe_vault_path` symlink containment, `choose_filename`/conflict naming, `choose_conflict_filename`, `conflict_note`, and trash-artifact behavior. Two of those tests codify the pre-existing vulnerabilities reported in the security report.
- **Suggested intent source:** `docs/superpowers/specs/2026-12-22-relax-vault-title-slug-design.md` ("Tests to add") and `docs/superpowers/plans/2026-12-22-relax-vault-title-slug.md` (untracked; the plan only instructs adding `VaultFilenameTests` methods to `sync/test_vault.py`, not the rest of the new file).
- **Confidence:** High
- **Found by:** Spec Compliance (`big-pickle`)

## Review Metadata

- **Agents dispatched:** Logic & Correctness — findings (4); Error Handling & Edge Cases — findings (1); Contract & Integration — findings (1); Concurrency & State — bailed: no-surface; Security — findings (3); Spec Compliance — findings (1)
- **Scope:** Changed: `sync/palmsid_vault.py`, `sync/test_sync.py`, `sync/test_vault.py`. Adjacent (traced via one-level caller/importer grep of the `palmsid_vault` public API): `sync/palmsid_sync.py`, `sync/palmsid_pdb.py`, `sync/palmsid_state.py`.
- **Raw findings:** 10
- **Verified findings:** 5
- **Filtered out:** 10 - 5 = 5 (reasons in the security report)
- **Out-of-scope findings:** 2 (Critical: 1, Important: 0, Suggestion: 1)
- **Out-of-scope additions:** 1
- **Backlog:** 0 new entries added, 0 re-confirmed (see `paad/code-reviews/backlog.md`)
- **Security:** 3 finding(s) written to `paad/security/code-review-feat-relax-vault-title-slug-2026-12-22-12-07-17-bbb2f6c.md`; security backlog: 2 new, 0 re-confirmed on this machine
- **Steering files consulted:** none found
- **Intent sources consulted:** `docs/superpowers/specs/2026-12-22-relax-vault-title-slug-design.md` (untracked), `docs/superpowers/plans/2026-12-22-relax-vault-title-slug.md` (untracked), recent commit messages (`bbb2f6c`, `564452a`), branch name
- **Verifier warnings:** none
