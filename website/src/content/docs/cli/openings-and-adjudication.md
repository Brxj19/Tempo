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
- `format=epd|pgn`, by default PGN for files named `.pgn` and EPD otherwise
- `order=sequential|random`
- `plies=<n>`
- `policy=default|single`

Both games of a pair start from the same opening with the colors changed, also when `--games` is odd: the last game of a round then makes a pair with the first one of the next. `policy=single` gives every game its own opening.

EPD lines may have operations such as `id "Najdorf";`, `hmvc`, and `fmvn`, and lines that start with `#` are comments. The whole file is checked before the first game.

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

If an opening is not valid, Tempo names its line or game and starts nothing. If games end too early, loosen the adjudication thresholds.

## Related pages

- [Match Runner](/cli/match-runner/)
- [Tournament Runner](/cli/tournament-runner/)
- [Common Errors](/reference/common-errors/)
