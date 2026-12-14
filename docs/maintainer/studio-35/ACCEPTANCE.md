# Studio 35 acceptance ledger

All gates start pending. The agent must replace a pending entry with
commit, platform, command, result and evidence before claiming completion.

| Gate | Status | Evidence |
| --- | --- | --- |
| Released v34 baseline reconciled | Pending | v34 is still unreleased (latest published release is 33.0.0); `origin/development/studio-34` has no commits beyond the `a37f43a` candidate, so there are no released v34 fixes to integrate yet. |
| Baseline build and tests reproduced | Done | See [AUDIT.md](AUDIT.md): Release build, all 26 suites and every `test-all` gate reproduced on the development host (macOS 27.3, M5 Max, AppleClang 21.0.0, CMake 4.1.0, Qt 6.9.0, Ninja 1.13.1). Commit `980d86a`, `development/studio-35`. |
| Ten language showcase journeys | Done | One tutorial per language (`docs/languages/tutorials/`), one reference section per language (`docs/languages/reference.md`), and one showcase example per language — `basic/star_patrol.bas`, `logo/mandala.logo`, `pilot/math_drill.pilot`, `focal/numerics.foc`, `apl/sensor_readings.apl`, `forth/turtle.fs`, `scheme/recursion.scm`, `comal/procedures.comal`, `rexx/log_analysis.rexx`, `smalltalk/shapes.st`. All run through `make smoke` or `lang_tests`. |
| Existing project and settings upgrade | Pending | |
| Save, undo, crash recovery and data integrity | Pending | |
| Three workspace presets and layout reset | Done | `ui_layout_tests` covers the fresh Essentials default, per-preset memory, reveal, reset safety and invalid-value fallback; the three presets render at 900x600 and 1400x900 in [A3 screenshots](A3.md). Offscreen host evidence; real desktop is the Linux gate. |
| Keyboard, scaling, contrast and dialog polish | Pending | Shortcut collisions fixed (see A3-01, A3-02) and the toolbar renders at 900 px with no clipping; keyboard-only use, contrast ratios, the text ladder and focus order need a real Linux desktop. |
| Assistant, lessons, templates and debugger | Done | Suites `assistant_tests`, `lessons_tests`, `classroom_tests`, `ui_layout_tests`, `ui_document_tests`, `editor_services_tests`, `debug_tests`, `debugger_runner_tests` pass; API smokes verified breakpoint/step/rewind for BASIC and Logo, Scheme breakpoints with its documented rewind refusal, and Smalltalk breakpoints on assignments after commit `8538737`. Commit `8538737` (fix) and `1e7a349` (docs), `development/studio-35`. |
| Security and privacy review | Pending | |
| Release/debug and sanitizers | Done on host | Release, Debug, AddressSanitizer and UndefinedBehaviorSanitizer trees each pass all 26 suites with no finding. Linux CI sanitizers are the release gate. |
| Corpus, smoke, command/REPL and curriculum | Done | `make test-all` passes: 26 suites, 67 examples, 535 command rows and 535 REPL rows, 636 corpus programs (36 documented divergences), 20 lessons and 60 checkpoints. |
| Performance on modest hardware vs v34 | Pending | Host figures unchanged from A1 (IDE about 0.2 s to a frame, about 81 MB; `time_warp_check` about 10 ms, about 12 MB). Modest-hardware comparison is a Linux task. |
| Documentation and verified heritage | Done | Ten tutorials and reference sections, the history archive, the migration reports, the feature-parity ledger and the historical source inventory all present and `doc-links`, `doc-claims` and `lint-md` clean. The independent Classic edition under `editions/` is intact and exempt from `tree-check`. |
| Real Linux x86-64 desktop | Pending | |
| Real Linux ARM64 desktop | Pending | |
| WASM browser smoke | Pending | CI browser build passed (workflow run `49132574721`); an interactive smoke in a browser is an owner/Linux task. |
| Package install, launch, checksums and provenance | Pending | Nonpublishing candidate workflow `49132127277` on `development/studio-35` (version 35.0.0) completed with every job green: verify, x86-64, ARM64, Flatpak and the container image; the release job was skipped, no release or image was published, and the artifacts (`linux-artifact-x86_64`, `linux-artifact-arm64`, the Flatpak) are retained. Independent install, launch and checksum verification is a Linux task. |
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
Status: fixed, commit `1e7a349`.

**A1-02 — Security supported-versions table omits 33.x.**
Priority P2. Source: [SECURITY.md](../../../SECURITY.md), Supported versions.
Reproduction: read the table. Expected: the table names the currently supported
line, which is 33.x (latest published release; the candidate is 34.0.0).
Actual: the table lists 32.x as supported and 31.x and earlier as not,
omitting 33.x. Proposed minimum change: update the table to 33.x and 34.x, and
carry it forward to 35.x at release. Regression test: the table is prose, so the
acceptance is that the supported line matches the latest published release.
Status: fixed, commit `1e7a349`.

### A2 findings

**A1-03 — Smalltalk breakpoint on an assignment line is silently skipped.**
Priority P1. Source: [smalltalk.cpp](../../../native/src/lang/smalltalk.cpp),
`evaluate` and the parser. Reproduction: start a debug session on
`x := 1.\nx := 2.\nx := 3.\n` with a breakpoint on the second source line and a
non-zero history; the run finishes without pausing. Expected: the breakpoint
pauses before `x := 2.` runs, and a step lands on `x := 3.`. Actual: the driver
offered pause points only at chunk boundaries and message sends, so a bare
assignment line was never stopped at. Minimum change: record the assignment's
source line in the parser and pause before it in the evaluator, exactly as a
send does. Regression test: `test_smalltalk_stops_at_an_assignment` in
`lang_tests`, which fails without the change. Status: fixed, commit `8538737`;
all 26 suites and every program and documentation gate pass.

Smalltalk and Scheme reverse execution remain the documented limitations the
[roadmap](../roadmap.md) and [enhancement report](../enhancement-report.md) name:
Smalltalk has no checkpoint and Scheme's state is not a value. The debugger
verification above confirms each answers `unmoved` with its documented error
rather than moving the run.

### A3 findings

**A3-01 — Explain Code and the project panel shared Ctrl+Shift+E.**
Priority P2. Source: [main_window_menus.cpp](../../../native/src/ui/main_window_menus.cpp).
Two actions on one shortcut, so only one fired and the other was unreachable
from the keyboard; the [shortcuts table](../../user/the-ide.md) listed both.
Minimum change: Explain Code now takes `Ctrl+Shift+D`; the project panel keeps
`Ctrl+Shift+E` (its documented file-explorer key). Regression test:
`test_assistant_and_project_panel_shortcuts_do_not_collide`. Status: fixed.

**A3-02 — Suggest Improvement shared Ctrl+Shift+S with Save As.**
Priority P2. Source: [main_window_menus.cpp](../../../native/src/ui/main_window_menus.cpp).
`QKeySequence::SaveAs` is Ctrl+Shift+S on every desktop, so the assistant's key
shadowed a standard file action. Minimum change: Suggest Improvement now takes
`Ctrl+Shift+R`; the docs were corrected. Regression test: the same collision
test asserts the two keys differ. Status: fixed.

### December 13 candidate verification

On the Debian 13.8 x86-64 Dell, both downloaded archives from run
49132127277 matched GitHub's SHA-256 digests. The five individual checksums
passed. The Debian package installed in a separate dpkg root with dependency
checks overridden there. A host APT simulation found no missing dependencies.
The installed IDE, tarball and AppImage reported 35.0.0 and rendered a
1024×768 BASIC run on X11. The host installation stayed at 33.0.0.
A normal 35 launch on Xvfb restored sample.bas from a 34 test profile,
retained recent files and theme, and closed cleanly. The source hash matched.
The isolated Flatpak installed and rendered offscreen. Its binary reported
35.0.0 but its metadata still listed 33.0.0. RPM execution remains untested.

A separate screenshot run cleared the profile's open file list. The follow-up
isolates render settings. On the Mac an explicit 1024×768 capture at 150%
left a seeded session INI byte-identical. All 26 suites passed at 100%, 125%,
150% and 200% after correcting physical-pixel capture and the splitter test.
The document suite now checks recovery after an abrupt process exit following
autosave, including original file preservation. This does not cover an
interrupted disk write. Recheck the replacement packages and Flatpak listing
before sign-off. Multi-file project migration and ARM64 desktop remain open.
