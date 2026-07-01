---
title: Documentation Workflow
description: How to write, check, and update Tempo's public documentation site.
sidebar:
  order: 10
---

## What you will learn

Public docs live in `website/` and use Astro + Starlight.

## Before you begin

Install Node dependencies:

```bash
cd website
npm ci
```

## Basic example

```bash
npm run dev
npm run generate:screenshots
npm run generate:cli-reference
npm run check
npm run check:links
npm run build
```

## Options and behaviour

Use Markdown for most pages. Use MDX only when a component improves clarity. Do not duplicate long internal specifications word-for-word.

## Common workflows

- Update CLI docs when CLI flags change.
- Update GUI docs when visible workflows change.
- Update licensing docs when dependencies or assets change.
- Regenerate the CLI reference after changing CLI metadata.

## Troubleshooting

If a page builds but a link is broken, run `npm run check:links` and fix the reported internal target.

## Related pages

- [Generated CLI Reference](/reference/generated-cli-reference/)
- [Release Process](/developers/release-process/)
