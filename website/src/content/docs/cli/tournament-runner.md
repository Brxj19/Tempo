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

In a knockout the first engines of the list get the free rounds, when there are any, and they all fall in the first round. A match without a winner gets up to three pairs of extra games. If there is still no winner, the engine that is higher in the list goes on.

With `--resume` the games that are already played are kept in `<pgnout>.state.json`. The file belongs to one list of engines: Tempo refuses to go on with it when the engines, the type, or `--games` are different.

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
