---
title: PGN Workspace
description: Navigate games, review moves, export PGN, and continue from edited positions.
sidebar:
  order: 4
---

## What you will learn

Tempo records played games, displays SAN move lists, lets users navigate positions, and exports completed games through the PGN layer.

## Before you begin

Start or finish a game in the desktop app.

## Basic example

Play a legal move. The move list updates with SAN, the board advances, clocks switch, and the current game snapshot becomes available for export.

![Tempo Position Editor dialog with piece palette, board, FEN field, and validation state.](../../../assets/screenshots/gui-position-editor-dialog.svg)

## Options and behaviour

The move list is two-column SAN. Clicking a move navigates to that position. Forward navigation plays the move sound; backward navigation is silent. After a game ends, Tempo offers to open the game in analysis mode.

The position editor accepts FEN, validates it, and lets play continue from arbitrary standard or Chess960 positions.

## Common workflows

- Export a completed game to PGN.
- Navigate to an earlier move and inspect it with analysis mode.
- Use the position editor to create a tactical test position.
- Copy a FEN into the editor and apply it before starting play.

## Troubleshooting

If a FEN is rejected, check that both kings are present, side to move is valid, castling rights match the board, and en-passant is legal for the position.

## Related pages

- [Board Controls](/desktop/board-controls/)
- [PGN Utilities](/cli/pgn-utilities/)
- [Common Errors](/reference/common-errors/)
