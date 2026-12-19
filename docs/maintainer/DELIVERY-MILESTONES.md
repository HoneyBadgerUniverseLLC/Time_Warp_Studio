# Time Warp Studio 20 delivery milestones

Each phase has a measurable completion condition. The sequence is proposed
engineering scope, not a release promise. Issues track individual assignments;
human review and deterministic test evidence are required before integration.

## M0 — development foundation

- Preserve the Studio 35.1 baseline and source history, separate profiles and
  credentials, and retain all ten interpreters and existing project documents.
- Validate inherited tests and CI; distinguish development status from release.
- Record historical source evidence and feature decisions without republishing
  private archives or unverified third-party code.

Exit: baseline tests pass; distinct development repo and CI; no release workflow.

## M1 — genuine native compiler

- Recover ideas from JAMES and early Time Warp, not unqualified implementation.
- Start with a narrow BASIC-to-C frontend, complete-input validation, precise
  diagnostics and independent native executable tests. No player wrapping.
- Establish a typed intermediate representation and runtime contract only as
  semantics justify it. Add differential interpreter/native fixtures, including
  negative tests and overflow, quoting and I/O cases.
- Grow language coverage systematically through BASIC, PILOT and Logo, then
  evaluate other engine backends. Report supported subsets precisely.

Exit: reproducible build from user source, independently runnable artifact,
documented dependencies, no executable on failure, differential evidence.

## M2 — language lineage and mixed projects

- Inventory historical dialects and source formats, including TempleCode,
  JAMES III and Rust TW BASIC, without changing current classic semantics.
- Build a reference corpus and compatibility importer before engine integration.
- Explore a deliberate typed module/interoperability boundary rather than
  silently sharing arbitrary execution state. Preserve original project files.

Exit: opt-in compatibility mode with clear diagnostics and independent
reference comparison; no existing interpreter regressions.

## M3 — developer workspace

- Project-level diagnostics and symbols, search, previewable refactoring,
  language comparison and configurable build/run/test profiles.
- Explicit executable output locations, compiler discovery, dependency reporting
  and source-mapped debugging.
- Responsive desktop-first layout, keyboard navigation, useful status feedback,
  and optional learning workspace. Avoid clutter and misleading actions.

Exit: acceptance scenarios for editing, building, running, debugging and
refactoring; existing accessibility, session and layout checks remain green.

## M4 — toolchains, profiling and extensions

- Distinguish real Studio 20 compiler frontends, external toolchain adapters
  and existing player export. Consider C/C++, Rust, Pascal, COBOL and Fortran
  adapters where installed and verified.
- Add observable profiling, source/line data, deterministic analysis and
  versioned opt-in extensions using explicit capability boundaries.
- Evaluate selected historical hardware simulation ideas independently;
  avoid reintroducing legacy remote or hardware operations by default.

Exit: tested adapters, bounded processes, clear failures, no implicit network,
device access or executable launch, and independent extension qualification.

## M5 — qualification and distribution

- Independent application/package identities, macOS, Linux and Windows checks,
  migration only by explicit consent, distribution/runtime licensing review.
- Verify installed executables and dependencies on clean supported hosts.
- Record remaining constraints, publish documentation and artifacts only under
  separate approval. No change to Time Warp release policy.

Exit: evidence-backed release candidate, independent packaging review and
owner authorization. No version tag or published installer before approval.

## Aider assignment protocol

Each task has a bounded worktree, inputs, allowed files, acceptance tests,
and a review checkpoint. Aider is a local development assistant, not a
GitHub account. Issue labels track work handed to Aider; only reviewed
commits may enter the development baseline. No automated publication,
credentials, arbitrary external tooling or unreviewed history rewriting.
