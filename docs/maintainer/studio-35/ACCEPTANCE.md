# Studio 35 acceptance ledger

All gates start pending. The agent must replace a pending entry with
commit, platform, command, result and evidence before claiming completion.

| Gate | Status | Evidence |
| --- | --- | --- |
| Released v34 baseline reconciled | Pending | Candidate only at kickoff |
| Baseline build and tests reproduced | Done | See [AUDIT.md](AUDIT.md): Release build, all 26 suites and every `test-all` gate reproduced on the development host (macOS 27.3, M5 Max, AppleClang 21.0.0, CMake 4.1.0, Qt 6.9.0, Ninja 1.13.1). Commit: A1 audit commit, `development/studio-35`. |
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

### A1 findings

No P0 or P1 defect reproduced at the baseline.

**A1-01 — `--no-svg` smoke recipe is stale.**
Priority P2. Source: [testing.md](../testing.md), the API and terminal tools
section. Reproduction: build, then
`TIME_WARP_SKIP_BUILD=1 ./twc Examples/basic/hello.bas -o /tmp/hello` followed by
`/tmp/hello --no-svg`. Expected: the recipe runs the generated artifact and
exits cleanly. Actual: `Time Warp Player: Unknown option 'no-svg'.`, exit 1; the
player accepts only `--help`, `--version`, `--screenshot <path>` and `--size
<WxH>`. Proposed minimum change: replace `/tmp/hello --no-svg` with
`/tmp/hello --screenshot /tmp/hello.png --size 640x480` (works offscreen, exit
0). Regression test: the recipe is prose, so the acceptance is that the corrected
recipe executes cleanly and `make doc-links doc-claims lint-md` still pass.
Status: open, fix in A2.

**A1-02 — Security supported-versions table omits 33.x.**
Priority P2. Source: [SECURITY.md](../../../SECURITY.md), Supported versions.
Reproduction: read the table. Expected: the table names the currently supported
line, which is 33.x (latest published release; the candidate is 34.0.0).
Actual: the table lists 32.x as supported and 31.x and earlier as not,
omitting 33.x. Proposed minimum change: update the table to 33.x and 34.x, and
carry it forward to 35.x at release. Regression test: the table is prose, so the
acceptance is that the supported line matches the latest published release.
Status: open, fix in A2.
