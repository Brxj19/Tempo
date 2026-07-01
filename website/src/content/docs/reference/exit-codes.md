---
title: Exit Codes
description: Stable tempo-cli exit codes for scripts and CI.
sidebar:
  order: 4
---

## What you will learn

`tempo-cli` uses stable exit codes so scripts can branch without parsing text.

## Before you begin

Run commands directly and inspect `$?` or your shell's equivalent.

## Basic example

```bash
./build/tempo_cli match --engine cmd=./new --engine cmd=./base --tc nodes=1000 --games 2
echo $?
```

## Options and behaviour

| Code | Meaning |
| --- | --- |
| `0` | Completed normally |
| `1` | Fatal error |
| `2` | Interrupted |
| `3` | SPRT accepted H1 |
| `4` | SPRT accepted H0 |

## Common workflows

Use `3` and `4` to branch SPRT CI jobs.

## Troubleshooting

If an engine crash returns `1`, inspect stderr and enable `--debug` if protocol traffic is needed.

## Related pages

- [SPRT Testing](/cli/sprt/)
- [CI and Automation](/cli/ci-and-automation/)
