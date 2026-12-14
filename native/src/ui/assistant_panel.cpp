// SPDX-License-Identifier: AGPL-3.0-only

#include "timewarp/ui/assistant_panel.hpp"

#ifdef TIME_WARP_HAVE_AI
#include "timewarp/ui/ai_panel.hpp"
#endif

#include <QFrame>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <QtConcurrent/QtConcurrentRun>

namespace timewarp::ui {

AssistantPanel::AssistantPanel(QWidget* parent) : QFrame{parent} {
    setObjectName(QStringLiteral("assistantPanel"));

    auto* layout = new QVBoxLayout{this};
    layout->setContentsMargins(0, 0, 0, 0);
    mode_tabs_ = new QTabWidget{this};
    mode_tabs_->setObjectName(QStringLiteral("assistantModeTabs"));
    layout->addWidget(mode_tabs_);

    analysis_page_ = new QWidget{mode_tabs_};
    auto* page = new QVBoxLayout{analysis_page_};
    page->setContentsMargins(6, 6, 6, 6);

    auto* header = new QHBoxLayout;
    summary_ = new QLabel{tr("No analysis yet."), analysis_page_};
    summary_->setWordWrap(true);
    header->addWidget(summary_, 1);
    cancel_ = new QToolButton{analysis_page_};
    cancel_->setText(tr("Cancel"));
    cancel_->setToolTip(tr("Stop the running analysis"));
    cancel_->setEnabled(false);
    connect(cancel_, &QToolButton::clicked, this, &AssistantPanel::cancel);
    header->addWidget(cancel_);
    page->addLayout(header);

    auto* scroll = new QScrollArea{analysis_page_};
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    rows_ = new QWidget{scroll};
    rows_layout_ = new QVBoxLayout{rows_};
    rows_layout_->setContentsMargins(0, 0, 0, 0);
    rows_layout_->addStretch(1);
    scroll->setWidget(rows_);
    page->addWidget(scroll, 1);
    mode_tabs_->addTab(analysis_page_, tr("Analysis"));
    mode_tabs_->setTabToolTip(mode_tabs_->count() - 1,
                              tr("Deterministic analysis: no service, no network"));

#ifdef TIME_WARP_HAVE_AI
    ai_page_ = new AiPanel{mode_tabs_};
    mode_tabs_->addTab(ai_page_, tr("Ask"));
    mode_tabs_->setTabToolTip(mode_tabs_->count() - 1,
                              tr("Ask a configured AI service about the program"));
    connect(ai_page_, &AiPanel::configureRequested, this,
            &AssistantPanel::configureAiRequested);
    connect(ai_page_, &AiPanel::insertRequested, this,
            &AssistantPanel::insertAiCodeRequested);
    connect(ai_page_, &AiPanel::usageChanged, this, &AssistantPanel::aiUsageChanged);
    connect(ai_page_, &AiPanel::statusMessage, this, &AssistantPanel::statusMessage);
#endif
}

void AssistantPanel::showAnalysisPage() {
    if (mode_tabs_ != nullptr) {
        mode_tabs_->setCurrentWidget(analysis_page_);
    }
}

#ifdef TIME_WARP_HAVE_AI
void AssistantPanel::showAskPage() {
    if (mode_tabs_ != nullptr && ai_page_ != nullptr) {
        mode_tabs_->setCurrentWidget(ai_page_);
    }
}

void AssistantPanel::setAiConfig(const timewarp::ai::Config& config) {
    if (ai_page_ != nullptr) {
        ai_page_->setConfig(config);
        const int index = mode_tabs_->indexOf(ai_page_);
        if (index >= 0) {
            // The tab stays one word; the mode is named at the top of the page, so
            // a narrow dock does not turn "Analysis" into an ellipsis.
            mode_tabs_->setTabToolTip(
                index, tr("Ask a model — %1").arg(ai_page_->modeLabel()));
        }
    }
}

const timewarp::ai::Config& AssistantPanel::aiConfig() const noexcept {
    static const timewarp::ai::Config empty;
    return ai_page_ != nullptr ? ai_page_->config() : empty;
}

void AssistantPanel::setAiContextProvider(
    std::function<timewarp::ai::Context()> provider) {
    if (ai_page_ != nullptr) {
        ai_page_->setContextProvider(std::move(provider));
    }
}

void AssistantPanel::ask(timewarp::ai::Task task, const QString& input) {
    showAskPage();
    if (ai_page_ != nullptr) {
        ai_page_->ask(task, input);
    }
}

void AssistantPanel::focusAiQuestion() {
    if (ai_page_ != nullptr) {
        ai_page_->focusInput();
    }
}

void AssistantPanel::clearAiConversation() {
    if (ai_page_ != nullptr) {
        ai_page_->clearConversation();
    }
}

bool AssistantPanel::aiConfigured() const {
    return ai_page_ != nullptr && ai_page_->configured();
}

bool AssistantPanel::aiBusy() const { return ai_page_ != nullptr && ai_page_->busy(); }

void AssistantPanel::setConversationDirectory(const QString& directory) {
    if (ai_page_ != nullptr) {
        ai_page_->setConversationDirectory(directory);
    }
}
#endif

void AssistantPanel::setContext(Language language, const QString& text) {
    language_ = language;
    text_ = text;
}

void AssistantPanel::run(AssistantTask task) {
    if (running_) {
        return;
    }
    task_ = task;
    cancelled_.store(false);
    running_ = true;
    cancel_->setEnabled(true);
    emit statusMessage(tr("Analyzing…"));

    const Language language = language_;
    const QString text = text_;
    auto* watcher = new QFutureWatcher<AssistantReport>{this};
    connect(watcher, &QFutureWatcher<AssistantReport>::finished, this, [this, watcher] {
        running_ = false;
        cancel_->setEnabled(false);
        display(watcher->result());
        watcher->deleteLater();
        if (findings_.isEmpty()) {
            emit statusMessage(tr("Assistant finished."));
        }
    });
    watcher->setFuture(
        QtConcurrent::run([language, text, task, this] {
            return runAssistant(task, language, text, &cancelled_);
        }));
}

void AssistantPanel::runBlocking(AssistantTask task) {
    if (running_) {
        return;
    }
    task_ = task;
    cancelled_.store(false);
    running_ = true;
    display(runAssistant(task, language_, text_, &cancelled_));
    running_ = false;
}

void AssistantPanel::cancel() {
    cancelled_.store(true);
    cancel_->setEnabled(false);
    emit statusMessage(tr("Stopping…"));
}

bool AssistantPanel::busy() const noexcept {
    return running_;
}

QString AssistantPanel::renderedText() const {
    QStringList lines;
    if (summary_ != nullptr) {
        lines << summary_->text();
    }
    for (const AssistantFinding& finding : findings_) {
        QString head = finding.title;
        if (finding.kind == AssistantFinding::Kind::Suggestion && finding.line > 0) {
            head += QStringLiteral(" (line %1, column %2)").arg(finding.line).arg(finding.column);
        }
        lines << head;
        if (!finding.detail.isEmpty()) {
            lines << finding.detail;
        }
    }
    return lines.join(QLatin1Char('\n'));
}

void AssistantPanel::display(const AssistantReport& report) {
    findings_ = report.findings;
    clearRows();
    summary_->setText(report.summary);
    for (int index = 0; index < findings_.size(); ++index) {
        const AssistantFinding& finding = findings_.at(index);
        auto* row = new QFrame{rows_};
        row->setFrameShape(QFrame::StyledPanel);
        auto* box = new QVBoxLayout{row};
        box->setContentsMargins(6, 4, 6, 4);

        auto* title = new QLabel{finding.title, row};
        title->setWordWrap(true);
        box->addWidget(title);

        if (!finding.detail.isEmpty()) {
            auto* detail = new QLabel{finding.detail, row};
            detail->setWordWrap(true);
            box->addWidget(detail);
        }
        if (finding.isReplaceable()) {
            auto* apply = new QPushButton{
                tr("Apply: %1").arg(finding.replacement), row};
            apply->setObjectName(QStringLiteral("assistantApplyButton"));
            apply->setToolTip(finding.reason);
            const int finding_index = index;
            connect(apply, &QPushButton::clicked, this, [this, finding_index] {
                applyFinding(finding_index);
            });
            box->addWidget(apply, 0, Qt::AlignLeft);
        }
        rows_layout_->insertWidget(rows_layout_->count() - 1, row);
    }
}

void AssistantPanel::clearRows() {
    while (rows_layout_->count() > 1) {
        QLayoutItem* item = rows_layout_->takeAt(0);
        if (item->widget() != nullptr) {
            item->widget()->deleteLater();
        }
        delete item;
    }
}

void AssistantPanel::applyFinding(int index) {
    if (index < 0 || index >= findings_.size()) {
        return;
    }
    const AssistantFinding& finding = findings_.at(index);
    if (!finding.isReplaceable()) {
        return;
    }
    emit applyRequested(finding.line, finding.column, finding.length, finding.replacement);
}

}  // namespace timewarp::ui
