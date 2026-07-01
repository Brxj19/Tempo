---
title: Screenshot Refresh Workflow
description: How Tempo will keep public screenshots current.
sidebar:
  order: 4
---

## What you will learn

Screenshots should demonstrate real Tempo features and reflect the current UI.

## Before you begin

Build the GUI and choose a clean, reproducible layout.

## Basic example

```bash
cd website
npm run generate:screenshots
```

## Options and behaviour

Public website screenshots live under `website/src/assets/screenshots/`. They are generated as deterministic SVG documentation captures by `website/scripts/generate-screenshots.mjs`, so they can be refreshed without requiring a live display server.

Every screenshot still needs useful alt text and should show a real Tempo workflow.

## Common workflows

Refresh screenshots after visible changes to the board, dialogs, panels, preferences, CLI output, or TUI dashboard.

## Troubleshooting

If a screenshot includes third-party asset content, confirm the asset attribution remains covered by `NOTICES.md`.

## Related pages

- [Desktop App Overview](/desktop/overview/)
- [Licensing](/project/licensing/)
