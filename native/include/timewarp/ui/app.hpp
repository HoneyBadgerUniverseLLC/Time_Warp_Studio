// SPDX-License-Identifier: AGPL-3.0-only
//
// Application identity: who this build is, as far as the operating system and
// QSettings are concerned.
//
// Keeping this in one place matters because the answer has to agree with itself:
// the window title, the settings file, the data directory and any future
// single-instance or desktop-file integration all derive from it.

#pragma once

#include <QString>

namespace timewarp::ui {

/// Use the independent TransWarpStudio settings scope and version before any
/// settings objects are constructed. No legacy profile is read or migrated;
/// user program and project documents remain compatible and explicitly openable.
void applyApplicationIdentity();

/// The project version, from the repository's `VERSION` file via CMake, so the
/// window title and the packaged version cannot drift apart.
[[nodiscard]] QString version();

}  // namespace timewarp::ui
