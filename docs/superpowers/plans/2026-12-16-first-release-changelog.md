# First Release Changelog Implementation Plan

**Implementation status:** Implemented on `master` (release workflow/changelog/version bump landed in `6bd7523`–`e513da6` and later releases followed the same flow). This plan is kept as the historical execution record.

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Establish `v0.1.0` as the pre-architecture-fix baseline, publish `v0.2.0` through the new release workflow, and leave a curated repository changelog.

**Architecture:** Add a focused changelog test, then write `CHANGELOG.md` and bump the root `VERSION` file inside PR #7. After that PR merges, create the historical baseline tag and the release tag, push them only with explicit confirmation, and verify the Actions run and release assets.

**Tech Stack:** Git tags, GitHub Actions, Python `unittest`, Markdown, GitHub CLI (`gh`).

**Spec:** `docs/superpowers/specs/2026-12-16-changelog-and-first-release-design.md`

## Global Constraints

- Baseline commit is exactly `23f21fcc18ed483238e0801d475503e9157ea1b1` (`23f21fc`, “Auto-detect the installed Palm OS SDK”, 2026-12-01).
- Baseline tag is annotated `v0.1.0` and points to the baseline commit; it is not expected to publish an artifact.
- Release version is exactly `0.2.0`; root `VERSION` must contain exactly `0.2.0`.
- Release tag is annotated `v0.2.0` and must point to post-merge `master` containing the PR #7 workflow content, regardless of whether PR #7 is merged, squashed, or rebased.
- Tag guard remains `tag == v$(cat VERSION)`.
- Release assets are exactly `PalmSid.prc` and `PalmSid.prc.sha256`.
- The pinned workflow image remains `tomari/prc-tools-remix@sha256:64cbe91d0418ca87cb9c249decd08b29bd6f73af6440ce4442671ebb0611cfda`.
- No tag is pushed without explicit user confirmation.
- If `v0.2.0` publishing fails, fix forward with the next patch tag; do not delete or recreate a published tag.

## Review Focus

- A `v0.2.0` tag pushed while `VERSION` is still `0.1.0` would be rejected before publishing — pinned by `tools/test_changelog.py::test_version_is_planned_release` in Task 1.
- A changelog that omits the baseline SHA, release date, or architecture/sync/security themes would not describe this release — pinned by `tools/test_changelog.py` assertions in Task 1.
- A baseline tag pointing at the wrong commit would make “since v0.1.0” meaningless — pinned by `git rev-parse v0.1.0^{commit}` in Task 2 Step 1.
- A release tag that predates PR #7 would not contain `release.yml` and could not publish — pinned by workflow content checks in Task 2 Step 3.
- A release that reports success but lacks one of the two assets would fail the user’s requirement — pinned by the GitHub API asset check in Task 2 Step 6.

---

### Task 1: Curated changelog and version bump

**Files:**
- Create: `CHANGELOG.md`
- Create: `tools/test_changelog.py`
- Modify: `VERSION`
- Commit with this task: `docs/superpowers/specs/2026-12-16-changelog-and-first-release-design.md`, `docs/superpowers/plans/2026-12-16-first-release-changelog.md`

**Interfaces:**
- Consumes: root `VERSION`; commit range `23f21fcc18ed483238e0801d475503e9157ea1b1..701e8b55170a6cdee8db810354018023bbf2df31`.
- Produces: `VERSION` containing `0.2.0`; `CHANGELOG.md` containing `[0.2.0] - 2026-12-16` and `[0.1.0] - 2026-12-01`; `tools/test_changelog.py`.

- [ ] **Step 1: Write the failing test**

Create `tools/test_changelog.py`:

```python
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CHANGELOG = ROOT / "CHANGELOG.md"
VERSION = ROOT / "VERSION"
BASELINE_SHA = "23f21fcc18ed483238e0801d475503e9157ea1b1"


class ChangelogTests(unittest.TestCase):
    def test_version_is_planned_release(self):
        self.assertEqual(VERSION.read_text(encoding="utf-8").strip(), "0.2.0")

    def test_changelog_has_baseline_and_release_sections(self):
        text = CHANGELOG.read_text(encoding="utf-8")
        self.assertIn("## [0.2.0] - 2026-12-16", text)
        self.assertIn("## [0.1.0] - 2026-12-01", text)
        self.assertIn(BASELINE_SHA, text)

    def test_changelog_covers_release_and_architecture_work(self):
        text = CHANGELOG.read_text(encoding="utf-8").lower()
        for phrase in ("release workflow", "version-derived", "architecture", "sync", "security", "layout"):
            self.assertIn(phrase, text)


if __name__ == "__main__":
    unittest.main()
```

- [ ] **Step 2: Run test to verify it fails**

Run: `python3 tools/test_changelog.py`

Expected: FAIL because `CHANGELOG.md` does not exist and `VERSION` is `0.1.0`.

- [ ] **Step 3: Write `CHANGELOG.md`**

Use a short Keep-a-Changelog-style document with a top-level `# Changelog`, a one-line note that versions follow SemVer and the baseline is `v0.1.0`, then these two version sections:

```markdown
## [0.2.0] - 2026-12-16

### Added
- GitHub Actions release workflow that builds and publishes `PalmSid.prc` and `PalmSid.prc.sha256` on version tags.
- VERSION-derived Palm OS `tver` generation and a release policy in `RELEASING.md`.
- Host/sync safety-net coverage and sync wrapper tests added before and during the architecture work.

### Changed
- Architecture modularization across DB access, desktop sync, navigation history, main UI, and app headers.
- Link navigation and note behavior now go through domain-level helpers.
- Palm OS SDK discovery now uses `palmdev-prep` where available.

### Fixed
- Security hardening for AppInfo consistency, YAML quoting, body terminators, and Find/DB boundary checks.
- Sync and PDB handling now preserve state on failures, refuse stale databases, skip unchanged rewrites, and report rename failures.
- Layout validation rejects unrecognized lines and hardens integer constant parsing.
- Conflict artifacts and untitled names use distinct canonical titles; failed link navigation stays out of history.
- Python 3.5 compatibility fallbacks allow the pinned Palm toolchain image to run repository tooling.

Changes in this section are between `23f21fcc18ed483238e0801d475503e9157ea1b1` (`v0.1.0`) and `701e8b55170a6cdee8db810354018023bbf2df31`.

## [0.1.0] - 2026-12-01

Baseline: the working PalmSid app at `23f21fcc18ed483238e0801d475503e9157ea1b1`, before the architecture-fix series began.
```

- [ ] **Step 4: Set the release version**

Replace the contents of `VERSION` with exactly:

```text
0.2.0
```

- [ ] **Step 5: Run tests**

Run: `python3 tools/test_changelog.py && python3 tools/test_release_workflow.py && make check`

Expected: 3 changelog tests OK, 2 workflow tests OK, and `make check` ends with 35 tool tests and 78 sync tests OK.

- [ ] **Step 6: Commit**

```bash
git add CHANGELOG.md VERSION tools/test_changelog.py docs/superpowers/specs/2026-12-16-changelog-and-first-release-design.md docs/superpowers/plans/2026-12-16-first-release-changelog.md
git commit -m "docs(release): add v0.2.0 changelog and bump version"
git push
```

---

### Task 2: Tag baseline and verify the v0.2.0 release

**Files:**
- No source changes expected.

**Interfaces:**
- Consumes: `v0.2.0` from Task 1; PR #7 workflow content; baseline `23f21fcc18ed483238e0801d475503e9157ea1b1`.
- Produces: remote tags `v0.1.0` and `v0.2.0`; verified GitHub Actions run and release assets.

- [ ] **Step 1: Wait for PR #7 to merge**

Confirm with `gh pr view 7 --json state,mergedAt,mergeCommit` that state is `MERGED`; stop and report if it is still open or closed unmerged.

- [ ] **Step 2: Create the baseline tag locally**

Run:

```bash
git fetch origin --prune
git tag -a v0.1.0 -m "PalmSid v0.1.0" 23f21fcc18ed483238e0801d475503e9157ea1b1
git rev-parse v0.1.0^{commit}
```

Expected: output is exactly `23f21fcc18ed483238e0801d475503e9157ea1b1`.

- [ ] **Step 3: Create the release tag locally**

Run:

```bash
git checkout master
git pull --ff-only
test "$(cat VERSION)" = 0.2.0
git tag -a v0.2.0 -m "PalmSid v0.2.0" 2>/dev/null || test "$(git rev-parse v0.2.0^{commit})" = "$(git rev-parse HEAD)"
test -f .github/workflows/release.yml
git grep -q 'softprops/action-gh-release@76df9a0d4636bcedaa4271df5a97749b18adabf5' HEAD -- .github/workflows/release.yml
git grep -q 'PALMOS_SDK=/opt/palmdev/sdk-3.5' HEAD -- .github/workflows/release.yml
git grep -q 'tomari/prc-tools-remix@sha256:64cbe91d0418ca87cb9c249decd08b29bd6f73af6440ce4442671ebb0611cfda' HEAD -- .github/workflows/release.yml
git rev-parse v0.2.0^{commit}
```

Expected: all checks exit 0; final output is the merged `master` commit SHA.

- [ ] **Step 4: Ask for explicit tag-push confirmation**

Ask the user to confirm pushing both tags; do not continue without an affirmative answer.

- [ ] **Step 5: Push tags**

Run: `git push origin refs/tags/v0.1.0 refs/tags/v0.2.0`

Expected: both tag refs are created on `origin`; no branch push occurs.

- [ ] **Step 6: Observe the release workflow**

Run:

```bash
/Users/dlyakh/Downloads/gh_2.107.0_macOS_amd64/bin/gh run list --repo dliakh/PalmSid --workflow release --limit 5
```

Expected: one run for `v0.2.0`; both `test` and `build-release` jobs succeed. No publishing run is expected for `v0.1.0` because its commit predates the workflow file.

- [ ] **Step 7: Verify release assets and checksum**

Run:

```bash
/Users/dlyakh/Downloads/gh_2.107.0_macOS_amd64/bin/gh api repos/dliakh/PalmSid/releases/tags/v0.2.0 --jq '.assets[].name'
```

Expected output contains exactly `PalmSid.prc` and `PalmSid.prc.sha256`.

Then run:

```bash
tmp=$(mktemp -d)
mkdir -p "$tmp/out"
/Users/dlyakh/Downloads/gh_2.107.0_macOS_amd64/bin/gh api repos/dliakh/PalmSid/releases/tags/v0.2.0 --jq '.assets[] | select(.name == "PalmSid.prc") | .browser_download_url' | xargs curl -fsSL -o "$tmp/out/PalmSid.prc"
/Users/dlyakh/Downloads/gh_2.107.0_macOS_amd64/bin/gh api repos/dliakh/PalmSid/releases/tags/v0.2.0 --jq '.assets[] | select(.name == "PalmSid.prc.sha256") | .browser_download_url' | xargs curl -fsSL -o "$tmp/out/PalmSid.prc.sha256"
(cd "$tmp" && shasum -a 256 -c out/PalmSid.prc.sha256)
```

Expected: `out/PalmSid.prc: OK`.

- [ ] **Step 8: Report results**

Report the Actions run URL, release URL, tag SHAs, and checksum verification result. Do not create another release unless the user asks for a fix-forward patch.
