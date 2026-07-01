---
title: TUI Dashboard
description: Watch long-running matches and tournaments with tempo-cli --tui.
sidebar:
  order: 4
---

## What you will learn

The terminal dashboard gives a full-screen view of active games, standings, score, SPRT status, progress, and recent events.

## Before you begin

Run the command in an interactive terminal. If stderr is redirected, `--tui` falls back to plain output.

## Basic example

```bash
./build/tempo_cli match \
  --engine cmd=/opt/homebrew/bin/stockfish name=SF-A option.Threads=1 \
  --engine cmd=/opt/homebrew/bin/stockfish name=SF-B option.Threads=1 \
  --tc nodes=10000 \
  --games 10 \
  --concurrency 2 \
  --seed 42 \
  --pgnout stockfish-10.pgn \
  --tui
```

![tempo-cli full-screen TUI dashboard with active games, score, progress, and event log.](../../../assets/screenshots/tui-dashboard.svg)

## Options and behaviour

Keyboard controls:

| Key | Action |
| --- | --- |
| `q` | Request safe stop |
| `p` | Mark pause requested in the dashboard |
| `r` | Clear pause request |
| `j` / Down | Move selection down |
| `k` / Up | Move selection up |
| Enter / `d` | Toggle selected game details |
| `l` | Toggle event log |
| `?` | Toggle help |
| Esc | Close overlays |

The current runner exposes safe stop but not a true pause/resume scheduling API, so `p` and `r` are dashboard state and log messages.

## Common workflows

Use `--tui` for overnight events when watching progress matters. Use `--format jsonl` instead for automation that needs structured event streams.

## Troubleshooting

If the dashboard reports that the terminal is too small, resize the terminal or run without `--tui`.

## Related pages

- [Output Modes](/cli/output-modes/)
- [Tournament Runner](/cli/tournament-runner/)
- [SPRT Testing](/cli/sprt/)
