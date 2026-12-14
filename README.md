# Time Warp Studio

![Time Warp Studio](hb-classic-banner.svg)

A programming environment for ten classic languages: BASIC, Logo, PILOT, FOCAL, APL, Forth, Scheme, COMAL, REXX and Smalltalk.

Native C++20 and Qt 6, with an editor, debugger, turtle graphics, interactive lessons and executable generation. Linux (x86-64 and ARM64) is the supported desktop target; a WebAssembly edition runs in a browser.

[![Version](https://img.shields.io/badge/Version-35.0.0-orange)](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio)

[Try it in your browser](https://honeybadgeruniversellc.github.io/Time_Warp_Studio/) | [Linux downloads](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/releases) | [Getting started](docs/user/getting-started.md) | [Documentation](docs/INDEX.md)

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

Studio is licensed under the [AGPL v3](LICENSE).
