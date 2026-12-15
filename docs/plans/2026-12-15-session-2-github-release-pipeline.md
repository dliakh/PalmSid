# Session 2: GitHub Tag Release Pipeline Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** When a version tag (`vX.Y.Z`) is pushed, GitHub Actions builds `PalmSid.prc` and publishes it as a release artifact on the GitHub project page.

**Architecture:** A GitHub Actions workflow triggers on `v*` tags. It runs host/sync tests, verifies the tag matches `VERSION` (Session 1), builds the 68k PRC using a verified Palm toolchain, then creates/updates the GitHub Release and uploads the PRC (+ checksum).

**Tech Stack:** GitHub Actions, Ubuntu runner, prc-tools (m68k-palmos-gcc/obj-res) + build-prc + pilrc + Palm OS SDK, `gh`/release action.

**Spec:** User request (this conversation): "add a GitHub pipeline so that when we tag a new version an artifact (binary) would be built and published threre on the GitHub's project page." Depends on Session 1 (`VERSION` file + `tver` resource + tag convention).

## Global Constraints

- Trigger is a pushed SemVer tag `vX.Y.Z` (matches Session 1 convention). Do not publish on ordinary branch pushes.
- The built artifact is `out/PalmSid.prc` (the Palm binary). Release name = tag.
- Tag must match `VERSION` (`v$(cat VERSION) == <tag>`); fail the workflow on mismatch to avoid publishing a mis-versioned binary.
- Use least-privilege workflow permissions (`contents: write` only where needed for release publishing).
- Do NOT guess a Palm toolchain container/image. The toolchain source must be pinned and verified (this is the main risk).
- Keep existing local build/test behavior unchanged.

## Review Focus

- Toolchain supply is pinned (image digest or checksummed artifacts) and actually builds this repo on Linux — unpinned `latest` toolchain images are a reproducibility/supply-chain risk.
- Tag/version mismatch is a hard failure before publishing.
- Workflow does not leak secrets; it only needs `GITHUB_TOKEN` contents:write.
- Release is idempotent enough for reruns (re-upload/replace asset) or fails clearly.

---

### Task 1: Confirm/lock the Palm toolchain source for CI (spike, decision gate)

**Files:**
- (No committed files required for the spike itself; record the decision in the workflow PR/commit message or a short note in `RELEASING.md`.)

**Context:** Local build uses `m68k-palmos-gcc`, `m68k-palmos-obj-res`, `build-prc`, `pilrc`, and a Palm OS SDK (see `Makefile`, `tools/find_palmos_sdk.py`). Stock GitHub Ubuntu runners do not have these.

- [ ] **Step 1: Evaluate candidate toolchain sources (pick one, pin it)**

Candidates (in preference order):
1. **Pinned container image** providing prc-tools + pilrc + Palm OS SDK (reproducible). Verify by running `make build` inside it against this repo. Pin by digest (`image@sha256:...`), not a floating tag.
2. **Scripted install** of pinned, checksummed toolchain/SDK artifacts (e.g. archived prc-tools/pilrc/SDK tarballs). Verify checksums and that `make build` succeeds.
3. **Self-hosted runner** with the toolchain preinstalled (least portable; only if 1/2 are not viable).

- [ ] **Step 2: Spike verification**

Run (inside the chosen environment): `make clean && make build`
Expected: `out/PalmSid.prc` produced; `out/version.rcp` shows the version; exit 0.

Also confirm the environment provides: `m68k-palmos-gcc`, `m68k-palmos-obj-res`, `build-prc`, `pilrc`, and an SDK containing `include/PalmOS.h` and `lib/m68k-palmos-coff` (the paths `make check-tools` validates).

- [ ] **Step 3: Record the decision**

Document the chosen source/pin in the workflow as comments and (optionally) in `RELEASING.md` (e.g. "CI builds with <image@digest>" or "CI installs <artifact + sha256>").

- [ ] **Step 4: Gate**

Do not proceed to Task 2 until the chosen source builds this repo successfully. If none work, stop and escalate (do not fake a green release pipeline).

### Task 2: Add the release workflow

**Files:**
- Create: `.github/workflows/release.yml`
- (Optional) Modify: `RELEASING.md` to mention the automated release

- [ ] **Step 1: Create the workflow skeleton (trigger + permissions)**

```yaml
name: release

on:
  push:
    tags:
      - 'v*'

permissions:
  contents: write

jobs:
  test:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: Host + sync tests
        run: |
          make test
          make sync-test
```
(Adjust checkout/setup only as needed; no Python/pip deps required.)

- [ ] **Step 2: Add version/tag guard**

In the build job (before building), fail on mismatch:
```sh
tag="${GITHUB_REF_NAME}"
file_version="v$(tr -d ' \n\r' < VERSION)"
test "$tag" = "$file_version" || { echo "tag $tag != VERSION $file_version" >&2; exit 1; }
```
This ensures the tag and the embedded `tver` version agree.

- [ ] **Step 3: Add PRC build job using the pinned toolchain**

Example shape (adapt to the Task 1 decision):
```yaml
  build-release:
    needs: test
    runs-on: ubuntu-latest
    container:
      image: <PINNED_IMAGE@sha256:...>   # decided in Task 1; DO NOT use floating tag
    steps:
      - uses: actions/checkout@v4
      - name: Verify tag matches VERSION
        run: |
          tag="${GITHUB_REF_NAME}"
          file_version="v$(tr -d ' \n\r' < VERSION)"
          test "$tag" = "$file_version" || { echo "tag $tag != VERSION $file_version" >&2; exit 1; }
      - name: Build PRC
        run: |
          make clean && make build
          test -f out/PalmSid.prc
      - name: Checksum
        run: sha256sum out/PalmSid.prc > out/PalmSid.prc.sha256
      - name: Publish GitHub Release
        uses: softprops/action-gh-release@<PINNED_SHA>
        with:
          files: |
            out/PalmSid.prc
            out/PalmSid.prc.sha256
          generate_release_notes: true
```
Notes:
- Pin `actions/checkout` and the release action by commit SHA (supply-chain hygiene) or at minimum a major version you trust; prefer SHA.
- If not using a container, replace the container block with the verified scripted install from Task 1.
- Confirm `make`/`python3`/`cc` availability in the chosen container; install only if missing and pinned.

- [ ] **Step 4: Local sanity checks**

Run: `python3 -c "import yaml,sys; yaml.safe_load(open('.github/workflows/release.yml'))"` if PyYAML is available, else basic parse check; at minimum `cat`/eyeball YAML structure.
Run: `make test && make sync-test` (ensure workflow-adjacent changes didn't break anything).

- [ ] **Step 5: Commit**

```bash
git add .github/workflows/release.yml RELEASING.md
git commit -m "ci(release): build and publish PalmSid.prc on version tags"
```

### Task 3: End-to-end verification

**Files:**
- No source changes expected.

- [ ] **Step 1: Dry-run / preflight**

- Confirm `git tag -l` shows existing `v0.1.0` and `VERSION` reads `0.1.0`.
- Confirm workflow YAML references the pinned toolchain decided in Task 1.
- Optionally run the build job steps locally inside the same container/image used by CI.

- [ ] **Step 2: Real verification (on push)**

After merging to the default branch:
- Bump `VERSION` to the next real version when a meaningful change lands (Session 1 policy), commit.
- Create tag: `git tag -a vX.Y.Z -m "PalmSid vX.Y.Z"` and `git push origin <branch> --tags` (or push tag).
- Observe GitHub Actions run for the tag: `test` passes, `build-release` passes.
- Confirm GitHub Release `vX.Y.Z` exists and contains `PalmSid.prc` (+ `.sha256`).

- [ ] **Step 3: Failure-mode check (mental/optional)**

- A tag not matching `VERSION` fails before publish (guard in Step 2 of Task 2).
- Re-running the workflow does not publish a wrong-version binary.

## Done when
- Pushing a valid `vX.Y.Z` tag produces a GitHub Release with `PalmSid.prc` (and checksum) built from that tag.
- Tag/version mismatch blocks publishing.
- Toolchain source is pinned and documented.
