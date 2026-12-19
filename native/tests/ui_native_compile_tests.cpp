// SPDX-License-Identifier: AGPL-3.0-only
// Real offscreen IDE native build & run, not an interpreter or mocked driver.
#include "ui_document/support.hpp"
#include <QProcess>
#include <QDir>

using namespace tw::ui_document;
using timewarp::ui::extensions;
using timewarp::ui::languageFromKey;
using timewarp::ui::settingsKey;

namespace {
struct Fixture {
    const char* key;
    const char* source;
    const char* expected;
};
constexpr Fixture fixtures[] = {
    {"basic", "10 PRINT 42\n20 END\n", "42\n"},
    {"pilot", "T: Hello\nE:\n", "Hello\n"},
    {"rexx", "SAY 'Hello'\n", "Hello\n"},
    {"forth", "2 3 + . CR\n", "5 \n"},
    {"logo", "PRINT SUM 2 3\n", "5\n"},
    {"focal", "01.10 T \"Hello\"\n", "Hello\n"},
    {"comal", "10 PRINT 2+3\n", "5\n"},
    {"apl", "2-3\n", "¯1\n"},
    {"smalltalk", "Transcript show: 'Hello'; cr.\n", "Hello\n"},
    {"scheme", "(display 42) (newline)\n", "42\n"},
};

QString exePath(const QTemporaryDir& dir, QString name) {
#ifdef Q_OS_WIN
    name += QStringLiteral(".exe");
#endif
    return dir.filePath(name);
}

bool complete(MainWindow& w, const QString& expected) {
    const bool finished = waitFor([&w] {
        return badgeText(w, "executionBadge") != QStringLiteral("running");
    }, 30000);
    TW_CHECK(finished);
    TW_CHECK_EQ(badgeText(w, "executionBadge").toStdString(), expected.toStdString());
    return finished && badgeText(w, "executionBadge") == expected;
}

void standalone(const QString& path, const QByteArray& expected) {
    const QFileInfo file(path);
    TW_CHECK(file.isFile());
    TW_CHECK(file.isExecutable());
    QProcess process;
    process.setStandardInputFile(QProcess::nullDevice());
    process.setProgram(path);
    process.start();
    const bool done = process.waitForFinished(5000);
    TW_CHECK(done);
    if (!done) {
        process.kill();
        (void)process.waitForFinished(1000);
        return;
    }
    TW_CHECK(process.exitStatus() == QProcess::NormalExit);
    TW_CHECK_EQ(process.exitCode(), 0);
    TW_CHECK_EQ(process.readAllStandardOutput().toStdString(), expected.toStdString());
    TW_CHECK(process.readAllStandardError().isEmpty());
}

void languageCase(const Fixture& fixture, const QTemporaryDir& dir,
                  const QString& variant = {}) {
    announce(fixture.key);
    const auto language = languageFromKey(QString::fromLatin1(fixture.key));
    const auto suffixes = extensions(language);
    TW_CHECK(!suffixes.isEmpty());
    if (suffixes.isEmpty()) { return; }
    QString suffix = suffixes.first();
    if (!suffix.startsWith(QLatin1Char('.'))) {
        suffix.prepend(QLatin1Char('.'));
    }
    const QString source = writeFile(dir, QString::fromLatin1(fixture.key) + variant + suffix,
                                     QByteArray(fixture.source));
    MainWindow window;
    TW_CHECK(window.openFile(source));
    auto* editor = window.currentEditor();
    TW_CHECK(editor != nullptr);
    if (editor == nullptr) { return; }
    TW_CHECK_EQ(settingsKey(editor->language()).toStdString(), std::string(fixture.key));
    TW_CHECK(window.findChild<QAction*>(QStringLiteral("buildNativeExecutableAction")) != nullptr);
    TW_CHECK(window.findChild<QAction*>(QStringLiteral("buildRunNativeAction")) != nullptr);
    QPlainTextEdit* console = viewOf(window, "consoleOutput");
    TW_CHECK(console != nullptr);
    if (console == nullptr) { return; }

    const auto build = exePath(dir, QString::fromLatin1(fixture.key) + variant + QStringLiteral(" build artifact"));
    const auto run = exePath(dir, QString::fromLatin1(fixture.key) + variant + QStringLiteral(" run artifact"));
    TW_CHECK(window.buildNativeDocumentTo(build, false));
    TW_CHECK_EQ(badgeText(window, "executionBadge").toStdString(), std::string("running"));
    if (complete(window, QStringLiteral("ready"))) {
        TW_CHECK(console->toPlainText().isEmpty()); // Build must not execute.
        standalone(build, QByteArray(fixture.expected));
    }
    TW_CHECK(window.buildNativeDocumentTo(run, true));
    TW_CHECK_EQ(badgeText(window, "executionBadge").toStdString(), std::string("running"));
    if (complete(window, QStringLiteral("ready"))) {
        TW_CHECK(QFileInfo(run).isExecutable());
        TW_CHECK_EQ(console->toPlainText().toUtf8().toStdString(), std::string(fixture.expected));
    }
}

void negativeAndSnapshot(const QTemporaryDir& dir) {
    announce("snapshot and negative cases");
    const QString path = writeFile(dir, QStringLiteral("snapshot.bas"), "10 PRINT 42\n20 END\n");
    MainWindow window;
    TW_CHECK(window.openFile(path));
    auto* editor = window.currentEditor();
    if (editor == nullptr) { TW_CHECK(false); return; }
    editor->setPlainText(QStringLiteral("10 PRINT 99\n20 END\n"));
    const QString snapshot = exePath(dir, QStringLiteral("snapshot artifact"));
    TW_CHECK(window.buildNativeDocumentTo(snapshot, false));
    // The source is copied before the asynchronous compiler starts.
    editor->setPlainText(QStringLiteral("10 PRINT 123\n20 END\n"));
    if (complete(window, QStringLiteral("ready"))) {
        standalone(snapshot, "99\n");
    }
    QFile original(path);
    TW_CHECK(original.open(QIODevice::ReadOnly));
    TW_CHECK_EQ(original.readAll().toStdString(), std::string("10 PRINT 42\n20 END\n"));
    const QString existing = writeFile(dir, QStringLiteral("do not overwrite"), "unchanged");
    TW_CHECK(!window.buildNativeDocumentTo(existing, true));
    QFile preserved(existing);
    TW_CHECK(preserved.open(QIODevice::ReadOnly));
    TW_CHECK_EQ(preserved.readAll().toStdString(), std::string("unchanged"));
    editor->setPlainText(QStringLiteral("10 NOT_A_VALID_STATEMENT\n"));
    const QString invalid = exePath(dir, QStringLiteral("invalid artifact"));
    TW_CHECK(window.buildNativeDocumentTo(invalid, true));
    if (complete(window, QStringLiteral("error"))) {
        TW_CHECK(!QFileInfo::exists(invalid));
    }
    editor->setPlainText(QStringLiteral("10 PRINT 987654\n20 END\n"));
    const QString cancelled = exePath(dir, QStringLiteral("cancelled artifact"));
    TW_CHECK(window.buildNativeDocumentTo(cancelled, true));
    window.stopRunningDocument();
    TW_CHECK_EQ(badgeText(window, "executionBadge").toStdString(), std::string("stopped"));
    QApplication::processEvents();
    if (auto* console = viewOf(window, "consoleOutput")) {
        TW_CHECK(!console->toPlainText().contains(QStringLiteral("987654")));
    }
    // A new job must work immediately after cancellation.
    const QString recovered = exePath(dir, QStringLiteral("after stop"));
    TW_CHECK(window.buildNativeDocumentTo(recovered, true));
    if (complete(window, QStringLiteral("ready"))) {
        if (auto* console = viewOf(window, "consoleOutput")) {
            TW_CHECK_EQ(console->toPlainText().toStdString(), std::string("987654\n"));
        }
    }
    // Restore the disk contents to avoid an unrelated unsaved-close prompt.
    editor->setPlainText(QStringLiteral("10 PRINT 42\n20 END\n"));
    editor->document()->setModified(false);
}
} // namespace

int main(int argc, char** argv) {
    QTemporaryDir dir;
    if (!dir.isValid()) { return 1; }
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("TRANSWARP_DATA_DIR", dir.filePath(QStringLiteral("data")).toUtf8());
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("TimeWarpTests"));
    QCoreApplication::setApplicationName(QStringLiteral("UiNativeCompileTests"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, dir.path());
    for (const auto& fixture : fixtures) {
        languageCase(fixture, dir);
    }
    languageCase({"rexx", "x=2\ny=3\nSAY x+y\n", "5\n"}, dir,
                 QStringLiteral(" variables"));
    languageCase({"focal", "01.10 T 2+3\n", "5.00\n"}, dir,
                 QStringLiteral(" arithmetic"));
    languageCase({"scheme", "(define x 2)\n(display (* x 3)) (newline)\n", "6\n"},
                 dir, QStringLiteral(" bindings"));
    languageCase({"pilot", "C: #X=2+3\nT: Result #X\nE:\n", "Result 5\n"},
                 dir, QStringLiteral(" compute"));
    languageCase({"forth", ": SQUARE DUP * ; 4 SQUARE . CR\n", "16 \n"},
                 dir, QStringLiteral(" definition"));
    languageCase({"basic", "10 LET X=1\n20 PRINT X\n30 LET X=X+1\n40 IF X<=3 THEN 20\n50 END\n", "1\n2\n3\n"}, dir,
                 QStringLiteral(" control"));
    languageCase({"logo", "MAKE \"X 4\nMAKE \"Y :X\nPRINT PRODUCT :X :Y\n", "16\n"}, dir,
                 QStringLiteral(" variables"));
    languageCase({"comal", "10 X:=2\n20 Y:=X+3\n30 PRINT Y\n", "5\n"}, dir,
                 QStringLiteral(" assignments"));
    languageCase({"apl", "1 2 3 + 10\n", "11 12 13\n"}, dir,
                 QStringLiteral(" vector"));
    languageCase({"smalltalk", "Transcript show: 2 + 3 * 4; cr.\n", "20\n"}, dir,
                 QStringLiteral(" arithmetic"));
    negativeAndSnapshot(dir);
    return tw::test::summary("ui_native_compile");
}
