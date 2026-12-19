// SPDX-License-Identifier: AGPL-3.0-only
#include "timewarp/ui/main_window.hpp"
#include "timewarp/ui/code_editor.hpp"
#include "timewarp/ui/language.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <algorithm>
#include <memory>
#ifdef Q_OS_UNIX
#include <signal.h>
#include <unistd.h>
#endif

namespace timewarp::ui {
namespace {

constexpr qsizetype kMaxSource = 1024 * 1024;
constexpr qsizetype kMaxOutput = 256 * 1024;

// The driver may have a C compiler child, not just the frontend. Put the
// whole job in a new session and stop its process group on Unix.
void killJob(QProcess* process) {
    if (process->state() == QProcess::NotRunning) {
        return;
    }
#ifdef Q_OS_UNIX
    const qint64 pid = process->processId();
    if (pid > 0) {
        (void)::kill(-static_cast<pid_t>(pid), SIGKILL);
    }
#endif
    process->kill();
}

struct JobOutput {
    QByteArray standard;
    QByteArray diagnostic;
    QString failure;

    void add(QByteArray& dest, const QByteArray& chunk) {
        const qsizetype remaining = std::max(qsizetype{0},
            kMaxOutput - standard.size() - diagnostic.size());
        dest.append(chunk.constData(), std::min(remaining, chunk.size()));
        if (chunk.size() > remaining && failure.isEmpty()) {
            failure = QObject::tr("Native job exceeded its output limit");
        }
    }
};

QString hostExecutable(QString name) {
#ifdef Q_OS_WIN
    name += QStringLiteral(".exe");
#endif
    return name;
}

} // namespace

bool MainWindow::buildNativeDocumentTo(const QString& output, bool runAfter) {
    CodeEditor* editor = currentEditor();
    const auto reject = [this](const QString& message) {
        appendOutput(message + QLatin1Char('\n'));
        if (native_artifact_job_ == nullptr) {
            setExecutionState(tr("error"), message);
        }
        return false;
    };
    if (editor == nullptr) {
        return reject(tr("No active document"));
    }
    const Language language = languageOf(editor);
    if (!allLanguages().contains(language)) {
        return reject(tr("Language is not supported for native compilation"));
    }
    const QFileInfo destination(output);
    if (output.trimmed().isEmpty() || destination.fileName().isEmpty() ||
        destination.exists() || destination.isSymLink() || !destination.dir().exists()) {
        return reject(tr("Choose a new executable path in an existing directory"));
    }
    const QString driver = QDir(QCoreApplication::applicationDirPath())
        .filePath(hostExecutable(QStringLiteral("time_warp_native_compile")));
    const QFileInfo driverInfo(driver);
    if (!driverInfo.isFile() || !driverInfo.isExecutable()) {
        return reject(tr("Native compiler driver is missing or not executable"));
    }
    const QByteArray source = editor->toPlainText().toUtf8();
    if (source.size() > kMaxSource) {
        return reject(tr("Source exceeds the 1 MiB native build limit"));
    }
    auto snapshot = std::make_shared<QTemporaryDir>();
    if (!snapshot->isValid()) {
        return reject(tr("Cannot create native build snapshot"));
    }
    const QString key = settingsKey(language);
    QFile file(snapshot->filePath(QStringLiteral("source.") + key));
    if (!file.open(QIODevice::WriteOnly) || file.write(source) != source.size() ||
        !file.flush()) {
        return reject(tr("Cannot write native build snapshot"));
    }
    file.close();
    stopEngines();
    clearOutput();
    const QString absoluteOutput = destination.absoluteFilePath();
    const QStringList args{QStringLiteral("--language"), key,
        QStringLiteral("--source"), file.fileName(),
        QStringLiteral("--output"), absoluteOutput};
    startNativeArtifactJob(driver, args, absoluteOutput, true, runAfter, snapshot);
    return true;
}

void MainWindow::buildNativeDocumentDialog(bool runAfter) {
    CodeEditor* editor = currentEditor();
    if (editor == nullptr) {
        return;
    }
    const QFileInfo source(pathOf(editor));
    const QString name = hostExecutable(source.completeBaseName().isEmpty()
        ? QStringLiteral("output.native") : source.completeBaseName() + QStringLiteral(".native"));
    const QString suggestion = QDir(source.absolutePath().isEmpty()
        ? QDir::currentPath() : source.absolutePath()).filePath(name);
    const QString destination = QFileDialog::getSaveFileName(this,
        runAfter ? tr("Build and Run Native Executable") : tr("Build Native Executable"),
        suggestion, tr("Executable files (*)"), nullptr, QFileDialog::DontConfirmOverwrite);
    if (!destination.isEmpty()) {
        (void)buildNativeDocumentTo(destination, runAfter);
    }
}

void MainWindow::stopNativeArtifactJob() {
    QProcess* process = native_artifact_job_.data();
    if (process == nullptr) {
        return;
    }
    native_artifact_job_.clear();
    // Disconnect before stopping: a cancelled compilation must never run its
    // artifact, even if the finished signal is delivered synchronously.
    process->disconnect(this);
    for (QTimer* timer : process->findChildren<QTimer*>()) {
        timer->stop();
    }
    killJob(process);
    if (process->state() != QProcess::NotRunning) {
        (void)process->waitForFinished(1000);
    }
    process->deleteLater();
}

void MainWindow::startNativeArtifact(const QString& output) {
    const QFileInfo artifact(output);
    if (!artifact.isFile() || !artifact.isExecutable() || artifact.isSymLink()) {
        setExecutionState(tr("error"), tr("Native executable is missing or not executable"));
        return;
    }
    startNativeArtifactJob(artifact.absoluteFilePath(), {}, artifact.absoluteFilePath(),
                           false, false, {});
}

void MainWindow::startNativeArtifactJob(const QString& program, const QStringList& arguments,
    const QString& output, bool build, bool runAfter, std::shared_ptr<QTemporaryDir> snapshot) {
    auto* process = new QProcess(this);
    auto* timer = new QTimer(process);
    timer->setSingleShot(true);
    auto capture = std::make_shared<JobOutput>();
    process->setProgram(program);
    process->setArguments(arguments);
    process->setStandardInputFile(QProcess::nullDevice());
    process->setWorkingDirectory(QFileInfo(output).absolutePath());
#ifdef Q_OS_UNIX
    process->setChildProcessModifier([] {
        if (::setsid() == -1) {
            ::_exit(127);
        }
    });
#endif
    // Set the pointer before start; failed-to-start may be reported immediately.
    native_artifact_job_ = process;
    setExecutionState(tr("running"), build ? tr("Compiling native executable…")
                                           : tr("Running native executable…"));
    const auto drain = [process, capture] {
        capture->add(capture->standard, process->readAllStandardOutput());
        capture->add(capture->diagnostic, process->readAllStandardError());
    };
    const auto read = [process, capture, drain] {
        drain();
        if (!capture->failure.isEmpty()) {
            killJob(process);
        }
    };
    connect(process, &QProcess::readyReadStandardOutput, this, read);
    connect(process, &QProcess::readyReadStandardError, this, read);
    connect(timer, &QTimer::timeout, this, [this, process, capture] {
        if (native_artifact_job_ == process) {
            capture->failure = tr("Native job timed out");
            killJob(process);
        }
    });
    // Keep the UTF-8 snapshot alive through the final process notification,
    // and release the current pointer BEFORE any new job can begin.
    const auto finish = [this, process, timer, capture, drain, snapshot = std::move(snapshot),
                         output, build, runAfter](bool ok) {
        (void)snapshot;
        if (native_artifact_job_ != process) {
            return;
        }
        timer->stop();
        drain();
        native_artifact_job_.clear();
        process->disconnect(this);
        process->deleteLater();
        if (!build || !ok || !capture->failure.isEmpty()) {
            appendOutput(QString::fromUtf8(capture->standard));
        }
        appendOutput(QString::fromUtf8(capture->diagnostic));
        if (!capture->failure.isEmpty() || !ok) {
            const QString message = capture->failure.isEmpty()
                ? tr("Native job failed") : capture->failure;
            appendOutput(message + QLatin1Char('\n'));
            setExecutionState(tr("error"), message);
            return;
        }
        if (build) {
            const QFileInfo artifact(output);
            if (!artifact.isFile() || !artifact.isExecutable() || artifact.isSymLink()) {
                setExecutionState(tr("error"), tr("Native build did not produce an executable"));
                return;
            }
            if (runAfter) {
                // No intermediate ready state: the entire build & run is one job.
                startNativeArtifact(output);
                return;
            }
            setExecutionState(tr("ready"), tr("Native executable built"));
        } else {
            setExecutionState(tr("ready"), tr("Native executable finished"));
        }
    };
    connect(process, &QProcess::finished, this,
        [finish](int code, QProcess::ExitStatus status) {
            finish(status == QProcess::NormalExit && code == 0);
        });
    connect(process, &QProcess::errorOccurred, this,
        [process, capture, finish](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                capture->failure = process->errorString();
                finish(false);
            }
            // Crashes are handled by finished; avoid double-completion.
        });
    timer->start(build ? 120000 : 60000);
    process->start();
}

} // namespace timewarp::ui
