---
title: Terminal App
description: Play against an engine, analyse, and review games in a terminal with tempo_tui.
sidebar:
  order: 1
---

## What you will learn

`tempo_tui` is Tempo as a full screen terminal app. It works with the keyboard and the mouse, on macOS and Linux.

## Before you begin

Build Tempo, and have a UCI engine such as Stockfish or TCE. The app uses the engine list of the desktop app. Without a list it looks for `tce` and `stockfish` in your `PATH`.

## Basic example

```bash
./build/tempo_tui
```

Click a piece and then its square, or press `m` and type a move such as `Nf3`. The engine answers by itself.

## Options and behaviour

```bash
tempo_tui [--engine PATH] [GAME.pgn]
```

- `--engine PATH` uses this UCI engine now, without adding it to the list.
- `GAME.pgn` opens the first game of the file in analysis.

Keys:

| Key | What it does |
|---|---|
| `n` | New game: your side, level, and start position |
| `m` | Type a move |
| `u` | Undo |
| `h` | Show a hint |
| `v` | Review the game and mark mistakes |
| `1`, `2`, `Tab` | Play, analysis, or switch between them |
| `[`, `]`, `Home`, `End` | Walk through the game |
| `+`, `-` | Stronger or weaker computer |
| `e` | Choose or add an engine |
| `s`, `o` | Save or open a PGN file |
| `p`, `F` | Set up a position from a FEN, or show it |
| `f` | Turn the board around |
| `b` | Pieces as pictures or characters |
| `t` | Next color theme |
| `Ctrl+P` | All commands |
| `?` | Help |
| `q` | Quit |

## Pieces in your terminal

| Terminal | Pieces |
|---|---|
| iTerm2, Ghostty, kitty, WezTerm, Konsole | Smooth images |
| VS Code | Smooth images, after you turn on `terminal.integrated.enableImages` and open a new terminal |
| foot, xterm with sixel, Windows Terminal with WSL | Smooth images |
| macOS Terminal, tmux, and others | Chess characters on white and black tiles |

`TEMPO_IMAGES=kitty`, `iterm`, `sixel`, or `off` overrides what the app finds out by itself.

## Common workflows

- Play a game, then press `v` to see where it went wrong.
- Open a PGN file, press `2`, and walk through it with `[` and `]` while the engine analyses.
- Press `e` to try another engine in the middle of a game.

## Troubleshooting

- **No engine:** press `e`, choose **Add an engine...**, and type its path. Only UCI engines work here. XBoard engines work in the desktop app.
- **The engine stopped:** press `1` to start it again, or `e` to choose another one.
- **Pieces are characters in VS Code:** turn on `terminal.integrated.enableImages` in its settings.

## Related pages

- [Engine Management](/desktop/engine-management/)
- [Build from Source](/getting-started/build-from-source/)
