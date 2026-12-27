# Releasing PalmSid

## Branching and integration

- Keep local `master` stable and synced with `origin/master`. Do not develop
  feature work directly on `master` or push directly to `master`; work reaches
  `master` through merged GitHub pull requests (PRs).
- Create a short-lived feature/fix/docs branch off up-to-date local `master`
  (for example `feat/<topic>`, `fix/<topic>`, or `docs/<topic>`). Publish it
  to GitHub immediately (`git push -u origin <branch>`) and push updates
  regularly while work is in progress.
- Commit designs, plans, code, and tests on the branch, run checks/review, and
  rebase or merge `master` into it if `master` moved. When the work is complete
  and ready for release/integration, open a GitHub pull request into `master`
  and merge it on GitHub. After merging, delete the merged branch on GitHub
  (GitHub's **Delete branch** button or `git push origin --delete <branch>`);
  keeping the local branch is optional.
- After a PR merge, update local `master` (`git switch master && git pull
  --ff-only`) before creating the next branch.
- Create release branches as `release/vX.Y.Z` from up-to-date local `master`,
  publish them to GitHub, and keep them updated like feature branches; do not
  put unrelated work on a release branch.

## Release steps

1. Create a `release/vX.Y.Z` branch from up-to-date, integrated local `master`
   and push it to GitHub. Update `VERSION` to `X.Y.Z`, add the `CHANGELOG.md`
   section, update `docs/releasing/RELEASE_NOTES.md` (release summary and known
   issues deferred from this release), and update `tools/test_changelog.py`.
2. Commit and push the release-prep changes to the release branch.
3. Run full verification: `make test`, `make sync-test`, `python3 tools/check_layout.py`, and the device build producing `out/PalmSid.prc` (see [Device build](#device-build)).
4. Physical testing: install that untagged `out/PalmSid.prc` on the developer's Tungsten E and run the [physical-test checklist](docs/releasing/physical-test-checklist.md). Extend the checklist whenever a release adds or changes user-visible behavior. Do not merge the release PR or any other PR to `master` yet, do not push any tag, and freeze `master` while the release candidate is being tested.
5. If physical testing finds issues, fix them in a follow-up commit on the release branch (push it), rebuild, re-run the verification suite, and re-run the affected items in the [physical-test checklist](docs/releasing/physical-test-checklist.md).
6. After explicit developer approval of the physical test, confirm the release branch still contains the tested commit and that `master` has not moved in a way that conflicts with it (no other PR merged while testing; if it did, integrate `master`, re-run the full verification suite, and repeat physical testing). Open/merge the release pull request on GitHub into `master`, then delete the merged branch on GitHub. Update local `master`:
   ```sh
   git switch master
   git pull --ff-only
   test "$(git rev-parse master^{tree})" = "$(git rev-parse <tested-sha>^{tree})"
   ```
   `<tested-sha>` is the commit on the release branch whose `out/PalmSid.prc`
   passed physical testing. If `master`'s tree differs (for example a merge
   conflict resolution changed it), stop and re-run verification/physical
   testing on the final tree before tagging.
7. Run the local pre-flight for the tag-triggered checks, then create and push the annotated tag on `<tested-sha>`:
   ```sh
   test "v$(tr -d ' \n\r' < VERSION)" = "vX.Y.Z"
   grep -F "VERSION ID <id> \"$(tr -d ' \n\r' < VERSION)\"" out/version.rcp
   git tag -a vX.Y.Z <tested-sha> -m "PalmSid vX.Y.Z"
   git push origin vX.Y.Z
   ```
   `<id>` is the `VERSION ID` literal pinned in `.github/workflows/release.yml`; it must match the ID emitted by the Makefile. Pushing the tag triggers `.github/workflows/release.yml`, which builds the PRC from that same tested commit. Do not push the tag earlier — the GitHub release is created by that workflow.
8. Verify the GitHub release publishes `PalmSid.prc`, `PalmSid.prc.sha256`, and the `palmsid_sync` wheel/sdist assets.
9. If the tag-triggered workflow fails before publication, do not move or delete the pushed tag. For a transient failure, re-run failed jobs for the same tag (`gh run rerun --failed`); if a code, workflow, or configuration change is required, fix it forward on a fix branch published and merged via GitHub PR into `master`, bump `VERSION` to the next patch version, and follow the release steps again. Once a GitHub release is published, never move its tag.

## Versioning

- The canonical app version is the root `VERSION` file (SemVer `MAJOR.MINOR.PATCH`, no `v` prefix).
- The Palm OS launcher app-info version (`tver`) is generated from `VERSION` at build time; Palm OS Launchers read the `tver` resource at ID 1000. Keep the ID emitted by the Makefile, the CI workflow check, and any contract tests that pin it in sync when changing it.
- Bump only for meaningful changes:
  - patch = fix
  - minor = user-visible feature or sync/behavior change
  - major = breaking DB/sync format
- The app version is independent of the PalmSidDB schema version (`PS_DB_SCHEMA_CURRENT` / AppInfo schema bytes).
- `tools/test_changelog.py` pins the expected release version and changelog sections; update it in the release-prep commit.

## Release steps

1. Create a `release/vX.Y.Z` branch from up-to-date, integrated local `master`, then update `VERSION` to `X.Y.Z`, add the `CHANGELOG.md` section, update `docs/releasing/RELEASE_NOTES.md` (release summary and known issues deferred from this release), and update `tools/test_changelog.py`.
2. Commit the release-prep changes.
3. Run full verification: `make test`, `make sync-test`, `python3 tools/check_layout.py`, and the device build producing `out/PalmSid.prc` (see [Device build](#device-build)).
4. Physical testing: install that untagged `out/PalmSid.prc` on the developer's Tungsten E and run the [physical-test checklist](docs/releasing/physical-test-checklist.md). Extend the checklist whenever a release adds or changes user-visible behavior. Do not push `master` or any tag yet (a local-only tag is harmless only if never pushed), and freeze `master`: merge no other work while the release candidate is being tested.
5. If physical testing finds issues, fix them in a follow-up commit, rebuild, re-run the verification suite, and re-run the affected items in the [physical-test checklist](docs/releasing/physical-test-checklist.md).
6. After explicit developer approval of the physical test, confirm `master` is still at the commit the release branch was cut from — no other work has merged while the candidate was in testing. Merge the final tested release branch into local `master` with a fast-forward merge:
   ```sh
   git switch master
   git merge --ff-only <release-branch>
   ```
   If the merge cannot fast-forward, stop: integrate `master` into the release branch, re-run the full verification suite, and repeat the physical test on the rebuilt `out/PalmSid.prc` before requesting approval again. Confirm that `master`'s tree is the tested commit's tree, then push `master`:
   ```sh
   test "$(git rev-parse master^{tree})" = "$(git rev-parse <tested-sha>^{tree})"
   git push origin master
   ```
   `<tested-sha>` is the commit whose `out/PalmSid.prc` passed physical testing (with a fast-forward merge, also `master`'s HEAD).
7. Run the local pre-flight for the tag-triggered checks, then create and push the annotated tag on the tested commit:
   ```sh
   test "v$(tr -d ' \n\r' < VERSION)" = "vX.Y.Z"
   grep -F "VERSION ID <id> \"$(tr -d ' \n\r' < VERSION)\"" out/version.rcp
   git tag -a vX.Y.Z <tested-sha> -m "PalmSid vX.Y.Z"
   git push origin vX.Y.Z
   ```
   `<id>` is the `VERSION ID` literal pinned in `.github/workflows/release.yml`; it must match the ID emitted by the Makefile. Pushing the tag triggers `.github/workflows/release.yml`, which builds the PRC from that same tested commit. Do not push the tag earlier — the GitHub release is created by that workflow.
8. Verify the GitHub release publishes `PalmSid.prc`, `PalmSid.prc.sha256`, and the `palmsid_sync` wheel/sdist assets.
9. If the tag-triggered workflow fails before publication, do not move or delete the pushed tag. For a transient failure, re-run failed jobs for the same tag (`gh run rerun --failed`); if a code, workflow, or configuration change is required, fix it forward on a feature/fix branch integrated into local `master`, bump `VERSION` to the next patch version, and follow the release steps again. Once a GitHub release is published, never move its tag.

## Device build

`make build` needs the Palm OS SDK and PilRC toolchain; `make check-tools` verifies it. Use the native toolchain when it is installed; otherwise build in the pinned Docker image used by CI:

```sh
docker run --rm \
  -e U="$(id -u)" -e G="$(id -g)" \
  -e PALMOS_SDK=/opt/palmdev/sdk-3.5 \
  -e PYTHON=python3 \
  -v "$PWD:/workspace" \
  -w /workspace \
  tomari/prc-tools-remix@sha256:64cbe91d0418ca87cb9c249decd08b29bd6f73af6440ce4442671ebb0611cfda \
  sh -c '
    if ! command -v python3 >/dev/null 2>&1; then
      apt-get update
      DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends python3
    fi
    make clean && make build
    test -f out/PalmSid.prc
    chown -R "$U:$G" /workspace/out
  '
```

Container builds run as root and leave `out/` root-owned; the command returns ownership to your host user.

## Automated release artifacts

Pushing a `vX.Y.Z` tag starts `.github/workflows/release.yml`. It runs the host and sync tests, verifies that the tag matches `VERSION`, builds `out/PalmSid.prc`, and publishes `PalmSid.prc` plus `PalmSid.prc.sha256` to the GitHub release for that tag. The same workflow also builds and smoke-tests the `palmsid_sync` Python wheel and sdist from that `VERSION`/tag, and attaches `dist/*` (the wheel and sdist) to the GitHub release.

The workflow verifies that the generated `out/version.rcp` contains an expected `VERSION ID` literal; that literal must match the ID emitted by the Makefile. Whenever the version resource ID changes, update the Makefile, the workflow check, and any contract tests that pin it in the same change.

The CI build runs in the pinned Docker image `tomari/prc-tools-remix@sha256:64cbe91d0418ca87cb9c249decd08b29bd6f73af6440ce4442671ebb0611cfda` and uses `/opt/palmdev/sdk-3.5`.
