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

The moves are running text, with small pieces and an icon for each rated move. Clicking a move navigates to that position. Forward navigation plays the move sound; backward navigation is silent. After a game ends, Tempo offers to analyse it.

**File → Open PGN** shows a game from a file. If the file holds several games, you choose one. Games with an error are left out, and the line at the bottom says what is wrong with them. You can go on from its last position on the free board. **File → Export PGN** saves the game on the board: your own game, the free board, an opened game, or a tournament game.

**Game → Take Back Move** takes back your last move and the answer of the engine, and gives back the time on the clocks. It works while you are to move. **Game → Stop Game** ends a game without a result.

### Games database

All your games are in one file on your computer, `games.db`, beside the settings of Tempo. Nothing is sent anywhere. A game that you play is saved when it ends, with its review, notes, drawings and variations, and changes that you make later are saved too. **File → Save to Database** adds a free board or a game from a PGN file. Tournaments are written to their PGN file only.

**Games** in the toolbar opens the list. Search by player, colour, opening and result, and double-click a game to open it in a tab. **Import** adds PGN files, such as your games from Lichess or Chess.com. Choose as many files as you like, or take all files in a folder. You can also drop files and folders on the window. Games that are there already are left out.

**Export** writes games to one PGN file, with their notes and variations: the games that you selected, or the whole list as the search shows it.

### Notes

The **Notes** tab has a text field and six marks for the move on the board, a list of all notes in the game, and who played it when and where. Click **Edit** to change these details. Notes and marks are ordinary PGN comments and symbols, so other programs show them too.

The position editor accepts FEN, validates it, and lets play continue from arbitrary standard or Chess960 positions.

## Common workflows

- Open a game from a PGN file and analyse it.
- Import a PGN file with many games, and look in the **Openings** tab at how they went.
- Export a game to PGN, or many games from the database at once.
- Navigate to an earlier move and inspect it with analysis mode.
- Use the position editor to create a tactical test position.
- Copy a FEN into the editor and apply it before starting play.

## Troubleshooting

If a FEN is rejected, check that both kings are present, side to move is valid, castling rights match the board, and en-passant is legal for the position.

## Related pages

- [Board Controls](/desktop/board-controls/)
- [PGN Utilities](/cli/pgn-utilities/)
- [Common Errors](/reference/common-errors/)
