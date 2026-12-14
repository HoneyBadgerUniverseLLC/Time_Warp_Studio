# Studio 34 release readiness

> **Historical record.** This page is the Studio 34 candidate record. The Studio 35
> candidate and its evidence are in
> [ULTIMATE-ACCEPTANCE.md](docs/maintainer/studio-35/ULTIMATE-ACCEPTANCE.md).

Status as of December 13, 2026: GitHub release candidate, not released.
The candidate VERSION is 34.0.0. At preparation, 33.0.0 was the latest published release.

## Implemented

- Offline, rule-based Code Assistant: analysis, explanations and suggestions.
- Optional Learning dashboard: points, badges and verified challenges.
- New from Template using the existing snippet catalogue.
- Essentials, Developer and Learning workspace presets, with per-preset layout memory and safe reset.
- Isolated settings when TIME_WARP_DATA_DIR is set.

## Development-host evidence

The following results were rechecked on December 12, 2026, on the
Apple Silicon macOS development host, after correcting the two UI sizing
contracts and the serial test fixture. They are not Linux or release CI results.

| Check | Result |
| --- | --- |
| Native Release build | Passed |
| CTest | All 26 suites passed |
| Example smoke gate | 67 programs passed |
| Command and REPL matrices | 535 rows each passed |
| Golden corpus | 432 agreed, 12 documented divergences; Scheme 168 agreed, 24 documented divergences; no unexpected differences |
| Curriculum | 20 lessons, 60 checkpoints |
| Documentation and structure gates | Passed |

The Lessons panel now honours its minimum width, and the toolbar minimum
height is restored after theme polishing. The serial test grants only its
own pseudo-terminal through the existing exact-path opt-in before the port
policy is cached. Production permissions are unchanged. Both formerly
failing suites passed, including 76 media assertions. The complete Release
build and CTest run passed, followed by smoke, command-matrix, repl-matrix,
golden-check, teach-check, lint-md, doc-links, doc-claims, tree-check,
registry-check and structure-check. The earlier failures remain recorded in
the historical UI refinement report.

## Before release

- [ ] Owner acceptance of all three presets, restored tools and upgrade behavior.
- [ ] Real Linux desktop tests on x86-64 and ARM64.
- [x] Resolve or document the outstanding host assertions with evidence.
- [x] Candidate CI, including native Release/Debug, ASan, UBSan, security, documentation and WebAssembly build (b8a1231, all applicable checks passed).
- [ ] Release packaging-only qualification on x86-64 and ARM64 (no publication).
- [ ] Independently install and smoke-test distribution artifacts.
- [x] Update VERSION and release history after owner approval.
- [ ] Publish the qualified release.

The older 32.0.0 transition record remains in Git history and the
[migration documents](docs/migration/VERIFICATION_REPORT.md).
See [release procedure](docs/maintainer/release.md) for the release gates.
