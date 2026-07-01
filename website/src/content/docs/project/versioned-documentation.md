---
title: Versioned Documentation
description: Strategy for documenting stable Tempo releases.
sidebar:
  order: 3
---

## What you will learn

Tempo currently publishes one documentation stream from `main`. Versioned docs can be added when stable releases begin.

## Before you begin

Do not create version directories until Tempo has tagged stable releases that need maintained docs.

## Basic example

Future layout:

```text
website/src/content/docs/          current development docs
website/src/content/versions/v1/   stable v1 docs, if needed later
```

## Options and behaviour

The first versioning milestone should happen with or after v1.0 packaging. Until then, pages should clearly mark unreleased or experimental workflows.

## Common workflows

When stable releases exist, update documentation by release branch and preserve old CLI references for users on older binaries.

## Troubleshooting

Do not backport docs for features unavailable in the target release.

## Related pages

- [Release Notes](/project/release-notes/)
- [Release Process](/developers/release-process/)
