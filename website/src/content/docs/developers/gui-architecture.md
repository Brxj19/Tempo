---
title: GUI Architecture
description: How Tempo's Qt Widgets UI consumes snapshots without owning chess or engine logic.
sidebar:
  order: 6
---

## What you will learn

The GUI displays state and sends user intent. Core, match, tournament, and engine layers own behaviour.

## Before you begin

Use worker threads for engine and tournament execution.

## Basic example

```text
BoardWidget → user move intent
GameWorker  → validated game flow
MainWindow  → snapshot rendering
```

## Options and behaviour

Board highlights come from legal moves. Engine output comes from typed search info. Raw protocol text belongs in diagnostic panels.

`BoardStage` places the board, both `PlayerStrip`s, and the `EvalBar`. The side of the board is always a multiple of eight, so all squares have the same number of pixels. Use `BoardWidget::squareRect()` instead of calculating square positions again.

`BoardWidget::setBoard()` compares the old and the new position with `planMotions()` and lets the pieces glide. Callers only set the position; they never start a motion themselves.

Colours come from the tokens in `style_manager.hpp`. Toolbar pictures are drawn by `uiIcon()` in the colours of the theme. Everything except `main.cpp` is in `tempo_gui_lib`, and `tests/gui_tests.cpp` tests it without a screen.

## Common workflows

Add UI state as a panel or dialog first; move business logic into non-widget libraries when it must be tested.

## Troubleshooting

If resizing or dragging freezes during engine search, check for blocking engine or match calls on the UI thread.

## Related pages

- [Desktop App Overview](/desktop/overview/)
- [Board Controls](/desktop/board-controls/)
