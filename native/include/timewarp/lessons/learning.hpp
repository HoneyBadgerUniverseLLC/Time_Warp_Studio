// SPDX-License-Identifier: AGPL-3.0-only
//
// Optional learning mode: points, achievements and challenges earned from
// verified accomplishments.
//
// The curriculum's ProgressStore already records where a learner got to. This
// is the layer above it: badges and points derived from *completed* work, not
// from clicks, attempts or streaks. Credit is idempotent -- a lesson or a
// challenge is credited once, and the points are the sum of the credited items,
// so there is no code path that can award the same work twice.
//
// The store keeps its own file beside the progress file, so an older build's
// progress.json is never rewritten here and a learner's place survives this
// feature arriving. A file that cannot be read is recovered from rather than
// thrown at the learner.

#pragma once

#include <set>
#include <string>
#include <vector>

#include <QSet>
#include <QString>

#include "timewarp/lessons/curriculum.hpp"
#include "timewarp/lessons/verify.hpp"

namespace timewarp::lessons {

/// One badge, earned when its requirement is met by the credited work.
struct Achievement {
    std::string id;
    std::string name;
    std::string description;
};

/// An adapted historical exercise, judged by the same verifier the lessons use.
struct Challenge {
    std::string id;
    std::string title;
    std::string description;
    lang::Language language = lang::Language::Basic;
    Checkpoint checkpoint;
    int points = 0;
};

/// The achievements are derived from these two facts, so the tests assert the
/// derivation rather than a stored flag.
struct LearningSummary {
    int points = 0;
    int lessons_completed = 0;
    int challenges_completed = 0;
    int challenge_languages = 0;
    std::vector<Achievement> unlocked;
    int achievements_total = 0;
};

class LearningStore {
public:
    /// `$TIME_WARP_DATA_DIR/learning.json`, or `~/.time_warp/learning.json`.
    [[nodiscard]] static QString default_path();

    /// Reads the store. A missing file is an empty store; a corrupt one is
    /// recovered from and `recovered()` answers true so a test can prove it.
    [[nodiscard]] bool load(const QString& path, QString* error = nullptr);
    [[nodiscard]] bool load_default(QString* error = nullptr);

    /// Writes through `QSaveFile`, so a failed write leaves the previous file.
    [[nodiscard]] bool save(QString* error = nullptr) const;

    /// Whether the file on disk was unreadable and was recovered from.
    [[nodiscard]] bool recovered() const noexcept { return recovered_; }

    /// The adapted challenges, in the order the dashboard lists them.
    [[nodiscard]] const std::vector<Challenge>& challenges() const noexcept {
        return challenges_;
    }

    /// Every achievement with its requirement, in the order the dashboard lists.
    [[nodiscard]] std::vector<Achievement> achievements() const;

    /// Records a lesson the verifier just passed. Answers true only when this
    /// is the first time that lesson earned credit, so a repeat cannot score.
    [[nodiscard]] bool record_lesson_completed(const std::string& lesson_id);

    /// Records a challenge the verifier just passed. Unknown ids are refused.
    [[nodiscard]] bool record_challenge_completed(const std::string& challenge_id);

    [[nodiscard]] bool is_lesson_credited(const std::string& lesson_id) const;
    [[nodiscard]] bool is_challenge_completed(const std::string& challenge_id) const;

    /// Derived counts and the unlocked badges; see `LearningSummary`.
    [[nodiscard]] LearningSummary summary() const;

    /// Forgets all earned credit. The curriculum and the challenges are data,
    /// so they are untouched.
    void reset();

    /// The store as an indented JSON document, for File > Export.
    [[nodiscard]] QString export_json() const;

private:
    [[nodiscard]] std::set<std::string> challenge_languages_earned() const;

    QString path_;
    QSet<QString> lessons_earned_;
    QSet<QString> challenges_earned_;
    bool recovered_ = false;
    std::vector<Challenge> challenges_;
};

}  // namespace timewarp::lessons
