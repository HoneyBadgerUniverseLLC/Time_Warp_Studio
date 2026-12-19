// SPDX-License-Identifier: AGPL-3.0-only
// Native compilation driver; never interprets or runs the input program.
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextStream>

#include <array>
#include <algorithm>
#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

namespace {
constexpr qint64 maxSource = 1024 * 1024;
constexpr qint64 maxGenerated = 16 * 1024 * 1024;
constexpr qint64 maxDiagnostics = 1024 * 1024;
constexpr qint64 maxArtifact = 64 * 1024 * 1024;
const std::array<QString, 10> languages{
    QStringLiteral("basic"), QStringLiteral("pilot"), QStringLiteral("logo"),
    QStringLiteral("comal"), QStringLiteral("rexx"), QStringLiteral("scheme"),
    QStringLiteral("focal"), QStringLiteral("apl"), QStringLiteral("smalltalk"),
    QStringLiteral("forth")};

QString executableSuffix() {
#ifdef Q_OS_WIN
    return QStringLiteral(".exe");
#else
    return {};
#endif
}

QString diagnostics(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(file.read(64 * 1024));
}

bool runStage(const QString& label, const QString& program, const QStringList& args,
              const QDir& dir, const QString& output, const QString& errors,
              const QString& artifact, qint64 outputLimit, int timeout,
              QTextStream& err) {
    QProcess process;
    process.setProgram(program);
    process.setArguments(args);
    process.setWorkingDirectory(dir.absolutePath());
    process.setStandardOutputFile(output, QIODevice::Truncate);
    process.setStandardErrorFile(errors, QIODevice::Truncate);
    process.setStandardInputFile(QProcess::nullDevice());
    QElapsedTimer elapsed;
    elapsed.start();
    process.start();
    if (!process.waitForStarted(5000)) {
        err << label << ": could not start: " << process.errorString() << '\n';
        return false;
    }
    const auto exceedsLimit = [&] {
        return QFileInfo(output).size() > outputLimit ||
               QFileInfo(errors).size() > maxDiagnostics ||
               (!artifact.isEmpty() && QFileInfo(artifact).size() > maxArtifact);
    };
    while (process.state() != QProcess::NotRunning) {
        process.waitForFinished(100);
        if (elapsed.elapsed() > timeout || exceedsLimit()) {
            process.kill();
            process.waitForFinished(5000);
            err << label << ": build time or output limit exceeded\n";
            return false;
        }
    }
    if (exceedsLimit()) {
        err << label << ": output limit exceeded\n";
        return false;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        err << label << ": failed (" << process.exitCode() << ")\n"
            << diagnostics(errors) << '\n';
        return false;
    }
    return true;
}

bool publish(const QString& temporary, const QString& output) {
#ifdef Q_OS_UNIX
    // Same filesystem: link atomically refuses an existing destination, including
    // a broken symlink or a file created while compilation was in progress.
    const QByteArray from = QFile::encodeName(temporary);
    const QByteArray to = QFile::encodeName(output);
    return ::link(from.constData(), to.constData()) == 0;
#else
    if (QFileInfo(output).exists() || QFileInfo(output).isSymLink()) return false;
    return QFile::rename(temporary, output);
#endif
}
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("time_warp_native_compile"));
    QTextStream err(stderr);
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Time Warp Studio native build (supported compiler subset)"));
    parser.addHelpOption();
    const QCommandLineOption language(QStringLiteral("language"), QStringLiteral("Exact language key"), QStringLiteral("key"));
    const QCommandLineOption source(QStringLiteral("source"), QStringLiteral("Source file"), QStringLiteral("file"));
    const QCommandLineOption output(QStringLiteral("output"), QStringLiteral("New native executable path"), QStringLiteral("file"));
    const QCommandLineOption cc(QStringLiteral("cc"), QStringLiteral("Absolute path to a C11 compiler"), QStringLiteral("executable"));
    parser.addOptions({language, source, output, cc});
    parser.process(app);
    if (!parser.isSet(language) || !parser.isSet(source) || !parser.isSet(output) ||
        !parser.positionalArguments().isEmpty()) {
        err << "Specify --language, --source and --output; use --help for details.\n";
        return 2;
    }
    const QString key = parser.value(language);
    if (std::find(languages.begin(), languages.end(), key) == languages.end()) {
        err << "Unknown native compiler language key.\n";
        return 2;
    }
    const QFileInfo sourceInfo(parser.value(source));
    if (!sourceInfo.isFile() || !sourceInfo.isReadable() || sourceInfo.size() > maxSource) {
        err << "Source must be a readable regular file of at most 1 MiB.\n";
        return 1;
    }
    QFile sourceFile(sourceInfo.absoluteFilePath());
    if (!sourceFile.open(QIODevice::ReadOnly)) {
        err << "Could not read source.\n"; return 1;
    }
    const QByteArray snapshot = sourceFile.read(maxSource + 1);
    if (snapshot.size() > maxSource || sourceFile.error() != QFileDevice::NoError || !sourceFile.atEnd()) {
        err << "Source read failed or source exceeds 1 MiB.\n"; return 1;
    }
    sourceFile.close();

    const QFileInfo outputInfo(parser.value(output));
    if (parser.value(output).isEmpty() || outputInfo.fileName().isEmpty() ||
        outputInfo.exists() || outputInfo.isSymLink()) {
        err << "Output must be a new file; existing files are never overwritten.\n";
        return 1;
    }
    const QString parent = outputInfo.dir().canonicalPath();
    if (parent.isEmpty() || !QFileInfo(parent).isDir()) {
        err << "Output directory does not exist.\n"; return 1;
    }
    const QString destination = QDir(parent).absoluteFilePath(outputInfo.fileName());
    const QString frontend = QDir(QCoreApplication::applicationDirPath())
        .absoluteFilePath(QStringLiteral("time_warp_compile_") + key + executableSuffix());
    if (!QFileInfo(frontend).isFile() || !QFileInfo(frontend).isExecutable()) {
        err << "Native compiler frontend is missing: " << frontend << '\n'; return 1;
    }
    QString compiler;
    if (parser.isSet(cc)) {
        const QFileInfo selected(parser.value(cc));
        if (!selected.isAbsolute() || !selected.isFile() || !selected.isExecutable()) {
            err << "--cc must be an absolute path to an executable C11 compiler.\n"; return 1;
        }
        compiler = selected.absoluteFilePath();
    } else {
        compiler = QStandardPaths::findExecutable(QStringLiteral("cc"));
        if (compiler.isEmpty()) compiler = QStandardPaths::findExecutable(QStringLiteral("clang"));
        if (compiler.isEmpty()) {
            err << "No host C11 compiler found; install one or specify --cc.\n"; return 1;
        }
    }

    QTemporaryDir temporary(QDir(parent).absoluteFilePath(QStringLiteral(".timewarp-native-XXXXXX")));
    if (!temporary.isValid()) {
        err << "Could not create an isolated build directory next to the output.\n"; return 1;
    }
    const QDir work(temporary.path());
    const QString input = work.absoluteFilePath(QStringLiteral("source.tw"));
    QFile inputFile(input);
    if (!inputFile.open(QIODevice::WriteOnly) || inputFile.write(snapshot) != snapshot.size() ||
        !inputFile.flush()) {
        err << "Could not snapshot source.\n"; return 1;
    }
    inputFile.close();
    const QString generated = work.absoluteFilePath(QStringLiteral("generated.c"));
    const QString frontErr = work.absoluteFilePath(QStringLiteral("frontend.stderr"));
    if (!runStage(QStringLiteral("Language frontend"), frontend, {input}, work, generated,
                  frontErr, {}, maxGenerated, 30000, err)) return 1;
    if (!QFileInfo(generated).isFile() || QFileInfo(generated).size() <= 0) {
        err << "Native frontend produced no C source.\n"; return 1;
    }
    const QString artifact = work.absoluteFilePath(QStringLiteral("program") + executableSuffix());
    const QString ccOut = work.absoluteFilePath(QStringLiteral("compiler.stdout"));
    const QString ccErr = work.absoluteFilePath(QStringLiteral("compiler.stderr"));
    if (!runStage(QStringLiteral("Host compiler"), compiler,
                  {QStringLiteral("-std=c11"), QStringLiteral("-Wall"), QStringLiteral("-Wextra"),
                   QStringLiteral("-Werror"), QStringLiteral("-pedantic"), generated,
                   QStringLiteral("-o"), artifact}, work, ccOut, ccErr, artifact,
                  maxDiagnostics, 60000, err)) return 1;
    const QFileInfo result(artifact);
    if (!result.isFile() || result.isSymLink() || !result.isExecutable() ||
        result.size() <= 0 || !publish(artifact, destination)) {
        err << "Could not publish a new native executable; destination left unchanged.\n"; return 1;
    }
    QTextStream(stdout) << destination << '\n';
    return 0;
}
