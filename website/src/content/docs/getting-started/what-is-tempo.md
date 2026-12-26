---
title: What is Tempo?
description: Understand Tempo as a desktop chess workspace, engine host, tournament runner, and CLI.
sidebar:
  order: 1
---

## What you will learn

Tempo is a C++17 and Qt 6 chess application for playing, analysing, and testing chess engines.

It combines a desktop GUI, a terminal app, engine management, match execution, tournament scheduling, PGN tools, and a headless `tempo-cli`.

## Before you begin

You should be comfortable with chess notation and with running terminal commands. Engine testing workflows need one or more UCI or XBoard engine executables.

## Basic example

Use the desktop app or the [terminal app](/terminal/overview/) when you want to play or analyse interactively. Use `tempo-cli` when you want reproducible matches, tournaments, SPRT tests, perft checks, or CI automation.

## Options and behaviour

Tempo keeps chess legality in the core library. The GUI and CLI consume validated state from the core, match, tournament, engine, and PGN layers.

## Common workflows

- Build Tempo from source and launch the desktop application.
- Register Stockfish or another engine and start analysis.
- Run a fixed-nodes engine match from `tempo-cli`.
- Run a round-robin or SPRT test and write PGN to a file.

## Troubleshooting

If Tempo builds but the GUI cannot launch, verify Qt 6 is installed and that the application can find its runtime assets. If an engine fails to start, verify the executable path and protocol.

## Related pages

- [Build from Source](/getting-started/build-from-source/)
- [CLI Overview](/cli/overview/)
- [Architecture Overview](/developers/architecture/)
