---
title: Writing and Running Tests
description: Contributor guidance for Tempo's C++ and documentation tests.
sidebar:
  order: 9
---

## What you will learn

Tempo uses GoogleTest for C++ behaviour and Astro checks for the website.

## Before you begin

Build with tests enabled.

## Basic example

```bash
cmake --build build --target tempo_tests --parallel 4
./build/tempo_tests --gtest_filter='*Tournament*:*Stats*:*Cli*'
```

Website checks:

```bash
cd website
npm run generate:cli-reference
npm run check
npm run check:links
npm run build
```

## Options and behaviour

Test areas are documented in `AGENTS.md`. Use mock engines instead of requiring third-party engines in CI.

## Common workflows

Run focused tests first, then the full suite before merging.

## Troubleshooting

If a GUI smoke test fails locally, set `QT_QPA_PLATFORM=offscreen` when the test is designed for headless execution.

## Related pages

- [Build and Test](/developers/build-and-test/)
- [Documentation Workflow](/developers/writing-documentation/)
