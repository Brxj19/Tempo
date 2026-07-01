---
title: CLI Architecture
description: How tempo-cli turns match and tournament snapshots into text, JSONL, rich terminal output, and TUI dashboards.
sidebar:
  order: 5
---

## What you will learn

The CLI is a presentation layer over existing libraries.

## Before you begin

Read `src/cli/run_model.*` and `src/cli/main.cpp`.

## Basic example

```text
tempo_match / tempo_tournament
            ↓
RunSnapshot / RunEvent
            ↓
plain text | JSON Lines | rich stderr | --tui dashboard
```

## Options and behaviour

The CLI must preserve stdout/stderr separation. PGN is written only through `--pgnout`.

## Common workflows

When adding a new output field, add it to the snapshot model once and render it from each presenter.

## Troubleshooting

If text, JSONL, and TUI disagree, move the calculation into the shared snapshot model instead of duplicating it in presenters.

## Related pages

- [Output Modes](/cli/output-modes/)
- [Generated CLI Reference](/reference/generated-cli-reference/)
