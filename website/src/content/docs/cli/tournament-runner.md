---
title: Tournament Runner
description: Run round-robin, gauntlet, knockout, and Swiss engine events.
sidebar:
  order: 3
---

## What you will learn

Use `tempo-cli tournament` to run multi-engine events and print standings or crosstables.

## Before you begin

Prepare at least two engine executables. Use fixed nodes or fixed depth when you need reproducible CI results.

## Basic example

```bash
./build/tempo_cli tournament \
  --type round-robin \
  --engine cmd=<engine-a> name=A \
  --engine cmd=<engine-b> name=B \
  --rounds 2 \
  --tc 60+0.6 \
  --concurrency 2 \
  --pgnout tournament.pgn
```

## Options and behaviour

Tournament types:

- `round-robin`
- `gauntlet`
- `knockout`
- `swiss`

Use `--tui` for the full-screen dashboard. Use `q` to request a safe stop, `l` for the event log, `?` for help, and `d` for details.

## Common workflows

Use seeded openings and a fixed node count for reproducible regression runs:

```bash
./build/tempo_cli tournament \
  --type round-robin \
  --engine cmd=<engine-a> name=A \
  --engine cmd=<engine-b> name=B \
  --tc nodes=10000 \
  --openings file=openings.epd format=epd plies=8 \
  --seed 42 \
  --pgnout tournament.pgn
```

## Troubleshooting

If the dashboard reports that the terminal is too small, resize the terminal or run without `--tui`.

## Related pages

- [CLI Overview](/cli/overview/)
- [Match Runner](/cli/match-runner/)
- [Architecture Overview](/developers/architecture/)
