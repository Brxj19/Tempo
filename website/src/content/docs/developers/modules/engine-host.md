---
title: Engine Host
description: Contributor notes for UCI, CECP/XBoard, options, process lifecycle, and transcripts.
sidebar:
  order: 2
---

## What you will learn

`src/engine/` owns protocol parsing and engine process lifecycle.

## Before you begin

Never trust engine output. Malformed protocol text must become typed errors.

## Basic example

UCI flow:

```text
uci → id/option lines → uciok
isready → readyok
position ... → go ... → info ... → bestmove ...
```

## Options and behaviour

Engine options are typed. Raw protocol transcripts are available for debugging but should not become UI state.

## Common workflows

Use `tempo_mock_engine` to test handshake, options, search, malformed output, and crash paths.

## Troubleshooting

If a GUI button blocks while an engine searches, the call escaped the worker-thread boundary and must be moved back into the engine/match worker path.

## Related pages

- [Engine Management](/desktop/engine-management/)
- [Engine Specification](/reference/engine-specification/)
