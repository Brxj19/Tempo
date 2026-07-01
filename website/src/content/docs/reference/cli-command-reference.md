---
title: CLI Command Reference
description: Public command surface for tempo-cli.
sidebar:
  order: 1
---

## What you will learn

This page mirrors the current `tempo-cli --help` command surface.

## Before you begin

Run:

```bash
./build/tempo_cli --help
```

## Basic example

```text
tempo-cli <subcommand> [options]
```

Subcommands:

| Command | Purpose |
| --- | --- |
| `match` | Run a two-engine match |
| `tournament` | Run a multi-engine tournament |
| `perft` | Run core perft |
| `pgn` | Validate, count, or extract PGN positions |

## Options and behaviour

Global flags:

| Flag | Meaning |
| --- | --- |
| `--format text|jsonl` | Select text or JSON Lines output |
| `--color auto|always|never` | Control terminal colour |
| `--no-color` | Disable ANSI output |
| `--tui` | Full-screen terminal dashboard |
| `--quiet` | Suppress nonessential text output |
| `--debug` | Enable engine transcript logging |
| `--seed <n>` | Seed deterministic workflows |
| `--help` | Show help |
| `--version` | Print version |

## Common workflows

Use subcommand help for command-specific examples:

```bash
./build/tempo_cli match --help
./build/tempo_cli tournament --help
./build/tempo_cli perft --help
./build/tempo_cli pgn --help
```

## Troubleshooting

Invalid `--format` and `--color` values include corrected examples in the error output.

## Related pages

- [Engine Specification](/reference/engine-specification/)
- [Time-Control Syntax](/reference/time-controls/)
- [Output Modes](/cli/output-modes/)
