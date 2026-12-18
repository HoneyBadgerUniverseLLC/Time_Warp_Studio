# Time Warp Studio

![Time Warp Studio](hb-classic-banner.svg)

A programming environment for ten classic languages: BASIC, Logo, PILOT, FOCAL, APL, Forth, Scheme, COMAL, REXX and Smalltalk.

Native C++20 and Qt 6, with an editor, debugger, turtle graphics, interactive lessons and executable generation. Linux (x86-64 and ARM64) is the supported desktop target; a WebAssembly edition runs in a browser.

[![Version](https://img.shields.io/badge/Version-35.0.0-orange)](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio)

[Try it in your browser](https://honeybadgeruniversellc.github.io/Time_Warp_Studio/) | [Linux downloads](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/releases) | [Getting started](docs/user/getting-started.md) | [Documentation](docs/INDEX.md)

## A bit of history

Time Warp Studio traces its ancestry to **FREDDIE PILOT**, a PILOT editor and interpreter I wrote in 1981, at age fifteen, for my father's 6502-based KIM-1. The original handwritten machine-code listings included editor V3.0 (July 1981) and interpreter V4.0 (August 1981).

Forty-five years later, those listings were recovered and the original system was brought back to life. [HB PILOT](https://github.com/HoneyBadgerUniverseLLC/HB_PILOT) preserves the original and amended 6502 editions alongside the modern successor. Time Warp Studio carries that early interest in language interpreters and integrated programming environments forward, now with ten classic languages in a native C++20 IDE.

This is a historical and conceptual lineage, not a claim that the modern IDE is a direct port of the 1981 machine code. The [original notebook photographs](https://github.com/HoneyBadgerUniverseLLC/HB_PILOT/tree/main/freddie/original/photos) and [historical account](https://github.com/HoneyBadgerUniverseLLC/HB_PILOT/blob/main/docs/HISTORY.md) are available in the HB PILOT archive.

## What is new in Studio 35

Studio 35 is the definitive edition. The offline Code Assistant keeps its deterministic analysis, and gains an optional **Ask** half: a model on this machine (Ollama or LM Studio) or a hosted OpenAI-compatible or Anthropic service can explain, fix, comment, translate or write a program. No service is configured or contacted by default; a hosted endpoint needs explicit consent, the page names the endpoint and the text beside it before anything is sent, and a command-line tool reads the same configuration. The three workspace presets, Learning mode, templates, debugger, SQL, terminal and executable generation are unchanged.

The offline analysis still needs no service and no network. See the [AI assistant guide](docs/user/ai-assistant.md), the [IDE guide](docs/user/the-ide.md), and the [Studio 35 acceptance ledger](docs/maintainer/studio-35/ULTIMATE-ACCEPTANCE.md).

## Install

Download a package for your Linux distribution and architecture from the release page.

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

Original Studio code is [AGPL-3.0-only](LICENSE). See [licence history](docs/migration/LICENSE_REVIEW.md) for earlier MIT grants and the transition; separate Classic and third-party components retain their existing terms.
