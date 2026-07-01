# FTXUI shim for Tempo CLI

Tempo vendors this tiny C++17-compatible surface for the Phase 8 `tempo-cli`
dashboard so builds do not fetch from GitHub in locked-down environments.  It
keeps the include paths and MIT licensing posture expected by the CLI design,
but only implements the subset Tempo uses for non-interactive status rendering.

When upstream FTXUI is added later, this directory can be replaced by the
pinned upstream source without changing `src/cli/main.cpp`.
