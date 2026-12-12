// SPDX-License-Identifier: AGPL-3.0-only

#include "timewarp/ui/assistant_panel.hpp"

#include <QFrame>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include <QtConcurrent/QtConcurrentRun>

namespace timewarp::ui {

AssistantPanel::AssistantPanel(QWidget* parent) : QFrame{parent} {
    setObjectName(QStringLiteral("assistantPanel"));

    auto* layout = new QVBoxLayout{this};
    layout->setContentsMargins(6, 6, 6, 6);

    auto* header = new QHBoxLayout;
    summary_ = new QLabel{tr("No analysis yet."), this};
    summary_->setWordWrap(true);
    header->addWidget(summary_, 1);
    cancel_ = new QToolButton{this};
    cancel_->setText(tr("Cancel"));
    cancel_->setToolTip(tr("Stop the running analysis"));
    cancel_->setEnabled(false);
    connect(cancel_, &QToolButton::clicked, this, &AssistantPanel::cancel);
    header->addWidget(cancel_);
    layout->addLayout(header);

    auto* scroll = new QScrollArea{this};
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    rows_ = new QWidget{scroll};
    rows_layout_ = new QVBoxLayout{rows_};
    rows_layout_->setContentsMargins(0, 0, 0, 0);
    rows_layout_->addStretch(1);
    scroll->setWidget(rows_);
    layout->addWidget(scroll, 1);
}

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
