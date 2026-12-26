# PalmSid agent guide

PalmSid is a Palm OS 3.5 note-taking app (68k PRC, C89, 160x160 UI) with an
Obsidian sync tool. `README.md` covers build and sync usage; `RELEASING.md`
covers versioning and the release gate; `handoff.md` (local, untracked) records
machine-specific details when present.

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
5. **Commit the design and plans before implementation.**
6. **Implement** with `subagent-driven-development` or `executing-plans`.
   Fresh subagents do not inherit this conversation; give them the spec/plan
   paths, branch, constraints, and acceptance checks. Use TDD, run
   `verification-before-completion`, and get review before merging.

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

- Never push `master` or any tag before manual physical testing on the
  Tungsten E and explicit developer approval. A local-only tag is harmless
  only if it is never pushed.
- Release prep builds the untagged `out/PalmSid.prc` candidate and updates
  `VERSION`, `CHANGELOG.md`, and `tools/test_changelog.py`. After approval,
  merge the final tested commit to `master`, push `master`, then push annotated
  tag `vX.Y.Z`. The tag push triggers `.github/workflows/release.yml`.
- If any fix lands after physical testing, rebuild, re-run the relevant
  physical checks, and tag only the final tested commit.
- Release prep and CI must run `make test`, `make sync-test`,
  `python3 tools/check_layout.py`, and the device build (`make build`; natively
  or via the pinned Docker image).
