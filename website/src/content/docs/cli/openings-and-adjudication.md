---
title: Openings and Adjudication
description: Configure opening suites and game adjudication for Tempo matches and tournaments.
sidebar:
  order: 6
---

## What you will learn

Tempo can start games from PGN or EPD openings and adjudicate games by score trends, maximum moves, and tablebase logic where configured.

## Before you begin

Prepare an opening file if you want paired opening starts.

## Basic example

```bash
./build/tempo_cli match \
  --engine cmd=./a name=A \
  --engine cmd=./b name=B \
  --tc nodes=10000 \
  --openings file=openings.epd format=epd order=random plies=8 \
  --adjudication draw.score=10 draw.moves=6 draw.minply=80 maxmoves=200 \
  --seed 42 \
  --pgnout results.pgn
```

## Options and behaviour

Opening fields:

- `file=<path>`
- `format=epd|pgn`
- `order=sequential|random`
- `plies=<n>`
- `policy=default|single`

Adjudication fields:

- `draw.score=<cp>`
- `draw.moves=<n>`
- `draw.minply=<plies>`
- `resign.score=<cp>`
- `resign.moves=<n>`
- `maxmoves=<n>`

## Common workflows

Use `order=random` with `--seed` for deterministic randomized opening order.

## Troubleshooting

If openings are ignored, verify the file path and format. If games end too early, loosen the adjudication thresholds.

## Related pages

- [Match Runner](/cli/match-runner/)
- [Tournament Runner](/cli/tournament-runner/)
- [Common Errors](/reference/common-errors/)
