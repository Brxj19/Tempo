---
title: Release Process
description: Prepare Tempo builds, documentation, notices, and release notes.
sidebar:
  order: 11
---

## What you will learn

Tempo releases need C++ builds, docs checks, licensing checks, and release notes.

## Before you begin

Start from a clean `main` branch.

## Basic example

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DTEMPO_BUILD_TESTS=ON
cmake --build build-release --parallel 4
ctest --test-dir build-release --output-on-failure
cd website
npm run generate:screenshots
npm run generate:cli-reference
npm run check
npm run check:links
npm run build
```

## Options and behaviour

Release notes belong in the public docs and should call out user-visible GUI, CLI, engine, tournament, and licensing changes.

## Common workflows

Before tagging, confirm `NOTICES.md`, `assets/LICENSING.md`, and the website licensing page agree.

## Troubleshooting

If docs deployment fails, inspect the GitLab Pages artifact and confirm `website/dist` was copied to root `public/`.

## Related pages

- [Release Notes](/project/release-notes/)
- [Versioned Documentation](/project/versioned-documentation/)
- [Licensing](/project/licensing/)
