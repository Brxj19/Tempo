---
title: Output Modes
description: Understand plain text, JSON Lines, rich terminal output, and --tui.
sidebar:
  order: 9
---

## What you will learn

Tempo separates machine-readable output, progress, diagnostics, terminal UI, and PGN.

## Before you begin

Use stdout for data you want to pipe. Use stderr for progress and diagnostics.

## Basic example

```bash
./build/tempo_cli match \
  --engine cmd=./a \
  --engine cmd=./b \
  --tc nodes=1000 \
  --games 2 \
  --format jsonl \
  --pgnout results.pgn
```

![tempo-cli JSON Lines output showing run, game, snapshot, and completion events.](../../../assets/screenshots/cli-jsonl-output.svg)

## Options and behaviour

- `--format text` uses human-readable status.
- `--format jsonl` writes `RunEvent` JSON Lines to stdout.
- `--color auto|always|never` controls rich terminal colour.
- `--no-color` disables ANSI.
- `--tui` starts the full-screen dashboard when stderr is a TTY.

PGN data is written only through `--pgnout`.

## Common workflows

Use JSON Lines in CI and rich output in local terminals.

## Troubleshooting

If JSONL output is mixed with progress, check that your script is not merging stdout and stderr.

## Related pages

- [TUI Dashboard](/cli/tui-dashboard/)
- [CLI Command Reference](/reference/cli-command-reference/)
