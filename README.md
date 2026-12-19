# Time Warp Studio

![Time Warp Studio](hb-classic-banner.svg)

Time Warp Studio is a local-first programming environment for classic languages, built for learning, experimentation and software development. It brings BASIC, Logo, PILOT, FOCAL, APL, Forth, Scheme, COMAL, REXX and Smalltalk together in a native C++20 and Qt 6 desktop IDE.

**In development: Time Warp Studio 20.0.0**

**Current published release:** [![Version](https://img.shields.io/badge/Version-35.0.0-orange)](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/releases/tag/v35.0.0)

[Try the published browser edition](https://honeybadgeruniversellc.github.io/Time_Warp_Studio/) | [Linux downloads](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/releases) | [Getting started](docs/user/getting-started.md) | [Documentation](docs/INDEX.md)

## Studio 20 development

Studio 20.0.0 is the next stage of Time Warp Studio. Rather than starting another project, development continues here, building on the ideas and code developed throughout the project's history. The version number is deliberate; earlier releases remain available and their history is unchanged.

The goal is an integrated development environment that retains the character of the classic languages while becoming more capable as a practical programming tool.

- Preserve the ten native interpreters, editor, debugger, project tools, graphics, lessons and existing workflows.
- Extend the languages beyond interpreted execution toward genuine native compilation. Experimental BASIC, PILOT and REXX compiler subsets already generate independently runnable executables. Language coverage, compiler integration and toolchain qualification remain in development.
- Bring forward useful ideas from JAMES IDE, TempleCode, Super-PILOT and earlier Time Warp editions, including stronger project workflows, clearer diagnostics and a refined desktop experience.
- Keep the environment deterministic and local-first. AI remains an optional tool, not a requirement.

Studio 20 is under development. The existing executable export embeds a program and its runtime in a standalone player; this is distinct from native code compilation. Studio 20 builds, installation packages and upgrade paths will be qualified before distribution.

## What is available today

The published edition includes an editor, debugger, turtle graphics, interactive lessons, three workspace presets, Learning mode, templates, SQL, a terminal and player-based executable export.

The offline Code Assistant performs deterministic analysis without a network connection. Its optional **Ask** feature can use a local model (Ollama or LM Studio) or a hosted OpenAI-compatible or Anthropic service to explain, fix, comment, translate or write a program. No service is configured or contacted by default. A hosted endpoint requires explicit consent; the interface identifies the endpoint and the text before anything is sent. The command-line tool reads the same configuration.

See the [AI assistant guide](docs/user/ai-assistant.md), [IDE guide](docs/user/the-ide.md) and [Studio 35 acceptance ledger](docs/maintainer/studio-35/ULTIMATE-ACCEPTANCE.md).

## A bit of history

Time Warp Studio traces its ancestry to **FREDDIE PILOT**, a PILOT editor and interpreter I wrote in 1981, at age fifteen, for my father's 6502-based KIM-1. The original handwritten machine-code listings included editor V3.0 (July 1981) and interpreter V4.0 (August 1981).

Forty-five years later, those listings were recovered and the original system was brought back to life. [HB PILOT](https://github.com/HoneyBadgerUniverseLLC/HB_PILOT) preserves the original and amended 6502 editions alongside the modern successor. Time Warp Studio carries that early interest in programming languages and integrated development environments forward.

This is a historical and conceptual lineage, not a claim that the modern IDE is a direct port of the 1981 machine code. The [original notebook photographs](https://github.com/HoneyBadgerUniverseLLC/HB_PILOT/tree/main/freddie/original/photos) and [historical account](https://github.com/HoneyBadgerUniverseLLC/HB_PILOT/blob/main/docs/HISTORY.md) are available in the HB PILOT archive.

## Install

The current published desktop edition supports Linux on x86-64 and ARM64. A WebAssembly edition runs in the browser.

Download a package for your Linux distribution and architecture from the [release page](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/releases).

| Distribution | Package |
| --- | --- |
| Debian, Ubuntu, Mint, Pop!_OS | `.deb` |
| Fedora, RHEL, openSUSE | `.rpm` |
| Other Linux distributions | Architecture-specific tarball |

The release page lists available assets, including any x86-64 AppImage and Flatpak packages. See [getting started](docs/user/getting-started.md) for installation and build instructions.

Snap packaging and the automatic update check are not available. See the [roadmap](docs/maintainer/roadmap.md).

## Classic edition

[Time Warp Classic](editions/classic/README.md) remains an independently installable Python edition under its original [MIT license](editions/classic/LICENSE).

The standalone [Time Warp Classic repository](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Classic) and [Time Warp 2000](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_2000) are separate editions; see their own instructions and terms.

## Licensing

Original Studio code is [AGPL-3.0-only](LICENSE). See [licence history](docs/migration/LICENSE_REVIEW.md) for earlier MIT grants and the transition. Separate Classic and third-party components retain their existing terms.
