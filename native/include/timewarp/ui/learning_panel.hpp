// SPDX-License-Identifier: AGPL-3.0-only
//
// The optional Learning Mode dashboard.
//
// A quiet page: it lists the points, badges and challenges derived from the
// learner's verified work, with one Check button per challenge and one Reset.
// It never notifies, ranks or nags. Credit is the LearningStore's job; this
// panel only renders it and asks the window to verify a challenge.

#pragma once

#include <QFrame>
#include <QList>

class QLabel;
class QVBoxLayout;

namespace timewarp::lessons {
class LearningStore;
}

namespace timewarp::ui {

class LearningPanel final : public QFrame {
    Q_OBJECT

public:
    explicit LearningPanel(QWidget* parent = nullptr);

    /// The store the panel renders. Null until the window attaches one.
    void setStore(lessons::LearningStore* store);
    /// Learning mode on or off. Off, the page says so and records nothing.
    void setEnabled(bool enabled);
    [[nodiscard]] bool enabled() const noexcept { return enabled_; }

    /// Rebuilds the page from the store. Called after any credit changes.
    void refresh();

    /// The page's text, for a test to read without reaching into widgets.
    [[nodiscard]] QString renderedText() const;

signals:
    /// The learner pressed Check on a challenge; the window verifies the
    /// current document against it and records the result.
    void checkChallengeRequested(const QString& challenge_id);
    /// The learner pressed Try it; the window opens the starter in a document.
    void openChallengeRequested(const QString& challenge_id);
    /// The learner pressed Reset; the window asks and then clears the store.
    void resetRequested();
    /// The learner pressed Export; the window asks for a path and writes JSON.
    void exportRequested();
    /// For the status bar.
    void statusMessage(const QString& message);

private:
    void clearRows();
    void addRow(QLabel* label);

    lessons::LearningStore* store_ = nullptr;
    bool enabled_ = true;
    QLabel* summary_ = nullptr;
    QWidget* rows_ = nullptr;
    QVBoxLayout* rows_layout_ = nullptr;
};

}  // namespace timewarp::ui
