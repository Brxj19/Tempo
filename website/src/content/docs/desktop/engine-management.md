---
title: Engine Management
description: Register UCI or XBoard engines and configure options for play, analysis, and tournaments.
sidebar:
  order: 3
---

## What you will learn

Tempo can register external chess engines, test-launch them, read advertised options, and reuse them in games, analysis, and tournaments.

## Before you begin

Install an engine such as Stockfish and note its executable path.

```bash
which stockfish
```

## Basic example

Open **Engines → Engine Manager**, add an engine executable, test the handshake, then save the detected engine definition.

![Tempo Engine Manager dialog showing a Stockfish executable, UCI detection, and engine options.](../../../assets/screenshots/gui-engine-manager-dialog.svg)

## Options and behaviour

Tempo supports UCI and CECP/XBoard engines. UCI options are presented with controls that match their type, such as spin boxes for numeric options, checkboxes for booleans, combo boxes for enumerations, and text fields for strings.

Registered engines persist in the engine registry JSON. Engine protocol communication is parsed into typed values and shown in the GUI without blocking the UI thread.

## Common workflows

- Register Stockfish for analysis mode.
- Register two builds of the same engine and run engine-vs-engine tests.
- Lower `Threads` and `Hash` for predictable local testing.
- Use the engine communication panel to inspect raw protocol traffic when diagnosing launch or option problems.

## Troubleshooting

If an engine loses by error immediately, confirm the protocol, executable permission, path, and working directory. If an engine needs command-line arguments, add them to the engine definition instead of wrapping the executable in an untracked script.

## Related pages

- [CLI Overview](/cli/overview/)
- [Engine Specification](/reference/engine-specification/)
- [Desktop App Overview](/desktop/overview/)
