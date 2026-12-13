// SPDX-License-Identifier: AGPL-3.0-only
//
// Tests for optional Learning Mode.
//
// Credit is derived from the earned sets, so the interesting failures are the
// ones a naive implementation gets wrong: awarding the same lesson twice,
// writing a corrupt file that bricks the dashboard, and a challenge whose
// starter already passes or whose solution does not. Each adapted challenge is
// judged here by the same verifier the Lessons panel uses.

#include <cstdio>

#include <QApplication>
#include <QCoreApplication>

#include "check.hpp"
#include "temp_dir.hpp"
#include "timewarp/lessons/learning.hpp"
#include "timewarp/lessons/verify.hpp"
#include "timewarp/ui/learning_panel.hpp"

namespace {

using timewarp::lessons::LearningStore;
using timewarp::lessons::LearningSummary;

void announce(const char* name) {
    std::printf("-- %s\n", name);
    std::fflush(stdout);
}

void test_challenge_solutions_pass_and_starters_fail() {
    announce("challenge solutions pass and starters fail");
    LearningStore store;
    TW_CHECK(store.load(QStringLiteral("/nonexistent/learning.json")));
    for (const timewarp::lessons::Challenge& challenge : store.challenges()) {
        const timewarp::lessons::VerifyResult solution = timewarp::lessons::verify_checkpoint(
            challenge.checkpoint, challenge.language, challenge.checkpoint.solution);
        TW_CHECK(solution.passed);
        const timewarp::lessons::VerifyResult starter = timewarp::lessons::verify_checkpoint(
            challenge.checkpoint, challenge.language, challenge.checkpoint.starter_code);
        TW_CHECK(!starter.passed);
    }
}

void test_duplicate_credit_is_refused() {
    announce("duplicate credit is refused");
    tw::test::TempDir dir;
    TW_CHECK(dir.valid());
    const QString path = dir.path(QStringLiteral("learning.json"));
    LearningStore store;
    TW_CHECK(store.load(path));
    TW_CHECK(store.record_lesson_completed("basic_first_steps"));
    TW_CHECK(!store.record_lesson_completed("basic_first_steps"));
    TW_CHECK(store.record_challenge_completed("square"));
    TW_CHECK(!store.record_challenge_completed("square"));
    TW_CHECK_EQ(store.summary().points, 10 + 20);
    TW_CHECK_EQ(store.summary().lessons_completed, 1);
    TW_CHECK_EQ(store.summary().challenges_completed, 1);
}

void test_reload_keeps_credit() {
    announce("reload keeps credit");
    tw::test::TempDir dir;
    TW_CHECK(dir.valid());
    const QString path = dir.path(QStringLiteral("learning.json"));
    {
        LearningStore store;
        TW_CHECK(store.load(path));
        TW_CHECK(store.record_lesson_completed("pilot_talking"));
        TW_CHECK(store.record_challenge_completed("calculator"));
    }
    LearningStore store;
    TW_CHECK(store.load(path));
    TW_CHECK(store.is_lesson_credited("pilot_talking"));
    TW_CHECK(store.is_challenge_completed("calculator"));
    TW_CHECK_EQ(store.summary().points, 10 + 30);
}

void test_a_corrupt_file_is_recovered_from() {
    announce("a corrupt file is recovered from");
    tw::test::TempDir dir;
    TW_CHECK(dir.valid());
    const QString path = dir.write(QStringLiteral("learning.json"), "not json at all");
    TW_CHECK(!path.isEmpty());
    LearningStore store;
    TW_CHECK(store.load(path));
    TW_CHECK(store.recovered());
    TW_CHECK_EQ(store.summary().points, 0);
    // And the next save replaces it rather than refusing.
    TW_CHECK(store.record_challenge_completed("square"));
    LearningStore again;
    TW_CHECK(again.load(path));
    TW_CHECK(!again.recovered());
    TW_CHECK(again.is_challenge_completed("square"));
}

void test_reset_clears_everything() {
    announce("reset clears everything");
    tw::test::TempDir dir;
    TW_CHECK(dir.valid());
    const QString path = dir.path(QStringLiteral("learning.json"));
    LearningStore store;
    TW_CHECK(store.load(path));
    TW_CHECK(store.record_lesson_completed("logo_shapes"));
    TW_CHECK(store.record_challenge_completed("star"));
    TW_CHECK(store.summary().points > 0);
    store.reset();
    TW_CHECK_EQ(store.summary().points, 0);
    TW_CHECK_EQ(store.summary().lessons_completed, 0);
    TW_CHECK(!store.is_challenge_completed("star"));
}

void test_unknown_challenge_is_refused() {
    announce("unknown challenge is refused");
    LearningStore store;
    TW_CHECK(store.load(QStringLiteral("/nonexistent/learning.json")));
    TW_CHECK(!store.record_challenge_completed("not-a-challenge"));
    TW_CHECK_EQ(store.summary().points, 0);
}

void test_learning_does_not_touch_progress() {
    announce("learning does not touch progress");
    tw::test::TempDir dir;
    TW_CHECK(dir.valid());
    dir.useAsDataDir();
    const QString progress = dir.path(QStringLiteral("progress.json"));
    dir.write(QStringLiteral("progress.json"),
              QByteArrayLiteral("{\"version\":1,\"lessons\":{}}"));
    LearningStore store;
    TW_CHECK(store.load_default());
    TW_CHECK(store.record_challenge_completed("square"));
    // The progress file's exact bytes are the learner's place; learning mode
    // must never rewrite them.
    QFile file{progress};
    TW_CHECK(file.open(QIODevice::ReadOnly));
    TW_CHECK_EQ(file.readAll(), QByteArrayLiteral("{\"version\":1,\"lessons\":{}}"));
    dir.restoreDataDir();
}

void test_data_directory_is_respected() {
    announce("data directory is respected");
    tw::test::TempDir dir;
    TW_CHECK(dir.valid());
    dir.useAsDataDir();
    const QString path = LearningStore::default_path();
    TW_CHECK(path.startsWith(dir.path()));
    TW_CHECK(path.endsWith(QStringLiteral("/learning.json")));
    dir.restoreDataDir();
}

void test_two_stores_are_isolated() {
    announce("two stores are isolated");
    tw::test::TempDir first;
    tw::test::TempDir second;
    TW_CHECK(first.valid());
    TW_CHECK(second.valid());
    LearningStore a;
    LearningStore b;
    TW_CHECK(a.load(first.path(QStringLiteral("learning.json"))));
    TW_CHECK(b.load(second.path(QStringLiteral("learning.json"))));
    TW_CHECK(a.record_challenge_completed("square"));
    TW_CHECK(!b.is_challenge_completed("square"));
}

void test_disabled_mode_hides_the_dashboard() {
    announce("disabled mode hides the dashboard");
    LearningStore store;
    TW_CHECK(store.load(QStringLiteral("/nonexistent/learning.json")));
    timewarp::ui::LearningPanel panel;
    panel.setStore(&store);
    panel.setEnabled(false);
    TW_CHECK(panel.renderedText().contains(QStringLiteral("off")));
    panel.setEnabled(true);
    TW_CHECK(panel.renderedText().contains(QStringLiteral("points")));
}

void test_summary_derives_badges() {
    announce("summary derives badges");
    LearningStore store;
    TW_CHECK(store.load(QStringLiteral("/nonexistent/learning.json")));
    TW_CHECK(store.record_lesson_completed("basic_first_steps"));
    TW_CHECK(store.record_challenge_completed("square"));
    TW_CHECK(store.record_challenge_completed("calculator"));
    TW_CHECK(store.record_challenge_completed("countdown"));
    const LearningSummary summary = store.summary();
    TW_CHECK(summary.points == 10 + 20 + 30 + 40);
    TW_CHECK(summary.challenge_languages == 3);
    bool has_polyglot = false;
    for (const timewarp::lessons::Achievement& badge : summary.unlocked) {
        if (badge.id == "polyglot") {
            has_polyglot = true;
        }
    }
    TW_CHECK(has_polyglot);
}

}  // namespace

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app{argc, argv};
    QCoreApplication::setOrganizationName(QStringLiteral("TimeWarpTests"));
    QCoreApplication::setApplicationName(QStringLiteral("LearningTests"));

    test_challenge_solutions_pass_and_starters_fail();
    test_duplicate_credit_is_refused();
    test_reload_keeps_credit();
    test_a_corrupt_file_is_recovered_from();
    test_reset_clears_everything();
    test_unknown_challenge_is_refused();
    test_learning_does_not_touch_progress();
    test_data_directory_is_respected();
    test_two_stores_are_isolated();
    test_disabled_mode_hides_the_dashboard();
    test_summary_derives_badges();

    return tw::test::summary("learning");
}
