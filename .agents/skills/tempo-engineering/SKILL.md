---
name: tempo-engineering
description: Use this skill when working on Tempo, a C++17/Qt 6 chess GUI, engine protocol host, tournament manager, and tempo-cli. Triggers include Tempo architecture, chess move generation, UCI, CECP/XBoard, PGN/FEN, Qt GUI, GTest, CMake, tournament scheduling, Elo, LOS, SPRT, or implementation tasks from Tempo_SRS_v1_0.md.
---

# Tempo Engineering Skill

This skill guides implementation work for the Tempo chess GUI and engine tournament manager.

Use this skill when the task involves:

- Chess rules, board representation, legal move generation, perft, notation, FEN, PGN, or Chess960.
- Engine protocol work: UCI, CECP/XBoard, engine options, process lifecycle, stdio logs, crash handling.
- Match/tournament logic: clocks, adjudication, openings, paired games, concurrency, resume, standings.
- Statistics: W-L-D, Elo, confidence interval, LOS, SPRT, pentanomial modelling.
- Qt 6 GUI: board widget, move list, clocks, engine output, tournament view, dialogs.
- `tempo-cli`: headless match/tournament runner.
- CMake/GTest/CPack setup for Tempo.

---

## First Step for Every Tempo Task

1. Open `Tempo_SRS_v1_0.md` and identify the relevant `REQ-*` and `NFR-*` IDs.
2. Open `DESIGN.md` for architecture and module boundaries.
3. Open `AGENTS.md` for build/test/style rules.
4. Before editing, inspect existing files in the target module.
5. Make the smallest coherent change that satisfies the requirement.
6. Add or update tests.
7. Run the narrowest relevant test first, then the broader suite when possible.

---

## Module Selection Guide

| Task type | Work mainly in |
|---|---|
| Board state, FEN, result detection | `src/core/board.*` |
| Legal move generation | `src/core/movegen.*` |
| SAN/UCI/LAN conversion | `src/core/notation.*` |
| Standard/Chess960 rules | `src/core/variant.*` |
| Engine lifecycle | `src/engine/engine.*` |
| UCI protocol | `src/engine/uci.*` |
| CECP/XBoard protocol | `src/engine/cecp.*` |
| Engine options/registry | `src/engine/option.*` |
| Clocks/time controls | `src/match/clock.*` |
| Single game controller | `src/match/game.*` |
| Openings/books/tablebases | `src/match/openings.*`, `book.*`, `tablebase.*` |
| Tournament scheduling | `src/tournament/schedule.*` |
| Tournament execution/recovery | `src/tournament/runner.*` |
| Elo/LOS/SPRT | `src/tournament/stats.*` |
| PGN/FEN/EPD import/export | `src/pgn/pgn.*` |
| Board UI | `src/gui/board/` |
| GUI panels | `src/gui/panels/` |
| GUI dialogs | `src/gui/dialogs/` |
| CLI options/reporting | `src/cli/main.cpp` |
| Tests | `tests/` |

---

## Preferred Implementation Order

When building a feature from scratch, follow this order:

1. Domain types and interfaces.
2. Pure logic implementation.
3. Unit tests.
4. Integration into match/tournament/GUI/CLI.
5. Error handling and persistence.
6. Documentation update.

Do not start with GUI unless the task is purely visual.

---

## Chess Core Rules

For move generation tasks:

- Generate pseudo-legal moves first, then filter illegal king-exposing moves unless an existing design uses direct legal generation.
- Test pinned pieces, check evasion, castling through check, en-passant discovered checks, and all promotion pieces.
- Use perft as the primary correctness guard.
- Keep SAN generation dependent on board context.
- Do not store notation strings inside the move object.

For Chess960:

- Validate castling semantics independently from standard chess.
- Ensure `UCI_Chess960` can be set for engines.

---

## Engine Protocol Rules

For UCI:

- Handshake: send `uci`, parse `id`, parse `option`, wait for `uciok`.
- Synchronization: send `isready`, wait for `readyok`.
- Search: send `position ...` then `go ...`.
- Parse `info` into typed `SearchInfo`.
- Parse `bestmove <move> [ponder <move>]`.

For CECP/XBoard:

- Send `xboard`, then `protover 2`.
- Parse `feature` lines and respond with `accepted`/`rejected` as needed.
- Handle `new`, `force`, `go`, `usermove`, `level`, `st`, `sd`, `setboard`, `result`, and `quit`.

For both:

- Unknown tokens should not crash parsing.
- Malformed critical output should produce typed errors.
- Log raw transcripts when enabled.
- Enforce timeouts for handshake, readiness, and move search.

---

## Match and Tournament Rules

- Validate every engine move against `tempo_core` before applying it.
- Clock state must be independent from GUI rendering.
- Adjudication must be configurable and explain the termination reason.
- Opening pairing should support color reversal.
- Tournament scheduling must be deterministic when seeded.
- Persist progress after every completed game.
- Kill or cleanly quit all engine processes on cancellation.

---

## GUI Rules

- GUI must never determine legal moves itself.
- GUI asks the current board for legal targets and renders them.
- GUI receives game snapshots and updates widgets.
- Long work must run outside the GUI thread.
- Do not call blocking engine or tournament operations directly from button handlers.
- Prefer model/view classes for large move lists and crosstables.

---

## CLI Rules

- CLI must be usable in CI.
- Return stable exit codes.
- Print parseable summaries.
- Support deterministic seeds.
- Never require a display server.

---

## Test Playbooks

### Core/movegen

```bash
cmake --build build --target tempo_tests --parallel 4
./build/tempo_tests --gtest_filter='*Perft*:*MoveGen*:*Notation*'
```

### Engine protocol

```bash
cmake --build build --target tempo_tests --parallel 4
./build/tempo_tests --gtest_filter='*Uci*:*Cecp*:*Engine*'
```

### Match/tournament/stats

```bash
cmake --build build --target tempo_tests --parallel 4
./build/tempo_tests --gtest_filter='*Clock*:*Game*:*Adjudication*:*Tournament*:*Stats*'
```

### Full suite

```bash
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

---

## Completion Response Format

When finishing a Tempo task, report:

```text
Changed:
- ...

Requirement IDs:
- REQ-...
- NFR-...

Tests:
- Added/updated ...
- Ran: ...
- Not run: ...

Notes:
- ...
```

Keep the response factual. Do not claim tests passed unless they were run.
