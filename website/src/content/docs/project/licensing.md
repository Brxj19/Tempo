---
title: Licensing
description: Understand Tempo code licensing, third-party notices, and bundled asset restrictions.
sidebar:
  order: 1
---

## What you will learn

Tempo includes source code, third-party libraries, and bundled chess assets with different licensing obligations.

## Before you begin

Read `NOTICES.md` and `assets/LICENSING.md` in the repository for the authoritative asset records.

## Basic example

Tempo code must remain GPL-compatible because bundled lila assets include GPL-covered sets such as `cburnett`.

Bundled desktop builds are non-commercial in practice because the full lila asset pack includes CC BY-NC-SA assets. Tempo ships those assets verbatim and records attribution.

## Options and behaviour

Important records:

- `NOTICES.md` lists shipped assets, authors, licenses, source URLs, and notes.
- `assets/LILA_COPYING.md` is the source licensing reference from the lila project.
- `assets/LICENSING.md` summarizes Tempo's asset posture.
- `third_party/ftxui/` is MIT-licensed and used for the CLI TUI.
- `third_party/fathom/` is vendored behind the Syzygy build option.

## Common workflows

When adding a dependency or asset, update `NOTICES.md` in the same merge request and explain why the dependency is needed.

## Troubleshooting

Do not describe the bundled desktop build as unrestricted commercial distribution while NC assets are shipped. Be explicit about the asset restrictions.

## Related pages

- [Architecture Overview](/developers/architecture/)
- [Build from Source](/getting-started/build-from-source/)
