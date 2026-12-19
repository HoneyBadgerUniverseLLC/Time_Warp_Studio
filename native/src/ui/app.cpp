// SPDX-License-Identifier: AGPL-3.0-only

#include "timewarp/ui/app.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QGuiApplication>
#include <QSettings>
#include <QStringList>

// Supplied by CMake from the repository's VERSION file. The fallback keeps a
// standalone compile of this file working.
#ifndef TIME_WARP_VERSION
#define TIME_WARP_VERSION "0.0.0"
#endif

namespace timewarp::ui {
void applyApplicationIdentity() {
    QCoreApplication::setOrganizationName(QStringLiteral("TransWarpStudio"));
    QCoreApplication::setApplicationName(QStringLiteral("TransWarpStudio"));
    QCoreApplication::setApplicationVersion(version());
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Time Warp Studio 20"));

#ifdef __EMSCRIPTEN__
    // The browser's default is an INI file in the in-memory home directory, which a
    // reload throws away: the theme, the window layout and the list of open documents
    // would reset on every visit. `localStorage` is synchronous, so it needs neither
    // the IndexedDB volume nor a JSPI-enabled build, and the settings are small enough
    // for its five-megabyte allowance. Set here because a format chosen after the first
    // `QSettings` object exists is too late.
    QSettings::setDefaultFormat(QSettings::WebLocalStorageFormat);
#else
    // An isolated profile. `TRANSWARP_DATA_DIR` keeps data *and* settings in one
    // scratch folder, so a screenshot or qualification run never touches a live
    // profile: the settings land beside the autosave and lesson data rather than
    // in the platform's own preferences location. Set before the first QSettings
    // exists, for the same reason the browser format is.
    const QString isolated = qEnvironmentVariable("TRANSWARP_DATA_DIR").trimmed();
    if (!isolated.isEmpty()) {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                           isolated + QStringLiteral("/settings"));
    }
#endif

    // The desktop entry this window belongs to. A distribution package names it
    // after the product, and a Flatpak names it after the application id; the
    // sandbox says which by exporting FLATPAK_ID, so the same binary is right in
    // both. Without it the window is not associated with its launcher and the
    // dock shows a second, unnamed icon.
    QString desktop = qEnvironmentVariable("FLATPAK_ID").trimmed();
    if (desktop.isEmpty()) {
        desktop = QStringLiteral("transwarp-studio");
    }
    QGuiApplication::setDesktopFileName(desktop);

    // Keep the old development profile identifiers for compatibility. Do not
    // migrate preferences from published Time Warp releases.
}

QString version() { return QString::fromUtf8(TIME_WARP_VERSION); }

}  // namespace timewarp::ui
