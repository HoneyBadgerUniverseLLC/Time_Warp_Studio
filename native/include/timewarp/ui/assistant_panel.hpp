// SPDX-License-Identifier: AGPL-3.0-only
//
// The Code Assistant's page in the right column.
//
// Two halves under one page, because they answer the same question and a second
// tab called "AI" would be a second place to look. **Analysis** is the deterministic
// offline report: it reads the text and never opens a socket. **Ask** is the
// optional generative assistant, whose provider, model and privacy note are named on
// the page itself.
//
// The analysis half is a thin view over `runAssistant`: it holds the document's text
// and language, runs the chosen task on a worker thread so a long document cannot
// stall the editor, and renders the report as rows. A suggestion is a preview;
// pressing Apply emits `applyRequested` and the window makes the edit, so the
// panel never writes to a document itself.
//
// The Ask half is `AiPanel`: it owns the conversation and the request in flight, and
// asks the window for the current document through a callback. Nothing in either
// half is built at start-up that could reach a network, and the offline half works
// in a build with no network module at all.

#pragma once

#include <QFrame>
#include <QList>

#include <atomic>
#include <functional>

#include "timewarp/ui/assistant.hpp"
#include "timewarp/ui/language.hpp"

#ifdef TIME_WARP_HAVE_AI
#include "timewarp/ai/config.hpp"
#include "timewarp/ai/prompt.hpp"
#endif

class QLabel;
class QPlainTextEdit;
class QTabWidget;
class QToolButton;
class QVBoxLayout;

namespace timewarp::ui {

#ifdef TIME_WARP_HAVE_AI
class AiPanel;
#endif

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

#ifdef TIME_WARP_HAVE_AI
    // -- the Ask half ------------------------------------------------------
    //
    // The configuration is the window's; the conversation and the request in
    // flight are the panel's. These forward to the embedded `AiPanel`, so the
    // window has one page to raise and one API to drive.

    void setAiConfig(const timewarp::ai::Config& config);
    [[nodiscard]] const timewarp::ai::Config& aiConfig() const noexcept;
    void setAiContextProvider(std::function<timewarp::ai::Context()> provider);
    /// Asks the model. The page is raised first, so an answer never arrives into a
    /// tab the user cannot see.
    void ask(timewarp::ai::Task task, const QString& input = {});
    void focusAiQuestion();
    void clearAiConversation();
    [[nodiscard]] bool aiConfigured() const;
    [[nodiscard]] bool aiBusy() const;
    [[nodiscard]] AiPanel* aiPanel() const noexcept { return ai_page_; }
    void setConversationDirectory(const QString& directory);
#endif

    /// Raises the offline report half, and the Ask half. The window uses these when
    /// a menu entry names one of them.
    void showAnalysisPage();
#ifdef TIME_WARP_HAVE_AI
    void showAskPage();
#endif

signals:
    /// Apply one suggestion: replace `length` characters at `line`/`column` with
    /// `replacement`. The window owns the document, so the edit and its undo
    /// step are the window's job.
    void applyRequested(int line, int column, int length, const QString& replacement);
    /// Progress and outcome, for the status bar.
    void statusMessage(const QString& message);
#ifdef TIME_WARP_HAVE_AI
    /// The user asked to configure the assistant; the window owns the dialog.
    void configureAiRequested();
    /// The user asked to put the last answer's code into the editor.
    void insertAiCodeRequested(const QString& code);
    /// One more answer arrived; the window's telemetry shows the tally.
    void aiUsageChanged();
#endif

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
    QTabWidget* mode_tabs_ = nullptr;
    QWidget* analysis_page_ = nullptr;
    QLabel* summary_ = nullptr;
    QToolButton* cancel_ = nullptr;
    QWidget* rows_ = nullptr;
    QVBoxLayout* rows_layout_ = nullptr;
#ifdef TIME_WARP_HAVE_AI
    AiPanel* ai_page_ = nullptr;
#endif
};

}  // namespace timewarp::ui
