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
