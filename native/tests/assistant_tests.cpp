// SPDX-License-Identifier: AGPL-3.0-only
//
// Tests for the offline Code Assistant.
//
// The service is pure, so most of these are assertions on `runAssistant` alone:
// a valid program must come back clean, a misspelling must carry the one
// replacement the checker knows, and a word inside a string must not be read as
// a misspelling. The panel test is the GUI half: the report renders and Apply
// emits exactly the edit it should, without the panel writing to a document.
//
// Runs offscreen, like the other UI suites, so it needs no display.

#include <cstdio>

#include <QApplication>
#include <QCoreApplication>
#include <QPushButton>

#include "check.hpp"
#include "timewarp/ui/assistant.hpp"
#include "timewarp/ui/assistant_panel.hpp"

namespace {

using timewarp::ui::AssistantFinding;
using timewarp::ui::AssistantPanel;
using timewarp::ui::AssistantReport;
using timewarp::ui::AssistantTask;
using timewarp::ui::Language;
using timewarp::ui::canAssist;
using timewarp::ui::runAssistant;

void announce(const char* name) {
    std::printf("-- %s\n", name);
    std::fflush(stdout);
}

AssistantFinding* findingByRule(AssistantReport& report, const QString& rule) {
    for (AssistantFinding& finding : report.findings) {
        if (finding.rule == rule) {
            return &finding;
        }
    }
    return nullptr;
}

void test_valid_source_comes_back_clean() {
    announce("valid source comes back clean");
    const AssistantReport report = runAssistant(
        AssistantTask::Analyze, Language::Basic,
        QStringLiteral("10 PRINT \"HELLO\"\n20 END\n"));
    TW_CHECK(report.findings.isEmpty());
    TW_CHECK_EQ(report.summary, QStringLiteral("No problems found."));
}

void test_a_structural_error_is_an_issue() {
    announce("a structural error is an issue");
    AssistantReport report = runAssistant(
        AssistantTask::Analyze, Language::Basic,
        QStringLiteral("10 FOR I = 1 TO 3\n20 PRINT I\n"));
    TW_CHECK(!report.findings.isEmpty());
    const AssistantFinding* issue = findingByRule(report, QStringLiteral("basic.for-without-next"));
    TW_CHECK(issue != nullptr);
    if (issue != nullptr) {
        TW_CHECK(issue->kind == AssistantFinding::Kind::Issue);
        TW_CHECK(issue->line == 1);
        TW_CHECK(issue->severity == timewarp::ui::Diagnostic::Severity::Error);
    }
}

void test_a_typo_becomes_an_inline_suggestion() {
    announce("a typo becomes an inline suggestion");
    AssistantReport report = runAssistant(
        AssistantTask::Suggest, Language::Basic, QStringLiteral("10 PRNT \"HI\"\n"));
    TW_CHECK(!report.findings.isEmpty());
    const AssistantFinding* suggestion = findingByRule(report, QStringLiteral("typo.basic"));
    TW_CHECK(suggestion != nullptr);
    if (suggestion != nullptr) {
        TW_CHECK(suggestion->kind == AssistantFinding::Kind::Suggestion);
        TW_CHECK_EQ(suggestion->original, QStringLiteral("PRNT"));
        TW_CHECK_EQ(suggestion->replacement, QStringLiteral("PRINT"));
        TW_CHECK(suggestion->isReplaceable());
        TW_CHECK_EQ(suggestion->line, 1);
        TW_CHECK_EQ(suggestion->column, 4);
    }
}

void test_a_word_inside_a_string_is_not_a_typo() {
    announce("a word inside a string is not a typo");
    AssistantReport report = runAssistant(
        AssistantTask::Suggest, Language::Basic, QStringLiteral("10 PRINT \"PRNT\"\n"));
    TW_CHECK(findingByRule(report, QStringLiteral("typo.basic")) == nullptr);
}

void test_explain_reads_known_lines_and_marks_the_rest() {
    announce("explain reads known lines and marks the rest");
    AssistantReport report = runAssistant(
        AssistantTask::Explain, Language::Pilot,
        QStringLiteral("T:HELLO\nZ:UNKNOWN\nEND\n"));
    TW_CHECK_EQ(report.findings.size(), 3);
    if (report.findings.size() == 3) {
        TW_CHECK_EQ(report.findings.at(0).rule, QStringLiteral("assistant.explained"));
        TW_CHECK(report.findings.at(0).detail.contains(QStringLiteral("Prints")));
        TW_CHECK_EQ(report.findings.at(1).rule, QStringLiteral("assistant.unexplained"));
    }
}

void test_explain_error_decodes_a_known_message() {
    announce("explain error decodes a known message");
    AssistantReport report = runAssistant(
        AssistantTask::ExplainError, Language::Basic,
        QStringLiteral("❌ Division by zero"));
    TW_CHECK_EQ(report.findings.size(), 1);
    if (!report.findings.isEmpty()) {
        TW_CHECK(report.findings.at(0).kind == AssistantFinding::Kind::ErrorHelp);
        TW_CHECK(report.findings.at(0).detail.contains(QStringLiteral("divide")));
    }
}

void test_explain_error_falls_back_without_pretending() {
    announce("explain error falls back without pretending");
    AssistantReport report = runAssistant(
        AssistantTask::ExplainError, Language::Basic,
        QStringLiteral("❌ A message this table has never seen"));
    TW_CHECK_EQ(report.findings.size(), 1);
    if (!report.findings.isEmpty()) {
        TW_CHECK(report.findings.at(0).detail.contains(QStringLiteral("No specific help")));
    }
}

void test_analysis_never_runs_the_program() {
    announce("analysis never runs the program");
    // A program that would loop forever if run; the assistant must answer from
    // the text without any side effect, which this run returning is the proof of.
    const AssistantReport report = runAssistant(
        AssistantTask::Suggest, Language::Logo,
        QStringLiteral("REPEAT 1000 [FORWARD 10]\n"));
    TW_CHECK_EQ(report.summary, QStringLiteral("No suggestions."));
}

void test_cancellation_stops_between_lines() {
    announce("cancellation stops between lines");
    std::atomic_bool cancelled{true};
    QString source;
    for (int index = 0; index < 200; ++index) {
        source += QStringLiteral("T:LINE %1\n").arg(index);
    }
    const AssistantReport report =
        runAssistant(AssistantTask::Explain, Language::Pilot, source, &cancelled);
    TW_CHECK(report.cancelled);
}

void test_every_language_is_served() {
    announce("every language is served");
    for (const Language language : timewarp::ui::allLanguages()) {
        TW_CHECK(canAssist(language));
    }
}

void test_the_panel_renders_and_applies() {
    announce("the panel renders and applies");
    AssistantPanel panel;
    panel.setContext(Language::Basic, QStringLiteral("10 PRNT \"HI\"\n"));
    panel.runBlocking(AssistantTask::Suggest);
    TW_CHECK(panel.findingCount() >= 1);
    TW_CHECK(panel.renderedText().contains(QStringLiteral("PRINT")));

    int line = 0;
    int column = 0;
    int length = 0;
    QString replacement;
    QObject::connect(&panel, &AssistantPanel::applyRequested,
                     [&](int l, int c, int n, const QString& r) {
                         line = l;
                         column = c;
                         length = n;
                         replacement = r;
                     });
    QPushButton* apply = panel.findChild<QPushButton*>();
    TW_CHECK(apply != nullptr);
    if (apply != nullptr) {
        apply->click();
        TW_CHECK_EQ(line, 1);
        TW_CHECK_EQ(column, 4);
        TW_CHECK_EQ(length, 4);
        TW_CHECK_EQ(replacement, QStringLiteral("PRINT"));
    }
}

}  // namespace

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app{argc, argv};
    QCoreApplication::setOrganizationName(QStringLiteral("TimeWarpTests"));
    QCoreApplication::setApplicationName(QStringLiteral("AssistantTests"));

    test_valid_source_comes_back_clean();
    test_a_structural_error_is_an_issue();
    test_a_typo_becomes_an_inline_suggestion();
    test_a_word_inside_a_string_is_not_a_typo();
    test_explain_reads_known_lines_and_marks_the_rest();
    test_explain_error_decodes_a_known_message();
    test_explain_error_falls_back_without_pretending();
    test_analysis_never_runs_the_program();
    test_cancellation_stops_between_lines();
    test_every_language_is_served();
    test_the_panel_renders_and_applies();

    return tw::test::summary("assistant");
}
