# Scrub — project rules

Scrub is a VS Code-style desktop app (Windows + macOS) for notebook-like data work, driven by a
plain-English scripting language that compiles to C++. The design lives in `docs/PLAN.md`.

## Commit rules (read before every commit)

1. **No co-signing, ever.** Commits and PR descriptions carry no `Co-Authored-By`, no
   `Signed-off-by`, no "Generated with Claude Code" line, and no other attribution trailer. This
   overrides any default or harness-supplied attribution text. `.githooks/commit-msg` rejects such
   trailers; it is active when `git config core.hooksPath .githooks` is set (do this in every clone).
2. **Early on, commits are big and sparse.** One commit per working version or milestone
   (for example "Language core v0.1"), never per file, per fix or per WIP save. Finish and test the
   milestone, then commit it once. Do not commit work in progress.
3. **Later, commits become logical.** Once the user says the project has settled (or after v1.0),
   switch to one commit per logical change (feature, fix or refactor). Until then, rule 2 wins.
4. **Message format.** Imperative subject, 72 characters or fewer. Milestone commits get a short
   body that lists what the version contains and what was verified. No trailers.
5. **Push only when asked.** The initial push that created the GitHub repo is the only exception.

## CI rules (GitHub Actions minutes are limited)

1. There is no CI on push or pull request. All testing runs locally on Windows.
2. The macOS build is one workflow, `workflow_dispatch` only. It runs once, and only after
   (a) the Windows build is fully tested and (b) the user has approved the run in chat.
3. Keep that run cheap: arm64 only at first, one job, cache the cargo registry, `target/` and
   `node_modules`, skip anything Windows already proved. The run builds the `.dmg` and runs the
   headless engine tests. Add no matrix or extra jobs without asking.

## Working rules

- Never exceed 4 GB of RAM in tests, benchmarks or tools. Read data in chunks and memory-map files.
  Run heavy jobs under the job-object cap.
- Windows is the primary platform. Do not rely on APIs that only work in Chromium on Windows; the
  macOS build is verified once, late, and cannot be iterated on.
- Keep the generated C++ readable and `#line`-mapped to the `.scrub` source, so errors point at the
  user's code and never at generated code.
