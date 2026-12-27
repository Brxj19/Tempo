# Phase 5a GUI Smoke Checklist

Use this checklist when manually verifying the Qt Widgets hotseat GUI.

## App Shell

- Launch `tempo_gui` and confirm the main window opens with board, move list dock, engine dock, names and clocks at the board, toolbar, and status bar.
- Move docks, close and reopen the app, and confirm geometry and dock layout are restored.
- Open Preferences, change app theme, board theme, and default time control, restart the app, and confirm the settings persist.
- Open Preferences, switch the piece set and board theme, restart the app, and confirm both persist and the board redraws with the selected SVG set.

## Hotseat Play

- Start a standard new game from the New Game dialog.
- Play legal moves via click-click and drag-drop.
- Confirm illegal moves are rejected and the status bar shows the latest error.
- Confirm legal target squares highlight only for the selected piece.
- Reach a promotion and confirm the promotion picker appears and applies the chosen piece.
- Flip the board and confirm orientation and coordinates update.
- Confirm the move list updates in two SAN columns and that clicking a move navigates the board.
- Use toolbar/menu/keyboard navigation for first, previous, next, and last ply.
- Set a time control and confirm the active side clock counts down and warns under the configured threshold.
- Finish a game and confirm the result is shown in the status bar and PGN export writes a valid file.
- Copy the current position as FEN and EPD and confirm both clipboard payloads are populated.

## Position Editing

- Open the Position Editor and place/remove pieces on the board.
- Change side to move, castling rights, en-passant square, and confirm the FEN preview updates.
- Apply a valid FEN and confirm the board updates.
- Try an invalid FEN/position and confirm validation prevents acceptance.
- Accept an edited position and confirm hotseat play continues from that position.
- Start a Chess960 game from a Chess960 SP value and confirm the board matches the chosen start.
