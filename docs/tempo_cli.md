# tempo-cli — Command-Line Interface Design

> This document is the agreed design spec for `tempo-cli` and feeds directly
> into the Phase 8 implementation prompt. It covers the command surface (flags,
> sub-commands, argument vocabulary), the two output modes (rich TTY /
> plain pipe), the full-screen `--tui` dashboard, the FTXUI dependency decision,
> and exit codes. The Phase 8 Codex prompt is at the bottom.

---

## 1. Design philosophy

`tempo-cli` is a **headless batch runner**, not an interactive agent. Its
primary consumers are:

- Engine developers running SPRT/regression tests in CI.
- Tournament organisers running large round-robin/gauntlet events overnight.
- Scripts piping results into logs, databases, or notification systems.

These users need output that is **parseable, pipe-safe, deterministic, and
CI-friendly** above all else. The visual polish is a secondary goal — it must
*never* compromise the primary one.

The design resolves this with **two modes that auto-select by context:**

| Mode | When | What it does |
|---|---|---|
| **Rich TTY** | stdout is a real terminal | Coloured, live-updating single progress line + boxed final summary; ANSI escapes on stderr only |
| **Plain** | piped / redirected / `--no-color` | One event per line, no ANSI, fully machine-readable; identical data |
| **`--tui`** | explicit opt-in | Full-screen live dashboard (alt-screen buffer); plain output still goes to stdout for PGN/log piping |

The three modes carry the same data, auto-degrade correctly, and the PGN/log
file is always clean regardless of which mode is active.

---

## 2. Invocation model

`tempo-cli` uses a **sub-command** model. The top-level command is `tempo-cli`;
the first positional argument selects the mode of operation.

```
tempo-cli <subcommand> [options]
tempo-cli --help
tempo-cli --version
```

### Sub-commands

| Sub-command | Description |
|---|---|
| `match` | Run a two-engine match (most common; supports SPRT). |
| `tournament` | Run a multi-engine tournament (round-robin / gauntlet / knockout / Swiss). |
| `perft` | Run a perft test on a position (useful for engine regression). |
| `pgn` | PGN utilities: validate, count games, extract positions. |

`match` and `tournament` are the core; `perft` and `pgn` are lightweight utilities
that reuse the core library. If no sub-command is given, print help.

---

## 3. Engine specification (`--engine` / `-e`)

Engines are specified with a composable key=value syntax, one `--engine` flag
per engine. This is the same pattern as `cutechess-cli` so engine developers
already know it.

```
--engine cmd=<path> [name=<str>] [proto=uci|xboard] [dir=<path>]
         [arg=<str>] [initstr=<str>]
         [option.<name>=<value> ...]
         [tc=<tc-spec>] [depth=<n>] [nodes=<n>] [movetime=<ms>]
         [book=<path>] [bookdepth=<n>]
         [timemargin=<ms>]
```

- `cmd` — path to the engine executable (required).
- `name` — display name; defaults to the engine's `id name`.
- `proto` — `uci` (default) or `xboard`. Auto-detected if omitted.
- `dir` — working directory for the engine process.
- `arg` — extra command-line argument passed to the engine (repeatable).
- `initstr` — a string sent to the engine at startup, before `uci`/`xboard`.
- `option.<name>=<value>` — set a UCI/XBoard option, e.g. `option.Hash=256`.
- `tc` — time control for this engine (overrides the global `--tc`).
- `depth` / `nodes` / `movetime` — fixed-depth/nodes/time TC for this engine.
- `book` / `bookdepth` — Polyglot `.bin` book for this engine.
- `timemargin` — per-move latency allowance in ms (overrides global `--timemargin`).

**Examples:**

```bash
# UCI engine with a Hash option and 128MB
--engine cmd=stockfish name="SF-dev" option.Hash=128

# XBoard engine in a specific directory
--engine cmd=./myengine proto=xboard dir=/home/user/engines

# Fixed-nodes TC for reproducible testing
--engine cmd=./engine-A nodes=10000
--engine cmd=./engine-B nodes=10000
```

---

## 4. `match` sub-command

Run a two-engine match, optionally with SPRT.

```
tempo-cli match
  --engine <spec>          (×2, required)
  [--games <n>]            number of games (default 1; ignored if SPRT)
  [--tc <tc-spec>]         global time control (see §6)
  [--openings <spec>]      opening suite (see §7)
  [--adjudication <spec>]  adjudication rules (see §8)
  [--concurrency <n>]      parallel games (default 1)
  [--pgnout <path>]        PGN output file (append mode)
  [--pgnin <path>]         resume from a partial PGN
  [--seed <n>]             RNG seed for openings/book selection
  [--recover]              restart crashed engine and continue (default: loss)
  [--resume]               resume from --pgnout if it exists
  [--timemargin <ms>]      global per-move latency allowance (default 50)
  [--variant <name>]       standard (default) | chess960
  [--debug]                enable engine transcript logging to stderr
  [--no-color]             disable ANSI output
  [--tui]                  full-screen dashboard
  [--sprt elo0=<n> elo1=<n> alpha=<f> beta=<f>]  (see §9)
```

**Minimal example — 100-game match, 10+0.1 TC:**
```bash
tempo-cli match \
  --engine cmd=stockfish-new name="SF-new" option.Hash=64 \
  --engine cmd=stockfish-base name="SF-base" option.Hash=64 \
  --tc 10+0.1 \
  --games 100 \
  --concurrency 4 \
  --openings file=openings.epd format=epd order=random plies=8 \
  --pgnout results.pgn
```

**SPRT example:**
```bash
tempo-cli match \
  --engine cmd=./new --engine cmd=./base \
  --tc nodes=10000 \
  --openings file=openings.epd format=epd plies=8 \
  --concurrency 8 \
  --sprt elo0=0 elo1=5 alpha=0.05 beta=0.05 \
  --pgnout sprt.pgn
```

---

## 5. `tournament` sub-command

Run a multi-engine event.

```
tempo-cli tournament
  --engine <spec>          (×2 or more)
  --type <type>            round-robin | gauntlet | knockout | swiss
  [--rounds <n>]           rounds per pairing (default 2 = paired openings)
  [--games <n>]            games per pairing pair (for round-robin)
  [--tc <tc-spec>]
  [--openings <spec>]
  [--adjudication <spec>]
  [--concurrency <n>]
  [--pgnout <path>]
  [--seed <n>]
  [--recover]
  [--resume]
  [--timemargin <ms>]
  [--variant <name>]
  [--debug]
  [--no-color]
  [--tui]
```

**Example — double round-robin among 4 engines:**
```bash
tempo-cli tournament \
  --type round-robin \
  --engine cmd=sf16 name="SF-16" \
  --engine cmd=sf15 name="SF-15" \
  --engine cmd=lc0  name="LC0"   \
  --engine cmd=bfish name="BFish" \
  --rounds 2 \
  --tc 60+0.6 \
  --concurrency 2 \
  --openings file=gm2600.pgn format=pgn plies=10 \
  --pgnout tournament.pgn \
  --tui
```

---

## 6. Time-control spec (`--tc`)

The `<tc-spec>` format follows `cutechess-cli` conventions so it's familiar:

| Format | Meaning | Example |
|---|---|---|
| `<moves>/<time>` | Classical: N moves in T seconds | `40/120` |
| `<moves>/<time>+<inc>` | Classical with increment | `40/120+1` |
| `<time>+<inc>` | Incremental / Fischer | `10+0.1` |
| `<time>` | Fixed time per game | `300` |
| `st<n>` | Fixed time per move (seconds) | `st5` |
| `sd<n>` | Fixed depth per move | `sd20` |
| `nodes<n>` | Fixed nodes per move | `nodes10000` |
| `inf` | Infinite (analysis) | `inf` |

Multiple periods: `40/120:20/60:0+30` (three periods, the last repeating).

---

## 7. Openings spec (`--openings`)

```
--openings file=<path> [format=pgn|epd] [order=sequential|random]
           [plies=<n>] [start=<n>] [policy=default|encounter]
```

- `file` — path to the PGN or EPD openings file.
- `format` — `epd` (default if `.epd`/`.pos`) or `pgn`.
- `order` — `sequential` (default) or `random` (seeded by `--seed`).
- `plies` — play the first N plies from the book then hand off to engines.
- `start` — skip the first N openings (for resuming a different start point).
- `policy` — `default` (each opening played twice, colours reversed) or
  `encounter` (each pairing plays each opening once per direction).

---

## 8. Adjudication spec (`--adjudication`)

```
--adjudication [draw.score=<cp>] [draw.moves=<n>] [draw.minply=<n>]
               [resign.score=<cp>] [resign.moves=<n>]
               [maxmoves=<n>]
               [tb=<path>] [tbpieces=<n>]
```

- `draw.score` — abs(score) ≤ N cp for draw (default 10).
- `draw.moves` — for at least M consecutive moves (default 6).
- `draw.minply` — not before ply N (default 80).
- `resign.score` — score ≥ N cp for resign (default 600).
- `resign.moves` — for at least M consecutive moves (default 5).
- `maxmoves` — declare draw after N total moves (default off).
- `tb` — path to Syzygy tablebase directory.
- `tbpieces` — max pieces to probe (default 5).

---

## 9. SPRT spec (`--sprt`)

```
--sprt elo0=<n> elo1=<n> alpha=<f> beta=<f> [model=trinomial|pentanomial]
```

- `elo0` / `elo1` — null and alternate hypothesis Elo differences (e.g. 0 and 5).
- `alpha` / `beta` — false-positive and false-negative error bounds (e.g. 0.05).
- `model` — `trinomial` (default) or `pentanomial` (lower variance for paired openings).

When SPRT is active, `--games` is ignored; the match runs until the LLR crosses
either bound, then exits with a distinct code (see §11).

---

## 10. Output design

Match and tournament progress is adapted into immutable `RunSnapshot` and
`RunEvent` values in `src/cli/run_model.*`:

```text
tempo_match / tempo_tournament
            ↓
RunSnapshot / RunEvent
            ↓
plain text | JSON Lines | rich stderr | --tui dashboard
```

The CLI presenters consume this shared model without owning engine, scheduling,
PGN, or chess logic, so all output modes carry the same data.

### 10.1 Plain mode (piped / `--no-color`)

One event per line, machine-readable, no ANSI. Suitable for `tee`, `grep`,
`awk`, and log parsers. PGN goes to `--pgnout`; this stream is status only.

```
[tempo-cli] Tempo v1.0 | match | SF-new vs SF-base | tc=10+0.1 | games=100 | c=4
[tempo-cli] game 1 started | white=SF-new | black=SF-base | opening="Sicilian B20"
[tempo-cli] game 1 finished | result=1-0 | moves=54 | reason=checkmate | w=SF-new
[tempo-cli] score | +1 -0 =0 | elo=+173 err=inf | los=83% | games=1/100
[tempo-cli] game 2 started | white=SF-base | black=SF-new | opening="Sicilian B20"
...
[tempo-cli] final | +52 -31 =17 | elo=+12.4 err=8.1 | los=93.7% | games=100/100
[tempo-cli] pgn written to results.pgn
```

Every line is prefixed `[tempo-cli]` and space-separated `key=value` pairs so
it's parseable with any tool without a dedicated parser.

For explicit machine-readable output, use `--format jsonl` on match/tournament
runs:

```bash
tempo-cli match ... --format jsonl --pgnout results.pgn
```

JSON Lines are written to stdout with stable event names such as `run_started`,
`game_started`, `game_finished`, `snapshot`, and `run_completed`. Human
diagnostics remain on stderr, and PGN is written only to `--pgnout`.

### 10.2 Rich TTY mode (auto, terminal attached)

A startup banner, then a single live-updating progress line on stderr (so stdout
/ `--pgnout` stay clean), then a boxed final summary.

```
╔═══════════════════════════════════════════════════════════╗
║  tempo-cli v1.0   ·   match   ·   concurrency 4          ║
╚═══════════════════════════════════════════════════════════╝

  SF-new  vs  SF-base      tc 10+0.1      100 games

  [████████████████████░░░░░░░░░░]  62/100   ETA 4m12s
  Score   +32  −18  =12   (62 games)
  Elo     +8.4 ± 11.2     LOS 77%

  ↩ Ctrl+C to stop and save
```

The progress line redraws in place (ANSI cursor-up / carriage-return). Ctrl+C
triggers a clean shutdown: finish in-flight games, write PGN, print the final
summary, exit with code 2 (interrupted).

Colour is controlled by `--color auto|always|never`; `--no-color` is equivalent
to `--color never`. Auto mode uses colour only when stderr is a TTY and
`NO_COLOR` is not set.

### 10.3 `--tui` full-screen dashboard

The marquee mode for watching a long tournament. Renders on the **alternate
screen buffer** (so the normal scrollback is untouched); stdout and `--pgnout`
are still redirectable.

```
┌─ tempo-cli ──────────────────────────────────── v1.0 ─┐
│  round-robin  ·  4 engines  ·  tc 60+0.6  ·  c=2     │
└───────────────────────────────────────────────────────┘

  RUNNING
  ⠹  game 47   SF-16 vs SF-15   e2e4 …   32 moves   1:58/2:01
  ⠼  game 48   LC0   vs BFish   d2d4 …   17 moves   2:00/1:47

  STANDINGS           W    L    D   Pts   Elo±
  ① SF-16            22    4   10  27.0  +18 ±9
  ② LC0              18    8   10  23.0   +7 ±9
  ③ SF-15             9   17   10  14.0  -10 ±9
  ④ BFish             5   21    6   8.0  -15 ±9

  PROGRESS  [███████████████████░░░░░░░░░]  58/100  ETA 28m

  q quit · p pause · r resume · ? help
```

For a two-engine SPRT match, the standings block is replaced by an SPRT gauge:

```
  SPRT   elo0=0  elo1=5  α=0.05  β=0.05  model=pentanomial
  LLR    1.34  [ ─────────────●──────── ]  bounds [-2.94, +2.94]
  Score  +142 −118 =320   Elo +7.2 ±9.1   LOS 84%   open
```

**Technology:** FTXUI (MIT licence), vendored into `third_party/ftxui/` so no
GitHub fetch is required at configure time (github.com is blocked in the local
dev environment). License recorded in `NOTICES.md`. Tempo uses only
`ftxui::screen`, `ftxui::dom`, and `ftxui::component`; the dependency stays
entirely inside `src/cli/`.

Keyboard controls: `q` requests safe stop, `p` marks pause requested, `r`
clears it, `j`/Down and `k`/Up change the selected active game, Enter/`d`
toggles details, `l` toggles the event log, `?` toggles help, and Esc closes
overlays. The current tournament runner exposes `stop()` but not a true
pause/resume scheduling API, so `p`/`r` are dashboard state plus event-log
messages for now.

If `--tui` is requested when stderr is not a TTY, Tempo prints a warning and
falls back to plain output. If the terminal is too small, the TUI renders a
compact resize message instead of a broken dashboard.

---

## 11. Exit codes

Stable, scriptable, CI-branchable.

| Code | Meaning |
|---|---|
| `0` | Match/tournament completed normally. |
| `1` | Fatal error (bad arguments, engine failed to start, file not found). |
| `2` | Interrupted (Ctrl+C); partial results written. |
| `3` | SPRT: H1 accepted (the alternate hypothesis — engine IS stronger). |
| `4` | SPRT: H0 rejected (fail to accept H1 — engine is NOT stronger). |

**CI usage example:**
```bash
tempo-cli match \
  --engine cmd=./new --engine cmd=./base \
  --tc nodes=10000 --concurrency 8 \
  --sprt elo0=0 elo1=5 alpha=0.05 beta=0.05 \
  --openings file=openings.epd plies=8 \
  --pgnout sprt.pgn

case $? in
  0) echo "Match finished (no SPRT)" ;;
  3) echo "✓ SPRT: new engine IS stronger (H1 accepted)" ;;
  4) echo "✗ SPRT: improvement NOT confirmed (H0 not rejected)" ;;
  1) echo "Fatal error"; exit 1 ;;
  2) echo "Interrupted" ;;
esac
```

---

## 12. `perft` sub-command

```
tempo-cli perft [--fen <fen>] [--depth <n>] [--divide]
```

Runs perft on the given position (default: start position) to depth N and
prints per-depth node counts. `--divide` prints per-move node counts at depth 1.
Useful for verifying engine move-generation correctness.

```
$ tempo-cli perft --depth 5
depth 1:        20
depth 2:       400
depth 3:      8902
depth 4:    197281
depth 5:   4865609
time: 312ms   nodes/sec: 15.6M
```

---

## 13. `pgn` sub-command

Lightweight PGN file utilities.

```
tempo-cli pgn validate <file>        # parse and report errors
tempo-cli pgn count <file>           # count games
tempo-cli pgn extract <file>         # extract FENs / EPDs from games
  [--ply <n>]                        # at ply N
  [--format fen|epd]
```

---

## 14. Global flags

Available on every sub-command:

| Flag | Meaning |
|---|---|
| `--help` / `-h` | Show sub-command help. |
| `--version` / `-v` | Print version string and exit. |
| `--no-color` | Disable ANSI; plain output. |
| `--color auto\|always\|never` | Control rich terminal colour. |
| `--format text\|jsonl` | Select human text or JSON Lines event output for match/tournament runs. |
| `--tui` | Full-screen dashboard. |
| `--debug` | Write raw engine transcripts to stderr. |
| `--seed <n>` | RNG seed (determinism for openings/pairing). |
| `--quiet` | Suppress all output except errors and the final summary. |

---

## 15. Design decisions & rationale

| Decision | Choice | Rationale |
|---|---|---|
| Sub-command model | Yes | Matches modern CLI conventions (cargo, git); each mode has independent flags so help is focused. |
| Engine spec syntax | `key=value` pairs per `--engine` | Identical to cutechess-cli; engine developers know it; composable without positional ordering. |
| Output separation | Status on stderr, PGN on `--pgnout` | Keeps stdout/file clean regardless of display mode; `tee` and log parsers work without stripping ANSI. |
| Auto-mode detection | `isatty()` | Standard UNIX convention; `--no-color` always forces plain. |
| TUI library | FTXUI (MIT, vendored) | The closest C++ equivalent to Ink/React-terminal; pure-C++17; fits the agent-CLI aesthetic; MIT license; no Qt dependency. |
| `--tui` alternate screen | Yes | The dashboard disappears when you quit, leaving a clean terminal — the same behaviour as htop, vim, etc. |
| SPRT exit codes 3/4 | H1-accept=3, H0-not-rejected=4 | Distinct from success (0) and error (1) so CI scripts can branch without parsing output. |
| `--quiet` | Suppress non-essential output | CI jobs that only care about the exit code shouldn't have to redirect everything. |

---

## 16. Phase 8 implementation prompt

```
Implement Phase 8 ("The Headless Runner") of Tempo. Branch: `phase-8-cli`.
The full CLI design is in docs/CLI_DESIGN.md — follow it as the primary spec.

## Read first
- docs/CLI_DESIGN.md (PRIMARY: command surface, output modes, TUI design,
  exit codes).
- AGENTS.md, docs/Tempo_SRS_v1_0.md §3.8 (REQ-CLI-01a–01e), NFR-06.
- Inspect src/match/, src/tournament/, src/pgn/ — reuse them; the CLI is a
  thin driver over the existing libraries. No chess/match/tournament logic
  in src/cli/.
- The skill's CLI Rules (scriptable, deterministic, no display server,
  stable exit codes).

## Technology
- FTXUI (MIT) for the --tui dashboard. VENDOR it into third_party/ftxui/
  (copy the source; do NOT use FetchContent — github.com is blocked in the
  local dev environment). Record the MIT licence in NOTICES.md (AGENTS rule 9).
- No Qt of any kind in src/cli/ or the tempo_cli target. No display server.
- auto-detect TTY via isatty(); rich TTY mode uses ANSI on stderr only.

## Scope — IN
- src/cli/main.cpp: argument parsing (§2–§9 of CLI_DESIGN.md). Recommend
  a lightweight header-only arg parser (e.g. CLI11, MIT) OR hand-roll the
  key=value engine-spec parser; either is fine, but keep it in src/cli/.
- The three output modes (§10): plain (piped/--no-color), rich TTY (auto),
  and --tui FTXUI dashboard (§10.3). Status/progress to stderr; PGN to
  --pgnout; all three carry the same data.
- match sub-command (§4): two-engine match, all TC types, SPRT mode with
  correct pentanomial/trinomial modelling, concurrency, openings, adjudication,
  --recover, --resume, --seed. (REQ-CLI-01a/01b/01c/01d)
- tournament sub-command (§5): multi-engine, all tournament types from
  tempo_tournament, standings/crosstable in the TUI.
- perft sub-command (§12): thin wrapper around tempo_core perft.
- pgn sub-command (§13): validate, count, extract.
- All exit codes from §11; --quiet; --debug for transcript logging.
  (REQ-CLI-01e)

## Scope — OUT
- No GUI, no Qt, no new match/tournament/stats logic (it all lives in the
  existing libs).

## NFR-06 determinism check
Two runs of:
  tempo-cli match --engine cmd=<mock> --engine cmd=<mock>
    --tc nodes=1000 --games 20 --seed 42
    --openings file=<epd> plies=6 --pgnout /tmp/a.pgn
must produce byte-identical /tmp/a.pgn. Run this as part of acceptance.

## Acceptance criteria
1. Build warning-clean; tempo_cli links no Qt; ctest green.
2. match: 100-game fixed-nodes match with concurrency runs and produces valid PGN.
3. SPRT: exits with code 3 or 4 (never 0) when bounds are crossed; LLR/bounds
   printed live in all three output modes.
4. tournament: a 4-engine round-robin runs to completion; crosstable printed.
5. perft: start-position d5=4865609.
6. All three output modes work: plain is ANSI-free, rich TTY updates in place,
   --tui renders the FTXUI dashboard and exits cleanly on q/Ctrl+C.
7. NFR-06: byte-identical PGN for the seeded fixed-nodes run above.
8. Exit codes: 0/1/2/3/4 each reachable and confirmed.

## Before finishing
Build + run ctest (green) + run the acceptance items above. Reply in the skill's
Completion Response Format. Don't claim tests passed unless run.
```

---

*End of CLI_DESIGN.md*
*This document drives Phase 8; the Phase 8 prompt is §16.*
