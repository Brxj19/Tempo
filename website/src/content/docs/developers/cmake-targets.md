---
title: CMake Targets
description: Know Tempo's build targets and dependency boundaries.
sidebar:
  order: 4
---

## What you will learn

Tempo's CMake targets mirror the product architecture.

## Before you begin

Configure with tests enabled:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DTEMPO_BUILD_TESTS=ON
```

## Basic example

```bash
cmake --build build --target tempo_cli --parallel 4
cmake --build build --target tempo_gui --parallel 4
cmake --build build --target tempo_tui --parallel 4
cmake --build build --target tempo_tests --parallel 4
```

## Options and behaviour

Targets:

- `tempo_core` must stay Qt-free.
- `tempo_engine`, `tempo_match`, and `tempo_tournament` may link Qt Core but not Widgets.
- `tempo_db` is the games database. It links Qt Core and Qt SQL, and only the desktop app uses it.
- `tempo_gui` may link Qt Widgets and Svg.
- `tempo_cli` must not link Widgets.
- `tempo_tui` and its library `tempo_tui_lib` must not link Widgets. They are not built on Windows.
- `tempo_tests` contains the unit and integration test suite.
- `tempo_mock_engine` supports engine/match/tournament tests.

## Common workflows

Build the narrow target first, then run the relevant GTest filter.

## Troubleshooting

If a non-GUI target begins linking Widgets, move UI-specific code back into `src/gui/`.

## Related pages

- [Build and Test](/developers/build-and-test/)
- [Architecture Overview](/developers/architecture/)
