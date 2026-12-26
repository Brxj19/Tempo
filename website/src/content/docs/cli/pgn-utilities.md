---
title: PGN Utilities
description: Validate, count, and extract positions from PGN files with tempo-cli.
sidebar:
  order: 8
---

## What you will learn

`tempo-cli pgn` provides lightweight PGN file utilities for scripts and regression workflows.

## Before you begin

Prepare a PGN file.

## Basic example

```bash
./build/tempo_cli pgn validate games.pgn
./build/tempo_cli pgn count games.pgn
./build/tempo_cli pgn extract games.pgn --format fen
```

## Options and behaviour

Actions:

- `validate <file>` parses the file and reports structured errors.
- `count <file>` prints the number of games that can be read.
- `extract <file>` prints positions from imported games.

Options:

- `--ply <n>` extracts only the target ply.
- `--format fen|epd` selects extracted position format.

## Common workflows

Use `validate` before importing a tournament PGN into another workflow.

## Troubleshooting

`validate` fails with the game, the token, and the move of every problem. `count` and `extract` leave out games that can't be read, print a warning about each to standard error, and go on with the others.

## Related pages

- [PGN Workspace](/desktop/pgn-workspace/)
- [Common Errors](/reference/common-errors/)
