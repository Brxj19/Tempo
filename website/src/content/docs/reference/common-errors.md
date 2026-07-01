---
title: Common Errors
description: Diagnose common Tempo GUI and tempo-cli problems.
sidebar:
  order: 5
---

## What you will learn

This page maps common failures to direct fixes.

## Before you begin

Capture the exact command, stderr output, and engine paths.

## Basic example

```text
Error: invalid time control "60-0.6".
Expected format: <base>+<increment>, for example: 60+0.6
```

## Options and behaviour

Common cases:

| Symptom | Likely fix |
| --- | --- |
| Engine cannot start | Check executable path, permissions, working directory, and protocol |
| Engine loses by error | Check UCI/XBoard compatibility and configured options |
| `--tui` falls back | Run in an interactive terminal with stderr attached |
| Perft mismatch | Inspect castling, en-passant, promotion, pins, and check evasion |
| FEN rejected | Validate kings, side to move, castling rights, en-passant, and clocks |
| PGN parse error | Use the reported game and token location |
| Missing pieces or boards | Verify runtime asset directory and preferences paths |

## Common workflows

Enable protocol logging while diagnosing engine problems:

```bash
./build/tempo_cli match --engine cmd=./a --engine cmd=./b --tc nodes=1000 --games 1 --debug
```

## Troubleshooting

Do not redirect stdout and stderr into the same stream when testing JSONL output. JSONL is stdout; progress and errors are stderr.

## Related pages

- [Output Modes](/cli/output-modes/)
- [Engine Specification](/reference/engine-specification/)
- [Build from Source](/getting-started/build-from-source/)
