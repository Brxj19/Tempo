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

The move list is two-column SAN. Clicking a move navigates to that position. Forward navigation plays the move sound; backward navigation is silent. After a game ends, Tempo offers to analyse it.

**File → Open PGN** shows a game from a file. If the file holds several games, you choose one. Games with an error are left out, and the line at the bottom says what is wrong with them. You can go on from its last position on the free board. **File → Export PGN** saves the game on the board: your own game, the free board, an opened game, or a tournament game.

**Game → Take Back Move** takes back your last move and the answer of the engine, and gives back the time on the clocks. It works while you are to move. **Game → Stop Game** ends a game without a result.

The position editor accepts FEN, validates it, and lets play continue from arbitrary standard or Chess960 positions.

## Common workflows

- Open a game from a PGN file and analyse it.
- Export a game to PGN.
- Navigate to an earlier move and inspect it with analysis mode.
- Use the position editor to create a tactical test position.
- Copy a FEN into the editor and apply it before starting play.

## Troubleshooting

If a FEN is rejected, check that both kings are present, side to move is valid, castling rights match the board, and en-passant is legal for the position.

## Related pages

- [Board Controls](/desktop/board-controls/)
- [PGN Utilities](/cli/pgn-utilities/)
- [Common Errors](/reference/common-errors/)
