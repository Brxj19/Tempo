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

![Tempo desktop main window with central board, docked move list, engine output, and clocks.](../../../assets/screenshots/gui-main-window.svg)

## Options and behaviour

The main window centres the board and uses dockable panels for move list, clocks, engine output, tournament state, and engine communication. The **View** menu controls panel visibility so users can keep the workspace focused.

The status bar reports mode, game state, and the most recent user-visible error. Layout and preferences persist through `QSettings`.

## Common dialogs

New games, preferences, and tournaments use focused dialogs that fit within normal laptop displays.

![Tempo New Game dialog with player, variant, start position, time control, and adjudication fields.](../../../assets/screenshots/gui-new-game-dialog.svg)

![Tempo Preferences dialog showing theme, piece set, board theme, external assets, and clock warning settings.](../../../assets/screenshots/gui-preferences-dialog.svg)

![Tempo New Tournament dialog showing type, engines, games, concurrency, time control, and PGN output.](../../../assets/screenshots/gui-new-tournament-dialog.svg)

## Common workflows

- Start a hotseat game from **Game → New Game**.
- Register engines from **Tools → Engine Manager**.
- Open analysis mode and watch principal variations in the engine output panel.
- Export a completed game to PGN.
- Use **Preferences** to choose piece set, board theme, time control defaults, and external asset folders.

## Troubleshooting

If a panel disappears, restore it from the **View** menu. If the layout becomes awkward, reset saved settings or remove the app's local settings entry.

## Related pages

- [Board Controls](/desktop/board-controls/)
- [Engine Management](/desktop/engine-management/)
- [Keyboard Shortcuts](/desktop/keyboard-shortcuts/)
