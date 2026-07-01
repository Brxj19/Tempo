---
title: Core Chess Library
description: Contributor notes for board state, legal moves, variants, notation, and hashing.
sidebar:
  order: 1
---

## What you will learn

`tempo_core` owns chess truth for the rest of the application.

## Before you begin

Read the core headers before changing move generation or board mutation.

## Basic example

The GUI and CLI ask `Board::legalMoves()` and apply validated moves through core/match APIs. They do not decide legality themselves.

## Options and behaviour

Core areas:

- Board state and FEN.
- Legal move generation.
- SAN, UCI, and LAN notation.
- Standard chess and Chess960 variants.
- Incremental hashing.

## Common workflows

For move-generation changes, run perft and notation tests.

## Troubleshooting

Most rule bugs appear in castling, en-passant, promotions, pins, and check evasion.

## Related pages

- [Build and Test](/developers/build-and-test/)
- [Perft](/cli/perft/)
