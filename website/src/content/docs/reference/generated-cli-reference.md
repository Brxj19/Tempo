---
title: Generated CLI Reference
description: Generated reference for tempo-cli commands and global flags.
sidebar:
  order: 6
---

## What you will learn

This page is generated from checked-in CLI command metadata so command docs can be refreshed consistently.

## Before you begin

Metadata source: `website/src/data/cli-reference.json`.

## Global flags

| Flag | Description |
| --- | --- |
| `--format text|jsonl` | Select human text or JSON Lines event output for match and tournament runs. |
| `--color auto|always|never` | Control rich terminal colour. |
| `--no-color` | Disable ANSI output. |
| `--tui` | Open the full-screen terminal dashboard when stderr is a TTY. |
| `--quiet` | Suppress nonessential text output. |
| `--debug` | Enable engine transcript logging. |
| `--seed <n>` | Seed deterministic openings, pairings, and random choices. |
| `--help` | Show command help. |
| `--version` | Print the version string. |

## Commands

### `match`

Run a two-engine match with optional SPRT and PGN output.

```text
tempo-cli match --engine <spec> --engine <spec> [options]
```

Required:

- `--engine cmd=<path> [name=<label>] [proto=uci|xboard] repeated exactly twice`

Options:

- `--games <n>`
- `--tc <spec>`
- `--concurrency <n>`
- `--seed <n>`
- `--openings file=<path> [format=epd|pgn] [plies=<n>]`
- `--sprt elo0=<n> elo1=<n> alpha=<f> beta=<f>`
- `--pgnout <file>`
- `--recover`
- `--resume`

Example:

```bash
tempo-cli match --engine cmd=./new name=New --engine cmd=./base name=Base --tc nodes=1000 --games 20 --seed 42 --pgnout match.pgn --format jsonl
```

### `tournament`

Run a multi-engine round-robin, gauntlet, knockout, or Swiss event.

```text
tempo-cli tournament --engine <spec> --engine <spec> [options]
```

Required:

- `--engine cmd=<path> [name=<label>] repeated two or more times`

Options:

- `--type round-robin|gauntlet|knockout|swiss`
- `--rounds <n>`
- `--games <n>`
- `--tc <spec>`
- `--concurrency <n>`
- `--seed <n>`
- `--pgnout <file>`

Example:

```bash
tempo-cli tournament --type round-robin --engine cmd=./a --engine cmd=./b --rounds 2 --tc 60+0.6 --concurrency 2 --tui
```

### `perft`

Run core legal-move tree counts.

```text
tempo-cli perft [--fen <fen>] [--depth <n>] [--divide]
```

Options:

- `--fen <fen>`
- `--depth <n>`
- `--divide`

Example:

```bash
tempo-cli perft --depth 5
```

### `pgn`

Validate, count, or extract positions from PGN files.

```text
tempo-cli pgn validate|count|extract <file> [options]
```

Required:

- `validate|count|extract <file>`

Options:

- `--ply <n>`
- `--format fen|epd`

Example:

```bash
tempo-cli pgn validate games.pgn
```

## Related pages

- [CLI Command Reference](/reference/cli-command-reference/)
- [Output Modes](/cli/output-modes/)
- [Exit Codes](/reference/exit-codes/)

