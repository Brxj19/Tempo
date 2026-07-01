# Tempo Web Documentation — Product & Technical Specification

**Status:** Proposed
**Recommended implementation branch:** `feature/docs-site`
**Documentation platform:** Astro + Starlight + TypeScript
**Hosting:** GitLab Pages
**Primary audience:** Tempo users, chess-engine developers, tournament organisers, contributors, and maintainers.

---

## 1. Purpose

Tempo needs a polished public documentation website that makes the project understandable and usable without requiring users to read source code, internal design documents, or long GitLab issues.

The documentation website will become the primary place for users to learn:

* What Tempo is and who it is for.
* How to install or build Tempo.
* How to use the desktop chess GUI.
* How to configure and run chess engines.
* How to run matches, tournaments, SPRT tests, perft checks, and PGN tools through `tempo-cli`.
* How to contribute to the project.
* How licensing, bundled assets, and attribution work.

The site must feel like Tempo itself: focused, calm, technically credible, and information-dense without becoming cluttered.

---

## 2. Product Context

Tempo is a C++17 and Qt 6 chess application that combines:

* A desktop chess GUI.
* A chess engine host.
* Engine analysis tools.
* Tournament and match execution.
* A headless CLI for automation and CI.
* A terminal dashboard for observing long-running tests and tournaments.

The documentation should present Tempo as a cohesive chess-development and tournament platform, rather than as separate GUI and CLI products.

---

## 3. Goals

### 3.1 Primary goals

1. Help a first-time user build and launch Tempo in under 15 minutes.
2. Help a chess-engine developer run a reproducible match or SPRT test in under 10 minutes.
3. Provide a trustworthy reference for every public CLI command, option, exit code, and output mode.
4. Explain Tempo’s architecture clearly enough for contributors to make safe changes.
5. Make licensing and bundled asset restrictions visible and easy to understand.
6. Keep documentation content versioned, reviewed, and deployed from the same GitLab repository as the code.
7. Work well on desktop, tablet, and mobile browsers.
8. Remain fast and fully usable without a backend, authentication system, database, or JavaScript-heavy application shell.

### 3.2 Non-goals for the first release

The first documentation release must not include:

* User accounts or login.
* A dynamic forum or comments system.
* Live tournament hosting.
* Cloud engine execution.
* A browser-based chessboard editor.
* A custom CMS.
* Paid analytics or advertising.
* Multiple language translations.

These can be considered later, after the core documentation is stable.

---

## 4. Technology Decision

## 4.1 Selected stack

| Area                    | Technology                                        | Reason                                                                                                                         |
| ----------------------- | ------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------ |
| Static site framework   | Astro                                             | Fast static output, excellent Markdown support, simple TypeScript setup, minimal client-side JavaScript by default.            |
| Documentation framework | Starlight                                         | Documentation-first navigation, search, sidebar structure, code blocks, dark mode, responsive layout, and accessible defaults. |
| Language                | TypeScript                                        | Safer configuration and reusable components.                                                                                   |
| Content format          | Markdown and MDX                                  | Markdown for most documentation; MDX only when an interactive or reusable component is genuinely useful.                       |
| Styling                 | Starlight custom CSS variables                    | Preserve a cohesive Tempo visual identity without adding Tailwind or a second design system.                                   |
| Search                  | Starlight built-in static search                  | Fast local search without maintaining a search backend.                                                                        |
| Diagrams                | Mermaid for simple architecture and flow diagrams | Keeps diagrams version-controlled and editable as text.                                                                        |
| Deployment              | GitLab CI/CD + GitLab Pages                       | Keeps source, reviews, deployment, and documentation changes in the same GitLab workflow.                                      |
| Quality checks          | Astro check, build validation, link checking      | Prevent broken links, invalid frontmatter, and failed builds before merge.                                                     |

## 4.2 Why Astro + Starlight

Astro + Starlight is the best fit because Tempo needs a high-quality documentation site, not a dynamic product dashboard.

It provides:

* Static pages that deploy cheaply and reliably.
* Documentation navigation and table of contents.
* Built-in full-text search.
* Dark and light themes.
* Strong Markdown and code-block support.
* Minimal JavaScript by default.
* Optional React or other UI components only where necessary.
* Good mobile behaviour without building a separate frontend.
* A clean way to add custom Tempo design tokens.

## 4.3 Alternatives considered

| Alternative       | Decision     | Reason                                                                                                                      |
| ----------------- | ------------ | --------------------------------------------------------------------------------------------------------------------------- |
| Docusaurus        | Not selected | Good platform, but more React-centric and heavier than required for Tempo’s first documentation site.                       |
| VitePress         | Not selected | Strong option, but introduces Vue into a project that otherwise does not use Vue.                                           |
| MkDocs Material   | Not selected | Excellent for internal technical docs, but less suitable for a polished product-facing site with custom presentation needs. |
| GitBook           | Not selected | External hosting and editing workflow would separate documentation from Tempo’s GitLab review process.                      |
| Custom React site | Not selected | Too much engineering for documentation features that Starlight already provides.                                            |

---

## 5. Repository Structure

Create the website as a dedicated directory inside the Tempo repository.

```text
tempo/
├── docs/                         # Existing internal specs and engineering documents
├── website/                      # Public documentation site
│   ├── astro.config.mjs
│   ├── package.json
│   ├── tsconfig.json
│   ├── src/
│   │   ├── content/
│   │   │   └── docs/
│   │   │       ├── index.mdx
│   │   │       ├── getting-started/
│   │   │       ├── desktop/
│   │   │       ├── cli/
│   │   │       ├── reference/
│   │   │       ├── developers/
│   │   │       ├── project/
│   │   │       └── community/
│   │   ├── components/
│   │   │   ├── TerminalBlock.astro
│   │   │   ├── KeyHint.astro
│   │   │   ├── StatusBadge.astro
│   │   │   ├── FeatureGrid.astro
│   │   │   ├── CommandExample.astro
│   │   │   └── ArchitectureDiagram.astro
│   │   ├── styles/
│   │   │   ├── tempo-theme.css
│   │   │   └── custom.css
│   │   └── assets/
│   │       ├── logo/
│   │       ├── screenshots/
│   │       └── diagrams/
│   ├── static/
│   │   ├── favicon.svg
│   │   ├── social-card.png
│   │   └── robots.txt
│   └── public/                   # GitLab Pages build output; ignored by Git
├── .gitlab-ci.yml
├── README.md
├── NOTICES.md
└── ...
```

### Important content ownership rule

* `docs/` remains the home for internal engineering specifications, design decisions, SRS material, and implementation plans.
* `website/src/content/docs/` contains curated user-facing documentation.
* Public pages may summarize internal documents, but should not duplicate long internal specifications word-for-word.
* Every public page must link to source code, design documents, or relevant issues only when those references improve contributor understanding.

---

## 6. Information Architecture

The site should use a simple, stable navigation structure.

```text
Home
├── Getting Started
│   ├── What is Tempo?
│   ├── Installation
│   ├── Build from Source
│   ├── First Game
│   ├── First Engine
│   └── Troubleshooting
│
├── Desktop App
│   ├── Overview
│   ├── Board Controls
│   ├── Playing Games
│   ├── Engine Analysis
│   ├── Managing Engines
│   ├── PGN Workspace
│   ├── Themes, Pieces, and Boards
│   ├── Keyboard Shortcuts
│   └── Preferences
│
├── CLI
│   ├── CLI Overview
│   ├── Installation and Verification
│   ├── Match Runner
│   ├── Tournament Runner
│   ├── SPRT Testing
│   ├── Openings and Adjudication
│   ├── Perft
│   ├── PGN Utilities
│   ├── Output Modes
│   ├── TUI Dashboard
│   ├── CI and Automation
│   └── Exit Codes
│
├── Reference
│   ├── CLI Command Reference
│   ├── Engine Specification
│   ├── Time-Control Syntax
│   ├── Openings Specification
│   ├── Adjudication Specification
│   ├── SPRT Specification
│   ├── PGN Support
│   ├── UCI and XBoard Support
│   ├── Configuration Files
│   ├── Glossary
│   └── Frequently Asked Questions
│
├── Developers
│   ├── Architecture Overview
│   ├── Build and Test
│   ├── Repository Layout
│   ├── Core Chess Library
│   ├── Engine Host
│   ├── Match and Tournament System
│   ├── CLI Architecture
│   ├── GUI Architecture
│   ├── Writing Documentation
│   ├── Contributing
│   └── Release Process
│
├── Project
│   ├── Roadmap
│   ├── Changelog
│   ├── Licensing
│   ├── Asset Attribution
│   ├── Security and Responsible Disclosure
│   └── Credits
│
└── Community
    ├── Report a Bug
    ├── Request a Feature
    ├── Ask a Question
    └── Code of Conduct
```

---

## 7. Homepage Specification

The homepage must communicate Tempo’s value in the first screenful.

## 7.1 Hero section

**Headline:**

> Tempo is a chess GUI, engine host, and tournament runner built for serious analysis and reproducible testing.

**Supporting text:**

> Play and analyse games in a focused desktop workspace. Run engine matches, round robins, SPRT tests, perft checks, and automated regression tests from the command line.

**Primary actions:**

* Get Started
* Build from Source
* Explore the CLI
* View on GitLab

## 7.2 Feature grid

Display six compact feature cards:

1. **Desktop Chess Workspace**
   Play, analyse, inspect positions, and work with PGN files.

2. **Engine Management**
   Run UCI and XBoard engines with configurable options and time controls.

3. **Tournament Runner**
   Execute round robin, gauntlet, knockout, and Swiss events.

4. **SPRT and Regression Testing**
   Compare engine changes with reproducible, CI-friendly testing.

5. **Terminal Dashboard**
   Observe long-running matches and tournaments through a focused TUI.

6. **Open Source and Offline First**
   Build locally, keep control of your engines and data, and contribute through GitLab.

## 7.3 Quick-start command section

Include a real, short CLI example.

```bash
tempo-cli match \
  --engine cmd=./new-engine name="New Engine" \
  --engine cmd=./base-engine name="Base Engine" \
  --tc nodes=10000 \
  --games 100 \
  --seed 42 \
  --pgnout results.pgn
```

Below the command, explain in one sentence:

> This runs a reproducible 100-game fixed-nodes match and writes the resulting games to `results.pgn`.

## 7.4 Documentation pathways

Present three user paths:

| I want to...                      | Link            |
| --------------------------------- | --------------- |
| Build Tempo and play a game       | Getting Started |
| Run an engine match or tournament | CLI Overview    |
| Contribute to Tempo               | Developer Guide |

## 7.5 Footer

The footer must include:

* Tempo project name and short description.
* GitLab repository link.
* Documentation license notice.
* Application and asset licensing link.
* Credits and attribution.
* Last updated date.
* Version identifier.

---

## 8. Visual Design System

The documentation site must visually align with Tempo’s desktop UX while remaining clearly a web documentation product.

## 8.1 Theme direction

Use a calm warm-neutral visual language.

### Dark theme

| Token                    | Value     | Use                               |
| ------------------------ | --------- | --------------------------------- |
| `--tempo-bg`             | `#1b1a18` | Main page background              |
| `--tempo-surface`        | `#24221f` | Sidebar, cards, code panels       |
| `--tempo-surface-raised` | `#2d2a26` | Hover states, elevated sections   |
| `--tempo-border`         | `#3a3733` | Dividers and low-emphasis borders |
| `--tempo-text-primary`   | `#e8e6e3` | Main text                         |
| `--tempo-text-secondary` | `#a8a39c` | Labels and descriptions           |
| `--tempo-text-muted`     | `#766f67` | Hints and disabled content        |
| `--tempo-accent`         | `#4a90d9` | Links, active state, focus        |
| `--tempo-positive`       | `#7fa650` | Success, completed result         |
| `--tempo-warning`        | `#d6a13d` | Warning and low-time state        |
| `--tempo-danger`         | `#cc5b54` | Failures and destructive actions  |

### Light theme

| Token                    | Value     | Use                  |
| ------------------------ | --------- | -------------------- |
| `--tempo-bg`             | `#faf9f7` | Main page background |
| `--tempo-surface`        | `#ffffff` | Cards and navigation |
| `--tempo-surface-raised` | `#f1efec` | Raised blocks        |
| `--tempo-border`         | `#e3e0db` | Borders              |
| `--tempo-text-primary`   | `#1e1c1a` | Main text            |
| `--tempo-text-secondary` | `#6b655d` | Secondary content    |
| `--tempo-accent`         | `#3f7fc4` | Links and focus      |

## 8.2 Typography

* Use system UI fonts for reading and navigation.
* Use a monospace font for commands, FENs, SAN examples, time controls, exit codes, and engine output.
* Avoid novelty chess fonts for body text.
* Use readable line height and generous vertical rhythm.
* Keep headings concise and task-focused.

## 8.3 Component style

* Prefer flat surfaces with subtle borders.
* Use rounded corners sparingly.
* Use coloured status badges only when colour communicates state.
* Avoid gradients, glassmorphism, animated backgrounds, and decorative visual noise.
* Use chessboard screenshots only when they demonstrate a real Tempo feature.
* Avoid copying Lichess layouts or visual assets directly into the website.

---

## 9. Content Standards

Every user-facing documentation page must follow a consistent structure.

## 9.1 Standard page template

```md
---
title: Match Runner
description: Run reproducible two-engine matches with Tempo CLI.
sidebar:
  order: 2
---

## What you will learn

Short explanation of the task and expected result.

## Before you begin

Required version, engine files, or prerequisites.

## Basic example

Runnable command or step-by-step flow.

## Options and behaviour

Explain the relevant options.

## Common workflows

Provide realistic examples.

## Troubleshooting

List likely errors and direct fixes.

## Related pages

Link to adjacent topics.
```

## 9.2 Writing style

Documentation should be:

* Direct and practical.
* Written in present tense.
* Focused on user outcomes.
* Explicit about defaults and side effects.
* Accurate about command output and exit codes.
* Short in introductory sections and detailed in reference sections.
* Free from vague phrases such as “simply”, “obviously”, or “just”.

Prefer:

> Run this command to start a 100-game fixed-nodes match.

Avoid:

> You can simply use this command to easily start a match.

## 9.3 Code example rules

Every command example must:

* Be copyable.
* Use valid syntax.
* Explain assumptions.
* Include expected output when useful.
* Avoid fake paths unless clearly marked.
* Use placeholders consistently, for example `<engine-path>`.

---

## 10. Core Documentation Pages

## 10.1 Getting Started

### Required pages

* What is Tempo?
* System requirements.
* Build from source.
* Running the desktop app.
* Running `tempo-cli`.
* Adding the first engine.
* Playing the first game.
* Running the first engine match.
* Troubleshooting build and launch issues.

### First-run flow

The first-run guide should include:

```text
1. Clone Tempo.
2. Configure CMake.
3. Build the project.
4. Run the desktop application.
5. Add an engine executable.
6. Open a board or PGN.
7. Run a basic engine analysis.
8. Run a basic CLI match.
```

## 10.2 Desktop App Guide

The desktop guide must cover:

* Main window layout.
* Board interaction.
* Click-click and drag-drop movement.
* Move highlights and legal move indicators.
* Clocks and game navigation.
* Engine analysis.
* Principal variation display.
* PGN import and export.
* Engine configuration.
* Board and piece settings.
* Keyboard shortcuts.
* Resetting layout and preferences.

Each visual feature should include a screenshot only when it improves understanding.

## 10.3 CLI Guide

The CLI guide must be one of the strongest sections of the site.

Required pages:

* CLI overview.
* Installation and verification.
* Engine specification.
* Match runner.
* Tournament runner.
* Openings.
* Adjudication.
* SPRT.
* Perft.
* PGN utilities.
* TUI dashboard.
* Plain output and JSON Lines output.
* CI and automation.
* Exit codes.
* Common errors.

The command reference must match the actual `tempo-cli --help` behaviour. Whenever CLI arguments change, the documentation update must be part of the same merge request.

## 10.4 Developer Guide

The developer section should explain the project in layers.

```text
Application
├── GUI
├── CLI
├── Engine host
├── Match runner
├── Tournament runner
├── PGN tools
└── Core chess library
```

Required developer pages:

* Architecture overview.
* Repository layout.
* Build and test workflow.
* CMake targets.
* Core library concepts.
* Engine protocol integration.
* Match execution lifecycle.
* Tournament scheduling.
* CLI event and snapshot architecture.
* GUI architecture.
* Adding a new CLI option.
* Adding a new tournament format.
* Writing and running tests.
* Documentation contribution guide.
* Release process.

---

## 11. Interactive Documentation Components

Use custom components only when they improve clarity.

## 11.1 Required reusable components

### `TerminalBlock`

A styled terminal-like display for commands and output.

Supported states:

* Command.
* Success output.
* Warning output.
* Error output.
* TUI snapshot.

### `KeyHint`

Display a keyboard key consistently.

Examples:

```text
Ctrl + C
q
Enter
Esc
```

### `StatusBadge`

Display semantic statuses:

* Stable
* Experimental
* Planned
* Deprecated
* GUI
* CLI
* Developer

### `CommandExample`

A reusable command block that contains:

* Command title.
* Copy button.
* Command body.
* Explanation.
* Expected output.
* Optional warning note.

### `FeatureGrid`

Reusable homepage and landing-page card grid.

## 11.2 Future components

Do not implement these in the first release, but reserve the architecture for them:

* Interactive time-control parser.
* Interactive SPRT boundary visualiser.
* Engine specification builder.
* Chessboard move visualiser.
* Release compatibility table.

---

## 12. Search and Discoverability

The site must support fast search across all public documentation.

Search requirements:

* Keyboard shortcut support.
* Search result titles and snippets.
* Search across headings, code-adjacent explanation, and page titles.
* Search result relevance for exact CLI flags such as `--sprt`, `--pgnout`, and `--tui`.
* No external search account or API key.

Use clear URLs:

```text
/getting-started/build/
/cli/match/
/cli/sprt/
/reference/time-controls/
/developers/architecture/
/project/licensing/
```

Avoid unstable URLs based on marketing copy or release names.

---

## 13. Accessibility Requirements

The site must meet practical accessibility expectations.

Requirements:

* Full keyboard navigation.
* Visible focus states.
* Sufficient contrast in both themes.
* No colour-only status communication.
* Semantic headings in correct hierarchy.
* Alt text for screenshots and diagrams.
* Copyable code blocks.
* Respect system theme preference by default.
* Avoid content that requires hover to understand.
* Avoid auto-playing animation.
* Ensure mobile navigation remains usable with a screen reader and keyboard.

---

## 14. Licensing and Asset Documentation

Tempo’s licensing posture must be explained clearly.

Create a dedicated `/project/licensing/` page that covers:

* Tempo code license.
* Third-party library notices.
* FTXUI license notice, when bundled for the CLI TUI.
* Chess piece, board texture, sound, and asset attribution.
* Non-commercial restrictions associated with bundled assets where applicable.
* Location of `NOTICES.md`.
* Location of asset licensing records.
* Contributor expectations for adding third-party dependencies or assets.

This page must be factual, explicit, and not use vague “open source” wording where bundled non-commercial assets limit distribution conditions.

---

## 15. GitLab Pages Deployment

The site should deploy from the Tempo repository through GitLab CI/CD.

## 15.1 Deployment strategy

* Run linting, Astro type checks, and site build checks for merge requests.
* Publish production documentation only from `main`.
* Store the generated static site as a GitLab Pages artifact.
* Use a predictable site URL.
* Configure Astro `site` and `base` values for the repository Pages path.
* Keep the documentation build independent from the C++ build unless a page explicitly depends on generated API or CLI reference content.

## 15.2 CI jobs

Recommended jobs:

```text
docs:check
docs:build
docs:deploy
```

### `docs:check`

Runs on merge requests and pushes.

```bash
cd website
npm ci
npm run check
```

### `docs:build`

Runs on merge requests and pushes.

```bash
cd website
npm ci
npm run build
```

### `docs:deploy`

Runs only on `main`.

```bash
cd website
npm ci
npm run build
```

The deployment job publishes the generated static output to GitLab Pages.

---

## 16. Quality Gates

A documentation merge request must not be merged until:

* The site builds successfully.
* Type checks pass.
* Internal links are valid.
* Navigation entries point to existing pages.
* Code examples are reviewed for correctness.
* Screenshots reflect the current application state.
* Licensing pages remain accurate.
* New CLI options include documentation updates.
* New user-visible GUI features include documentation updates when relevant.
* No dead placeholder pages are added to the main sidebar.

---

## 17. Documentation Release Strategy

### Phase 1 — Foundation

Deliver:

* Astro + Starlight setup.
* GitLab Pages deployment.
* Tempo visual theme.
* Homepage.
* Getting Started section.
* CLI overview.
* Match runner guide.
* Tournament runner guide.
* Build and test guide.
* Architecture overview.
* Licensing page.
* Search and responsive navigation.

### Phase 2 — Complete User Documentation

Deliver:

* Desktop app guide.
* Engine management guide.
* PGN guide.
* TUI guide.
* SPRT guide.
* Perft and PGN utility pages.
* Full CLI reference.
* Troubleshooting section.
* Keyboard shortcut reference.

### Phase 3 — Contributor Documentation

Deliver:

* Repository architecture detail.
* Module-level guides.
* Testing documentation.
* Release process.
* Documentation contribution workflow.
* Issue and merge-request templates.

### Phase 4 — Polish and Automation

Deliver:

* Generated CLI reference from command metadata or `--help`.
* Screenshot refresh workflow.
* Link validation in CI.
* Release notes page.
* Versioned documentation strategy when Tempo begins publishing stable releases.

---

## 18. Acceptance Criteria

The first production documentation release is complete when:

1. The site is deployed through GitLab Pages.
2. The homepage clearly explains Tempo in one screenful.
3. A new user can build Tempo from source using the documentation.
4. A user can run a basic engine match using the CLI guide.
5. A user can find `--tui`, `--pgnout`, `--sprt`, and time-control syntax through search.
6. The site works in dark and light mode.
7. The site is fully usable on mobile and desktop.
8. All primary pages have working internal links.
9. CLI examples match the real command interface.
10. Licensing and asset attribution are visible and accurate.
11. The documentation passes CI validation before deployment.
12. No backend service, database, or external CMS is required.

---

## 19. Final Product Principle

Tempo’s documentation should feel like the application itself:

> A focused workspace for serious chess work.

It should make common tasks quick, advanced workflows discoverable, and technical details dependable. The user should never need to inspect the source code merely to understand how to build Tempo, configure an engine, run a tournament, interpret an SPRT result, or contribute safely.
