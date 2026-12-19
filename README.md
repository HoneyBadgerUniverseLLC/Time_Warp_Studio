# TransWarp Studio

![Development version](https://img.shields.io/badge/Version-0.1.0-orange)

TransWarp Studio is the next-generation development environment from Honey Badger
Universe LLC, building on the entire JAMES IDE, TempleCode, Super-PILOT and Time
Warp lineage. It is intended as a potential successor to Time Warp Studio, not
another maintenance release.

**Development status:** experimental source baseline, not a release. The native
Studio 35.1 foundation passed all 28 inherited regression suites on macOS ARM64.
Other platforms and independent packaging still need qualification.

## What works today

- Ten native language engines: BASIC, PILOT, Logo, COMAL, FOCAL, APL, Scheme,
  REXX, Smalltalk and Forth.
- Editor, project documents, debugger, REPL, lessons, notebooks, graphics,
  sound, SQLite, deterministic local analysis and optional consent-based AI.
- Separate application profile and read-only project inspection.
- Existing player export, which embeds a program in an executable containing
  its runtime; this is not native language code generation.

## What we are building

- Genuine compilers that generate independently runnable executables, beginning
  with a strictly validated BASIC subset, then PILOT, Logo and broader coverage.
- TempleCode compatibility and deliberate multi-language project workflows.
- Project-wide diagnostics, build configurations, refactoring, profiling and
  source-mapped debugging.
- Toolchain discovery and optional external compilers; portable artifacts,
  explicit dependencies and independent qualification.
- A polished, uncluttered desktop-first workspace with learning tools and
  local-first execution. AI remains optional.

See the [development roadmap](docs/maintainer/TRANSWARP.md), the
[lineage and compiler program](docs/maintainer/LINEAGE-AND-COMPILERS.md) and
[delivery milestones](docs/maintainer/DELIVERY-MILESTONES.md). The
[documentation index](docs/INDEX.md) includes inherited Studio references;
not every inherited installation or packaging instruction applies to TransWarp.

## Development

An existing C++20 and Qt 6 toolchain is required for the inherited native IDE.
Build from a dedicated checkout and use a separate development profile.

```sh
cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --parallel
QT_QPA_PLATFORM=offscreen ctest --test-dir native/build --output-on-failure
```

No installer, package, deploy or release workflow is authorized yet. Snap
packaging and an automatic update check are not implemented. The
[Time Warp Studio repository](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio)
remains independent and existing installations are not automatically migrated.

## Licensing

Original Studio code retains AGPL-3.0-only; earlier grants, Classic code and
third-party terms remain in force. See [LICENSE](LICENSE) and
[NOTICE-HB.md](NOTICE-HB.md). Compiler runtime and output distribution terms
must be reviewed before distribution; no claim is made that inherited
licensing terms automatically apply to a user's source code.
