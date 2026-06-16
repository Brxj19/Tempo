# Phase 5b GUI Smoke Checklist

Use this checklist when manually verifying worker-thread engine integration in the Qt Widgets GUI.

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
- Confirm the Engine Output panel shows multiple PV rows rendered in SAN.
- Navigate first/prev/next/last and confirm the analysis refreshes for the newly displayed position.
- Stop Analysis and confirm no `tempo_mock_engine` process remains.

## Teardown

- Switch from Analysis back to a new game and confirm the previous analysis engine is gone.
- Close the app while an engine is active and confirm no `tempo_mock_engine` process remains afterward.
