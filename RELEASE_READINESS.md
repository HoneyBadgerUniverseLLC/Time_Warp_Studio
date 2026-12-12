# Studio 34 release readiness

Status as of December 12, 2026: local development candidate, not released.
The candidate VERSION is 34.0.0. At preparation, 33.0.0 was the latest published release.

## Implemented

- Offline, rule-based Code Assistant: analysis, explanations and suggestions.
- Optional Learning dashboard: points, badges and verified challenges.
- New from Template using the existing snippet catalogue.
- Essentials, Developer and Learning workspace presets, with per-preset layout memory and safe reset.
- Isolated settings when TIME_WARP_DATA_DIR is set.

## Development-host evidence

The following results were recorded at development commit 7231067 on the
Apple Silicon macOS development host. They are not Linux or release CI results.

| Check | Result |
| --- | --- |
| Native Release build | Passed |
| CTest | 24 of 26 suites passed |
| Example smoke gate | 67 programs passed |
| Command and REPL matrices | 535 rows each passed |
| Golden corpus | 432 agreed, 12 documented divergences; Scheme 168 agreed, 24 documented divergences; no unexpected differences |
| Curriculum | 20 lessons, 60 checkpoints |
| Documentation and structure gates | Passed at that revision |

Two UI layout assertions and three serial-port assertions failed on this host
at baseline and remain unresolved. See the [UI refinement report](docs/maintainer/studio-34-ui-refinement.md) for details.

## Before release

- [ ] Owner acceptance of all three presets, restored tools and upgrade behavior.
- [ ] Real Linux desktop tests on x86-64 and ARM64.
- [ ] Resolve or document the outstanding host assertions with evidence.
- [ ] Full release CI, sanitizer builds and WebAssembly verification.
- [ ] Independently install and smoke-test distribution artifacts.
- [x] Update VERSION and release history after owner approval.
- [ ] Publish the qualified release.

The older 32.0.0 transition record remains in Git history and the
[migration documents](docs/migration/VERIFICATION_REPORT.md).
See [release procedure](docs/maintainer/release.md) for the release gates.
