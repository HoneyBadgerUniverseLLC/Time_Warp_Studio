# Time Warp Studio

![Time Warp Studio](hb-classic-banner.svg)

<!-- hbu-portfolio-badges -->
[![Native](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/actions/workflows/native.yml/badge.svg?branch=main)](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/actions/workflows/native.yml) [![Classic](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/actions/workflows/classic.yml/badge.svg?branch=main)](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/actions/workflows/classic.yml) [![Release](https://img.shields.io/github/v/release/HoneyBadgerUniverseLLC/Time_Warp_Studio?include_prereleases)](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/releases) [![License](https://img.shields.io/github/license/HoneyBadgerUniverseLLC/Time_Warp_Studio)](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/blob/main/LICENSE)
<!-- /hbu-portfolio-badges -->

[Project Wiki](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/wiki)

Time Warp Studio is a local-first integrated development environment from Honey Badger Universe LLC. It brings the expressive simplicity of classic programming languages into a contemporary workspace for writing, running, debugging and learning from real programs.

**Time Warp Studio 20.0.0 (development build)**

**Current published release:** [![Version](https://img.shields.io/badge/Version-35.0.0-orange)](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/releases/tag/v35.0.0)

[Downloads](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/releases) | [Browser edition](https://honeybadgeruniversellc.github.io/Time_Warp_Studio/) | [Getting started](docs/user/getting-started.md) | [Documentation](docs/INDEX.md)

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

The native compiler experiments currently support limited BASIC expressions and statements, PILOT literal text and forward jumps, and REXX literal `SAY` statements. These frontends emit C, which a host compiler turns into native executables. They are not full-language compilers and are not yet integrated into the IDE. The existing player export instead contains the source program and its interpreter runtime.

## Local-first by design

The offline Code Assistant analyzes programs deterministically without a network connection. The Studio does not require an account, and has no telemetry. AI is optional: the **Ask** feature can use a locally configured model or a hosted OpenAI-compatible or Anthropic service. No service is enabled by default; a hosted endpoint requires explicit consent and the interface identifies what will be sent and where. The command-line assistant uses the same configuration.

AI can suggest explanations, changes, comments and translations; it is not required to edit, run, debug or learn a language.

See the [AI assistant guide](docs/user/ai-assistant.md) and [IDE guide](docs/user/the-ide.md) for details.

## A bit of history

Time Warp Studio traces its conceptual roots to **FREDDIE PILOT**, a PILOT editor and interpreter I wrote in 1981, at age fifteen, for my father's 6502-based KIM-1. Surviving handwritten machine-code listings identify editor V3.0 (July 27, 1981) and interpreter V4.0 (August 22, 1981).

Years later, Super-PILOT and subsequent development environments explored how those ideas could work on contemporary computers. In December 2026 the handwritten listings were used to reconstruct the 1981 editor and interpreter and run them in a 6502 emulator. [HB PILOT](https://github.com/HoneyBadgerUniverseLLC/HB_PILOT) preserves the original listings, the amended 6502 edition and the modern successor.

Time Warp Studio carries forward that interest in language design and integrated programming environments. It is not a direct port of the 1981 machine code. The [original notebook photographs](https://github.com/HoneyBadgerUniverseLLC/HB_PILOT/tree/main/freddie/original/photos), [historical account](https://github.com/HoneyBadgerUniverseLLC/HB_PILOT/blob/main/docs/HISTORY.md) and [Studio release history](docs/project/history.md) document the lineage.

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

[Time Warp Classic](editions/classic/README.md) is a separate, intentionally smaller Python/Tkinter edition with its own language selection. It remains available under its original [MIT license](editions/classic/LICENSE) in this tree. The separate Classic edition is a personal project; the standalone repository is not currently listed publicly.

Time Warp 2000 is a separate personal native Win32 development project for Windows 2000, rather than a Windows build of the current Studio. Its standalone repository is not currently listed publicly.

## Licensing

The current Studio source code is [AGPL-3.0-only](LICENSE), subject to existing grants and applicable third-party terms. The [licence history](docs/migration/LICENSE_REVIEW.md) records the earlier MIT grants and subsequent transition. Classic and other separately licensed components retain their original grants. See the [project notice](NOTICE-HB.md).

## Community

Join the [Honey Badger Universe Discord](https://discord.gg/Vu2sq8WYbN) for informal project discussion. Please use GitHub for reproducible bug reports and source changes.
