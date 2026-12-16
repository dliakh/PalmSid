# Prompt 3 - Versioning and release pipeline (planning)

## User request

> We'd need now to add two things: version changes when we do actually change something that matters (I mean semantic versioninig, tagging, displaying the current version number in the application info on the Palm itself). And we'd need to add a GitHub pipeline so that when we tag a new version an artifact (binary) would be built and published threre on the GitHub's project page.
>
> (makes sense to plan the two changes then implement them (optionally) in a several subsequent separate sessions)

## Clarification / decisions

- "Application info on the Palm itself" means the **Palm OS system app-info/version** (`tver` resource the launcher/OS shows), for sure.
- The in-app About dialog exists (`Menu > Note > About`) but **must not** duplicate the version. Palm OS system app-info version is enough; no version added to About.
- Work split into two separate sessions/plans:
  1. `docs/plans/2026-12-15-session-1-app-version-tver.md` - app version identity (`VERSION` source of truth + Palm OS `tver` + tagging policy).
  2. `docs/plans/2026-12-15-session-2-github-release-pipeline.md` - GitHub Actions tag-triggered build + publish `PalmSid.prc` release artifact (pinned/verified Palm toolchain; main risk).

## Project documentation principle (stated by user)

- General principle: documentation should make it possible to reproduce the source code from the prompts.
- Keep important documents tracked in git so development can continue on another machine without losing context (`git pull` and continue).
