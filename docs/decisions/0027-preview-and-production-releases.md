# 0027. Preview and Production Releases

- Status: Accepted
- Date: 2026-12-31

## Context

The only release was `canary`, which every build replaced. There was no version that stays, and nothing to tell users which build is stable.

## Decision

The `App Build` workflow takes an environment instead, and `canary` is gone.

- **Preview**: Replaces the prerelease `release/preview`.
- **Production**: Drafts `release/vX.Y.Z` with the version in `package.blood`. A person writes the notes and publishes it, which creates the tag.

## Consequences

- A published version cannot be built again. The workflow stops before the builds until the version is raised.
- Building a version again while it is a draft replaces its files and keeps its notes.
- Earlier decisions that mention canary builds now mean preview builds.
