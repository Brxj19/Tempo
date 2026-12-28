# Tempo GUI Smoke Checklist

Use this checklist when manually verifying the Qt Widgets GUI after engine integration and the Phase 7.5 UI/UX pass.

## Phase 7.5 Board Input

- Start a hotseat game from the default start position.
- Click a movable piece once and confirm the legal-target hints stay visible after the selecting click completes.
- Click a legal target square and confirm the move is made.
- Click the selected piece again and confirm the selection clears.
- Click one own piece, then click a different own piece, and confirm the selection transfers and the new hints are shown.
- Click a selected piece, drag past the drag threshold, and confirm the piece follows the cursor while hints remain visible.
- Drop the dragged piece on a legal target and confirm the move is made.
- Start a drag and drop back on the origin square; confirm the piece snaps back and remains selected with hints still visible.
- Reach a promotion and confirm the promotion picker appears for both click-to-move and drag-and-drop input paths.
- Flip the board while a piece is selected and confirm the selection and hints survive the repaint.

## Phase 7.5 Theme / Preferences

- Open Preferences and confirm the category sidebar switches between Display, Board & Pieces, Clock, and Sound pages.
- On the Board & Pieces page, change the piece set, board theme, coordinates toggle, move-hint toggle, highlight toggle, high-contrast toggle, animation toggle, and board-size control; confirm the embedded preview board updates immediately for each change.
- Pick at least one colour theme and one texture theme and confirm both render correctly in the embedded preview and the main board.
- Change App Theme to Follow System, Light, and Dark; confirm the main window updates live with no restart.
- Change sound enable/mute/set/volume controls and confirm the values persist after closing and reopening the app.
- Change board/piece/theme preferences, close the dialog with Cancel, and confirm the main window returns to the prior settings.
- Reopen Preferences, apply the same changes with OK, restart the app, and confirm they persist.

## Phase 7.5 Shell / Panels

- Confirm toolbar and menu actions all show an icon and tooltip.
- Press `?` and confirm the keyboard-shortcuts overlay appears.
- Press `F1` and confirm the same keyboard-shortcuts overlay appears.
- Confirm move list, clocks, engine output, and tournament panels all show sensible empty/busy text when idle.
- Start analysis or a human-vs-engine game and confirm the engine output panel switches from its empty state to live rows once output arrives.
- Confirm the low-time clock warning uses the emphasized warning style and the active side is visually distinguished.

## Phase 7.5 Accessibility

- Use only the keyboard to move focus through the board, move list, and the main dialog controls; confirm the focus ring is always visible.
- With the board focused, use `Shift` + arrow keys to move the board focus square, `Enter` or `Space` to select/play, and `Esc` to clear; confirm the board is fully operable without the mouse.
- Use the move list with the keyboard and confirm changing the selected move updates the displayed board position.

## Responsiveness

- Register `tempo_mock_engine` in Engine Manager.
- Start a human-vs-engine game with the mock engine and confirm the window stays responsive while the engine is searching:
  resize the main window, drag docks, flip the board, and navigate completed plies once available.
- Start Analysis mode with MultiPV > 1 and confirm the window stays responsive while analysis is updating.

## Engine Manager

- Open Engine Manager and add `tempo_mock_engine` by browsing to the executable.
- Use Test Launch and confirm the detected name/protocol/options are shown.
- Edit at least one stored option (for example `MultiPV`) and close/reopen the app; confirm the value persists.
- Remove the engine, restart the app, and confirm it stays removed.

## Human Vs Engine

- Start a game with one Human side and one engine side.
- Confirm the board defaults to the human colour at the bottom.
- Play a legal human move and confirm the engine replies through the validated game flow.
- Confirm the Engine Output panel shows live depth/score/nodes/nps/hashfull/PV updates while the engine is thinking.
- Finish the game and confirm the result is shown and no `tempo_mock_engine` process remains after the game ends.

## Analysis

- Start Analysis mode on the current position with MultiPV > 1.
- Confirm the panel shows the score, a sentence about who is better, the best move and a blue arrow on the board.
- Press Details and confirm it shows multiple PV rows rendered in SAN.
- Press Threat and confirm a red arrow for the other side, while the score and the evaluation bar stay.
- Open a checkmate position and confirm the panel names the winner and no arrow is shown.
- Navigate first/prev/next/last and confirm the analysis refreshes for the newly displayed position.
- Draw a circle and an arrow with the right mouse button, step away and back, and confirm they are still there.
- Stop Analysis and confirm no `tempo_mock_engine` process remains.

## Game review

- Open a PGN with a blunder and press Review Game. Confirm the progress counts up and Stop takes the marks away.
- Let it finish. Confirm bad moves are marked, the graph has a dot for each, and a click on a note shows the position with a blue arrow.
- Press Learn beside a player. Confirm that the evaluation bar and the moves are hidden, the move from the game is red, and the board is turned to that player.
- Try a bad move, a good move, Hint, Show Answer and Skip. Press Close and confirm that the moves of the game are unchanged.
- Take back a move and confirm that the review goes.

## Teardown

- Switch from Analysis back to a new game and confirm the previous analysis engine is gone.
- Close the app while an engine is active and confirm no `tempo_mock_engine` process remains afterward.
