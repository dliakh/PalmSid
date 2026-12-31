# PalmSid agent guide

PalmSid is a Palm OS 3.5 note-taking app (68k PRC, C89, 160x160 UI) with an
Obsidian sync tool. `README.md` covers build and sync usage; `RELEASING.md`
covers versioning and the release gate; `handoff.md` (local, untracked) records
machine-specific details when present.

## Branch policy

- Never do feature work directly on `master` or push directly to `master`;
  keep local `master` stable and synced with `origin/master`. Work reaches
  `master` through merged GitHub pull requests (PRs).
- Create a short-lived feature/fix/docs branch off up-to-date local `master`
  (for example `feat/<topic>`, `fix/<topic>`, or `docs/<topic>`). Publish it
  to GitHub immediately (`git push -u origin <branch>`) and push updates
  regularly while the work is in progress.
- Commit designs, plans, code, and tests on that branch. Run verification and
  review on the branch; if `master` moved, merge/rebase `master` into the
  branch and re-run checks.
- When the work is complete and ready for release/integration, open a GitHub
  pull request (PR/MR) into `master` and merge it on GitHub. After the merge,
  delete the merged branch on GitHub (GitHub's **Delete branch** button or
  `git push origin --delete <branch>`); keeping the local branch is optional.
  Then update local `master` (`git switch master && git pull --ff-only`)
  before starting the next branch.
- Release preparation uses a `release/vX.Y.Z` branch off up-to-date local
  `master`, also published on GitHub and kept updated like a feature branch.
  Do not develop unrelated features on a release branch. Merge its PR on
  GitHub only after physical testing and explicit developer approval, delete
  the remote branch after merge, and tag the tested commit per the release
  gate.
- Push tags only as part of the release gate. Leave machine-local untracked
  files alone.

## Workflow for non-trivial changes

1. **Design** with the `brainstorming` skill; write the design to
   `docs/superpowers/specs/YYYY-MM-DD-<topic>-design.md`.
2. **Review the design** with `/pushback` before implementation; apply agreed
   changes to the design.
3. **Plan** with the `writing-plans` skill only after the design is settled;
   write implementation plans to `docs/superpowers/plans/`.
4. **Align** with `/alignment <design> <plans...>` after the plan is written
   and after any later design change. Alignment rewrites tasks into
   RED/GREEN/REFACTOR form; resolve its findings in the plan.
5. **Commit the design and plans before implementation** on the workstream's
   feature/fix branch.
6. **Implement** with `subagent-driven-development` or `executing-plans`.
   Fresh subagents do not inherit this conversation; give them the spec/plan
   paths, branch, constraints, and acceptance checks. Use TDD, run
   `verification-before-completion`, and get review before merging via GitHub
   pull request into `master`.

Do not start implementation while the design and plans disagree or are
uncommitted.

For a small same-module fix (1-3 files) use `/vibe` instead of the full
design/plan pipeline, except DB/PDB schema or sync behavior, version/resource
IDs, and Palm UI resource layouts, which always take the full design/plan
pipeline.

## Commands

- `make test` — host C tests + Python tool contract tests.
- `make sync-test` — sync Python tests.
- `python3 tools/check_layout.py` — form layout/resource overlap check.
- `make build` — device PRC build; needs the Palm OS SDK/PilRC toolchain
  (`make check-tools` verifies it). Use the native toolchain when installed;
  otherwise build in the pinned Docker image with the command in `RELEASING.md`.
  Container builds run as root and leave `out/` root-owned, so return ownership
  after a container build.
- `make emulate ROM_IMAGE=... EMU_ARGS='...'` — POSE64 when the emulator and a
  ROM are available.

PilRC warnings are fatal. Tests use only the Python standard library. Host C
test recipes use `-std=c89 -Wall -Werror -Wno-multichar -Itests/host -Isrc`.
Contract tests under `tools/` pin layout, resource IDs, and behavior; update
them deliberately when behavior changes — do not weaken them just to pass.

## Design principles

- Avoid artificial limitations. Allow valid user data and names even when they
  contain awkward characters, and only disallow what the platform or format
  truly cannot represent. Warn the user about consequences instead of silently
  blocking or rewriting their choice. The UNIX filename model is the reference:
  `/` (and NUL) are disallowed for technical reasons, while characters such as
  `|`, `[`, `]`, `*`, or newlines are permitted with their consequences made
  clear. Apply the same rule to PalmSid features, for example allowing `|` in
  note titles while warning that wikilinks cannot address such titles, rather
  than forbidding the character.

## Repository rules

- Keep `VERSION`, the version resource ID emitted by the Makefile, and the
  expected literal check in `.github/workflows/release.yml` in sync. Whenever
  the version resource ID changes (Palm OS Launchers read `tver` at ID 1000),
  update the Makefile, the workflow check, and any contract tests that pin it
  in the same change.
- Database/PDB schema and sync behavior are compatibility contracts; change
  them only through an explicit design/plan.
- Do not commit or delete machine-local untracked files: `handoff.md`,
  `docs/reference/` (copyrighted local reference material), and local
  review/backup files. Stage files with explicit paths (`git add <path>`); never
  use `git add -A` or directory-level `git add docs`.

## Release gate

- Never merge a release PR or push any tag before manual physical testing on
  the Tungsten E and explicit developer approval. A local-only tag is harmless
  only if it is never pushed.
- Feature and release branches are published on GitHub and updated regularly
  while work continues. `master` changes only through merged GitHub PRs.
- Release prep happens on a published `release/vX.Y.Z` branch off up-to-date
  local `master` and builds the untagged `out/PalmSid.prc` candidate. It
  updates `VERSION`, `CHANGELOG.md`, `docs/releasing/RELEASE_NOTES.md`, and
  `tools/test_changelog.py`. After approval, merge the final tested release
  PR on GitHub, delete the remote release branch, update local `master`,
  verify its tree matches the tested commit tree, then push annotated tag
  `vX.Y.Z` on the tested commit. The tag push triggers
  `.github/workflows/release.yml`.
- If any fix lands after physical testing, push it to the release branch,
  rebuild, re-run the relevant physical checks, and tag only the final tested
  commit.
- If a tag workflow fails before publication, leave the pushed tag untouched;
  fix forward on a fix branch published and merged via GitHub PR into
  `master`, bump `VERSION` to the next patch version, and follow
  `RELEASING.md`.
- Release prep and CI must run `make test`, `make sync-test`,
  `python3 tools/check_layout.py`, and the device build (`make build`; natively
  or via the pinned Docker image). If the native toolchain is SDK 5r3 but CI
  uses SDK 3.5, verify the pinned Docker build before tagging.
