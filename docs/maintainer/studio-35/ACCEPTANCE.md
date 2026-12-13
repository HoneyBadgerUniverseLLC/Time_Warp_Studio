# Studio 35 acceptance ledger

All gates start pending. The agent must replace a pending entry with
commit, platform, command, result and evidence before claiming completion.

| Gate | Status | Evidence |
| --- | --- | --- |
| Released v34 baseline reconciled | Pending | Candidate only at kickoff |
| Baseline build and tests reproduced | Pending | |
| Ten language showcase journeys | Pending | |
| Existing project and settings upgrade | Pending | |
| Save, undo, crash recovery and data integrity | Pending | |
| Three workspace presets and layout reset | Pending | |
| Keyboard, scaling, contrast and dialog polish | Pending | |
| Assistant, lessons, templates and debugger | Pending | |
| Security and privacy review | Pending | |
| Release/debug and sanitizers | Pending | |
| Corpus, smoke, command/REPL and curriculum | Pending | |
| Performance on modest hardware vs v34 | Pending | |
| Documentation and verified heritage | Pending | |
| Real Linux x86-64 desktop | Pending | |
| Real Linux ARM64 desktop | Pending | |
| WASM browser smoke | Pending | |
| Package install, launch, checksums and provenance | Pending | |
| Owner acceptance and release approval | Pending | |
| Public release and maintenance handoff | Pending | |

## Defect register

Record ID, priority, source location, reproducible steps, expected and actual
behavior, proposed minimum change, regression test, commit and status.
Do not mark an item fixed without running the relevant test. P0/P1 defects
block release; P2 must be resolved or explicitly accepted by the owner.
