---
title: SPRT Testing
description: Run sequential probability ratio tests with tempo-cli match.
sidebar:
  order: 5
---

## What you will learn

SPRT compares two engines until the likelihood ratio crosses a configured bound.

## Before you begin

Use fixed-depth or fixed-nodes time controls when you need reproducible regression testing.

## Basic example

```bash
./build/tempo_cli match \
  --engine cmd=./new-engine name=New \
  --engine cmd=./base-engine name=Base \
  --tc nodes=10000 \
  --openings file=openings.epd format=epd plies=8 \
  --concurrency 4 \
  --seed 42 \
  --sprt elo0=0 elo1=5 alpha=0.05 beta=0.05 \
  --pgnout sprt.pgn
```

## Options and behaviour

`--sprt` accepts:

- `elo0=<n>` for the null hypothesis.
- `elo1=<n>` for the alternate hypothesis.
- `alpha=<f>` for false-positive risk.
- `beta=<f>` for false-negative risk.
- `model=trinomial|pentanomial` for result modelling.

Exit codes:

- `3` means H1 accepted.
- `4` means H0 accepted.

Tempo uses the generalized SPRT: it asks how well both hypotheses explain all results so far, without assuming a normal distribution. A short run of equal results therefore proves nothing: with `elo0=0 elo1=5` even a perfect score needs more than 200 games. With `model=pentanomial` only finished pairs of games count.

## Common workflows

Use paired openings with colour reversal and a fixed seed to reduce noise.

## Troubleshooting

If an SPRT run returns `0`, SPRT was not enabled or the run completed outside the SPRT decision path. Check that `--sprt` was provided with key-value fields.

## Related pages

- [Match Runner](/cli/match-runner/)
- [Exit Codes](/reference/exit-codes/)
- [Openings and Adjudication](/cli/openings-and-adjudication/)
