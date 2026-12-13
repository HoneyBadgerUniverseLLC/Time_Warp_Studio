// SPDX-License-Identifier: AGPL-3.0-only
//
// The Code Assistant's page in the right column.
//
// The panel is a thin view over `runAssistant`: it holds the document's text and
// language, runs the chosen task on a worker thread so a long document cannot
// stall the editor, and renders the report as rows. A suggestion is a preview;
// pressing Apply emits `applyRequested` and the window makes the edit, so the
// panel never writes to a document itself.

#pragma once

#include <QFrame>
#include <QList>

#include <atomic>

#include "timewarp/ui/assistant.hpp"
#include "timewarp/ui/language.hpp"

class QLabel;
class QPlainTextEdit;
class QToolButton;
class QVBoxLayout;

namespace timewarp::ui {

class AssistantPanel final : public QFrame {
    Q_OBJECT

public:
    explicit AssistantPanel(QWidget* parent = nullptr);

    /// The document the next run reads. Set by the window when the panel is
    /// raised and whenever a task is asked for.
    void setContext(Language language, const QString& text);
    [[nodiscard]] Language language() const noexcept { return language_; }
    [[nodiscard]] QString sourceText() const { return text_; }

    /// Runs `task` in the background. `statusMessage` reports progress and the
    /// outcome, so the window can show it in the status bar.
    void run(AssistantTask task);
    /// Runs `task` synchronously and displays the answer. Exists for tests and
    /// for callers that already hold the work; the menu path uses `run`.
    void runBlocking(AssistantTask task);
    /// Stops a running task at the next line boundary.
    void cancel();
    [[nodiscard]] bool busy() const noexcept;
    /// The task the panel last ran, so the window can re-run it after Apply.
    [[nodiscard]] AssistantTask task() const noexcept { return task_; }

    /// The rendered rows, one line per title and detail, for a test to read.
    [[nodiscard]] QString renderedText() const;
    /// How many rows the last report held.
    [[nodiscard]] int findingCount() const noexcept { return findings_.size(); }

signals:
    /// Apply one suggestion: replace `length` characters at `line`/`column` with
    /// `replacement`. The window owns the document, so the edit and its undo
    /// step are the window's job.
    void applyRequested(int line, int column, int length, const QString& replacement);
    /// Progress and outcome, for the status bar.
    void statusMessage(const QString& message);

private:
    void display(const AssistantReport& report);
    void clearRows();
    void applyFinding(int index);

    Language language_ = Language::Unknown;
    QString text_;
    AssistantTask task_ = AssistantTask::Analyze;
    std::atomic_bool cancelled_{false};
    bool running_ = false;
    QList<AssistantFinding> findings_;
    QLabel* summary_ = nullptr;
    QToolButton* cancel_ = nullptr;
    QWidget* rows_ = nullptr;
    QVBoxLayout* rows_layout_ = nullptr;
};

}  // namespace timewarp::ui
