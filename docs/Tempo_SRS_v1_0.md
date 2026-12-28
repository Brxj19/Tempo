# Tempo — Software Requirements Specification

> **Tempo — Software Requirements Specification**   |   Version 1.1   |   CONFIDENTIAL

## **TEMPO**

### Cross-Platform Chess GUI & Engine Match / Tournament Manager

*Software Requirements Specification (SRS)*

| Field | Value |
| --- | --- |
| **Document Version** | 1.1 — Adds visual-asset & theming requirements |
| **Project Codename** | Tempo |
| **Target Platform** | Windows 10+, macOS 12+, Ubuntu 22.04+ |
| **Primary Language** | C++17 / Qt 6.x |
| **Document Status** | Draft — Pending Technical Review |
| **Target Audience** | Engine developers, correspondence/OTB players, analysts, tournament organisers, chess hobbyists |
| **Authors** | Tempo Engineering Team |
| **Build Agent** | OpenAI Codex (this document is the canonical implementation brief) |
| **Last Updated** | 16 June 2026 |

### **REVISION HISTORY**

| Version | Date | Changes | Author |
| --- | --- | --- | --- |
| 1.0 | 16 Jun 2026 | Initial SRS document creation — full V1 scope defined (GUI + match engine + CLI). | Engineering Team |
| 1.1 | 16 Jun 2026 | Added Visual Assets & Theming requirements (§3.7.4, REQ-ASSET-*); added Qt6::Svg + Qt Resource System to the technology stack (§2); added an asset-licensing packaging requirement and risk; clarified NFR-03 wording to "Qt-Widgets-free" for the engine/match/tournament layers to match the implemented architecture. | Engineering Team |

---

# **1. Introduction**

## **1.1 Purpose of This Document**

This Software Requirements Specification (SRS) formally defines the complete functional, non-functional, and architectural requirements for Version 1.0 of **Tempo**, a cross-platform graphical chess interface and chess-engine match/tournament manager built in modern C++ and Qt 6. Tempo is functionally modelled on **Cute Chess** (the GUI plus its `cutechess-cli` tournament runner).

This document is the single source of truth for implementation. Because Tempo is to be built by an autonomous coding agent (Codex), every requirement is written to be independently implementable and testable, with stable identifiers (`REQ-*`, `NFR-*`) that test cases, commits, and pull requests must trace back to.

## **1.2 Project Vision**

Engine testing, opening preparation, and game analysis are central to competitive chess and engine development, yet most full-featured engine-vs-engine tournament tools are either command-line only or closed-source. Tempo aims to deliver:

- A protocol-correct host for both **UCI** and **CECP/XBoard** chess engines.
- A polished interactive **GUI** for playing, watching, and analysing games against engines or other humans.
- A robust **tournament engine** (round-robin, gauntlet, knockout, Swiss) with concurrency, automatic adjudication, crash recovery, and statistical result analysis (Elo, error margins, LOS, **SPRT**).
- A scriptable **command-line runner** (`tempo-cli`) suitable for headless CI / cluster use.
- Fully packaged, installable desktop applications for Windows, Linux, and macOS.

## **1.3 Scope of Version 1.0**

Version 1.0 covers the desktop GUI, the match/tournament core, and the CLI. Features explicitly deferred:

- Cloud/distributed match orchestration across multiple machines → V1.5
- Built-in engine **download/auto-update** manager → V1.5
- Integrated database engine for large game collections (millions of games) → V2.0
- Web companion / live broadcast viewer → V2.5
- Full Fairy/large-board variant support beyond the set listed in §3 → V2.0

## **1.4 Intended Audience & Usage**

- **Engine developers:** Run regression matches and SPRT tests between two builds to decide whether a change is an improvement.
- **Tournament organisers:** Run round-robin or gauntlet events between many engines and export standings and PGNs.
- **Players:** Play against an engine at a chosen strength, or human-vs-human locally.
- **Analysts:** Load a PGN, run an engine in analysis (infinite) mode, and step through games with live evaluation and principal variation.

## **1.5 Definitions, Acronyms & Abbreviations**

| Term / Acronym | Definition |
| --- | --- |
| **GUI** | Graphical User Interface. |
| **UCI** | Universal Chess Interface — text protocol for engine ↔ GUI communication. |
| **CECP / XBoard** | Chess Engine Communication Protocol (a.k.a. WinBoard/XBoard protocol). |
| **SAN** | Standard Algebraic Notation (e.g. `Nf3`, `O-O`, `exd5`). |
| **LAN / UCI-move** | Long algebraic / coordinate move notation (e.g. `g1f3`, `e7e8q`). |
| **FEN** | Forsyth–Edwards Notation — a single-line board position description. |
| **EPD** | Extended Position Description — FEN plus opcodes; used for opening suites/test sets. |
| **PGN** | Portable Game Notation — standard text format for recording games. |
| **PV** | Principal Variation — the best line the engine currently sees. |
| **TC** | Time Control. |
| **Polyglot** | A standard binary opening-book format (`.bin`). |
| **Syzygy** | Endgame tablebase format (`.rtbw` / `.rtbz`) for perfect play with few pieces. |
| **Adjudication** | Automatically ending a game (win/draw) before mate/stalemate based on rules (score, tablebase, move count). |
| **SPRT** | Sequential Probability Ratio Test — sequential hypothesis test used to accept/reject an engine change. |
| **LOS** | Likelihood Of Superiority — probability one engine is stronger than another given results. |
| **Elo** | Rating scale; Tempo reports performance Elo differences with error bars. |
| **Chess960** | Fischer Random Chess — randomised back-rank starting positions. |
| **Concurrency** | Number of games run in parallel during a tournament. |
| **Piece set** | A complete set of 12 piece images (`{w,b}{K,Q,R,B,N,P}`) sharing one visual style. |
| **Board theme** | The colour/texture scheme for the board squares and coordinates. |
| **`.qrc`** | Qt Resource Collection file — compiles assets into the binary so no loose files ship. |
| **CMake / GTest / CPack** | Build system / unit-test framework / packaging tool. |

---

# **2. Technology Stack**

The following technologies are mandated for Version 1.0. Substitution of a core component requires a formal change request approved by the lead architect.

| Component | Technology / Version | Rationale |
| --- | --- | --- |
| **Core / Match Engine** | C++17 (GCC 12+ / Clang 15+ / MSVC 2022) | Performance and deterministic behaviour for the move generator and match scheduler; lets the core compile as a Qt-free library reusable by GUI and CLI. |
| **GUI Framework** | Qt 6.x (Widgets; Qt Creator + Qt Designer) | Mature cross-platform toolkit with native rendering; signal/slot model cleanly decouples engine I/O from UI updates and keeps the UI thread responsive. |
| **Vector Asset Rendering** | Qt 6 `Qt6::Svg` (`QSvgRenderer`) | Renders scalable SVG piece sets crisply at any board size without per-resolution bitmaps. |
| **Asset Bundling** | Qt Resource System (`.qrc`) | Compiles selected piece sets / board themes / sounds into the binary so installers carry no loose files and assets cannot go missing at runtime. |
| **Process / IPC** | `QProcess` (engine subprocesses over stdio) | Engines are external executables driven via standard input/output pipes; `QProcess` provides cross-platform spawn, pipe, and lifecycle handling. |
| **Build System** | CMake 3.25+ | Single source generating Make/Ninja/MSVC projects; required for CPack packaging and `FetchContent`. |
| **Unit Testing** | Google Test (GTest) 1.14+ | CMake integration via `find_package` first (preferred) with `FetchContent` fallback; supports mocking engine I/O to validate protocol parsing in isolation. |
| **Packaging** | CPack (+ `windeployqt` / `macdeployqt` / `linuxdeployqt`) | Generates `.msi`/`.exe` (Windows), `.dmg` (macOS), and `.deb`/`.AppImage` (Linux) and bundles required Qt modules. |
| **Serialisation** | Qt JSON (`QJsonDocument`) | Engine configs, GUI settings, and tournament definitions stored as human-readable JSON. |

---

# **3. Functional Requirements**

## **3.1 Chess Rules Core (`libtempo`)**

The rules core is pure C++ with no Qt dependency. It is the foundation for the board, the move generator, legality, and PGN/FEN handling. It must compile as a standalone static library (`libtempo.a` / `tempo.lib`).

### **3.1.1 Board Representation & Move Generation**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-CORE-01a** | **Board Model** | Represent a full chess position: 8×8 piece placement, side to move, castling rights (KQkq), en-passant target square, halfmove clock, and fullmove number. Provide load/save to and from FEN. | Critical | Ph.1 |
| **REQ-CORE-01b** | **Legal Move Generation** | Generate the complete set of legal moves for the side to move, correctly handling castling (including through/into check rules), en passant, promotion (to Q/R/B/N), pinned pieces, and check evasion. | Critical | Ph.1 |
| **REQ-CORE-01c** | **Move Application & Undo** | Apply a move to produce a new position and support exact undo (restore prior castling rights, en-passant square, clocks). Maintain full move history for navigation. | Critical | Ph.1 |
| **REQ-CORE-01d** | **Game-End Detection** | Detect checkmate, stalemate, insufficient material, threefold (and fivefold) repetition, and the 50-move (and 75-move) rules, returning a typed result and reason. | Critical | Ph.1 |
| **REQ-CORE-01e** | **Notation Conversion** | Convert moves to/from SAN and to/from UCI/LAN coordinate notation, including disambiguation, check (`+`) and mate (`#`) markers. | Critical | Ph.1 |
| **REQ-CORE-01f** | **Zobrist Hashing** | Compute an incremental 64-bit position hash for repetition detection and opening-book lookup. | High | Ph.1 |

### **3.1.2 Variant Support**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-CORE-02a** | **Standard Chess** | Full standard rules per FIDE laws as the default variant. | Critical | Ph.1 |
| **REQ-CORE-02b** | **Chess960 (FRC)** | Support Fischer Random starting positions (all 960), including the correct castling semantics for arbitrary king/rook files and the `UCI_Chess960` engine option. | High | Ph.2 |
| **REQ-CORE-02c** | **Variant Abstraction** | The core must expose a variant interface so additional variants (e.g. Atomic, Antichess, Horde, Crazyhouse) can be added post-V1 without changing the match engine. V1 ships Standard + Chess960 only; the abstraction is the deliverable. | Medium | Ph.2 |

## **3.2 Engine Subsystem**

The engine subsystem launches external engine executables and speaks their protocol over stdio. No GUI (Qt Widgets) headers may be included in this module.

### **3.2.1 UCI Protocol**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-ENG-01a** | **UCI Handshake** | On launch, send `uci`, parse `id name`/`id author`, enumerate `option` lines (with type spin/check/combo/string/button and min/max/default), and wait for `uciok`. Use `isready`/`readyok` for synchronisation. | Critical | Ph.3 |
| **REQ-ENG-01b** | **Position & Go** | Set positions via `position [startpos|fen <fen>] moves ...` and start search via `go` with the relevant limits (`wtime`/`btime`/`winc`/`binc`/`movestogo`, `movetime`, `depth`, `nodes`, `infinite`). | Critical | Ph.3 |
| **REQ-ENG-01c** | **Info Parsing** | Parse `info` lines for `depth`, `seldepth`, `score cp`/`score mate`, `nodes`, `nps`, `time`, `hashfull`, and `pv`, exposing them as a structured search-info object. | Critical | Ph.3 |
| **REQ-ENG-01d** | **Bestmove & Ponder** | Parse `bestmove <move> [ponder <move>]`. Support optional pondering (`go ponder` / `ponderhit`), configurable per match. | High | Ph.3 |
| **REQ-ENG-01e** | **Option Setting** | Send `setoption name <id> value <v>` for all configured options, including `Hash`, `Threads`, `MultiPV`, `Ponder`, `UCI_Chess960`, `UCI_LimitStrength`/`UCI_Elo`, and engine-specific options. | Critical | Ph.3 |

### **3.2.2 CECP / XBoard Protocol**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-ENG-02a** | **CECP Handshake & Features** | Support CECP (protocol v2): send `xboard`, `protover 2`, parse `feature` lines, and respond with `accepted`/`rejected`. Negotiate `done=1`. | High | Ph.3 |
| **REQ-ENG-02b** | **CECP Game Flow** | Drive games via `new`, `force`, `go`, `usermove`, `level`/`st`/`sd` time controls, `setboard <fen>`, `result`, and `quit`. Parse engine moves and `1-0`/`0-1`/`1/2-1/2` results. | High | Ph.3 |
| **REQ-ENG-02c** | **CECP Thinking Output** | Parse the engine's analysis output (`<ply> <score> <time> <nodes> <pv>`) when `post` is enabled and map it to the same structured search-info object used for UCI. | Medium | Ph.3 |

### **3.2.3 Engine Management**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-ENG-03a** | **Engine Registry** | Maintain a persistent list of configured engines (JSON): name, executable path, protocol, working directory, command-line args, and stored option values. | Critical | Ph.3 |
| **REQ-ENG-03b** | **Add / Edit / Remove** | Provide a GUI dialog to add an engine (auto-detect protocol where possible), edit its stored options (rendered from the engine's advertised option list with correct widget per type), and remove it. | Critical | Ph.5 |
| **REQ-ENG-03c** | **Lifecycle & Robustness** | Spawn, monitor, and cleanly terminate engine processes. Detect crashes, hangs (no `readyok` within a timeout), and illegal/unparseable output, surfacing each as a typed engine error rather than crashing Tempo. | Critical | Ph.3 |
| **REQ-ENG-03d** | **stdio Logging** | Optionally log the full raw stdin/stdout transcript per engine per game to a file for debugging protocol issues. | High | Ph.3 |

## **3.3 Game & Match Controller**

The controller orchestrates a single game between two players (each of which is an engine, a human, or — for analysis — none), enforcing rules, clocks, and adjudication.

### **3.3.1 Game Play Modes**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-MATCH-01a** | **Engine vs Engine** | Run a complete game between two engines, alternating `position`/`go`, validating each returned move for legality, applying it, updating clocks, and detecting game end. | Critical | Ph.4 |
| **REQ-MATCH-01b** | **Human vs Engine** | Allow a human (via the board) to play one side and an engine the other, with correct turn handoff and clock switching. | Critical | Ph.5 |
| **REQ-MATCH-01c** | **Human vs Human** | Allow two humans to play locally on one board (hotseat). | High | Ph.5 |
| **REQ-MATCH-01d** | **Analysis Mode** | Attach an engine in `infinite`/`MultiPV` mode to the current board position; the engine analyses without playing, updating evaluation and PV live as the user navigates moves. | Critical | Ph.5 |

### **3.3.2 Time Controls**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-MATCH-02a** | **Clock Model** | Maintain an independent clock per side with millisecond resolution. The active clock decrements during that side's turn; a flag-fall while it is the side to move is a loss on time. | Critical | Ph.4 |
| **REQ-MATCH-02b** | **TC Types** | Support: tournament/classical (`moves/time`, optional repeating), incremental/Fischer (`base + increment`), fixed time per move, fixed depth, fixed nodes, and infinite (analysis). Multiple time-control periods per game must be supported. | Critical | Ph.4 |
| **REQ-MATCH-02c** | **Overhead / Margin** | Provide a configurable per-move time margin (latency allowance) so engines are not flagged for harmless I/O/scheduling overhead. | High | Ph.4 |

### **3.3.3 Openings, Books & Adjudication**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-MATCH-03a** | **Opening Suites** | Seed games from an openings file (PGN or EPD). Support sequential or random selection and a configurable opening depth/ply count. | High | Ph.4 |
| **REQ-MATCH-03b** | **Paired Openings** | Support playing each opening twice with colours reversed (the standard fair-pairing scheme). | High | Ph.4 |
| **REQ-MATCH-03c** | **Polyglot Books** | Allow assigning a Polyglot `.bin` opening book per engine (or shared), with a configurable max book depth; book moves are chosen by the book, not the engine. | Medium | Ph.6 |
| **REQ-MATCH-03d** | **Draw Adjudication** | Adjudicate a draw when both engines' scores stay within a threshold for at least M consecutive moves after a minimum move number — all parameters configurable. | High | Ph.4 |
| **REQ-MATCH-03e** | **Resign / Win Adjudication** | Adjudicate a win when one engine's score stays beyond a threshold for M consecutive moves, configurable. | High | Ph.4 |
| **REQ-MATCH-03f** | **Tablebase Adjudication** | Optionally adjudicate positions with ≤ K pieces using Syzygy tablebases to the theoretically correct result. | Medium | Ph.6 |
| **REQ-MATCH-03g** | **Max-Moves Adjudication** | Optionally declare a draw after a configurable maximum number of moves to bound game length. | Medium | Ph.4 |

## **3.4 Tournament Manager**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-TOUR-01a** | **Tournament Types** | Support round-robin (single/double/N-fold), gauntlet, and knockout. Swiss pairing is High priority within Ph.7. | Critical | Ph.7 |
| **REQ-TOUR-01b** | **Pairing & Scheduling** | Generate the full game schedule for the chosen type, assigning colours fairly and pairing openings per REQ-MATCH-03b. | Critical | Ph.7 |
| **REQ-TOUR-01c** | **Concurrency** | Run up to a configurable number of games in parallel without exceeding host resources. Scheduling must keep all slots busy until the schedule is exhausted. | Critical | Ph.7 |
| **REQ-TOUR-01d** | **Crash Recovery** | On engine crash/hang, classify the game per a configurable policy (lose-on-crash, or `-recover` to restart and continue) so one bad process doesn't abort the tournament. | High | Ph.7 |
| **REQ-TOUR-01e** | **Resume** | Persist tournament progress so an interrupted event can resume from the last completed game. | High | Ph.7 |
| **REQ-TOUR-01f** | **Crosstable & Standings** | Maintain and display a live crosstable (W-L-D per pairing) and a standings table (points, games, score %). | Critical | Ph.7 |

## **3.5 Statistics & Engine Testing**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-STAT-01a** | **Score & Elo** | Continuously compute the head-to-head score, the performance Elo difference, and a confidence interval (error bars) from the running W-L-D counts. | Critical | Ph.7 |
| **REQ-STAT-01b** | **LOS & Draw Ratio** | Report Likelihood Of Superiority and draw ratio for a two-engine match. | High | Ph.7 |
| **REQ-STAT-01c** | **SPRT** | Support a Sequential Probability Ratio Test for a two-engine match: configurable `elo0`/`elo1`, `alpha`/`beta`; the match stops automatically when the LLR crosses the accept (H1) or reject (H0) bound. | Critical | Ph.7 |
| **REQ-STAT-01d** | **Pentanomial Option** | Support pentanomial (game-pair) result modelling for SPRT/Elo when openings are played in reversed pairs, reducing variance. | Medium | Ph.7 |

## **3.6 PGN, FEN & Persistence**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-PGN-01a** | **PGN Export** | Write standard PGN with the Seven Tag Roster plus extras (TimeControl, engine names/versions, opening source, termination reason). Append every completed game to the configured output file. | Critical | Ph.4 |
| **REQ-PGN-01b** | **Move Annotations** | Optionally embed per-move comments containing engine evaluation, depth, and elapsed time. | High | Ph.4 |
| **REQ-PGN-01c** | **PGN Import** | Parse single- and multi-game PGN files, including SAN moves, variations (recursive), comments, and NAGs, into navigable game objects. | High | Ph.6 |
| **REQ-PGN-01d** | **FEN / EPD I/O** | Set up any position from a FEN string and export the current position as FEN/EPD. | Critical | Ph.5 |
| **REQ-PGN-01e** | **Configuration Persistence** | Persist engine registry, GUI preferences (theme, board/piece set), and last-used tournament settings across sessions (JSON via `QSettings`/files). | High | Ph.5 |

### **3.6.1 Games Database**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-DB-01a** | **Saved Games** | Keep the user's games in one SQLite file beside the settings. A game against an engine or a person is saved by itself when it ends, with openings, clock times, reviews, notes, and variations; later changes to it are saved too. Free boards and opened games are saved on request. Games of tournaments go to their PGN file only. | High | Ph.6 |
| **REQ-DB-01b** | **Search** | Find games by player, colour, opening, result, and position, newest first, and open or delete them. | High | Ph.6 |
| **REQ-DB-01c** | **Moves of a Position** | Tell for any position within the first 60 half-moves which moves the saved games went on with, and how those games ended, from an index that stays fast with tens of thousands of games. | High | Ph.6 |
| **REQ-DB-01d** | **Import** | Add the games of one or many PGN files, or of all PGN files in a folder, in the background; files and folders can also be dropped on the window. Games that are there already are left out, and games with errors are counted and reported. | High | Ph.6 |
| **REQ-DB-01e** | **Export** | Write the selected games, or all games that match the search, to one PGN file with their notes and variations. | High | Ph.6 |

## **3.7 Graphical User Interface**

The GUI is a Qt 6 application wrapping `libtempo` and the match/engine modules. It must communicate with the core exclusively via the Tempo Public API (§5.2). No Qt Widgets headers may appear in `src/core/`, `src/engine/`, `src/match/`, or `src/tournament/`.

### **3.7.1 Board & Interaction**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-GUI-01a** | **Board Widget** | Render an 8×8 board with selectable piece sets and board themes, file/rank coordinates, last-move highlight, and check highlight. Must scale cleanly with window size (vector/SVG pieces — see §3.7.4). | Critical | Ph.5 |
| **REQ-GUI-01b** | **Move Input** | Support click-click and drag-and-drop move entry, highlighting legal target squares for the selected piece and rejecting illegal moves. Show a promotion picker when a pawn reaches the last rank. | Critical | Ph.5 |
| **REQ-GUI-01c** | **Board Flip & Orientation** | Allow flipping the board; in human-vs-engine games default to the human's colour at the bottom. | High | Ph.5 |
| **REQ-GUI-01d** | **Position Editor** | Provide a board/position editor: place/remove pieces, set side to move, castling rights, and en-passant square; load/apply a FEN. Validate the position before use. | High | Ph.5 |

### **3.7.2 Game Information Panels**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-GUI-02a** | **Move List** | Display the game's moves in SAN in a scrollable move list, as running text. Clicking a move navigates the board to that position. The name and ECO code of the opening stand above the list and follow the shown position. In a finished or opened game a move can be played from any position; it becomes a variation, and the game itself stays as it is. Variations, also those from imported PGN, are shown indented, can be deleted, and are written to PGN. | Critical | Ph.5 |
| **REQ-GUI-02b** | **Navigation Controls** | Provide first / previous / next / last and keyboard arrow navigation through the game, updating the board, move list, and any attached analysis. | Critical | Ph.5 |
| **REQ-GUI-02c** | **Clocks** | Display both players' remaining time, counting down live for the side to move, with a visual warning under a configurable threshold. | Critical | Ph.5 |
| **REQ-GUI-02d** | **Engine Output Panel** | For each active engine, show live depth, score (cp or mate), nodes, NPS, hashfull, and the principal variation (rendered as SAN). Support MultiPV (multiple lines). | Critical | Ph.5 |
| **REQ-GUI-02e** | **Evaluation Bar / Graph** | Show a vertical eval bar reflecting the current side-relative score and a per-move evaluation graph across the game. | Medium | Ph.6 |
| **REQ-GUI-02f** | **Material / Captured** | Display captured material and the material balance. | Low | Ph.6 |
| **REQ-GUI-02g** | **Notes** | Let the user write a note on any move or variation and mark it with one of six marks (!!, !, !?, ?!, ?, ??), also with the keys 1 to 6. List all notes of the game, and let the user edit its players, event, date, and site. Everything is written to PGN. | Medium | Ph.6 |
| **REQ-GUI-02h** | **Openings** | Show for the position on the board the moves of the user's games, or the moves that lead to a named opening, each with the opening's name, an engine score, the number of games, and how they ended, and the newest games with this position. | Medium | Ph.6 |

### **3.7.3 Dialogs & Application Shell**

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-GUI-03a** | **New Game Dialog** | Let the user start a game by choosing each side (Human / a registered engine), the variant, the time control, the starting position (start / FEN / opening), and book/adjudication options. | Critical | Ph.5 |
| **REQ-GUI-03b** | **New Tournament Dialog** | Let the user configure a tournament: participating engines, type, games per pairing, concurrency, time control, openings, adjudication, and (for 2 engines) SPRT parameters. | Critical | Ph.7 |
| **REQ-GUI-03c** | **Tournament View** | Show the live crosstable, standings, Elo ± error / LOS / SPRT status, and a list of running and completed games; allow opening any completed game on the board. | Critical | Ph.7 |
| **REQ-GUI-03d** | **Engine Manager Dialog** | The add/edit/remove engine UI from REQ-ENG-03b, with a "test launch" that performs the handshake and reports detected name/protocol/options. | Critical | Ph.5 |
| **REQ-GUI-03e** | **Preferences** | Theme (light/dark), board theme, piece set, default time control, time margin, move-input style, and engine log toggle — persisted per REQ-PGN-01e. | High | Ph.5 |
| **REQ-GUI-03f** | **Main Layout & Status Bar** | A dockable main layout (board centre; move list / engine output / clocks docked around it) with a status bar showing current mode, game state, and the most recent error. Panels must be resizable and dock state persisted. Several games can be open at once, each in its own tab, and go on while another one is shown. | Critical | Ph.5 |

### **3.7.4 Visual Assets & Theming**

Tempo renders pieces from bundled vector piece sets and draws board squares programmatically. Asset selection, rendering, bundling, and licensing are formal requirements so that shipped builds are visually flexible and legally clean.

| Req. ID | Title | Detailed Description | Priority | Phase |
| --- | --- | --- | --- | --- |
| **REQ-ASSET-01a** | **SVG Piece Rendering** | Render pieces from SVG piece sets using `Qt6::Svg` (`QSvgRenderer`), so pieces are crisp at any board size. Each set is a directory of 12 files named `{w,b}{K,Q,R,B,N,P}.svg` (the standard lila/lichess convention used by the source assets). The board squares themselves are drawn with `QPainter` from theme colours — no board bitmap is required. | Critical | Ph.5 |
| **REQ-ASSET-01b** | **Selectable Sets & Themes** | Provide at least one bundled piece set and a small set of board themes, selectable in Preferences (REQ-GUI-03e) and persisted (REQ-PGN-01e). The piece-set loader must be data-driven (discover sets by directory name) so adding a set requires no code change. | High | Ph.5 |
| **REQ-ASSET-01c** | **Resource Bundling** | Bundle the shipped piece sets and board themes into the binary via the Qt Resource System (`.qrc`), so installers contain no loose asset files and assets cannot be missing at runtime. Only the sets selected for shipping (per REQ-ASSET-01d) are compiled in; the full source asset tree is kept out of the resource bundle. | High | Ph.5 |
| **REQ-ASSET-01d** | **Asset Licensing Gate** | Only assets under licenses compatible with Tempo's distribution may be bundled into shipped builds. Permissive (CC0, CC-BY, BSD, MIT) sets are allowed; **non-commercial (NC) licensed sets must NOT be shipped**, and GPL-licensed assets may only be shipped if Tempo's own licensing permits it. For every shipped asset record its name, author, license, and source URL in `NOTICES.md` (or a `licenses/` folder). The default shipped piece set is `rhosgfx` (CC0). | Critical | Ph.5 |
| **REQ-ASSET-01e** | **Move Sounds (Optional)** | Optionally play move/capture/check sounds from a bundled sound set, toggleable in Preferences. Subject to the same licensing gate as REQ-ASSET-01d. | Low | Ph.6 |

---

# **4. Non-Functional Requirements**

| NFR ID | Category | Requirement | Acceptance Criteria |
| --- | --- | --- | --- |
| **NFR-01** | **Move-Gen Correctness** | The legal move generator must be perft-verified against published node counts for the standard start position and a standard set of test positions to at least depth 5. | *`perft` unit test matches reference counts at depths 1–5 for ≥ 6 positions, including Kiwipete and known en-passant/promotion traps.* |
| **NFR-02** | **Protocol Robustness** | The host must never crash, hang indefinitely, or deadlock due to malformed, slow, or absent engine output; every such case resolves to a typed, logged error. | *Fuzz/mock-engine test feeds malformed and truncated output; Tempo recovers and reports for every case.* |
| **NFR-03** | **Separation of Concerns** | `src/core/` must build Qt-free. `src/engine/`, `src/match/`, and `src/tournament/` may link `Qt6::Core` but must not link `Qt6::Widgets`. Only `src/gui/` may link `Qt6::Widgets`, and `tempo-cli` must link no Widgets code. | *Building the core/engine/match/tournament/CLI targets succeeds with Qt Widgets unavailable; CI enforces no `Qt6::Widgets` linkage outside `src/gui/`.* |
| **NFR-04** | **GUI Responsiveness** | The UI thread must never block on engine I/O. All engine communication and match execution run off the UI thread; the UI updates via signals. The window must stay interactive during a running tournament. | *No UI stall > 16 ms during Run / tournament, verified with the Qt profiler; manual interaction stays smooth at concurrency = host core count.* |
| **NFR-05** | **Concurrency Scaling** | A tournament at concurrency = C must run C games in parallel and keep CPU utilisation high without oversubscription instability, on Windows, macOS, and Linux. | *A 100-game match at C = number-of-cores completes with no orphaned engine processes and near-linear speedup vs C = 1.* |
| **NFR-06** | **Determinism / Reproducibility** | Given the same engines, options, opening, time control (using fixed nodes/depth to remove wall-clock variance), and seeds, a match must produce identical games and results. | *Two CLI runs with `--seed` and fixed-nodes TC produce byte-identical PGN output (with wall-clock time annotations disabled).* |
| **NFR-07** | **Portability** | The codebase must compile with zero errors and zero warnings on GCC 12+, Clang 15+, and MSVC 2022 in C++17 mode (`-Wall -Wextra` / `/W4`). | *CI matrix passes on all three compilers and all three OSes.* |
| **NFR-08** | **Memory Safety** | No raw `new`/`delete` in new code; use smart pointers and STL/Qt containers. AddressSanitizer/Valgrind must report zero leaks on the test suite and a sample match. | *CI run with `-fsanitize=address,undefined` is clean over the test suite and a scripted 20-game match.* |
| **NFR-09** | **Test Coverage** | Core rules, both protocols (via mock engines), clock logic, adjudication, PGN/FEN round-trips, and SPRT/Elo maths must have dedicated unit tests. | *GTest suite covers each REQ-CORE/ENG/MATCH/STAT/PGN area with ≥ 1 asserting test; CI gate requires all green.* |
| **NFR-10** | **Package Size** | Each installer must stay within a reasonable bound (target ≤ 120 MB) by bundling only required Qt modules and only the shipped (not all) piece sets. | *Installer sizes verified on all three platforms post-packaging.* |
| **NFR-11** | **Usability** | A user who knows chess must be able to register an engine and start a human-vs-engine game within 5 minutes of first launch without documentation. | *Validated via a 5-person usability session.* |
| **NFR-12** | **Asset Licensing Compliance** | Every asset compiled into a shipped build must have a recorded, distribution-compatible license; no NC-licensed asset ships, and `NOTICES.md` must list every shipped asset's author/license/source. | *A licensing audit of the `.qrc` contents matches `NOTICES.md` entry-for-entry, with zero NC/unknown-license assets.* |

---

# **5. Architecture & Project Structure**

## **5.1 Directory Layout**

This canonical structure must be maintained throughout development. Deviations require a PR description explaining the change.

| Path | Purpose |
| --- | --- |
| `Tempo/CMakeLists.txt` | Master build. Targets: `tempo_core`, `tempo_engine`, `tempo_match`, `tempo_tournament`, `tempo_pgn` (static libs), `tempo_gui` (exe), `tempo_cli` (exe), `tempo_tests`. |
| `src/core/` | Board, movegen, notation, variants, Zobrist (Qt-free). |
| `src/engine/` | Engine lifecycle, UCI, CECP, options, transcript logs (Qt Core allowed, no Widgets). |
| `src/match/` | Clocks, game controller, openings, adjudication, books, tablebases. |
| `src/tournament/` | Scheduling, runner, recovery, stats. |
| `src/pgn/` | PGN/FEN/EPD import/export. |
| `src/gui/main.cpp` | Qt entry point: `QApplication`, `MainWindow`. |
| `src/gui/mainwindow.*` | Wires GUI signals to the Tempo API; owns the worker thread(s). |
| `src/gui/board/` | `BoardWidget`, **piece-set/theme rendering (`Qt6::Svg`)**, move input, position editor. |
| `src/gui/panels/` | Move list, clocks, engine-output/PV, eval bar, crosstable/standings. |
| `src/gui/dialogs/` | New game, new tournament, engine manager, preferences. |
| `src/gui/assets.qrc` | **Qt resource bundle compiling only the shipped piece sets / board themes (per REQ-ASSET-01c/01d).** |
| `src/cli/main.cpp` | `tempo-cli` argument parsing → match/tournament runner. |
| `assets/` | **Source asset tree (full piece-set / board / sound library). NOT all shipped; the `.qrc` references only the licensing-cleared subset.** |
| `NOTICES.md` | **Per-asset attribution: name, author, license, source URL for every shipped asset (REQ-ASSET-01d, NFR-12).** |
| `tests/` | GTest suite, perft/movegen/notation/protocol/clock/adjudication/pgn/stats tests, and `mock_engine/`. |
| `docs/` | SRS, DESIGN, AGENTS, Doxygen, user manual, GUI smoke checklists. |

## **5.2 Tempo Public API (C++ Interface)**

The formal contract the GUI and CLI use to drive a match. Signatures are illustrative; types live in the corresponding headers under `src/`.

| Method Signature | Description |
| --- | --- |
| `Board Board::fromFen(string fen)` | Construct a position from FEN; fails on invalid FEN. |
| `vector<Move> Board::legalMoves() const` | All legal moves for the side to move. (The GUI obtains legal targets here; it never computes legality itself.) |
| `Board Board::afterMove(Move) const` | Position after applying a legal move. |
| `GameResult Board::result() const` | Ongoing / checkmate / stalemate / draw-* with reason. |
| `string toSan(Move, const Board&)` / `Move fromSan(string, const Board&)` | SAN conversion in both directions. |
| `Engine::start()` / `Engine::quit()` | Launch / cleanly terminate the engine process. |
| `void Engine::setOption(string name, string value)` | Set an advertised engine option. |
| `void Engine::go(const SearchLimits&)` | Start a search with the given time/depth/nodes limits. |
| `signal Engine::infoReceived(SearchInfo)` | Emitted for each parsed `info`/thinking line. |
| `signal Engine::bestMove(Move, optional<Move> ponder)` | Emitted when the engine returns its move. |
| `signal Engine::errorOccurred(EngineError)` | Crash / timeout / illegal-move / parse error. |
| `Game::start(PlayerSpec white, PlayerSpec black, TimeControl, StartPos)` | Run one game between two players (engine/human/none). |
| `signal Game::moveMade(Move, SearchInfo)` / `signal Game::finished(GameResult)` | Per-move and end-of-game notifications. |
| `Tournament::start(TournamentConfig)` | Begin a scheduled tournament at the configured concurrency. |
| `signal Tournament::gameFinished(GameId, GameResult)` / `signal Tournament::updated(Standings, SprtStatus)` | Live result and stats updates. |
| `string Pgn::write(const Game&)` / `vector<Game> Pgn::read(string text)` | PGN export / import. |
| `PieceSet PieceSetRegistry::load(string name)` | Load a piece set by directory name; resolves the 12 `{w,b}{K,Q,R,B,N,P}.svg` resources for rendering (REQ-ASSET-01a/01b). |

---

# **6. Development Milestones — Version 1.0**

| Phase | Name | Duration | Deliverables & Exit Criteria | Requirements Covered |
| --- | --- | --- | --- | --- |
| **Ph. 1** | **The Rules** | Weeks 1–3 | `tempo_core`: board, FEN, legal movegen, make/unmake, game-end, notation, Zobrist. **Perft passes (NFR-01).** | *REQ-CORE-01, 02a; NFR-01, 03, 07, 08, 09* |
| **Ph. 2** | **The Variants** | Week 4 | Chess960 start positions + castling; variant abstraction in place. | *REQ-CORE-02b, 02c* |
| **Ph. 3** | **The Engines** | Weeks 5–7 | `tempo_engine`: lifecycle, UCI, CECP, option model, logging — validated against mock engines. | *REQ-ENG-01, 02, 03a, 03c, 03d; NFR-02, 09* |
| **Ph. 4** | **The Match** | Weeks 8–10 | `tempo_match`/`tempo_pgn`: clocks + all TC types, engine-vs-engine controller, opening suites + reversed pairing, adjudication, PGN export. | *REQ-MATCH-01a, 02, 03a/b/d/e/g; REQ-PGN-01a/01b; NFR-06* |
| **Ph. 5a** | **The Board** | Weeks 11–12 | `tempo_gui` shell + board widget + move input + editor, move list + nav + clocks, **SVG piece sets + themes (REQ-ASSET-01a–01d)**, preferences, human-vs-human, FEN/EPD I/O, persistence. | *REQ-MATCH-01c; REQ-GUI-01,02a–c,03e,03f; REQ-ASSET-01a–01d; REQ-PGN-01d/01e; NFR-03, 11, 12* |
| **Ph. 5b** | **The Brain in the GUI** | Weeks 13–14 | Worker-thread engine/match integration, New Game (engine selection), Engine Manager dialog, engine-output/PV panel, human-vs-engine, analysis mode. | *REQ-MATCH-01b/01d; REQ-GUI-02d,03a,03d; REQ-ENG-03b; NFR-04* |
| **Ph. 6** | **The Extras** | Weeks 15–16 | Polyglot books, Syzygy adjudication, PGN import, eval bar/graph, captured material, optional move sounds. | *REQ-MATCH-03c, 03f; REQ-PGN-01c; REQ-GUI-02e, 02f; REQ-ASSET-01e* |
| **Ph. 7** | **The Arena** | Weeks 17–19 | `tempo_tournament`: scheduling, concurrency runner, recovery + resume, crosstable/standings, Elo/error/LOS, **SPRT**; tournament dialog + live view. | *REQ-TOUR-01; REQ-STAT-01; REQ-GUI-03b/03c; NFR-05* |
| **Ph. 8** | **The Headless Runner** | Week 20 | `tempo_cli`: full match/tournament specification, SPRT mode, live + final reporting, exit codes. | *REQ-CLI-01* |
| **Ph. 9** | **The Package** | Week 21 | CMake/CPack installers on all three platforms (bundled Qt + shipped assets + `NOTICES.md`), smoke-tested; v1.0 tag + release notes. | *NFR-07, 10, 12* |

---

# **7. Future Scope (Post V1.0)**

| Version | Feature | Description | Dependency |
| --- | --- | --- | --- |
| **V1.5** | **Distributed Matches** | Farm out games to multiple worker machines for very large SPRT runs. | *The Qt-Widgets-free match/tournament libs (NFR-03)* |
| **V1.5** | **Engine Auto-Update Manager** | Download and update common engines and books from within the app. | *V1.0 engine registry* |
| **V1.5** | **Asset Download Manager** | Let users fetch additional (licensing-cleared) piece sets / themes at runtime instead of bundling them. | *REQ-ASSET-01b/01c* |
| **V2.0** | **Additional Variants** | Atomic, Antichess, Horde, Crazyhouse, Three-check via the V1 variant abstraction. | *REQ-CORE-02c* |
| **V2.0** | **Game Database** | A database backend for searching/storing millions of games. | *V1.0 PGN import* |
| **V2.5** | **Live Broadcast Viewer** | Stream an ongoing tournament to a lightweight web/companion viewer. | *V1.5 distributed matches* |

---

# **8. Risks & Mitigations**

| Risk | Likelihood | Impact | Mitigation |
| --- | --- | --- | --- |
| Move-gen edge cases (e.p., Chess960 castling, promotion under check) subtly wrong | Medium | High | Perft-verify against published reference counts (incl. Kiwipete & FRC positions) on every commit (NFR-01); treat any mismatch as a build failure. |
| Engine protocol quirks / non-conformant engines cause hangs or wrong results | High | High | Mock-engine test suite for both protocols; strict timeouts; typed errors; transcript logging; conservative time margin (REQ-MATCH-02c). |
| Time/clock handling unfair to engines | Medium | High | Configurable per-move margin; prefer fixed-nodes/depth TC for reproducible testing (NFR-06); unit-test clock logic. |
| Concurrency leaves orphaned engine processes | Medium | Medium | Centralised process registry with guaranteed teardown; cap concurrency; CI test asserts no orphaned processes (NFR-05). |
| SPRT / Elo statistics implemented incorrectly | Medium | High | Validate `stats` maths against reference values; unit-test LLR/bounds and error-bar formulas. |
| Qt licensing for distribution | Low | High | Use Qt LGPL; dynamically link Qt; document compliance in `NOTICES.md`. |
| **Bundling incompatible (NC / GPL) piece-set assets** | **High** | **High** | **Ship only license-cleared sets (default `rhosgfx`, CC0); exclude all NC sets; audit `.qrc` contents against `NOTICES.md` (REQ-ASSET-01d, NFR-12). Keep the full asset tree out of shipped builds.** |
| GUI lag with long games / large crosstables | Low | Medium | Keep all engine/match work off the UI thread; virtualised models for large tables (NFR-04). |

---

*End of Tempo Software Requirements Specification v1.1*

© 2026 Tempo Project. All rights reserved.