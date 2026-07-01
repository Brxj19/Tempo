---
title: Architecture Overview
description: Understand Tempo's core modules and how GUI, CLI, engine, match, tournament, and PGN layers fit together.
sidebar:
  order: 1
---

## What you will learn

Tempo is split into small libraries so chess rules, engine I/O, match execution, tournament scheduling, GUI, and CLI remain testable.

## Before you begin

Read this page before making cross-module changes.

## Basic example

```text
Application
├── GUI
├── CLI
├── Engine host
├── Match runner
├── Tournament runner
├── PGN tools
└── Core chess library
```

## Options and behaviour

- `src/core/` owns board state, variants, move generation, notation, and hashing.
- `src/engine/` owns UCI and CECP/XBoard process integration.
- `src/match/` owns clocks, game flow, openings, adjudication, books, and tablebase interfaces.
- `src/tournament/` owns schedules, standings, SPRT, and recovery.
- `src/pgn/` owns PGN and EPD import/export.
- `src/gui/` owns Qt Widgets UI.
- `src/cli/` is a thin headless driver over the existing libraries.

## Common workflows

When adding a user-visible CLI option, keep parsing and presentation in `src/cli/`, but keep match or tournament behaviour in the appropriate library.

## Troubleshooting

If a GUI change starts duplicating chess logic, move the rule decision back into `src/core/` and let the GUI render snapshots.

## Related pages

- [Build and Test](/developers/build-and-test/)
- [CLI Overview](/cli/overview/)
- [Licensing](/project/licensing/)
