---
title: Adding a CLI Option
description: Safe workflow for extending tempo-cli.
sidebar:
  order: 7
---

## What you will learn

Add CLI options without duplicating match or tournament logic.

## Before you begin

Identify which library owns the behaviour. The CLI should parse, validate, and present.

## Basic example

1. Add typed configuration to the owning library if needed.
2. Parse the option in `src/cli/main.cpp`.
3. Add actionable validation errors.
4. Add snapshot/event fields if output changes.
5. Update `website/src/data/cli-reference.json`.
6. Run `npm run generate:cli-reference`.
7. Add or update tests.

## Options and behaviour

Use stable exit codes and keep PGN out of stdout.

## Common workflows

Update the public docs in the same merge request as the code change.

## Troubleshooting

If an option only works in rich output but not JSONL, it is probably implemented in the presenter instead of the shared model.

## Related pages

- [CLI Architecture](/developers/cli-architecture/)
- [Generated CLI Reference](/reference/generated-cli-reference/)
