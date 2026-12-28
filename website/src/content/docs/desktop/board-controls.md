---
title: Board Controls
description: Move pieces, draw arrows, use highlights, flip the board, and edit positions in Tempo.
sidebar:
  order: 2
---

## What you will learn

This page covers the interactive board controls used during games, analysis, idle demo play, and position editing.

## Before you begin

Open Tempo and make sure the board is visible in the centre of the main window.

## Basic example

Move a piece in either of two ways:

- Click a piece, then click a highlighted target square.
- Drag a piece to a legal target square and release it.

![Tempo board controls with legal target dots and a local analysis arrow.](../../../assets/screenshots/gui-board-controls.svg)

Illegal moves are rejected by the core board state. The GUI only renders legal targets from `Board::legalMoves()`.

## Options and behaviour

The board shows coordinates, last-move highlights, legal target dots, check highlights, and gliding pieces: they start and stop gently, a captured piece fades out, and castling moves both pieces together. The same happens when you step through the moves of a game. Turn it off with **Animate Moves** in Preferences. If a drag is cancelled or dropped on an illegal square, the piece returns to its origin.

You can draw on the board at any time, also during a game. Drawings never change the game:

- Right-click a square for a circle.
- Right-drag for an arrow. It snaps to the squares that a piece could reach.
- Hold Shift for red, Option/Alt for blue, and both for yellow. Without a key it is green.
- Draw the same again to remove it. Click an empty square to remove everything.

Each position keeps its own drawings, so they are there again when you step back through the game. **Export PGN** saves them, and they appear when you open a PGN file with drawings from another program, such as a Lichess study.

Promotion uses a piece picker rendered from the current piece set.

## Common workflows

Use arrows during analysis to compare candidate moves. Use board flip when playing from Black's perspective. Use the position editor to place pieces, set side to move, castling rights, en-passant, and FEN.

## Troubleshooting

If pieces do not move in game mode, confirm it is the human player's turn. In engine-vs-engine or engine-to-move positions, the board is read-only for human moves.

## Related pages

- [Desktop App Overview](/desktop/overview/)
- [Keyboard Shortcuts](/desktop/keyboard-shortcuts/)
- [PGN Workspace](/desktop/pgn-workspace/)
