# Contributing

## Commits

1. **No co-signing.** Commits and pull-request descriptions carry no `Co-Authored-By`, no `Signed-off-by` and no
   tool-attribution line. `.githooks/commit-msg` rejects them once you run `git config core.hooksPath .githooks`
   (do this in every clone).
2. **While the project is young, commits are big and sparse.** One commit per working version or milestone
   (for example "Windows build v0.1"), never per file, per fix or per work-in-progress save. Finish and test the
   milestone, then commit it once.
3. **Later, commits become logical**: one per feature, fix or refactor, once the project has settled (or after v1.0).
4. **Message format.** Imperative subject of 72 characters or fewer. Milestone commits get a short body that lists what
   the version contains and what was verified.
5. **Push only when asked.**

Files that belong to AI coding assistants (`CLAUDE.md`, `.claude/`, `AGENTS.md`, `.agents/`, ...) are gitignored and
never committed.

## CI

GitHub Actions minutes are limited.

- There is no CI on push or pull request; all testing runs locally on Windows (see the README for the commands).
- macOS builds are done on the maintainer's own Mac over SSH: the sources are copied to a fresh temporary folder, built
  there, the binary is copied back and everything that was added is deleted again. This happens on request, after the
  Windows build is fully tested.
- `.github/workflows/macos.yml` is an opt-in fallback, started by hand (`workflow_dispatch`) only when the maintainer
  asks for CI. It builds an arm64 `.dmg` in a single cached job and runs the headless engine tests.

## Working rules

- Keep tests, benchmarks and tools under 4 GB of RAM: read data in chunks and memory-map files. Heavy jobs run through
  `tools/serial.py`, which takes a lock (one heavy job at a time) and caps memory with a Windows job object.
- Windows is the primary platform; avoid APIs that only work in Chromium on Windows, because the Mac is only reached for a
  build on request.
- The generated C++ stays readable and `#line`-mapped to the `.scrub` source, so errors point at the user's code.
