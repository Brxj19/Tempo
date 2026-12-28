---
title: Desktop App Overview
description: Learn the Tempo desktop workspace layout, panels, and core workflows.
sidebar:
  order: 1
---

## What you will learn

The desktop app is the interactive Tempo workspace for playing games, analysing positions, managing engines, and exporting PGN.

## Before you begin

Build and launch Tempo:

```bash
./build/tempo_gui
```

## Basic example

Use **New Game** to choose players, variant, time control, and starting position. Human-vs-human, human-vs-engine, and engine-vs-engine workflows use the same validated match flow under the UI.

![Tempo desktop main window with the board, names and clocks, evaluation bar, move list, and engine lines.](../../../assets/screenshots/gui-main-window.png)

## Options and behaviour

The board takes all the room it can use. Above and below it are the players with their name, the pieces they have won, the lead in points, and their clock. While an engine searches, a bar at the left edge of the board shows who is better. Scores are always from White's side: `+1.00` means that White is a pawn ahead.

Moves, engine lines, the engine transcript, and the tournament are dockable panels. The **View** menu shows and hides them. The tournament panel opens with the first tournament.

The panels get the width that the board can't use, also when the window changes its size. Drag the edge between board and panels to choose your own width.

The status bar reports mode, game state, and the most recent user-visible error. Layout and preferences persist through `QSettings`.

## Common dialogs

New games, preferences, and tournaments use focused dialogs that fit within normal laptop displays.

![Tempo New Game dialog with player, variant, start position, time control, and adjudication fields.](../../../assets/screenshots/gui-new-game-dialog.svg)

![Tempo Preferences dialog showing theme, piece set, board theme, external assets, and clock warning settings.](../../../assets/screenshots/gui-preferences-dialog.svg)

![Tempo New Tournament dialog showing type, engines, games, concurrency, time control, and PGN output.](../../../assets/screenshots/gui-new-tournament-dialog.svg)

## Common workflows

- Start a hotseat game from **File → New Game** or the toolbar.
- Play several games at once: each **New Game** gets its own tab above the board, and all the games and clocks go on. A blue dot shows where it is your turn, an orange one where a game has ended. Closing a tab asks first when its game still runs.
- Register engines from **Engines → Engine Manager**.
- Press **Analyse** or the switch in the engine panel. Tempo says who is better and what to play, and shows the best move as a blue arrow. The engine follows you through the moves until you switch it off.
- Press **Threat** to see, with a red arrow, what the other side would do if it could move now.
- Press **Options** to choose another engine or more lines. Tempo remembers this choice.
- Press **Review Game** under the moves of a finished game, or **Game → Review Game**. The engine looks at 250,000 positions for every move, which takes about a quarter of a second, and every move gets an icon, from Brilliant (!!) over Great, Best, Excellent and Good to Inaccuracy (?!), Mistake (?) and Blunder (??). Book means a known opening move, and Forced the only legal move. The **Review** tab counts them for both players, with the accuracy from 0 to 100% and a graph of the game. Click a number to go through those moves, or the graph to go to that moment.
- After a review, press **Learn** beside a player to go through their mistakes. Tempo shows the position before each mistake and asks you to find a better move on the board. Any move that keeps the winning chances counts, not only the best one. **Hint** names the piece to move, and **Show Answer** gives the solution. Your game does not change.
- Scores are in pawns, from White's side: +1.0 means that White is better by about one pawn, and #3 that White can force checkmate in 3 moves.
- Start a tournament and watch it: the board follows a running game. Click another game in the tournament panel to see that one. **Game → Stop Tournament** ends it at once; games that were cut off are not counted.
- In a finished or opened game, go to any move and play another one. Tempo keeps your moves as a variation in a box under the game, starts the engine, and says what they are worth. The game itself does not change. **Back to the game** returns to where you left it. Press **⋯** or right-click a move to delete a variation. In opened games and on the free board a variation can also become the main line. While a game against an engine runs, you can only look at earlier moves.
- Variations in PGN files are shown and saved.
- The name of the opening stands above the moves, with its code: `C50 Italian Game`. It follows the position on the board, also when the moves came in another order. The list of 3,865 names is from Lichess and works offline.
- Every game that you play is saved by itself. **Games** in the toolbar finds and opens them, and imports PGN files. See [PGN Workspace](/desktop/pgn-workspace/).
- Write a note on any move in the **Notes** tab, and mark it with the keys 1 to 6.
- The **Openings** tab shows what was played from the position on the board in your games: how often, how those games ended, the name of the opening, and what the engine thinks. **Named openings** shows every move that leads to an opening with a name. Click a move to play it.
- Export a completed game to PGN. The file also gets the name of the opening.
- Use **Preferences** to choose piece set, board theme, time control defaults, and external asset folders.

## Troubleshooting

If a panel disappears, restore it from the **View** menu. If the layout becomes awkward, use **View → Reset Layout**.

## Related pages

- [Board Controls](/desktop/board-controls/)
- [Engine Management](/desktop/engine-management/)
- [Keyboard Shortcuts](/desktop/keyboard-shortcuts/)
