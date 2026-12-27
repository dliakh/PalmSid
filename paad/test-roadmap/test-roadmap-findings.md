## F1 — Overlong `[[link]]` targets are silently truncated instead of rejected

**Where:** src/engine.c:201-204 (`PSEngCollectLinks`), src/engine.c:151-154
(`PSEngLinkAtPosition`), src/engine.c:172-176 (`PSEngLinkSpanTarget`),
src/engine.c:246-248 (`PSEngCollectLinkSpans`), src/engine.c:368-370
(`PSEngLinkSpanAtSelection`), all via `PSEngTrimCopy` at src/engine.c:31-33.

**Behavior:** A wiki-link target longer than `PS_TITLE_MAX` (80 bytes) is
truncated to its first 80 characters by `PSEngTrimCopy` before
`PSEngValidateTitle` runs. The truncated prefix is therefore valid, so an
81-character `[[...]]` target is collected as a link, reported as a valid link
at a position, and accepted/followed as an 80-character title instead of being
rejected as too long.

**Contradicts:** `PSEngValidateTitle` (src/engine.c:88-90) rejects titles
longer than `PS_TITLE_MAX` with `PS_ERR_TITLE_TOO_LONG`, and
`PSEngValidateLinkSelection` (src/engine.c:337-340) explicitly rejects a
selection longer than `PS_TITLE_MAX` with the same error when creating a link
via New Link. The canonical system specification
(`docs/superpowers/specs/2026-12-27-v0.6.0-system-specification.md`, New Link
section) also specifies rejecting selections over 80 bytes, while link target
extraction must validate the target with `PSEngValidateTitle`. The same
document content is rejected when inserted but silently truncated when
collected or followed later.

**Action:** In the link parsers, reject or skip slices longer than
`PS_TITLE_MAX` before calling `PSEngTrimCopy` (or make `PSEngTrimCopy` itself
fail rather than truncate when the slice exceeds the destination capacity),
returning the appropriate error/skip for each API. Add host tests for 81+
character link content across `PSEngCollectLinks`, `PSEngCollectLinkSpans`,
`PSEngLinkAtPosition`, `PSEngLinkSpanTarget`, and `PSEngLinkSpanAtSelection`.

**Pinned by:** Phase 10 — its host tests lock in the current truncation
behavior (accepted link, first 80 characters returned). Fixing the code turns
those tests red; that is the signal to update the tests, not a regression.
