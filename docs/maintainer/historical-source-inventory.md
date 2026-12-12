# Historical source inventory

This page records where the historical Time Warp source lives, what it contains,
and what was verified. It is the evidence behind the
[feature parity ledger](feature-parity-ledger.md). Nothing here merges a
historical engine into the native product; the editions stay separate, and the
native tree builds, tests and checks without any of them.

The historical media are external to this repository and are read, never edited.
They are named as the locations they were read from; those paths are not in this
tree and are not claims the documentation gates can resolve.

## Original Python IDE, v1.0.0

Location: `/Volumes/Neptune/Documents/Time_Warp-1.0.0/` (its own Git repository,
one commit, `77b8b30`). Interactive confirmation by the owner covers startup and
Analyze Code; every other feature is unqualified until tested.

| File | SHA-256 | Contents |
| --- | --- | --- |
| `TimeWarp.py` | `ed57f96188f7138305d688a9b843d29ff41c6e08b80860c5b9bbeab3af02dbfd` | the Tkinter application and feature wiring |
| `features/ai_assistant.py` | `122b1026b12472d66cb242caf06c446152307d2394d3748bbb31dff8387ed022` | deterministic PILOT/BASIC/Logo analyzers, explanations, suggestions |
| `features/gamification.py` | `4487cbbaea5ad47bcb7c4af37fdb864299e5b2c309138176865439827893e7ef` | XP, 22 achievements, challenges, daily activities |
| `features/tutorial_system.py` | `585296d612ae95d54322535520e224a7bcd0b3c66be50fbb09833e9801222956` | tutorial steps, validation and saved progress |

The 1.0.0 tree has no root license file. The v1.1 tree in the next row carries a
docs/LICENSE file (MIT, copyright 2024 TimeWarp IDE Development Team), so the
v1.x line is treated as MIT for planning and verified before any source is
reused.

## JAMES IDE and the v1.x tags

Location: `/Volumes/Neptune/Documents/Time_Warp/` (its own Git repository).
Tags `v1.2.0` and `v1.3.0` point at the same commit `b82a9fe`, so they are one
tree with two names, not two releases.

| Object | What it is |
| --- | --- |
| `1dae3a1` | 2025-10-08 "Initial commit: JAMES IDE with enhanced theme system" — `JAMES.py` and a theme module |
| `dab3450` | 2025-10-13 "timewarp v1.1 - Verified release with TW BASIC, TW PILOT, and TW Logo support" |
| `v1.2.0`, `v1.3.0` | both resolve to `b82a9fe` |

Another snapshot, `/Volumes/Neptune/Temple/Time_Warp-IDE-v1.1/Time_Warp.py`
(SHA-256 `41e684a45c8d62226712ec3df517af7db1325d8d85d7e81d74851f5c68bc4820`),
says 1.0.0 in its packaging metadata, so it is qualified independently of the
tag it was filed under.

## Rust editions and Super-PILOT

| Location | Version | What it is |
| --- | --- | --- |
| `/Volumes/Neptune/Documents/Time Warp/Time_Warp_Rust` | 0.1.0 | `src/main.rs`, 569 lines, eframe/egui |
| `/Volumes/Neptune/Documents/TW/Time_Warp_II` | 2.0.0 | structured parser, tokenizer, AST and interpreter |
| `/Volumes/Neptune/Documents/TW` | 3.0.0 | Super-PILOT root, with a user guide and platform trees |
| `/Volumes/Neptune/Documents/Super-PILOT` | — | release notes and six platform trees; documentation claims need functional verification |

## The 13.0.0 PySide6 snapshot

Location: `/Volumes/M-Space/Time_Warp_Studio`. Python `time_warp` package under
`Platforms/Python/`, version 13.0.0, the immediate ancestor of the code the
native port replaced. Its `features/` directory matches the v14.0.0 module list
in kind, which is why the ledger decides on the v14.0.0 set.

## v14.0.0 and the removal commit

In this repository's history: tag `v14.0.0` (`2bcd14ce`) holds the Python
feature modules; commit `530ffbc` (2026-10-15, "refactor: align Studio codebase
and docs with current capabilities") removed the obsolete ones. The ledger
decides on the modules the assignment names: assistant, auditor, refactoring,
language comparator, reference search, templates, theme editor and learning
analytics.

## Metadata notes

- `v1.2.0`, `v1.3.0` and `v2.0.0` through `v4.0.0` all resolve to `b82a9fe` in
  the `/Volumes/Neptune/Documents/Time_Warp` repository: six tag names, one tree.
- Duplicates exist under `/Volumes/Neptune/Documents/daddy` and
  `/Volumes/M-Space`, including zip and tar copies; this inventory is a listing,
  not a forensic disk scan, so untagged commits and archive internals still need
  targeted deduplication.
- Licenses are verified only where stated; third-party components bundled in the
  historical trees need separate checks before any reuse.

## What was not run

No historical binary, network-enabled module or untrusted archive was executed.
The historical trees were read as source and metadata only, and any runtime
qualification that a later milestone needs is done in an isolated worktree with
a synthetic profile, never against the originals.
