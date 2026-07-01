---
title: Perft
description: Use tempo-cli perft to verify legal move generation.
sidebar:
  order: 7
---

## What you will learn

`tempo-cli perft` counts legal move trees from a position. It is useful for core move-generation regression checks.

## Before you begin

Build Tempo and run from the repository root.

## Basic example

```bash
./build/tempo_cli perft --depth 5
```

Expected start-position anchors include:

```text
depth 1: 20
depth 2: 400
depth 3: 8902
depth 4: 197281
depth 5: 4865609
```

## Options and behaviour

- `--depth <n>` sets the maximum depth.
- `--fen <fen>` starts from a custom FEN.
- `--divide` prints per-move node counts.

## Common workflows

Use perft after changing core board, notation, variant, or move generation code.

## Troubleshooting

If counts differ from published references, inspect castling, en-passant, promotion, check-evasion, and pin handling first.

## Related pages

- [CLI Overview](/cli/overview/)
- [Build and Test](/developers/build-and-test/)
