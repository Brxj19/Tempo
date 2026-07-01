---
title: Adding a Tournament Format
description: Safe workflow for extending tournament scheduling.
sidebar:
  order: 8
---

## What you will learn

Tournament formats belong in `src/tournament/`, not the GUI or CLI.

## Before you begin

Define deterministic scheduling rules and test them with fixed seeds.

## Basic example

1. Add the format enum/configuration.
2. Implement schedule generation in `src/tournament/`.
3. Add standings/crosstable expectations.
4. Surface the format through CLI and GUI dialogs.
5. Update documentation and generated CLI metadata.

## Options and behaviour

Schedules should be deterministic and resumable where possible.

## Common workflows

Start with unit tests for pairings before wiring the format into runners.

## Troubleshooting

If pairings differ between runs with the same seed, isolate random choices behind the configured tournament seed.

## Related pages

- [Match and Tournament System](/developers/modules/match-tournament/)
- [Tournament Runner](/cli/tournament-runner/)
