// SPDX-License-Identifier: AGPL-3.0-only

#include "timewarp/lessons/learning.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

namespace timewarp::lessons {

namespace {

QString data_directory() {
    const QString override = qEnvironmentVariable("TIME_WARP_DATA_DIR").trimmed();
    if (!override.isEmpty()) {
        return override;
    }
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    return home + QStringLiteral("/.time_warp");
}

Checkpoint lines_checkpoint(std::vector<std::string> lines) {
    Checkpoint checkpoint;
    checkpoint.expect_lines = std::move(lines);
    return checkpoint;
}

Checkpoint turtle_checkpoint(int segments, bool returns_home) {
    Checkpoint checkpoint;
    TurtleExpectation turtle;
    turtle.segments = segments;
    turtle.returns_home = returns_home;
    checkpoint.expect_turtle = std::move(turtle);
    return checkpoint;
}

/// The historical exercises, re-spelled in the syntax the native engines run
/// and judged by the same verifier as a lesson checkpoint. Each carries a
/// starter that fails, so a learner has work to do, and a solution that passes.
std::vector<Challenge> make_challenges() {
    std::vector<Challenge> challenges;

    {
        Challenge calculator;
        calculator.id = "calculator";
        calculator.title = "Simple calculator";
        calculator.description =
            "Make a PILOT program that adds two numbers and prints the sum.";
        calculator.language = lang::Language::Pilot;
        calculator.points = 30;
        calculator.checkpoint = lines_checkpoint({"10 + 5 = 15"});
        calculator.checkpoint.title = "The calculator";
        calculator.checkpoint.starter_code = "C: A = 10\nC: B = 5\nEND";
        calculator.checkpoint.solution =
            "C: A = 10\nC: B = 5\nC: RESULT = A + B\n"
            "T: $A + $B = $RESULT\nEND";
        challenges.push_back(std::move(calculator));
    }

    {
        Challenge greeting;
        greeting.id = "greeting";
        greeting.title = "Personal greeting";
        greeting.description =
            "Store a name and print a greeting that uses it.";
        greeting.language = lang::Language::Pilot;
        greeting.points = 20;
        greeting.checkpoint = lines_checkpoint({"Hello, Alice!"});
        greeting.checkpoint.title = "The greeting";
        greeting.checkpoint.starter_code = "C:$NAME = Alice\nEND";
        greeting.checkpoint.solution = "C:$NAME = Alice\nT: Hello, $NAME!\nEND";
        challenges.push_back(std::move(greeting));
    }

    {
        Challenge square;
        square.id = "square";
        square.title = "Perfect square";
        square.description = "Draw a square with 100-step sides.";
        square.language = lang::Language::Logo;
        square.points = 20;
        square.checkpoint = turtle_checkpoint(4, true);
        square.checkpoint.title = "The square";
        square.checkpoint.starter_code = "; Draw a square here";
        square.checkpoint.solution = "REPEAT 4 [FORWARD 100 RIGHT 90]";
        challenges.push_back(std::move(square));
    }

    {
        Challenge star;
        star.id = "star";
        star.title = "Five-pointed star";
        star.description = "Draw a five-pointed star.";
        star.language = lang::Language::Logo;
        star.points = 40;
        star.checkpoint = turtle_checkpoint(5, true);
        star.checkpoint.title = "The star";
        star.checkpoint.starter_code = "; Draw a star here";
        star.checkpoint.solution = "REPEAT 5 [FORWARD 100 RIGHT 144]";
        challenges.push_back(std::move(star));
    }

    {
        Challenge countdown;
        countdown.id = "countdown";
        countdown.title = "Countdown";
        countdown.description = "Print the numbers 10 down to 1, then Blast off!";
        countdown.language = lang::Language::Basic;
        countdown.points = 40;
        countdown.checkpoint = lines_checkpoint(
            {"10", "9", "8", "7", "6", "5", "4", "3", "2", "1", "Blast off!"});
        countdown.checkpoint.title = "The countdown";
        countdown.checkpoint.starter_code = "10 REM Countdown\n20 END";
        countdown.checkpoint.solution =
            "10 FOR I = 10 TO 1 STEP -1\n20 PRINT I\n30 NEXT I\n"
            "40 PRINT \"Blast off!\"\n50 END";
        challenges.push_back(std::move(countdown));
    }

    {
        Challenge golf;
        golf.id = "golf_hello";
        golf.title = "Code golf: Hello, World!";
        golf.description = "Print Hello World in the fewest PILOT units.";
        golf.language = lang::Language::Pilot;
        golf.points = 35;
        golf.checkpoint = lines_checkpoint({"Hello World"});
        golf.checkpoint.title = "The golf";
        golf.checkpoint.starter_code = "END";
        golf.checkpoint.solution = "T:Hello World\nEND";
        challenges.push_back(std::move(golf));
    }

    return challenges;
}

}  // namespace

QString LearningStore::default_path() {
    return data_directory() + QStringLiteral("/learning.json");
}

bool LearningStore::load(const QString& path, QString* error) {
    // The store cannot fail to load: a missing file is empty, and a corrupt one
    // is recovered from. `error` is kept in the signature so the callers read
    // the same shape as ProgressStore.
    Q_UNUSED(error);
    path_ = path;
    lessons_earned_.clear();
    challenges_earned_.clear();
    recovered_ = false;
    challenges_ = make_challenges();

    QFile file{path_};
    if (!file.open(QIODevice::ReadOnly)) {
        return true;  // no file yet: an empty store, not a failure
    }
    QJsonParseError parse{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parse);
    file.close();
    if (document.isNull() || !document.isObject()) {
        recovered_ = true;
        return true;  // a corrupt file is worth less than the credit it held
    }

    const QJsonObject object = document.object();
    const QJsonArray lessons = object.value(QStringLiteral("lessons")).toArray();
    for (const QJsonValue& value : lessons) {
        if (value.isString()) {
            lessons_earned_.insert(value.toString());
        }
    }
    const QJsonArray challenges = object.value(QStringLiteral("challenges")).toArray();
    for (const QJsonValue& value : challenges) {
        if (value.isString()) {
            challenges_earned_.insert(value.toString());
        }
    }
    return true;
}

bool LearningStore::load_default(QString* error) {
    return load(default_path(), error);
}

bool LearningStore::save(QString* error) const {
    const QFileInfo info{path_};
    if (!QDir{}.mkpath(info.absolutePath())) {
        if (error != nullptr) {
            *error = QStringLiteral("cannot create %1").arg(info.absolutePath());
        }
        return false;
    }

    QJsonArray lessons;
    QList<QString> sorted_lessons = lessons_earned_.values();
    std::sort(sorted_lessons.begin(), sorted_lessons.end());
    for (const QString& id : sorted_lessons) {
        lessons.append(id);
    }
    QJsonArray challenges;
    QList<QString> sorted_challenges = challenges_earned_.values();
    std::sort(sorted_challenges.begin(), sorted_challenges.end());
    for (const QString& id : sorted_challenges) {
        challenges.append(id);
    }

    QJsonObject payload;
    payload.insert(QStringLiteral("version"), 1);
    payload.insert(QStringLiteral("lessons"), lessons);
    payload.insert(QStringLiteral("challenges"), challenges);

    QSaveFile file{path_};
    if (!file.open(QIODevice::WriteOnly)) {
        if (error != nullptr) {
            *error = file.errorString();
        }
        return false;
    }
    file.write(QJsonDocument{payload}.toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error != nullptr) {
            *error = file.errorString();
        }
        return false;
    }
    return true;
}

std::vector<Achievement> LearningStore::achievements() const {
    return {
        {"first_lesson", "First lesson", "Complete one lesson."},
        {"five_lessons", "Five lessons", "Complete five lessons."},
        {"first_challenge", "First challenge", "Complete one challenge."},
        {"challenge_square", "Square", "Draw the square."},
        {"challenge_star", "Star", "Draw the five-pointed star."},
        {"challenge_calculator", "Calculator", "Make the calculator."},
        {"challenge_greeting", "Greeting", "Write the greeting."},
        {"challenge_countdown", "Countdown", "Count down and blast off."},
        {"challenge_golf", "Code golf", "Win the Hello, World! golf."},
        {"polyglot", "Polyglot", "Complete challenges in three languages."},
    };
}

bool LearningStore::record_lesson_completed(const std::string& lesson_id) {
    const QString key = QString::fromStdString(lesson_id);
    if (lessons_earned_.contains(key)) {
        return false;
    }
    lessons_earned_.insert(key);
    static_cast<void>(save());
    return true;
}

bool LearningStore::record_challenge_completed(const std::string& challenge_id) {
    const auto found = std::find_if(challenges_.begin(), challenges_.end(),
                                    [&](const Challenge& challenge) {
                                        return challenge.id == challenge_id;
                                    });
    if (found == challenges_.end()) {
        return false;
    }
    const QString key = QString::fromStdString(challenge_id);
    if (challenges_earned_.contains(key)) {
        return false;
    }
    challenges_earned_.insert(key);
    static_cast<void>(save());
    return true;
}

bool LearningStore::is_lesson_credited(const std::string& lesson_id) const {
    return lessons_earned_.contains(QString::fromStdString(lesson_id));
}

bool LearningStore::is_challenge_completed(const std::string& challenge_id) const {
    return challenges_earned_.contains(QString::fromStdString(challenge_id));
}

std::set<std::string> LearningStore::challenge_languages_earned() const {
    std::set<std::string> languages;
    for (const Challenge& challenge : challenges_) {
        if (challenges_earned_.contains(QString::fromStdString(challenge.id))) {
            languages.insert(std::string{lang::display_name(challenge.language)});
        }
    }
    return languages;
}

LearningSummary LearningStore::summary() const {
    LearningSummary result;
    result.lessons_completed = static_cast<int>(lessons_earned_.size());
    result.challenges_completed = static_cast<int>(challenges_earned_.size());
    result.challenge_languages = static_cast<int>(challenge_languages_earned().size());
    result.achievements_total = static_cast<int>(achievements().size());

    for (const Challenge& challenge : challenges_) {
        if (challenges_earned_.contains(QString::fromStdString(challenge.id))) {
            result.points += challenge.points;
        }
    }
    result.points += result.lessons_completed * 10;

    const auto add = [&](const char* id) {
        for (const Achievement& achievement : achievements()) {
            if (achievement.id == id) {
                result.unlocked.push_back(achievement);
                return;
            }
        }
    };
    if (result.lessons_completed >= 1) {
        add("first_lesson");
    }
    if (result.lessons_completed >= 5) {
        add("five_lessons");
    }
    if (result.challenges_completed >= 1) {
        add("first_challenge");
    }
    if (is_challenge_completed("square")) {
        add("challenge_square");
    }
    if (is_challenge_completed("star")) {
        add("challenge_star");
    }
    if (is_challenge_completed("calculator")) {
        add("challenge_calculator");
    }
    if (is_challenge_completed("greeting")) {
        add("challenge_greeting");
    }
    if (is_challenge_completed("countdown")) {
        add("challenge_countdown");
    }
    if (is_challenge_completed("golf_hello")) {
        add("challenge_golf");
    }
    if (result.challenge_languages >= 3) {
        add("polyglot");
    }
    return result;
}

void LearningStore::reset() {
    lessons_earned_.clear();
    challenges_earned_.clear();
    static_cast<void>(save());
}

QString LearningStore::export_json() const {
    QJsonObject payload;
    payload.insert(QStringLiteral("version"), 1);
    payload.insert(QStringLiteral("points"), summary().points);

    QJsonArray lessons;
    QList<QString> sorted_lessons = lessons_earned_.values();
    std::sort(sorted_lessons.begin(), sorted_lessons.end());
    for (const QString& id : sorted_lessons) {
        lessons.append(id);
    }
    payload.insert(QStringLiteral("lessons"), lessons);

    QJsonArray challenges;
    QList<QString> sorted_challenges = challenges_earned_.values();
    std::sort(sorted_challenges.begin(), sorted_challenges.end());
    for (const QString& id : sorted_challenges) {
        challenges.append(id);
    }
    payload.insert(QStringLiteral("challenges"), challenges);
    return QString::fromUtf8(QJsonDocument{payload}.toJson(QJsonDocument::Indented));
}

}  // namespace timewarp::lessons
