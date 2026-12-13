# Feature parity ledger

This page is the standing record for Studio 34 development: each user-facing
capability that existed in a historical Time Warp edition is named here with the
evidence for it, the native equivalent if one exists, and a decision. It is a
gate, not a history: the [history](../project/history.md) records what shipped
when, and the [historical source inventory](historical-source-inventory.md)
records where the originals live and what they contain. A capability that is not
on this page has no recorded decision, which is the failure this page exists to
prevent.

The decisions are four words:

- **Retain** — the native product already has a tested equivalent; nothing to do.
- **Restore** — a user-facing gap worth closing in native; milestone and status
  named.
- **Retire** — deliberately not restored, with the reason recorded.
- **Defer** — worth keeping on the backlog, not scheduled for this release.

Status is one of `evidence`, `planned`, `in progress`, `done`, or `blocked`. The
acceptance test names the gate or fixture that proves the decision, because a
row without one is a claim the gates cannot check.

---

## Baseline, recorded 2026-12-12

Recorded on the development host before any Studio 34 feature work, with an
isolated `TIME_WARP_DATA_DIR` profile so no real learner data was touched.

| What | Reading |
| --- | --- |
| HEAD | `b2f49378daa258d96930577426b9d24fc7f2b533` on `development/studio-34` |
| VERSION | `33.0.0` (unchanged; 34.0.0 is not decided) |
| Host | macOS 27.3, Apple Silicon; AppleClang 21.0.0, CMake 4.1.0, Qt 6.9.0, Ninja 1.13.1 |
| Build | `cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release` then `cmake --build native/build -j`, clean |

The Mac is a development host, not a production target. Its linker cannot see the
`AGL` framework that Qt 6.9 requests and that the CommandLineTools SDK no longer
ships, so the local configure passes a `CMAKE_PROJECT_INCLUDE` that defines
`WrapOpenGL::WrapOpenGL` against `OpenGL::GL` before Qt is found. That workaround
is a build host fix, not a tree change, and is recorded here rather than left
implicit.

| Gate | Result on the development host |
| --- | --- |
| `ctest --test-dir native/build` | 22 of 24 suites pass at the baseline. `ui_layout_tests` fails a toolbar minimum-height assertion and a LessonPanel minimum-width assertion, and `media_tests` fails three serial-port assertions; all are Linux-oriented checks, recorded as host-only failures |
| `make smoke` | 67 example programs ran |
| `make command-matrix` | all 535 command rows behaved |
| `make repl-matrix` | all 535 rows behaved through the REPL |
| `make golden-check` | 432 language + 168 Scheme agreed, 0 differed, 36 documented divergences |
| `make teach-check` | 20 lessons, 60 checkpoints |
| `make doc-links doc-claims lint-md registry-check structure-check` | pass |
| `make tree-check` | failed before this ledger: the Classic edition's 77 Python files had no exemption. The gate now skips `editions/` |

Measured baselines, to set performance budgets from rather than invent them:

| Measurement | Value |
| --- | --- |
| `time_warp_ide` cold start (offscreen platform) | about 2 s to a live event loop |
| `time_warp_ide` resident set | about 72 MB after start |
| `time_warp_check` per program | about 10 ms, about 11 MB resident |

The Linux figures that matter for the shipped package — real desktop cold start,
RSS on the Dell Core 2 Duo, and ARM64 — are to be established on the authorised
Linux workspace; the Mac numbers above are host-relative.

---

## The ledger

### Code assistance

| Feature | Origin / ref | Evidence | Current equivalent | Decision | Rationale | License | Acceptance test | Status |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Analyze Code | v1.0.0 `features/ai_assistant.py`, `PilotAnalyzer`/`BasicAnalyzer`/`LogoAnalyzer` | deterministic per-language issue detectors; owner confirmed the action runs | none in native; lint and formatter exist but no diagnostic explainer | Restore, milestone B | the historical feature is deterministic and offline, which matches the product | MIT (v1.x tree); verify before reuse | `assistant_tests`: valid source clean, structural error located | done |
| Explain Code | v1.0.0 `AICodeAssistant.explain_code` | line-by-line natural-language notes for PILOT/BASIC/Logo | none in native | Restore, milestone B | turns a running program into a reading of it without executing it | as above | `assistant_tests`: known line explained, unknown line marked | done |
| Explain Error | v1.0.0 `get_help_for_error`; v14.0.0 `LocalAIAssistant.explain_error` | keyed error help by language | console shows engine errors, no explanation | Restore, milestone B | a learner needs the error decoded, not repeated | as above | `assistant_tests`: known message decoded, fallback honest | done |
| Suggest Improvement | v1.0.0 `suggest_refactoring`/`get_suggestions`; v14.0.0 `RefactoringEngine.suggest` | previews with a reason and a location | none in native | Restore, milestone B | suggestions are previews, never silent edits | as above | `assistant_tests`: typo preview, read-only, panel Apply | done |
| Online / remote assistant | v14.0.0 `RemoteAIAssistant` | network module, unqualified | none | Retire | the product is entirely offline; no telemetry or external AI | n/a | `make tree-check` keeps it out | evidence |

### Learning mode

| Feature | Origin / ref | Evidence | Current equivalent | Decision | Rationale | License | Acceptance test | Status |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| XP, badges, achievements | v1.0.0 `features/gamification.py` (22 achievements) | dataclasses and unlock logic, unqualified at runtime | `ProgressStore` records lesson progress only | Restore, milestone C | credit only for verified accomplishments, never clicks or streaks | MIT (v1.x tree); verify | `learning_tests`: duplicate credit, reset, recovery, isolation | done |
| Coding challenges | v1.0.0 `initialize_challenges` (calculator, greeting, square, star, countdown, golf) | challenge dataclasses with test cases | lesson checkpoints already verify programs | Restore, milestone C | adapt the challenges to current syntax and the verifier | as above | `learning_tests`: every solution passes, every starter fails | done |
| Tutorial system | v1.0.0 `features/tutorial_system.py` | step lists and saved progress | lessons, curriculum and `time_warp_teach` | Retain | the native curriculum is the tested replacement | n/a | `make teach-check` | evidence |
| Daily challenges | v1.0.0 `initialize_daily_challenges` | rotating pool | none | Defer | not evidenced as useful; scheduled only if a later pass shows demand | as above | — | evidence |
| Leaderboard / social | v1.0.0 `get_leaderboard` | ranking output | none | Retire | learner privacy: no online rankings or shared identifiers | n/a | — | evidence |
| Local learner summary | v14.0.0 `learning_analytics.py` | concept mastery and error patterns | classroom and progress data | Restore, milestone C | the Learning page is the evidenced summary; analytics beyond it is speculative | AGPLv3 (v14 tree) | `learning_tests` | done |

### Developer workflow

| Feature | Origin / ref | Evidence | Current equivalent | Decision | Rationale | License | Acceptance test | Status |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Code auditor | v14.0.0 `code_auditor.py` | security/perf/maintainability report classes | native lint is the build; no audit panel | Retire | a "security" report over an in-process interpreter would be theatre; the safety boundaries are in the engines | AGPLv3 (v14 tree) | — | evidence |
| Refactoring engine | v14.0.0 `refactoring.py` | suggestion types and smells | formatter, completion, lint | Defer | covered by milestone B suggestions; deeper refactors need a decision about preview mechanics | as above | — | evidence |
| Project templates | v14.0.0 `project_templates.py` | template library dataclasses | none in native | Restore, milestone D | an evidenced gap: a new program should start from a skeleton, not a blank file | as above | `ui_layout_tests` (menu wired); the picker and resolver are the snippet suite's | done |
| Language comparator | v14.0.0 `language_comparator.py` | side-by-side execution pairs | none in native | Defer, milestone D | safe cross-language example comparison only, after templates; no evidenced demand yet | as above | — | evidence |
| Reference search | v14.0.0 `reference_search.py` | offline docs/examples index | Reference panel and Help browser | Retain | the native Reference panel is the tested replacement | n/a | `help_browser_tests` | evidence |
| Theme editor | v14.0.0 `theme_editor.py` | theme mutation UI | 35 themes as data, no editor | Retire | a theme is a palette record, edited as data; a live editor invites a stylesheet back | n/a | `ui_layout_tests` pins the table | evidence |
| Plugin system / marketplace / cloud / collaboration | v14.0.0 `plugin_system.py` and neighbours | module presence only | none | Retire | abandoned stubs; the automation API is the sanctioned extension point | n/a | `make tree-check` | evidence |

### Editions kept separate

| Edition | Evidence | Decision | License |
| --- | --- | --- | --- |
| Classic 1.7.1 | `editions/classic/`, independent Tkinter package | Retain as its own package; share fixtures and examples only, never engines | MIT |
| Time Warp 2000 | native C++98 BASIC/PILOT/Logo legacy edition, referenced in the historical review | Keep separate | to verify |
| Super-PILOT and the Rust IDE trees | `/Volumes/Neptune` snapshots, 0.1.0–3.0.0 | Keep separate; documentation claims unqualified | to verify |
| Kestrel family and COSMAC VIP | separate repositories | Keep separate | — |

---

## Backlog

The backlog is this table's `planned` rows, worked in milestone order. It is
updated after every milestone, so a row that says `planned` here and is `done`
in the milestone report is an inconsistency to fix.

| Milestone | Rows |
| --- | --- |
| B — offline Code Assistant | Analyze Code, Explain Code, Explain Error, Suggest Improvement |
| C — optional Learning Mode | XP/badges/achievements, coding challenges |
| D — justified workflow | project templates, then language comparator |
| UI refinement | the one-IDE three-preset workspace (Essentials, Developer, Learning), recorded in [studio-34-ui-refinement.md](studio-34-ui-refinement.md) |
