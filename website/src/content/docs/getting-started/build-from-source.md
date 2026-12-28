---
title: Build from Source
description: Configure, build, test, and launch Tempo from a local checkout.
sidebar:
  order: 2
---

## What you will learn

This page builds Tempo from source and verifies the C++ test suite.

## Before you begin

Install a C++17 compiler, CMake 3.25 or newer, Qt 6 with Core, Sql, Widgets, and Svg components, and GoogleTest. On macOS, Homebrew packages for Qt and GoogleTest are the usual path.

## Basic example

From the repository root:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DTEMPO_BUILD_TESTS=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

Run the desktop app:

```bash
./build/tempo_gui
```

Run the CLI:

```bash
./build/tempo_cli --help
```

## Options and behaviour

Tempo uses an out-of-source `build/` directory. `-DTEMPO_BUILD_TESTS=ON` enables the GoogleTest suite and mock engine targets.

## Common workflows

Run a quick rules check:

```bash
./build/tempo_cli perft --depth 5
```

Run all tests after changing code:

```bash
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

## Troubleshooting

Always give `--parallel` a number. Without one, Makefile builds start every compiler at once, which can fill the memory and freeze the computer. Use 4, or 2 to 3 on a computer with 8 GB. To build only the desktop app, add `--target tempo_gui`.

If configure cannot find GoogleTest, install a system package first. The CMake fallback can fetch GoogleTest, but local endpoint protection may block GitHub downloads.

If Qt reports missing Vulkan headers on macOS but configure succeeds, this is usually a non-fatal Qt diagnostic. Continue to build unless CMake exits with an error.

## Related pages

- [CLI Overview](/cli/overview/)
- [Build and Test](/developers/build-and-test/)
- [Licensing](/project/licensing/)
