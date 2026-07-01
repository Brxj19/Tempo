---
title: Match and Tournament System
description: Contributor notes for game flow, clocks, adjudication, openings, schedules, standings, and SPRT.
sidebar:
  order: 3
---

## What you will learn

`src/match/` runs single games. `src/tournament/` schedules and aggregates many games.

## Before you begin

Keep clock state independent from rendering and keep tournament scheduling deterministic under fixed seeds.

## Basic example

```text
TournamentConfig
  → schedule
  → Game controllers
  → completed games
  → standings, crosstable, SPRT
```

## Options and behaviour

Match logic validates every engine move against core legal moves. Tournament logic persists progress and can recover from interrupted runs when configured.

## Common workflows

Use fixed nodes and a seed for reproducible tests. Use paired openings to reduce colour bias.

## Troubleshooting

If a seeded tournament is not reproducible, inspect opening order, engine options, concurrency, and wall-clock time controls.

## Related pages

- [Tournament Runner](/cli/tournament-runner/)
- [SPRT Testing](/cli/sprt/)
- [CI and Automation](/cli/ci-and-automation/)
