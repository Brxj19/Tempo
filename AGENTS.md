# AGENTS.md — Tempo Agent Instructions

This file gives coding agents repository-specific instructions for **Tempo**, a C++17 / Qt 6 chess GUI, engine match runner, tournament manager, and `tempo-cli`.

The canonical product specification is `Tempo_SRS_v1_0.md`. Treat it as the source of truth for requirements, priorities, phases, and acceptance criteria.

---

## Project Mission

Build Tempo as a cross-platform alternative to Cute Chess:

- Correct chess rules core.
- UCI and CECP/XBoard engine hosting.
- Human and engine play modes.
- Tournament runner with concurrency, recovery, PGN output, Elo, LOS, and SPRT.
- Qt 6 Widgets GUI.
- Headless `tempo-cli` for CI and engine testing.

Every implementation change should trace back to an SRS requirement ID such as `REQ-CORE-01b` or `NFR-03`.

---

## Non-Negotiable Architecture Rules

1. Preserve module boundaries.
2. `src/core/` must remain Qt-free.
3. `src/gui/` is the only layer that may link Qt Widgets.
4. `tempo-cli` must not depend on GUI or Qt Widgets code.
5. Chess legality must come from `tempo_core`, never from GUI-only logic.
6. Engine protocol output must be parsed into typed data objects, not passed around as raw UI strings.
7. Engine crashes, malformed output, and timeouts must become typed errors.
8. No raw `new` / `delete` in new code. Use RAII, smart pointers, STL containers, and Qt ownership where appropriate.
9. Do not add production dependencies without a clear reason and a small note in the PR/commit message.
10. Do not implement post-v1 features unless required for a v1 abstraction.

---

## Expected Repository Layout

```text
src/core/          Board, movegen, notation, variants, hashing.
src/engine/        Engine lifecycle, UCI, CECP, options, transcript logs.
src/match/         Clocks, game controller, openings, adjudication.
src/tournament/    Scheduling, runner, recovery, stats.
src/pgn/           PGN/FEN/EPD import/export.
src/gui/           Qt Widgets application.
src/cli/           Headless command runner.
tests/             GTest suite and mock engines.
docs/              Doxygen and user manual sources.
```

---

## Build Commands

Prefer out-of-source builds.

### Configure

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DTEMPO_BUILD_TESTS=ON
```

### Build

```bash
cmake --build build --parallel 4
```

### Run tests

```bash
ctest --test-dir build --output-on-failure
```

### Run selected GTest binary if present

```bash
./build/tempo_tests
```

### Release build

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DTEMPO_BUILD_TESTS=ON
cmake --build build-release --parallel 4
ctest --test-dir build-release --output-on-failure
```

---

## Test Requirements

When changing these areas, add or update these tests:

| Changed area | Required tests |
|---|---|
| `src/core/board.*` | FEN round-trip, make/unmake, result detection. |
| `src/core/movegen.*` | Perft, pins, checks, castling, e.p., promotion. |
| `src/core/notation.*` | SAN and UCI/LAN round trips. |
| `src/engine/uci.*` | Mock engine handshake, options, info, bestmove. |
| `src/engine/cecp.*` | Mock engine features, moves, result parsing. |
| `src/match/clock.*` | TC periods, increment, margin, flag fall. |
| `src/match/game.*` | Legal move flow, illegal engine move, PGN output. |
| `src/tournament/*` | Schedule determinism, concurrency, resume, stats. |
| `src/pgn/*` | PGN import/export including comments/variations/NAGs. |
| `src/gui/*` | At minimum a manual smoke checklist until GUI test automation exists. |

If tests cannot be run in the environment, clearly state what was not run and why.

---

## Coding Style

- Language standard: C++17.
- Prefer `enum class` for domain types.
- Prefer `std::optional`, `std::variant`, `std::unique_ptr`, `std::shared_ptr` only when ownership requires it.
- Use `std::string_view` for read-only string inputs when lifetime is safe.
- Keep public APIs small and typed.
- Avoid global mutable state except deterministic static lookup tables.
- Keep protocol parsing separate from process I/O.
- Keep chess notation separate from board mutation.
- Avoid hiding business logic inside UI callbacks.
- Prefer small files with clear ownership over large catch-all classes.

---

## Naming Conventions

- Types: `PascalCase`.
- Functions and variables: `camelCase`.
- Constants: `kPascalCase` or `UPPER_SNAKE_CASE` if already established.
- Files: lowercase with underscores when needed, e.g. `movegen.cpp`, `transcript_logger.cpp`.
- Tests: `test_<module>.cpp`.

---

## Requirement Traceability

Every non-trivial commit should mention related requirement IDs.

Good examples:

```text
Implement legal castling validation for REQ-CORE-01b
Add UCI bestmove parser for REQ-ENG-01d
Fix CLI SPRT exit code for REQ-CLI-01e
```

When adding a test, include the requirement in the test name or comment when useful.

---

## Safety and Robustness Rules

- Never trust engine output.
- Never let malformed protocol text crash the app.
- Always terminate child engine processes on cancellation, crash, or app exit.
- Avoid blocking waits on the GUI thread.
- Any timeout must be configurable or documented.
- File paths from users must be validated before use.
- PGN/FEN parsing must return structured errors instead of throwing uncaught exceptions.

---

## GUI Rules

- GUI displays snapshots of state; it should not own chess truth.
- Board selection highlights must be based on `Board::legalMoves()`.
- Use worker threads for engine and tournament execution.
- Communicate to UI via signals/slots or queued events.
- Persist dock layout and preferences.
- Keep dialogs focused: New Game, New Tournament, Engine Manager, Preferences.

---

## CLI Rules

`tempo-cli` must be scriptable and deterministic.

- Print clear running W-L-D and final summary.
- Use stable exit codes.
- Support fixed-depth and fixed-node modes for reproducible engine testing.
- Use `--seed` wherever randomized openings or pairings are involved.
- Never require a display server.

---

## Documentation Rules

Update `DESIGN.md` when architecture changes.
Update user docs when command-line flags, GUI workflows, or file formats change.
Do not duplicate the full SRS into code comments. Instead, cite requirement IDs.

---

## Before Finishing a Task

Run, when applicable:

```bash
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

Then report:

- What changed.
- Which requirement IDs were touched.
- Which tests were added or updated.
- Which commands were run.
- Any commands that could not be run.
