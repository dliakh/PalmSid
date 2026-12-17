# Releasing PalmSid

## Versioning

- The canonical app version is the root `VERSION` file (SemVer `MAJOR.MINOR.PATCH`, no `v` prefix).
- The Palm OS system/launcher app-info version (`tver`) is generated from `VERSION` at build time; the in-app About dialog does not show the version.
- Bump only for meaningful changes:
  - patch = fix
  - minor = user-visible feature or sync/behavior change
  - major = breaking DB/sync format
- The app version is independent of the PalmSidDB schema version (`PS_DB_SCHEMA_CURRENT` / AppInfo schema bytes).

## Release steps

1. Update `VERSION` to `X.Y.Z`.
2. Commit the change.
3. Create an annotated tag: `git tag -a vX.Y.Z -m "PalmSid vX.Y.Z"`.
4. Push the commit and tag.

## Automated release artifacts

Pushing a `vX.Y.Z` tag starts `.github/workflows/release.yml`. It runs the host and sync tests, verifies that the tag matches `VERSION`, builds `out/PalmSid.prc`, and publishes `PalmSid.prc` plus `PalmSid.prc.sha256` to the GitHub release for that tag. The same workflow also builds and smoke-tests the `palmsid_sync` Python wheel and sdist from that `VERSION`/tag, and attaches `dist/*` (the wheel and sdist) to the GitHub release.

The CI build runs in the pinned Docker image `tomari/prc-tools-remix@sha256:64cbe91d0418ca87cb9c249decd08b29bd6f73af6440ce4442671ebb0611cfda` and uses `/opt/palmdev/sdk-3.5`.
