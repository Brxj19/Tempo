# DESIGN.md — Tempo

> Design guide for **Tempo**, a cross-platform chess GUI, engine match runner, tournament manager, and `tempo-cli` implementation.
>
> Source of truth: `Tempo_SRS_v1_0.md`. This file converts the SRS into a buildable engineering design for developers and coding agents.

---

## 1. Product Summary

Tempo is a desktop and command-line chess engine testing platform inspired by Cute Chess. It must support:

- Standard chess and Chess960.
- Human-vs-human, human-vs-engine, engine-vs-engine, and analysis mode.
- UCI and CECP/XBoard engine protocols.
- Match and tournament execution with clocks, openings, adjudication, concurrency, crash recovery, resume, PGN export, Elo, LOS, and SPRT.
- A Qt 6 Widgets GUI and a headless `tempo-cli` sharing the same core libraries.

The key design rule is separation: chess rules, engine protocol, match control, tournament scheduling, statistics, and PGN logic must be reusable by both GUI and CLI.

---

## 2. Architectural Principles

### 2.1 Hard Boundaries

Tempo is divided into strict layers:

```text
+-------------------------------------------------------------+
|                         tempo_gui                           |
| Qt Widgets, dialogs, board rendering, panels, status bar     |
+-------------------------+-----------------------------------+
                          |
                          v
+-------------------------------------------------------------+
|                   tempo_tui, tempo_cli                      |
| Terminal app; headless command parser and reporting          |
+-------------------------+-----------------------------------+
                          |
                          v
+-------------------------------------------------------------+
|              tempo_match + tempo_tournament                 |
| Game controller, clocks, adjudication, pairings, runner      |
+-------------------------+-----------------------------------+
                          |
                          v
+-------------------------------------------------------------+
|                         tempo_engine                        |
| Engine process lifecycle, UCI, CECP, options, logging        |
+-------------------------+-----------------------------------+
                          |
                          v
+-------------------------------------------------------------+
|                         tempo_core                          |
| Board, movegen, notation, variants, hashing, game result     |
+-------------------------------------------------------------+
```

### 2.2 Dependency Direction

Allowed dependency direction:

```text
tempo_gui  ─┐
tempo_cli  ─┼──> tempo_tournament ──> tempo_match ──> tempo_engine
            │                         │
            └─────────────────────────┴──> tempo_core

tempo_tui  ───> tempo_pgn, tempo_engine, tempo_core
```

Rules:

- `src/core/` must not include Qt headers.
- `src/match/`, `src/tournament/`, and `src/pgn/` should be standard C++ where possible.
- `src/engine/` may use Qt Core for `QProcess`, timers, and signals if the project decides to implement engine I/O through Qt. It must not depend on Qt Widgets.
- Only `src/gui/` may link `Qt6::Widgets`.
- `src/db/` uses Qt Core and Qt SQL. Only the desktop app links it.
- `tempo-cli` and `tempo_tui` must not link GUI or Widgets code.

---

## 3. Repository Layout

```text
Tempo/
├── CMakeLists.txt
├── DESIGN.md
├── AGENTS.md
├── README.md
├── docs/
├── src/
│   ├── core/
│   │   ├── board.hpp / board.cpp
│   │   ├── move.hpp / move.cpp
│   │   ├── movegen.hpp / movegen.cpp
│   │   ├── notation.hpp / notation.cpp
│   │   ├── variant.hpp / variant.cpp
│   │   └── zobrist.hpp / zobrist.cpp
│   ├── engine/
│   │   ├── engine.hpp / engine.cpp
│   │   ├── uci.hpp / uci.cpp
│   │   ├── cecp.hpp / cecp.cpp
│   │   ├── option.hpp / option.cpp
│   │   └── transcript_logger.hpp / transcript_logger.cpp
│   ├── match/
│   │   ├── clock.hpp / clock.cpp
│   │   ├── game.hpp / game.cpp
│   │   ├── adjudication.hpp / adjudication.cpp
│   │   ├── openings.hpp / openings.cpp
│   │   ├── book.hpp / book.cpp
│   │   └── tablebase.hpp / tablebase.cpp
│   ├── tournament/
│   │   ├── schedule.hpp / schedule.cpp
│   │   ├── runner.hpp / runner.cpp
│   │   └── stats.hpp / stats.cpp
│   ├── pgn/
│   │   ├── pgn.hpp / pgn.cpp
│   │   ├── game_tree.hpp / game_tree.cpp
│   │   ├── opening_names.hpp / opening_names.cpp / opening_names.inc
│   │   └── reader.hpp / reader.cpp
│   ├── db/
│   │   ├── game_database.hpp / game_database.cpp
│   │   └── pgn_import.hpp / pgn_import.cpp
│   ├── gui/
│   │   ├── main.cpp
│   │   ├── mainwindow.hpp / mainwindow.cpp
│   │   ├── game_tab.hpp / game_tab.cpp
│   │   ├── board/
│   │   ├── panels/
│   │   └── dialogs/
│   ├── tui/
│   │   ├── main.cpp
│   │   ├── app.hpp / app.cpp / app_draw.cpp
│   │   ├── game_record.hpp / game_record.cpp
│   │   ├── evaluation.hpp / evaluation.cpp
│   │   ├── engine_session.hpp / engine_session.cpp
│   │   ├── engine_choice.hpp / engine_choice.cpp
│   │   ├── terminal.hpp / terminal.cpp
│   │   └── images.hpp / images.cpp / piece_images.hpp
│   └── cli/
│       └── main.cpp
├── tests/
│   ├── test_perft.cpp
│   ├── test_movegen.cpp
│   ├── test_notation.cpp
│   ├── test_uci.cpp
│   ├── test_cecp.cpp
│   ├── test_clock.cpp
│   ├── test_adjudication.cpp
│   ├── test_pgn.cpp
│   ├── test_stats.cpp
│   └── mock_engine/
└── cmake/
```

---

## 4. Build Targets

The root CMake project should expose these targets:

| Target | Type | Purpose |
|---|---:|---|
| `tempo_core` | static lib | Chess board, movegen, notation, variant, result detection. |
| `tempo_engine` | static lib | Engine process management, UCI, CECP, engine options. |
| `tempo_match` | static lib | Clocks, game controller, openings, adjudication. |
| `tempo_tournament` | static lib | Pairings, concurrency, recovery, standings, stats. |
| `tempo_pgn_reader` | static lib | Splits PGN text into games and tokens, for `tempo_pgn` and for openings. |
| `tempo_pgn` | static lib | PGN/FEN/EPD import/export. |
| `tempo_db` | static lib | The games database (SQLite through Qt SQL) and the import of PGN files into it. |
| `tempo_gui` | executable | Qt Widgets desktop application. |
| `tempo_tui_lib` | static lib | Everything of the terminal app but `main`, so that tests can use it (not on Windows). |
| `tempo_tui` | executable | Full screen terminal app to play, analyse, and review games (not on Windows). |
| `tempo_cli` | executable | Headless match/tournament runner. |
| `tempo_tests` | executable | GTest test suite. |

CMake should fail fast when a forbidden dependency is introduced, especially if non-GUI targets start depending on Qt Widgets.

### 4.1 Terminal App

`tempo_tui` keeps the layer rules of the desktop app: moves are legal only when `tempo_core` says so, PGN goes through `tempo_pgn`, and engine output arrives as typed objects.

- `EngineSession` owns a `UciEngine` on one worker thread, because `go()` blocks. A pipe wakes the `poll()` loop of the screen when there is news. Every search has a number, and results of an older search are dropped.
- `SearchLimits::stopRequested` lets the owner end a search early. `UciEngine::go()` asks it between lines and in every I/O slice, sends `stop` once, and reports a `SearchTimeout` when the engine doesn't answer within the ready timeout.
- `Game::setInterruption()` uses it to stop a game or to resign while an engine thinks. `Tournament::stop()` ends running games the same way; games that were cut off are not recorded.
- `GameRecord` shares immutable boards between copies, because each board carries its history and undo keeps hundreds of games.
- The engine list is the `engines.json` of the desktop app. A list that can't be read is never overwritten. CECP engines are left out, as this app speaks only UCI.
- Pieces are images where the terminal can show them (kitty, iTerm2, or sixel protocol) and characters elsewhere. `tools/tui_pieces/make_pieces.py` draws them; they are not part of the lila asset pack.

---

## 5. Core Design

### 5.1 Board

`Board` represents an immutable or copyable chess position:

```cpp
class Board {
public:
    static expected<Board, FenError> fromFen(std::string_view fen);

    std::string toFen() const;
    Color sideToMove() const;
    CastlingRights castlingRights() const;
    std::optional<Square> enPassantSquare() const;
    int halfmoveClock() const;
    int fullmoveNumber() const;

    std::vector<Move> legalMoves() const;
    bool isLegal(Move move) const;
    Board afterMove(Move move) const;
    void makeMove(Move move);
    void unmakeMove();

    GameResult result() const;
    uint64_t zobrist() const;
};
```

Implementation notes:

- Keep move generation separate from board state mutation.
- Validate edge cases first: castling through check, pinned en-passant captures, promotion under check, insufficient material, repetition.
- Store reversible state in a `StateInfo` stack for exact undo.

### 5.2 Move Model

```cpp
enum class MoveType {
    Quiet,
    Capture,
    DoublePawnPush,
    EnPassant,
    CastleKingSide,
    CastleQueenSide,
    Promotion,
    PromotionCapture
};

struct Move {
    Square from;
    Square to;
    PieceType promotion = PieceType::None;
    MoveType type = MoveType::Quiet;
};
```

Do not store SAN inside `Move`. SAN is derived from `Move + Board`.

### 5.3 Variants

Use a variant interface:

```cpp
class VariantRules {
public:
    virtual ~VariantRules() = default;
    virtual std::string name() const = 0;
    virtual Board initialBoard() const = 0;
    virtual bool isCastlingMove(const Board&, Move) const = 0;
    virtual std::vector<Move> generatePseudoLegal(const Board&) const = 0;
};
```

V1 implementations:

- `StandardRules`
- `Chess960Rules`

Future variants must not force redesign of `Game`, `Tournament`, or `PGN`.

---

## 6. Engine Subsystem Design

### 6.1 Engine Abstraction

```cpp
class Engine {
public:
    virtual ~Engine() = default;

    virtual void start() = 0;
    virtual void quit() = 0;
    virtual void newGame() = 0;
    virtual void setOption(std::string name, std::string value) = 0;
    virtual void setPosition(const Board& board, std::span<const Move> history) = 0;
    virtual void go(const SearchLimits& limits) = 0;
    virtual void stop() = 0;

    Signal<SearchInfo> infoReceived;
    Signal<BestMove> bestMoveReceived;
    Signal<EngineError> errorOccurred;
};
```

Use derived classes:

- `UciEngine`
- `CecpEngine`

### 6.2 Process Lifecycle

Each engine process has:

- Executable path.
- Working directory.
- Arguments.
- Protocol.
- Timeout policy.
- Transcript logging flag.
- Advertised options.

Every line sent to and received from an engine should optionally be written to a transcript log for debugging.

### 6.3 Protocol Safety

All protocol parsers must be resilient:

- Unknown tokens are ignored, not fatal.
- Malformed critical lines become typed parse errors.
- Missing `uciok`, `readyok`, `bestmove`, or CECP `done=1` after `done=0` must timeout.
- A CECP engine that sends no `feature` at all within two seconds is one from before protocol version 2, and is used with the defaults of the protocol.
- A position is always sent with its moves, so that engines can see repetitions.
- Engine crash must produce a typed `EngineError`; it must not crash Tempo.

---

## 7. Match Design

### 7.1 Game Controller

`Game` owns one board, two player specs, clocks, adjudication policy, and game state.

```cpp
class Game {
public:
    void start(PlayerSpec white, PlayerSpec black, TimeControl tc, StartPosition start);
    void submitHumanMove(Move move);
    void resign(Color side);
    void stop();

    Signal<GameSnapshot> positionChanged;
    Signal<MoveRecord> moveMade;
    Signal<GameResult> finished;
    Signal<GameError> errorOccurred;
};
```

### 7.2 Turn Flow

```text
start game
  ↓
load opening/start position
  ↓
while result is ongoing:
  ↓
start active side clock
  ↓
if engine: send position + go
if human: wait for legal UI move
  ↓
receive move
  ↓
validate legal move using tempo_core
  ↓
apply move, update clocks, save move record
  ↓
check mate/stalemate/rules/adjudication
  ↓
finish or switch side
```

### 7.3 Time Controls

Support:

- Classical/tournament periods: `moves/time`, optionally repeating.
- Fischer increment: `base + increment`.
- Fixed time per move.
- Fixed depth.
- Fixed nodes.
- Infinite analysis.

Clock code must be unit-tested independently of engines.

---

## 8. Tournament Design

### 8.1 Scheduler

Tournament scheduling creates a deterministic list of `GameSpec` objects:

```cpp
struct GameSpec {
    EngineId white;
    EngineId black;
    int round;
    std::optional<OpeningRef> opening;
    bool reversedPair;
    uint64_t seed;
};
```

Supported tournament types:

- Round-robin.
- Gauntlet.
- Knockout.
- Swiss.

### 8.2 Runner

The runner executes game specs with configurable concurrency:

```text
schedule queue → worker slots → completed games → standings/stats/persistence
```

Rules:

- Keep up to `C` games active.
- Each active game uses separate engine processes.
- Persist completed games and tournament state immediately after each result.
- On restart, resume from completed state and skip already finished games. The state file (`state_file.cpp`) names its participants, is replaced in one step, and is refused when it is damaged or from another tournament. It holds the moves of every game.
- The schedule must come out the same on a resume. Swiss pairs therefore depend only on the rounds before.
- The two games of an opening pair share a `pairId`; the pentanomial count uses it.
- No orphan engine processes after cancellation or crash.

### 8.3 Stats

Stats module computes:

- W-L-D.
- Score percentage.
- Elo difference and error bars.
- Draw ratio.
- LOS.
- SPRT LLR and bounds.
- Pentanomial result modelling for paired openings.

The SPRT is the generalized one (most likely distribution under each hypothesis), because the shortcut with the variance decides after a few equal results.

Stats code must be deterministic and tested against reference values.

---

## 9. PGN, FEN, EPD, and Persistence

### 9.1 PGN Export

Every finished game should produce PGN with:

- Seven Tag Roster.
- Engine names and versions.
- TimeControl.
- Opening source.
- Termination reason.
- Optional per-move eval/depth/time annotations.

### 9.2 PGN Import

The PGN parser must handle:

- Multi-game files.
- SAN moves.
- Comments.
- NAGs.
- Recursive variations.
- Forms that other programs write: `1.e4`, `e4!`, `0-0`, `a8Q`, `Ngf3`, comments with `;` or line breaks, `%` lines, and a byte order mark.

One game with an error must not hide the others: `readFile()` returns the games and the problems, `parse()` is the strict form for `pgn validate`.

### 9.3 Settings Storage

Persist user-facing configuration as JSON or `QSettings`:

- Engine registry.
- GUI theme.
- Board/piece set.
- Last tournament settings.
- Default time control.
- Engine logging preference.

### 9.4 Games Database

`tempo::db::GameDatabase` is one SQLite file, `games.db`, beside the settings.

- `games` has a row for each game: what the list shows and searches, the whole game as PGN, and the review as JSON of the GUI. PGN keeps the file readable for other programs, and new kinds of notes need no new columns.
- `positions` has a row for each of the first 60 half-moves: the `positionKey()`, the next move, and how the game ended. The moves of a position come from this index alone, so no game has to be read.
- A connection belongs to one thread. `ImportWorker` opens its own, and write-ahead logging lets the window read while it writes. `version()` tells the window that something changed, also through the other connection.
- `MainWindow::noteChange()` marks a game as changed, and it is written a second later. Closing a tab or the window writes it at once.

---

## 10. GUI Design

### 10.1 Main Window Layout

```text
+---------------------------------------------------------------+
| Menu / Toolbar                                                |
+-------------------+-------------------------+-----------------+
| Engine / Analysis |                         | Move List       |
| Panel             |        Board            | Variations      |
|                   |                         | Navigation      |
+-------------------+-------------------------+-----------------+
| Clocks / Status / Engine PV / Eval Graph / Tournament Summary |
+---------------------------------------------------------------+
```

### 10.2 Core Widgets

| Widget | Responsibility |
|---|---|
| `BoardWidget` | Render board, pieces, coordinates, highlights, the user's drawings and the engine's arrow, drag/click input. The window keeps the drawings of each position; `pgn/drawing` stores them as `%csl` and `%cal`. |
| `PieceMotion` | How each piece gets from one position to the next: easing, duration, captures, castling, promotion. |
| `AnalysisPanel` | The right side of the window: the opening, the tabs Analysis, Review, Openings, and Notes, and the navigation. During a game there are no tabs, and the moves stand above the engine. |
| `move_rating`, `rating_icon` | How good a move is (Brilliant to Blunder, Forced, Book) from the scores before and after it, and the icon for it. `GameTab::ratings()` keeps them, whether the scores come from a review or from the analysis. |
| `NotesPanel`, `NoteList` | The user's note and mark for the shown move, all notes, and the details of the game. |
| `OpeningsPanel` | The moves from the shown position, from the database or from the list of names. A `ReviewWorker` of its own scores them, except while a game runs. |
| `DatabaseDialog` | The Games window: search, open, delete, import. |
| `MoveListPanel`, `MoveText` | The moves as running text and the navigation. Variations stand in boxes under the move that they replace, variations of those in brackets. After a review: notes under bad moves, graph, accuracy, and the score of a move when the mouse rests on it. |
| `pgn/GameTree` | A game with everything that was tried in it. The first children are the game, up to `gameLength()`. `GameTab::syncTree()` follows the game of the worker, which knows nothing about variations. Moves that were tried after the last move of the game are written to PGN as a variation that repeats that move, because PGN has no other place for them. |
| `GameTab`, `GameTabBar` | Everything that belongs to one game: players, moves, drawings, review, transcript, and its own `GameWorker` and `ReviewWorker` threads. `MainWindow` shows one tab; the others go on. What a worker sends is matched to its tab by number, because the tab can be closed by then. A new game takes a new tab unless the shown board is still empty. There is one tournament at a time, in its own tab, and one analysis, which belongs to the shown tab. The bar is hidden with a single tab. |
| `BoardStage` | Lay out the board with a player strip above and below it and the evaluation bar beside it. |
| `PlayerStrip` | Player name, captured material, live clock and low time warning. |
| `EvalBar` | Evaluation from White's side as an upright bar. |
| `EngineOutputPanel` | Analysis: switch, big score, verdict in words, best move, threat; depth, nodes, NPS and MultiPV lines behind Details. Engine games: the lines of both engines. |
| `OpeningLabel` | Code and name of the opening above the moves, for the shown position. `pgn/opening_names` finds it by the position and not by the moves, so other move orders count too; the en passant square is left out. Its list is compiled in and played through once, at the first question. |
| `EvalGraph` | The score through a reviewed game, with a dot for each bad move. Part of `MoveListPanel`. |
| `Practice`, `PracticeCard` | Asks for a better move in the place of each mistake of one side. `ReviewWorker` judges a move that is not the best one, with the limits of `GameReview`. The game itself never changes. |
| `GameReview`, `ReviewWorker` | An engine looks at every position for a short time; moves are judged by the winning chances that they give away. |
| `TournamentPanel` | Crosstable, standings, running games, SPRT status. |
| `EngineManagerDialog` | Add/edit/test/remove engines. |
| `NewGameDialog` | Configure human/engine game. |
| `NewTournamentDialog` | Configure tournament and SPRT. |
| `PreferencesDialog` | Theme, board, piece set, defaults. |

### 10.3 GUI Thread Rule

The GUI thread must never block on:

- Engine I/O.
- Tournament scheduling.
- Game execution.
- Long PGN parsing.

Use worker threads and signal/slot updates. GUI receives snapshots, not mutable game internals.

---

## 11. CLI Design

`tempo-cli` must support full headless execution:

```bash
tempo-cli \
  --engine name=EngineA,path=/path/a,protocol=uci,option.Hash=128 \
  --engine name=EngineB,path=/path/b,protocol=uci,option.Hash=128 \
  --tournament round-robin \
  --games 100 \
  --concurrency 4 \
  --tc nodes=100000 \
  --openings openings.epd --opening-order sequential --reverse \
  --pgn out/match.pgn \
  --sprt elo0=0,elo1=5,alpha=0.05,beta=0.05 \
  --seed 12345
```

Exit codes:

| Code | Meaning |
|---:|---|
| 0 | Normal completion. |
| 10 | SPRT accepts H1. |
| 11 | SPRT accepts H0. |
| 20 | Fatal configuration error. |
| 21 | Fatal engine/protocol error. |
| 22 | Fatal file I/O error. |

---

## 12. Error Model

Prefer typed errors over strings:

```cpp
enum class EngineErrorCode {
    LaunchFailed,
    HandshakeTimeout,
    ReadyTimeout,
    SearchTimeout,
    Crashed,
    InvalidMove,
    ParseError,
    UnsupportedOption
};

struct EngineError {
    EngineErrorCode code;
    std::string engineName;
    std::string message;
    std::string transcriptPath;
};
```

All user-facing errors must be actionable.

---

## 13. Testing Strategy

### 13.1 Unit Tests

| Test file | Scope |
|---|---|
| `test_perft.cpp` | Published perft positions to depth 5 or more. |
| `test_movegen.cpp` | Pins, checks, castling, en-passant, promotions. |
| `test_notation.cpp` | SAN/UCI/LAN round trips. |
| `test_uci.cpp` | Mock UCI handshake, options, info, bestmove. |
| `test_cecp.cpp` | Mock CECP handshake, features, moves, result. |
| `test_clock.cpp` | TC periods, increments, flag fall, margins. |
| `test_adjudication.cpp` | Draw, resign, max moves, tablebase wrapper behavior. |
| `test_pgn.cpp` | Export/import, comments, variations, NAGs. |
| `test_stats.cpp` | Elo, LOS, SPRT, pentanomial maths. |

### 13.2 Integration Tests

- Run mock engine vs mock engine.
- Run deterministic fixed-node matches with seeded openings.
- Verify byte-identical PGN output for repeated seeded runs.
- Verify no orphan processes after cancellation/crash.

### 13.3 GUI Smoke Tests

- Launch app.
- Register mock engine.
- Start human-vs-engine game.
- Start analysis mode.
- Start small tournament.
- Export PGN.

---

## 14. Implementation Milestones

| Phase | Goal | First working demo |
|---|---|---|
| 1 | Rules | `tempo_tests --filter perft` passes. |
| 2 | Variants | Chess960 legal castling works. |
| 3 | Engines | Mock UCI + CECP handshakes pass. |
| 4 | Match | Engine-vs-engine game exports PGN. |
| 5 | GUI | User can play engine on Qt board. |
| 6 | Extras | PGN import, eval graph, books/tablebases. |
| 7 | Arena | Tournament with standings + SPRT. |
| 8 | CLI | Full headless tournament command. |
| 9 | Package | Installers/AppImage/DMG/MSI release. |

---

## 15. Design Decisions

### D1 — Core owns rules, GUI owns visuals

GUI must not decide legality. It asks `tempo_core` for legal moves and renders the result.

### D2 — Engine output is data, not UI text

Protocol parsers convert output into typed `SearchInfo`, `BestMove`, and `EngineError`. GUI and CLI render these differently.

### D3 — Tournament state is append-friendly

Save game results and PGN as soon as each game completes. Never rely only on in-memory tournament state.

### D4 — Determinism matters

For engine testing, fixed depth/nodes plus seeded openings must produce reproducible PGNs.

### D5 — Safety over cleverness

Malformed engine output, clock weirdness, illegal moves, or subprocess crashes must produce typed errors and logs, not undefined behavior.

---

## 16. Done Criteria

A feature is complete only when:

1. It maps to at least one SRS `REQ-*` or `NFR-*` ID.
2. It has tests or a justified manual verification path.
3. It respects dependency boundaries.
4. It does not block the GUI thread.
5. It preserves deterministic behavior where applicable.
6. It updates relevant docs when behavior changes.
