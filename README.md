# Time Warp Studio

![Time Warp Studio](hb-classic-banner.svg)

A programming environment for ten classic languages: BASIC, Logo, PILOT, FOCAL, APL, Forth, Scheme, COMAL, REXX and Smalltalk.

Native C++20 and Qt 6, with an editor, debugger, turtle graphics, interactive lessons and executable generation. Linux (x86-64 and ARM64) is the supported desktop target; a WebAssembly edition runs in a browser.

[![Version](https://img.shields.io/badge/Version-33.0.0-orange)](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio)

[Try it in your browser](https://honeybadgeruniversellc.github.io/Time_Warp_Studio/) | [Linux downloads](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/releases) | [Getting started](docs/user/getting-started.md) | [Documentation](docs/INDEX.md)

## Studio 34 development

The next version brings back the offline Code Assistant, optional Learning mode and new-from-template workflow. The native IDE has three workspace presets: Essentials, Developer and Learning. All use the same editor and engines.

These changes are in development, not in the published 33.0.0 release. See the [Studio 34 status](RELEASE_READINESS.md) and [IDE guide](docs/user/the-ide.md).

## Install

Download a package for your Linux distribution and architecture from the release page.

| Distribution | Package |
| --- | --- |
| Debian, Ubuntu, Mint, Pop!_OS | `.deb` |
| Fedora, RHEL, openSUSE | `.rpm` |
| Other Linux distributions | Architecture-specific tarball |

The 33.0.0 release also lists x86-64 AppImage and Flatpak assets. Their presence does not establish runtime qualification. See [getting started](docs/user/getting-started.md) for installation and build instructions.

Snap packaging and the automatic update check are not available. See the [roadmap](docs/maintainer/roadmap.md).

## Classic edition

[Time Warp Classic](editions/classic/README.md) remains an independently installable Python edition under its original [MIT license](editions/classic/LICENSE).

Studio is licensed under the [AGPL v3](LICENSE).
