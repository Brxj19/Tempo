---
title: Time-Control Syntax
description: Time-control formats accepted by tempo-cli and engine matches.
sidebar:
  order: 3
---

## What you will learn

Tempo accepts common chess-engine testing time-control formats.

## Before you begin

Choose fixed nodes or fixed depth for reproducible tests.

## Basic example

```bash
--tc nodes=10000
--tc 60+0.6
--tc 40/120+1
```

## Options and behaviour

| Format | Meaning |
| --- | --- |
| `<time>` | Fixed base time in seconds |
| `<time>+<inc>` | Fischer increment |
| `<moves>/<time>` | Moves in time |
| `<moves>/<time>+<inc>` | Moves in time with increment |
| `st<n>` | Fixed time per move in seconds |
| `sd<n>` | Fixed depth |
| `nodes=<n>` | Fixed nodes |
| `nodes<n>` | Fixed nodes shorthand |
| `inf` | Infinite search |

## Common workflows

Use `nodes=10000` in CI and quick local regression tests.

## Troubleshooting

Avoid `60-0.6`; use `60+0.6`.

## Related pages

- [Match Runner](/cli/match-runner/)
- [CI and Automation](/cli/ci-and-automation/)
