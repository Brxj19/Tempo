---
title: Build and Test
description: Build Tempo targets and run the test suite before submitting changes.
sidebar:
  order: 2
---

## What you will learn

This page lists the standard developer commands for building and testing Tempo.

## Before you begin

Install CMake, Qt 6, a C++17 compiler, and GoogleTest.

## Basic example

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DTEMPO_BUILD_TESTS=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

## Options and behaviour

Important targets:

- `tempo_core`
- `tempo_engine`
- `tempo_match`
- `tempo_tournament`
- `tempo_pgn`
- `tempo_gui`
- `tempo_cli`
- `tempo_tests`

`tempo_gui` is the only target that may link Qt Widgets. `tempo-cli` must not depend on GUI or Widgets code.

## Common workflows

Run the CLI after building:

```bash
./build/tempo_cli --help
```

Run focused tests:

```bash
./build/tempo_tests --gtest_filter='*Tournament*:*Stats*:*Cli*'
```

## Troubleshooting

If a dependency download fails during configure, prefer installing the system package first. The project avoids mandatory GitHub fetches in normal local development where possible.

## Related pages

- [Build from Source](/getting-started/build-from-source/)
- [Architecture Overview](/developers/architecture/)
