# Tempo

Tempo is a C++17 / Qt 6 chess GUI, engine host, and tournament runner.

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DTEMPO_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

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
