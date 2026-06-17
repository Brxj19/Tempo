# Lichess UI/UX Analysis → Tempo (Qt 6) Design Reference

> Purpose: capture the *ideas* behind Lichess's interface and translate each into a concrete
> Qt 6 Widgets approach for Tempo, so the Phase 7.5 UI/UX pass can be executed in one coherent
> sweep. This is design adaptation, not duplication: we take the principles and interaction
> patterns, and build them with our own palette, icons, name, and code.
>
> **Rev. 2:** asset strategy resolved — Tempo ships the **full lila bundle** (pieces + board
> textures + sounds) as a non-commercial open-source project; see §2.5, §4, §5, §21.

---

## 0. How to use this document

Each component section follows the same shape:

- **Lichess** — what it does and how it feels.
- **Idea to keep** — the underlying principle worth inheriting.
- **Tempo in Qt** — the concrete Qt 6 Widgets mechanism to realise the same idea.
- **Maps to** — the SRS requirement ID(s) it satisfies.

Section 1 is the philosophy, Section 2 is the proposed token system (concrete values), Sections
3–20 are component-by-component, and Section 21 lists the decisions you need to lock before the pass.

---

## 1. Design philosophy (the principles to inherit)

Lichess's interface succeeds because of a few consistent commitments, not because of any single
flashy element:

1. **The board is the hero.** Everything else is quiet chrome. The board is the largest, highest-
   contrast element on screen; panels sit around it in muted tones so the eye rests on the position.
2. **Calm, warm-neutral palette.** The dark theme is a *warm* near-black (not cold blue-gray), with
   one restrained accent colour used sparingly for interactive/active states. Low chrome contrast,
   high board contrast.
3. **Density without clutter.** Information-dense (move list, clocks, engine lines, eval) but
   organised into clear blocks with consistent spacing, so it never feels noisy.
4. **Speed and directness.** Minimal modal interruption; actions give immediate, lightweight
   feedback; keyboard works everywhere.
5. **Consistency across surfaces.** The same spacing, type, colours, and component styling repeat on
   every page, so the app feels like one thing.
6. **Instant, visible preference feedback.** Changing a board/piece/theme setting updates a live
   preview immediately — you never guess what a setting does.

These six are the real deliverable of the UX pass; the component details below are how they show up.

---

## 2. Proposed Tempo design tokens (concrete, original values)

A single token set drives the whole app. Inspired by Lichess's warm-neutral calm, but our own values.

### 2.1 Colour — Dark (default, follows OS)

| Token | Value | Use |
|---|---|---|
| `bg.base` | `#1b1a18` | window background (warm near-black) |
| `surface` | `#24221f` | panels, docks |
| `surface.raised` | `#2d2a26` | cards, popovers, headers |
| `border` | `#3a3733` | separators, panel edges |
| `text.primary` | `#e8e6e3` | main text |
| `text.secondary` | `#a8a39c` | labels, hints |
| `text.muted` | `#766f67` | disabled, placeholders |
| `accent` | `#4a90d9` | active/selected/interactive (one accent, used sparingly) |
| `accent.hover` | `#5a9fe6` | hover state |
| `positive` | `#7fa650` | wins / good eval (white-ish green) |
| `warning` | `#d6a13d` | low time, inaccuracies |
| `danger` | `#cc5b54` | flag-fall, errors, blunders |

### 2.2 Colour — Light

| Token | Value |
|---|---|
| `bg.base` | `#faf9f7` |
| `surface` | `#ffffff` |
| `surface.raised` | `#f1efec` |
| `border` | `#e3e0db` |
| `text.primary` | `#1e1c1a` |
| `text.secondary` | `#6b655d` |
| `accent` | `#3f7fc4` (same hue, tuned for light) |

### 2.3 Board highlight tokens (theme-independent overlays, alpha-blended)

| Token | Value | Use |
|---|---|---|
| `hl.lastmove` | `rgba(205,210,106,0.45)` | from/to squares of last move |
| `hl.selected` | `rgba(74,144,217,0.45)` | currently selected square |
| `hl.check` | radial `rgba(204,91,84,0.75)→0` | king in check |
| `hl.move-dot` | `rgba(20,18,16,0.28)` | legal move to empty square (centred dot) |
| `hl.capture-ring` | `rgba(20,18,16,0.28)` | legal capture (ring around target) |
| `hl.premove` | `rgba(204,91,84,0.40)` | queued premove (later) |

### 2.4 Spacing scale, radii, type

- **Spacing:** `4, 8, 12, 16, 24, 32` px. Every margin/padding/gap comes from this scale.
- **Radii:** `4` (controls), `8` (cards/dialogs). Flat, minimal rounding.
- **Typography:** system sans (`SF Pro` / `Segoe UI` / `Noto Sans`) for UI; a **monospaced** face for
  clocks and node/nps numbers so digits don't jitter; figurine or letter SAN in the move list.
- **Elevation:** flat by default; popovers/menus get a single soft shadow only.

These become a `StyleManager` that emits QSS + a `QPalette`; widgets reference tokens, never raw hex.

---

## 2.5 Asset strategy & licensing (project decision)

**Decision:** Tempo ships the **full lila asset bundle** — all piece sets, board textures, and sound
sets — because Tempo is a **free, non-commercial, open-source** project. This section records the
posture and its consequences so the implementation honours them.

- **Scope of "open source":** the *code* is open-source licensed (pick a GPL-compatible licence, since
  the bundle includes GPL `cburnett`). The *distributed build*, because it bundles **CC BY-NC-SA**
  (non-commercial) sets, is **restricted to non-commercial distribution** — that is the intended,
  accepted trade-off. The shipped package is not "OSI open source" while those assets are bundled;
  the source tree still is.
- **Per-asset licences, not one licence:** every set/board/sound keeps its own licence. The
  authoritative mapping is lila's **`COPYING.md`** — place a copy in the repo (e.g.
  `assets/LILA_COPYING.md`) so attributions can be transcribed exactly.
- **Verbatim only:** NC/ShareAlike assets are shipped **unmodified** (no recolouring/editing), so
  ShareAlike obligations on adaptations are never triggered.
- **Attribution:** `NOTICES.md` lists every bundled asset's name, author, licence, and source URL,
  generated from `COPYING.md`. GPL `cburnett` additionally needs source availability.
- **Delivery mechanism:** the ~30 MB bundle ships as an on-disk **resource directory** (app-bundle
  Resources / install data dir), loaded at runtime — **not** compiled into a `.qrc` (which would bloat
  the binary). The earlier `.qrc`-only plan (SRS REQ-ASSET-01c) is superseded for the full bundle and
  should be reconciled in the SRS; a tiny built-in fallback set (e.g. `rhosgfx`) may still be embedded
  so the app always renders even if the data dir is missing.
- **Version control:** keep SVGs (text) in git normally; put binary assets (board PNG/WebP textures,
  sounds, fonts) under **Git LFS** to avoid history bloat.
- **User-supplied sets:** the same directory-based loader lets users drop additional sets into a
  configured folder — extends REQ-ASSET-01b.

---

## 3. App shell & layout

- **Lichess:** board centred; contextual panels to the right (move list, controls, chat/analysis);
  clocks above/below; a slim top nav. Layout reflows by viewport.
- **Idea to keep:** board centred and dominant; everything else docked around it in a stable,
  predictable arrangement; nothing competes with the board for attention.
- **Tempo in Qt:** `QMainWindow` with the `BoardWidget` as the central widget and `QDockWidget`s for
  move list, clocks, engine output, and (later) tournament view. Persist dock layout via
  `saveState()/restoreState()`. Default layout: board centre, move-list + engine-output docked right,
  clocks top of the right column, status bar bottom. Provide a "Reset layout" action.
- **Maps to:** REQ-GUI-03f.

---

## 4. The board

- **Lichess:** large, crisp; coordinates faint on the board edge; last-move highlight (translucent),
  check glow on the king, selected-square highlight; **legal-move hints** = a centred dot on empty
  reachable squares and a ring around capturable pieces; drag-and-drop with a lifted piece and a
  highlighted hover square; click-click also works; optional smooth move animation; instant flip.
- **Idea to keep:** the board *teaches* legality visually (dots/rings), gives constant spatial
  feedback (last move, check, selection), and supports both input styles fluidly.
- **Tempo in Qt:** a custom `QWidget` (`BoardWidget`) overriding `paintEvent`:
  - Squares drawn with `QPainter::fillRect` from the two board-theme colours (no board image) **for
    colour themes**; **for texture themes**, the board image is drawn as the background (scaled to the
    8×8 area) and squares are not filled — highlights/coordinates/pieces composite on top (see §5).
  - Pieces rendered via `QSvgRenderer` from the selected piece set (one renderer per piece, cached).
  - A highlight layer painted *under* pieces (last-move, selected, check radial via `QRadialGradient`).
  - Legal-move hints painted *over* squares from `Board::legalMoves()` — dot for quiet, ring for
    capture. (The widget never computes legality; it only renders the supplied move list — keep this.)
  - Input: `mousePressEvent`/`mouseMoveEvent`/`mouseReleaseEvent` for drag; click-click as a state
    machine; a promotion picker as a small popup `QWidget` over the target square.
  - Animation: `QVariantAnimation` interpolating a moving piece's pixel position; togglable.
  - Flip: a boolean that inverts square mapping; repaint.
- **Maps to:** REQ-GUI-01a, 01b, 01c; REQ-ASSET-01a.

---

## 5. Piece sets & board themes

- **Lichess:** dozens of piece sets and board themes, chosen **independently**; previewed live; the
  chosen pair persists. Board themes include both flat colours and **textured images** (wood, marble,
  blue/brown/green, etc.).
- **Idea to keep:** piece set and board theme are separate, swappable, instantly previewed choices —
  not a single bundled "skin"; boards can be flat colours *or* textures.
- **Tempo in Qt:** a data-driven `PieceSetRegistry` and `BoardThemeRegistry` that discover assets by
  directory name from the on-disk resource dir (see §2.5) **and** an optional user folder — no code
  change to add a set/theme. Two board-theme kinds:
  - **Colour themes:** a light/dark square colour pair (tokens), painted with `QPainter::fillRect`.
  - **Texture themes:** a board image (`QPixmap`/`QImage` from the bundled board asset) drawn as the
    board background, scaled to the 8×8 area, with highlights/coordinates/pieces composited on top.
  Pickers render *actual thumbnails*: a `QListView` in `IconMode` whose piece-set items are rendered
  from each set's own SVGs, and board-theme items rendered as either two-colour tiles or a scaled crop
  of the texture — so the picker shows the real thing.
- **Maps to:** REQ-ASSET-01a/01b, REQ-GUI-03e. **Ships the full lila bundle** (per §2.5); default
  piece set `cburnett` (the familiar look) or `rhosgfx`, default board a neutral wood/colour theme.

---

## 6. Move list / notation

- **Lichess:** compact SAN; the current move is highlighted; click any move to jump; in analysis,
  **variations are an indented tree** with comments and move glyphs (`!`, `?`, `?!`, `!!`); arrow
  keys step through.
- **Idea to keep:** the move list is a navigable index of the game, not just a log; variations are
  first-class and visually nested; current position always obvious.
- **Tempo in Qt:** a `QAbstractItemModel` representing the game/variation tree, shown in a
  `QTreeView` (or a custom `QListView` with a delegate for the mainline + nested rows for variations).
  A styled `QStyledItemDelegate` highlights the current move (accent background) and renders glyphs/
  comments. Clicking emits a "navigate to ply" signal. This model/view choice also satisfies the
  large-list performance rule.
- **Maps to:** REQ-GUI-02a, 02b; REQ-PGN-01c (variations from import).

---

## 7. Clocks

- **Lichess:** large, prominent, one per side; the **active** clock is visually emphasised; time
  drops into a red/urgent state when low; digits are stable-width.
- **Idea to keep:** at-a-glance read of whose move it is and who's in trouble; no layout jitter as
  digits change.
- **Tempo in Qt:** a `ClockWidget` (`QWidget` + `QPainter` or a styled `QLabel`) with a large
  **monospaced** font; active state = accent border/background via a dynamic QSS property
  (`clock[active="true"]`); under-threshold state = `danger` colour and slightly larger weight. Driven
  by the match clock model off the UI thread; updated via signal.
- **Maps to:** REQ-GUI-02c, REQ-MATCH-02a.

---

## 8. Engine / analysis panel

- **Lichess:** a toggle turns the engine on; it lists **MultiPV** lines, each with an eval and the
  SAN continuation; shows depth/nodes/nps quietly; the top line drives the eval bar.
- **Idea to keep:** engine output is scannable — eval first, then the line; multiple lines stacked;
  technical stats present but de-emphasised.
- **Tempo in Qt:** an `EngineOutputPanel` (`QWidget`) with a header row (engine name, depth, nps,
  hashfull in `text.secondary`) and one row per PV line: a bold eval chip (cp/mate, coloured by sign)
  plus the SAN line in a flowing label. Lines come from `SearchInfo` via queued signals from the
  worker thread (never block the UI). MultiPV count configurable.
- **Maps to:** REQ-GUI-02d, REQ-MATCH-01d, NFR-04.

---

## 9. Evaluation bar

- **Lichess:** a thin vertical bar beside the board, filled white-from-one-end proportional to the
  advantage, with the numeric eval; flips with the board; mate shows as full fill.
- **Idea to keep:** an instant, non-numeric read of who stands better, co-located with the board.
- **Tempo in Qt:** a slim custom `QWidget` painting a two-tone fill mapped from the top PV score via a
  squashing function (so ±3 pawns ≈ near-saturated), animated with `QVariantAnimation`; mate = full
  fill; orientation flips with the board. Bound to the same `SearchInfo` stream.
- **Maps to:** REQ-GUI-02e.

---

## 10. Evaluation graph

- **Lichess:** a line/area chart of evaluation across the game; hover shows the position; click jumps
  to that move; mistakes/blunders/inaccuracies are marked; produced by "request analysis".
- **Idea to keep:** the whole game's story at a glance, and a second way to navigate (click-to-jump).
- **Tempo in Qt:** `Qt6::Charts` (`QChartView` with a `QLineSeries`/`QAreaSeries`) or a custom
  `QPainter` chart; x = ply, y = squashed eval; clickable points emit navigate-to-ply; `QToolTip` on
  hover; mistake markers from per-move eval deltas. Reuses the per-move `SearchInfo` already stored.
- **Maps to:** REQ-GUI-02e.

---

## 11. Captured material / material balance

- **Lichess:** small captured-piece icons near each player with a numeric material delta.
- **Idea to keep:** quiet, glanceable material context; never competes with the board.
- **Tempo in Qt:** a thin `MaterialStrip` widget rendering small piece glyphs (from the active set's
  SVGs at small size) per side plus a `+N` delta in `text.secondary`.
- **Maps to:** REQ-GUI-02f.

---

## 12. Navigation controls & keyboard

- **Lichess:** first/prev/next/last buttons, a flip button, and rich keyboard support (arrows to step,
  flip key, etc.), plus a "keyboard shortcuts" help overlay.
- **Idea to keep:** mouse and keyboard are equal-class; shortcuts are discoverable.
- **Tempo in Qt:** a `QToolBar` of `QAction`s (first/prev/next/last/flip) with `setShortcut`
  (Left/Right/Home/End/F); a `?`-triggered shortcuts overlay `QDialog`. Actions are the single source
  of truth (menu + toolbar + shortcut all point to the same `QAction`).
- **Maps to:** REQ-GUI-02b, NFR-11.

---

## 13. Toolbars, menus & iconography

- **Lichess:** a small, consistent, line-style icon vocabulary; minimal toolbar; clear grouping.
- **Idea to keep:** one coherent icon family; every action has an icon + tooltip; restrained toolbar.
- **Tempo in Qt:** adopt a **permissively-licensed** icon set (Lucide/Feather, MIT; or Material
  Symbols, Apache-2.0) as SVGs → `QIcon`. Do **not** use Lichess's icon font (their branding/AGPL).
  Group actions logically; `setToolTip` on every action; record the icon set in `NOTICES.md`.
- **Maps to:** REQ-GUI-03f, NFR-12.

---

## 14. Dialogs (New Game / New Tournament / Engine Manager)

- **Lichess:** setup is fast and visual — pick options with clear controls; sensible defaults; little
  friction.
- **Idea to keep:** one consistent visual language across all dialogs; defaults that let you start in
  one or two clicks; controls grouped by meaning.
- **Tempo in Qt:** all dialogs share the token spacing, a consistent button order (primary action
  right), and a consistent header. Engine Manager shows advertised options rendered per type
  (spin→`QSpinBox`, check→`QCheckBox`, combo→`QComboBox`, string→`QLineEdit`, button→`QPushButton`).
- **Maps to:** REQ-GUI-03a, 03b, 03d.

---

## 15. Preferences with LIVE PREVIEW (the highlighted pattern)

- **Lichess:** preferences are grouped into clear categories (display, behaviour, clock, sound, …); the
  board/piece/theme settings sit beside a **live preview board** that updates the instant you change a
  setting — you see the new pieces/colours/coordinates/animation immediately, before committing.
- **Idea to keep:** **no setting is abstract.** Anything visual is previewed live; settings are
  categorised, not a flat wall of toggles; changes feel safe because you see them first.
- **Tempo in Qt:**
  - A `PreferencesDialog` = `QListWidget` category sidebar + `QStackedWidget` pages (Display, Board &
    Pieces, Clock, Behaviour, Sound, Engines).
  - On the **Board & Pieces** page, embed a **real `BoardWidget` instance** showing a fixed sample
    position. Every control (piece-set combo, board-theme swatch, coordinates toggle, last-move/
    legal-hint toggles, animation toggle, board size) is wired by signal to the preview widget's
    setters, so the preview repaints on `currentIndexChanged`/`toggled` *before* Apply.
  - Apply/OK commits to `QSettings`; Cancel discards. (This reuses the production `BoardWidget`, so the
    preview is guaranteed faithful.)
  - Theme/density/accent live on the **Display** page with the same instant-apply preview behaviour.
- **Maps to:** REQ-GUI-03e, REQ-PGN-01e, REQ-ASSET-01b.

---

## 16. Sounds

- **Lichess:** move/capture/check/low-time sounds; selectable sound set; volume control; mute.
- **Idea to keep:** subtle audio feedback that's fully optional and themeable.
- **Tempo in Qt:** `Qt6::Multimedia` `QSoundEffect` for low-latency one-shots; a sound-set picker +
  volume slider + master mute in Preferences. Bundle one license-cleared sound set via `.qrc` (check
  the set's license; record in `NOTICES.md`). Default: off or low volume.
- **Maps to:** REQ-ASSET-01e.

---

## 17. Feedback & states (busy / empty / error)

- **Lichess:** lightweight flash messages; clear empty states; the engine shows a "thinking" state;
  errors are inline, not alarming.
- **Idea to keep:** the app always communicates what it's doing and what's missing, quietly.
- **Tempo in Qt:**
  - **Busy/thinking:** a subtle indicator in the engine panel + status bar while a search runs.
  - **Empty states:** "No engines configured — add one" with an action button; "No game — start a
    new game".
  - **Errors:** engine launch/crash surfaces as an inline panel message + status-bar text (from the
    typed `EngineError`), never a raw crash dialog.
  - **Transient confirmations:** a small non-blocking toast/overlay ("PGN exported", "Engine added")
    or status-bar message — not modal.
- **Maps to:** REQ-ENG-03c, NFR-02, NFR-11.

---

## 18. Theming engine (light / dark / system / accent)

- **Lichess:** background and board/piece themes are independent; dark is warm-toned; the choice
  persists and applies app-wide instantly.
- **Idea to keep:** one global theme switch (light/dark/follow-OS), warm-neutral dark, a single accent,
  applied everywhere with no per-widget hard-coding.
- **Tempo in Qt:** a `StyleManager` singleton that, given a theme, builds a `QPalette` and a generated
  QSS string from the §2 tokens and applies them via `qApp->setPalette` + `qApp->setStyleSheet`.
  Follow-OS uses Qt 6's `QStyleHints::colorScheme()` and reacts to changes. Switching theme re-applies
  live with no restart.
- **Maps to:** REQ-GUI-03e, REQ-PGN-01e.

---

## 19. Accessibility

- **Lichess:** keyboard move entry, screen-reader board, high-contrast options, blindfold mode.
- **Idea to keep:** the core flows are operable without a mouse and legible for low-vision users.
- **Tempo in Qt:** logical tab/focus order; `setAccessibleName`/`setAccessibleDescription` on key
  widgets; visible focus styling; full keyboard navigation of the board and move list; a high-contrast
  board theme option. (Blindfold/screen-reader board is a nice-to-have, post-pass.)
- **Maps to:** NFR-11.

---

## 20. Tournament / crosstable view (for after Phase 7)

- **Lichess (tournaments/swiss):** a clear standings table, live updates, and per-pairing results,
  with the leader emphasised.
- **Idea to keep:** dense results made scannable — alignment, subtle row separation, the important
  numbers (score, Elo±, SPRT state) emphasised.
- **Tempo in Qt:** `QTableView` + a model for the crosstable/standings (virtualised for large fields),
  a styled delegate for W/L/D cells and the leader row, and a compact stats header (Elo ± error, LOS,
  SPRT LLR/bounds). Live updates via queued signals.
- **Maps to:** REQ-GUI-03c, REQ-TOUR-01f, REQ-STAT-01.

---

## 21. Decisions to lock before the pass

The pass is deterministic once these are set (defaults proposed):

1. **Accent colour** — default `#4a90d9` (calm blue). Alt: teal `#2fa6a0`.
2. **Default theme** — follow-OS, with warm-neutral dark + clean light. (Confirm warm vs cold dark.)
3. **Density** — comfortable (default) vs compact.
4. **Piece-move animation** — on by default, togglable? (Proposed: on, ~120ms.)
5. **Icon set** — Lucide (MIT) vs Material Symbols (Apache-2.0). (Proposed: Lucide.)
6. **Sounds** — ship the lila sound sets (full bundle); default off, selectable + volume in Prefs.
7. **Move-list style** — figurine pieces vs letters in SAN. (Proposed: letters; figurine optional.)
8. **Default piece set / board theme** — proposed `cburnett` pieces + a wood/colour board. (Confirm.)
9. **Code licence** — must be GPL-compatible (bundle includes GPL `cburnett`); the shipped build is
   non-commercial (bundle includes CC BY-NC-SA). You pick the exact code licence (e.g. GPL-3.0).

**Resolved (this revision):** ship the **full lila bundle** of pieces + board textures + sounds, as an
on-disk resource directory, attributions in `NOTICES.md`, per §2.5.

Qt modules this pass introduces: `Qt6::Svg` (pieces), `Qt6::Charts` (eval graph), and `Qt6::Multimedia`
(sounds). All within `src/gui/` only — no non-GUI lib gains a Qt dep.

---

## 22. Lichess-idea → Tempo → Qt mechanism → REQ (summary map)

| Lichess idea | Tempo component | Qt mechanism | REQ |
|---|---|---|---|
| Board as hero, panels around | App shell | QMainWindow + QDockWidget | GUI-03f |
| Legal-move dots/rings, highlights | BoardWidget | QPainter overlay from legalMoves() | GUI-01a/01b |
| Independent piece set + board theme (colour/texture) | Pickers + registries | QListView IconMode thumbnails; texture via QPixmap | ASSET-01a/01b |
| Navigable variation tree | Move list | QAbstractItemModel + QTreeView + delegate | GUI-02a, PGN-01c |
| Prominent active/low clock | ClockWidget | monospaced font + dynamic QSS property | GUI-02c |
| Scannable MultiPV lines | Engine panel | rows: eval chip + SAN, from SearchInfo | GUI-02d |
| Eval bar beside board | EvalBar | painted two-tone fill, animated | GUI-02e |
| Game-story eval graph, click-to-jump | EvalGraph | Qt6::Charts, clickable points | GUI-02e |
| Live preference preview | PreferencesDialog | embedded real BoardWidget, signal-wired | GUI-03e |
| One coherent icon family | Toolbar/menus | permissive SVG icons → QIcon | GUI-03f, NFR-12 |
| Warm dark + single accent, app-wide | Theming | StyleManager → QPalette + QSS tokens | GUI-03e |
| Quiet busy/empty/error states | Feedback | inline panels, status bar, toasts | ENG-03c, NFR-11 |
| Optional themeable sounds | Sounds | Qt6::Multimedia QSoundEffect | ASSET-01e |

---

*This reference feeds the single Phase 7.5 UI/UX pass: §2 tokens + §21 decisions become the concrete
spec, and §3–20 become the per-area acceptance items. Build with our own assets, icons, palette, and
name — the inheritance is of ideas and patterns, not of Lichess's code or brand.*
