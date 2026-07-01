---
title: Engine Specification
description: Configure engines with tempo-cli --engine key=value syntax.
sidebar:
  order: 2
---

## What you will learn

Engines are configured with one `--engine` flag per participant.

## Before you begin

Know the engine executable path and protocol.

## Basic example

```bash
--engine cmd=/opt/homebrew/bin/stockfish name=Stockfish proto=uci option.Hash=128 option.Threads=1
```

## Options and behaviour

Common fields:

| Field | Meaning |
| --- | --- |
| `cmd=<path>` | Engine executable path, required |
| `name=<label>` | Display name |
| `proto=uci|xboard` | Protocol, defaults to UCI |
| `dir=<path>` | Working directory |
| `arg=<value>` | Extra process argument |
| `option.<name>=<value>` | UCI/XBoard option value |
| `book=<path>` | Polyglot book |
| `bookdepth=<n>` | Maximum book depth in plies |

## Common workflows

Repeat `--engine` exactly twice for `match` and two or more times for `tournament`.

## Troubleshooting

If parsing fails, ensure every field uses `key=value`. Quote values with spaces according to your shell.

## Related pages

- [Match Runner](/cli/match-runner/)
- [Engine Management](/desktop/engine-management/)
- [Common Errors](/reference/common-errors/)
