// SPDX-License-Identifier: AGPL-3.0-only

#include "timewarp/ui/learning_panel.hpp"

#include <QCheckBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

#include "timewarp/lessons/learning.hpp"

namespace timewarp::ui {

namespace {
QString status_word(bool unlocked) {
    return unlocked ? QStringLiteral("Unlocked") : QStringLiteral("Locked");
}
}  // namespace

LearningPanel::LearningPanel(QWidget* parent) : QFrame{parent} {
    setObjectName(QStringLiteral("learningPanel"));

    auto* layout = new QVBoxLayout{this};
    layout->setContentsMargins(6, 6, 6, 6);

    auto* header = new QHBoxLayout;
    auto* title = new QLabel{tr("Learning mode"), this};
    header->addWidget(title, 1);
    auto* toggle = new QCheckBox{tr("On"), this};
    toggle->setChecked(true);
    toggle->setObjectName(QStringLiteral("learningToggle"));
    connect(toggle, &QCheckBox::toggled, this, [this](bool on) {
        enabled_ = on;
        refresh();
    });
    header->addWidget(toggle);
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

    auto* footer = new QHBoxLayout;
    auto* reset = new QPushButton{tr("Reset"), this};
    reset->setObjectName(QStringLiteral("learningReset"));
    connect(reset, &QPushButton::clicked, this, &LearningPanel::resetRequested);
    footer->addWidget(reset);
    auto* export_button = new QPushButton{tr("Export"), this};
    export_button->setObjectName(QStringLiteral("learningExport"));
    connect(export_button, &QPushButton::clicked, this, &LearningPanel::exportRequested);
    footer->addWidget(export_button);
    footer->addStretch(1);
    layout->addLayout(footer);

    summary_ = new QLabel{this};
    refresh();
}

void LearningPanel::setStore(lessons::LearningStore* store) {
    store_ = store;
    refresh();
}

void LearningPanel::setEnabled(bool enabled) {
    enabled_ = enabled;
    refresh();
}

void LearningPanel::refresh() {
    clearRows();
    if (!enabled_) {
        summary_->setText(tr("Learning mode is off. Turn it on to see points and badges."));
        return;
    }
    if (store_ == nullptr) {
        summary_->setText(tr("Learning mode is not available in this build."));
        return;
    }

    const lessons::LearningSummary summary = store_->summary();
    summary_->setText(tr("%1 points — %2 lessons, %3 challenges completed")
                          .arg(summary.points)
                          .arg(summary.lessons_completed)
                          .arg(summary.challenges_completed));

    auto* achievements_title = new QLabel{
        tr("Badges (%1 of %2)").arg(summary.unlocked.size()).arg(summary.achievements_total),
        rows_};
    achievements_title->setObjectName(QStringLiteral("learningBadgesTitle"));
    addRow(achievements_title);

    for (const lessons::Achievement& achievement : store_->achievements()) {
        const bool unlocked =
            std::any_of(summary.unlocked.begin(), summary.unlocked.end(),
                        [&](const lessons::Achievement& earned) {
                            return earned.id == achievement.id;
                        });
        auto* row = new QLabel{
            tr("%1 — %2 (%3)").arg(status_word(unlocked),
                                   QString::fromStdString(achievement.name),
                                   QString::fromStdString(achievement.description)),
            rows_};
        row->setWordWrap(true);
        row->setObjectName(QStringLiteral("learningBadge_%1")
                               .arg(QString::fromStdString(achievement.id)));
        addRow(row);
    }

    auto* challenges_title = new QLabel{
        tr("Challenges (%1 of %2)")
            .arg(summary.challenges_completed)
            .arg(static_cast<int>(store_->challenges().size())),
        rows_};
    challenges_title->setObjectName(QStringLiteral("learningChallengesTitle"));
    addRow(challenges_title);

    for (const lessons::Challenge& challenge : store_->challenges()) {
        const bool completed =
            store_->is_challenge_completed(challenge.id);
        auto* row = new QFrame{rows_};
        row->setFrameShape(QFrame::StyledPanel);
        auto* box = new QVBoxLayout{row};
        box->setContentsMargins(6, 4, 6, 4);

        auto* head = new QLabel{
            tr("%1 — %2 points")
                .arg(QString::fromStdString(challenge.title))
                .arg(challenge.points),
            row};
        head->setObjectName(QStringLiteral("learningChallenge_%1")
                                .arg(QString::fromStdString(challenge.id)));
        box->addWidget(head);

        auto* body = new QLabel{QString::fromStdString(challenge.description), row};
        body->setWordWrap(true);
        box->addWidget(body);

        auto* status = new QLabel{
            completed ? tr("Completed") : tr("Not completed yet"), row};
        status->setObjectName(QStringLiteral("learningChallengeStatus_%1")
                                  .arg(QString::fromStdString(challenge.id)));
        box->addWidget(status);

        auto* buttons = new QHBoxLayout;
        auto* try_it = new QPushButton{tr("Try it"), row};
        const QString try_id = QString::fromStdString(challenge.id);
        connect(try_it, &QPushButton::clicked, this,
                [this, try_id] { emit openChallengeRequested(try_id); });
        buttons->addWidget(try_it);
        auto* check = new QPushButton{tr("Check"), row};
        check->setEnabled(!completed);
        const QString check_id = try_id;
        connect(check, &QPushButton::clicked, this,
                [this, check_id] { emit checkChallengeRequested(check_id); });
        buttons->addWidget(check);
        buttons->addStretch(1);
        box->addLayout(buttons);

        rows_layout_->insertWidget(rows_layout_->count() - 1, row);
    }
}

QString LearningPanel::renderedText() const {
    QStringList lines;
    if (summary_ != nullptr) {
        lines << summary_->text();
    }
    for (QLabel* label : findChildren<QLabel*>()) {
        if (label->objectName().startsWith(QLatin1String("learningBadge_")) ||
            label->objectName().startsWith(QLatin1String("learningChallenge_")) ||
            label->objectName().startsWith(QLatin1String("learningChallengeStatus_"))) {
            lines << label->text();
        }
    }
    return lines.join(QLatin1Char('\n'));
}

void LearningPanel::clearRows() {
    while (rows_layout_->count() > 1) {
        QLayoutItem* item = rows_layout_->takeAt(0);
        if (item->widget() != nullptr) {
            item->widget()->deleteLater();
        }
        delete item;
    }
}

void LearningPanel::addRow(QLabel* label) {
    rows_layout_->insertWidget(rows_layout_->count() - 1, label);
}

}  // namespace timewarp::ui
