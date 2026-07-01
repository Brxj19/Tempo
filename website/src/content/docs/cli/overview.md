---
title: CLI Overview
description: Use tempo-cli for reproducible engine matches, tournaments, perft checks, and PGN utilities.
sidebar:
  order: 1
---

## What you will learn

`tempo-cli` is the headless runner for engine developers, tournament organisers, and CI jobs.

## Before you begin

Build Tempo and verify the CLI:

```bash
./build/tempo_cli --help
```

You need engine executables for match and tournament commands.

## Basic example

```bash
./build/tempo_cli match \
  --engine cmd=./new-engine name=New \
  --engine cmd=./base-engine name=Base \
  --tc nodes=1000 \
  --games 20 \
  --seed 42 \
  --pgnout results.pgn
```

## Options and behaviour

Subcommands:

- `match` runs a two-engine match.
- `tournament` runs multi-engine events.
- `perft` runs core move-generation checks.
- `pgn` validates, counts, and extracts positions from PGN files.

Output modes:

- `--format text` prints human-readable status on stderr.
- `--format jsonl` writes machine-readable events to stdout.
- `--tui` opens the full-screen terminal dashboard when stderr is a TTY.
- `--color auto|always|never` controls rich terminal colour.

PGN is written only through `--pgnout`.

## Common workflows

Run a fixed-nodes match for reproducibility, use `--seed` for deterministic openings, and keep PGN output in a file.

## Troubleshooting

If `--tui` falls back to plain output, stderr is not attached to an interactive terminal. Run the command directly in a terminal window.

## Related pages

- [Match Runner](/cli/match-runner/)
- [Tournament Runner](/cli/tournament-runner/)
- [Build and Test](/developers/build-and-test/)
