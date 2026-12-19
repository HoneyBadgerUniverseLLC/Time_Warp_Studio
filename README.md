# Time Warp Studio 20

![Time Warp Studio](hb-classic-banner.svg)

Time Warp Studio is a local-first integrated development environment from Honey Badger Universe LLC. It brings the expressive simplicity of classic programming languages into a contemporary workspace for writing, running, debugging and learning from real programs.

![Development version](https://img.shields.io/badge/Version-20.0.0-orange)

[Published release: 35.0.0](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/releases/tag/v35.0.0).

[Development direction](docs/maintainer/TRANSWARP.md) | [Compiler program](docs/maintainer/LINEAGE-AND-COMPILERS.md) | [Delivery milestones](docs/maintainer/DELIVERY-MILESTONES.md) | [Documentation](docs/INDEX.md)

## What Time Warp Studio is

The desktop application is written in C++20 with Qt 6. Ten built-in interpreters support BASIC, Logo, PILOT, FOCAL, APL, Forth, Scheme, COMAL, REXX and Smalltalk. No separate language runtime is required to use those interpreters.

The editor, debugger, project tools, interactive console, turtle graphics, sound, SQLite, examples and lessons work together in one environment. Workspace presets let users choose a straightforward editor, a more complete development workspace or a learning-oriented layout.

The Studio is not a virtual-computer emulator. Previously integrated computer systems have their own projects, documented in the [migration guide](docs/maintainer/migration.md). Programming language engines and their graphics and sound capabilities remain part of Studio.

## Studio 20

Studio 20 includes development work in the following areas:

- Native compilation that produces independently runnable executables without embedding the interpreter.
- Project-wide diagnostics, configurable build and run workflows, and clearer debugging tools.
- Compatibility research across historical language dialects and separately qualified support for additional compiler toolchains.
- A desktop-first workspace that stays approachable for learners and useful for experienced developers.

The native compiler experiments currently support bounded BASIC integer expressions, statements and numbered control flow, PILOT literal text, forward jumps and bounded numeric computation/substitution, REXX literal `SAY` statements, bounded numeric variables and arithmetic, Forth integer stack operations, multiplication and nonrecursive word definitions, Logo integer variables, arithmetic and word output, FOCAL numbered literal text and bounded integer arithmetic output, COMAL numbered text, integer assignments and arithmetic, APL scalar and vector arithmetic, Smalltalk transcript and bounded integer message output, and Scheme literal display, bounded numeric bindings and arithmetic. These frontends emit C, which a host compiler turns into native executables. The desktop Run menu offers **Build Native Executable** and **Build and Run Native** for all ten documented compiler subsets, using a local C toolchain. Builds use the current editor contents and require a new executable path. Ordinary Run uses the interpreter. The existing player export instead contains the source program and its interpreter runtime.

The macOS ARM64 native-build acceptance suite verifies Build and Build & Run across all ten languages. The compiler frontends passed 329 tests and 270 exact interpreter-versus-native output comparisons within their documented subsets. These are subset-level results, not full language qualification. See the [native compiler qualification checklist](docs/maintainer/NATIVE-COMPILER-QUALIFICATION.md) for acceptance criteria and remaining dialect coverage.

## Local-first by design

The offline Code Assistant analyzes programs deterministically without a network connection. The Studio does not require an account, and has no telemetry. AI is optional: the **Ask** feature can use a locally configured model or a hosted OpenAI-compatible or Anthropic service. No service is enabled by default; a hosted endpoint requires explicit consent and the interface identifies what will be sent and where. The command-line assistant uses the same configuration.

AI can suggest explanations, changes, comments and translations; it is not required to edit, run, debug or learn a language.

See the [AI assistant guide](docs/user/ai-assistant.md) and [IDE guide](docs/user/the-ide.md) for details.

## A bit of history

Time Warp Studio traces its conceptual roots to **FREDDIE PILOT**, a PILOT editor and interpreter I wrote in 1981, at age fifteen, for my father's 6502-based KIM-1. Surviving handwritten machine-code listings identify editor V3.0 (July 27, 1981) and interpreter V4.0 (August 22, 1981).

Years later, Super-PILOT and subsequent development environments explored how those ideas could work on contemporary computers. In December 2026 the handwritten listings were used to reconstruct the 1981 editor and interpreter and run them in a 6502 emulator. [HB PILOT](https://github.com/HoneyBadgerUniverseLLC/HB_PILOT) preserves the original listings, the amended 6502 edition and the modern successor.

Time Warp Studio carries forward that interest in language design and integrated programming environments. It is not a direct port of the 1981 machine code. The [original notebook photographs](https://github.com/HoneyBadgerUniverseLLC/HB_PILOT/tree/main/freddie/original/photos), [historical account](https://github.com/HoneyBadgerUniverseLLC/HB_PILOT/blob/main/docs/HISTORY.md) and [Studio release history](docs/project/history.md) document the lineage.

## Development

Build from a dedicated checkout with a C++20 compiler and Qt 6. The development profile stays separate from the published Studio editions.

```sh
cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --parallel
QT_QPA_PLATFORM=offscreen ctest --test-dir native/build --output-on-failure
```

Existing development settings and environment identifiers are retained for compatibility. No published installation is automatically migrated. No installer, package, deployment or release workflow is enabled for Studio 20 publication.

## Install

The published Studio 35.0.0 release is available for Apple Silicon macOS and Linux on x86-64 and ARM64. The browser edition runs with WebAssembly.

| Platform | Available download |
| --- | --- |
| macOS (Apple Silicon) | [Signed and notarized DMG](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/releases/download/v35.0.0/Time-Warp-Studio-35.0.0-macOS-arm64.dmg) |
| Debian, Ubuntu, Mint, Pop!_OS | `.deb` (x86-64 / ARM64) |
| Fedora, RHEL, openSUSE | `.rpm` (x86-64 / ARM64) |
| Other Linux distributions | Architecture-specific tarball; x86-64 AppImage or Flatpak where suitable |

Download from the [release page](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/releases/tag/v35.0.0), where checksums and format-specific instructions are available. The Linux packages and certain artifact names retain the earlier Time Warp Universe identifiers for compatibility. See the [getting started guide](docs/user/getting-started.md) for Linux installation and source-build instructions.

Snap packaging and an automatic update check are not available. See the [roadmap](docs/maintainer/roadmap.md).

## Related editions

[Time Warp Classic](editions/classic/README.md) is a separate, intentionally smaller Python/Tkinter edition with its own language selection. It remains available under its original [MIT license](editions/classic/LICENSE) in this tree and in the [standalone Classic repository](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Classic).

[Time Warp 2000](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_2000) is a separate native Win32 development project for Windows 2000, rather than a Windows build of the current Studio.

## Licensing

The current Studio source code is [AGPL-3.0-only](LICENSE), subject to existing grants and applicable third-party terms. The [licence history](docs/migration/LICENSE_REVIEW.md) records the earlier MIT grants and subsequent transition. Classic and other separately licensed components retain their original grants. See the [project notice](NOTICE-HB.md). Compiler-runtime and generated-artifact distribution terms require review; the existing Studio license does not by itself establish rights or obligations for programs users create.
