# Tempo

Tempo is a C++17 / Qt 6 chess GUI, engine host, and tournament runner.

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DTEMPO_BUILD_TESTS=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

Keep a number after `--parallel`, and use 2 or 3 with 8 GB of memory: without one, all files are compiled at once, which can freeze the computer.

## Terminal App

`tempo_tui` is Tempo for the terminal, on macOS and Linux: play against a UCI engine, analyse, and find the mistakes in a game, with the keyboard or the mouse.

```bash
./build/tempo_tui                       # the engines are those of the desktop app
./build/tempo_tui game.pgn              # open a game
./build/tempo_tui --engine /path/to/engine
```

Press `?` in the app for all keys and `e` to choose or add an engine. The pieces are smooth images in iTerm2, Ghostty, kitty, WezTerm, and VS Code (with its setting `terminal.integrated.enableImages`, which is on in this folder), and chess characters elsewhere.

## Documentation Website

The public documentation site lives in `website/` and uses Astro + Starlight.

```bash
cd website
npm ci
npm run generate:screenshots
npm run generate:cli-reference
npm run check
npm run build
```

## Licensing

Tempo code must remain under a GPL-compatible license because the bundled lila asset pack includes GPL-covered assets such as `cburnett`.

Bundled desktop builds are non-commercial in practice because they also ship CC BY-NC-SA assets verbatim from the full lila asset pack. Asset attribution and per-asset licensing details live in [NOTICES.md](/Users/as-mac-1293/Desktop/tempo/NOTICES.md) and [assets/LICENSING.md](/Users/as-mac-1293/Desktop/tempo/assets/LICENSING.md).
