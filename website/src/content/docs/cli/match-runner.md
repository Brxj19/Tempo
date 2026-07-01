---
title: Match Runner
description: Run reproducible two-engine matches with tempo-cli.
sidebar:
  order: 2
---

## What you will learn

Use `tempo-cli match` to compare two engines under the same time control, opening policy, and seed.

## Before you begin

Build Tempo and identify two engine executable paths. The examples use placeholder paths.

## Basic example

```bash
./build/tempo_cli match \
  --engine cmd=<new-engine> name=New \
  --engine cmd=<base-engine> name=Base \
  --tc nodes=1000 \
  --games 20 \
  --seed 42 \
  --pgnout match.pgn
```

## Options and behaviour

Required:

- Two `--engine` specifications.

Useful options:

- `--tc <spec>` sets the global time control.
- `--games <n>` sets the game count when SPRT is not active.
- `--concurrency <n>` runs multiple games at once.
- `--openings file=<path> format=epd|pgn plies=<n>` applies opening suites.
- `--sprt elo0=<n> elo1=<n> alpha=<f> beta=<f>` enables SPRT.
- `--pgnout <file>` writes games to a PGN file.
- `--format jsonl` emits machine-readable progress events.
- `--tui` opens the terminal dashboard.

## Common workflows

Run a watched 10-game match:

```bash
./build/tempo_cli match \
  --engine cmd=/opt/homebrew/bin/stockfish name=SF-A option.Threads=1 \
  --engine cmd=/opt/homebrew/bin/stockfish name=SF-B option.Threads=1 \
  --tc nodes=10000 \
  --games 10 \
  --concurrency 2 \
  --seed 42 \
  --pgnout stockfish-10.pgn \
  --tui
```

## Troubleshooting

Error messages for malformed options include the expected format and a corrected example. If an engine loses by error immediately, verify protocol, executable permissions, and whether the engine accepts the configured time-control mode.

## Related pages

- [CLI Overview](/cli/overview/)
- [Tournament Runner](/cli/tournament-runner/)
- [Build from Source](/getting-started/build-from-source/)
