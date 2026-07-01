---
title: CI and Automation
description: Use tempo-cli in reproducible scripts and continuous integration.
sidebar:
  order: 10
---

## What you will learn

Tempo CLI is designed for deterministic engine testing in scripts and CI.

## Before you begin

Prefer fixed nodes or fixed depth over wall-clock time when comparing engine changes.

## Basic example

```bash
./build/tempo_cli match \
  --engine cmd=<new-engine> name=New \
  --engine cmd=<base-engine> name=Base \
  --tc nodes=10000 \
  --games 20 \
  --seed 42 \
  --format jsonl \
  --pgnout /tmp/tempo-regression.pgn
```

## Options and behaviour

For reproducibility, keep these stable:

- Engine binaries and options.
- Time control.
- Opening file and plies.
- Seed.
- Concurrency when engines have shared resources.

## Common workflows

Use exit codes to branch CI jobs. Store PGN as an artifact for failed or suspicious runs.

## Troubleshooting

If two seeded runs differ, check for wall-clock time controls, nondeterministic engine options, books, tablebases, or engine thread counts.

## Related pages

- [Output Modes](/cli/output-modes/)
- [Exit Codes](/reference/exit-codes/)
- [SPRT Testing](/cli/sprt/)
