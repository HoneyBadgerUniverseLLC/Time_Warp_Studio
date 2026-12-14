// SPDX-License-Identifier: AGPL-3.0-only
//
// Tests for the Code Assistant.
//
// The offline service is pure, so most of these are assertions on `runAssistant`
// alone: a valid program must come back clean, a misspelling must carry the one
// replacement the checker knows, and a word inside a string must not be read as a
// misspelling. The panel test is the GUI half: the report renders and Apply emits
// exactly the edit it should, without the panel writing to a document.
//
// The AI half is tested for the promises that are visible without a network: the
// page is empty and inert until configured, a remote endpoint is not configured
// until it has been consented to, the preview says what would be sent and where,
// and the editor's ghost line is shown, accepted and dismissed by the keys it
// documents. The transport itself is `ai_tests`' subject.
//
// Runs offscreen, like the other UI suites, so it needs no display.

#include <cstdio>

#include <QApplication>
#include <QCoreApplication>
#include <QLabel>
#include <QPushButton>

#include "check.hpp"
#include "timewarp/ui/assistant.hpp"
#include "timewarp/ui/assistant_panel.hpp"
#ifdef TIME_WARP_HAVE_AI
#include <QCheckBox>
#include <QLineEdit>

#include "timewarp/ui/ai_panel.hpp"
#include "timewarp/ui/ai_settings.hpp"
#include "timewarp/ui/code_editor.hpp"
#include "timewarp/ui/language.hpp"
#endif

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
    QPushButton* apply = panel.findChild<QPushButton*>(
        QStringLiteral("assistantApplyButton"));
    TW_CHECK(apply != nullptr);
    if (apply != nullptr) {
        apply->click();
        TW_CHECK_EQ(line, 1);
        TW_CHECK_EQ(column, 4);
        TW_CHECK_EQ(length, 4);
        TW_CHECK_EQ(replacement, QStringLiteral("PRINT"));
    }
}

#ifdef TIME_WARP_HAVE_AI

timewarp::ai::Config local_ai_config() {
    timewarp::ai::Config config;
    config.enabled = true;
    config.base_url = QStringLiteral("http://localhost:11434/v1");
    config.model = QStringLiteral("a-local-model");
    config.send_document = true;
    return config;
}

timewarp::ai::Config remote_ai_config(bool consented) {
    timewarp::ai::Config config;
    config.enabled = true;
    config.base_url = QStringLiteral("https://api.deepseek.com/v1");
    config.model = QStringLiteral("a-remote-model");
    config.send_document = true;
    config.consented = consented;
    return config;
}

void test_the_ai_page_is_quiet_until_configured() {
    announce("the AI page is quiet until configured");
    AssistantPanel panel;
    panel.setAiConfig(timewarp::ai::Config{});
    TW_CHECK(!panel.aiConfigured());
    TW_CHECK(panel.aiPanel() != nullptr);
    if (panel.aiPanel() != nullptr) {
        TW_CHECK(panel.aiPanel()->emptyStateVisible());
        TW_CHECK_EQ(panel.aiPanel()->requestsSent(), 0);
        TW_CHECK(panel.aiPanel()->modeLabel().contains(QStringLiteral("not configured")));
        TW_CHECK(panel.aiPanel()->contextHint()->text().contains(
            QStringLiteral("No service configured")));
    }
}

void test_asking_before_configured_opens_the_settings() {
    announce("asking before configured opens the settings");
    AssistantPanel panel;
    panel.setAiConfig(timewarp::ai::Config{});
    int configure_requests = 0;
    QObject::connect(&panel, &AssistantPanel::configureAiRequested,
                     [&configure_requests] { ++configure_requests; });
    panel.ask(timewarp::ai::Task::Explain);
    TW_CHECK_EQ(configure_requests, 1);
    // Nothing left the machine: the refusal happens before a request is built.
    TW_CHECK_EQ(panel.aiPanel()->requestsSent(), 0);
}

void test_a_local_service_is_ready_without_consent() {
    announce("a local service needs no consent");
    AssistantPanel panel;
    panel.setAiConfig(local_ai_config());
    TW_CHECK(panel.aiConfigured());
    if (panel.aiPanel() != nullptr) {
        TW_CHECK(!panel.aiPanel()->emptyStateVisible());
        TW_CHECK_EQ(panel.aiPanel()->modeLabel(), QStringLiteral("Local AI"));
        TW_CHECK(panel.aiPanel()->modeLabelWidget()->text().contains(
            QStringLiteral("Local AI")));
        TW_CHECK(panel.aiPanel()->privacyNote()->text().contains(
            QStringLiteral("Nothing leaves")));
    }
}

void test_a_remote_service_needs_consent() {
    announce("a remote service is consented to");
    AssistantPanel panel;
    panel.setAiConfig(remote_ai_config(false));
    TW_CHECK(!panel.aiConfigured());
    panel.setAiConfig(remote_ai_config(true));
    TW_CHECK(panel.aiConfigured());
    if (panel.aiPanel() != nullptr) {
        TW_CHECK_EQ(panel.aiPanel()->modeLabel(), QStringLiteral("Online AI"));
        TW_CHECK(panel.aiPanel()->modeLabelWidget()->text().contains(
            QStringLiteral("Online AI")));
        TW_CHECK(panel.aiPanel()->privacyNote()->text().contains(QStringLiteral("go to")));
    }
}

void test_the_preview_says_what_would_be_sent() {
    announce("the page previews the endpoint and the context");
    AssistantPanel panel;
    panel.setAiContextProvider([] {
        timewarp::ai::Context context;
        context.language = QStringLiteral("BASIC");
        context.file_name = QStringLiteral("hello.bas");
        context.source = QStringLiteral("10 PRINT \"HI\"\n20 END\n");
        return context;
    });
    panel.setAiConfig(local_ai_config());
    TW_CHECK(panel.aiPanel() != nullptr);
    if (panel.aiPanel() != nullptr) {
        TW_CHECK(panel.aiPanel()->contextHint()->text().contains(QStringLiteral("program")));
        TW_CHECK(panel.aiPanel()->contextHint()->text().contains(QStringLiteral("hello.bas")));
        TW_CHECK(panel.aiPanel()->contextHint()->text().contains(QStringLiteral("localhost")));
        TW_CHECK(panel.aiPanel()->contextHint()->text().contains(
            QStringLiteral("Nothing is sent")));
    }
}

void test_the_settings_dialog_round_trips() {
    announce("the settings dialog reads and writes the configuration");
    timewarp::ui::AiSettingsDialog local{local_ai_config()};
    // A local endpoint needs no consent, and a dialog that left the box clear
    // would make the page refuse a configuration the user had just saved.
    TW_CHECK(local.config().consented);
    TW_CHECK_EQ(local.baseUrlField()->text(), QStringLiteral("http://localhost:11434/v1"));
    TW_CHECK_EQ(local.modelField()->text(), QStringLiteral("a-local-model"));

    timewarp::ui::AiSettingsDialog remote{remote_ai_config(false)};
    TW_CHECK(!remote.config().consented);
    remote.consentBox()->setChecked(true);
    TW_CHECK(remote.config().consented);
}

void test_the_editor_shows_and_accepts_a_suggestion() {
    announce("the editor shows and accepts a suggestion");
    timewarp::ui::CodeEditor editor;
    timewarp::ui::EditorSettings settings;
    settings.lint = false;
    settings.completion = false;
    settings.inline_suggestions = true;
    editor.applySettings(settings);
    editor.setPlainText(QStringLiteral("10 PRINT\n20 "));
    QTextCursor caret = editor.textCursor();
    caret.movePosition(QTextCursor::End);
    editor.setTextCursor(caret);

    editor.setGhostText(QStringLiteral("PRINT \"HI\"\n30 END"));
    // Only the first line is shown: a line-based editor cannot show a second one
    // honestly.
    TW_CHECK_EQ(editor.ghostText(), QStringLiteral("PRINT \"HI\""));
    TW_CHECK(editor.acceptGhostText());
    TW_CHECK(editor.toPlainText().endsWith(QStringLiteral("PRINT \"HI\"")));
    TW_CHECK(editor.ghostText().isEmpty());

    // A keystroke dismisses it before that key is handled.
    editor.setGhostText(QStringLiteral("GOTO 10"));
    TW_CHECK(!editor.ghostText().isEmpty());
    editor.insertPlainText(QStringLiteral("X"));
    TW_CHECK(editor.ghostText().isEmpty());

    // A read-only buffer never offers one.
    editor.setReadOnly(true);
    editor.setGhostText(QStringLiteral("nope"));
    TW_CHECK(editor.ghostText().isEmpty());
    TW_CHECK(!editor.acceptGhostText());
}

void test_the_editor_offers_the_text_before_the_caret() {
    announce("the editor offers the text before the caret");
    timewarp::ui::CodeEditor editor;
    editor.setPlainText(QStringLiteral("10 PRINT \"HI\"\n20 END\n"));
    QTextCursor caret = editor.textCursor();
    caret.movePosition(QTextCursor::End);
    editor.setTextCursor(caret);
    const QString prefix = editor.textBeforeCursor(4000);
    TW_CHECK(prefix.endsWith(QStringLiteral("20 END\n")));
    // A tail, not a head: a suggestion is about what comes next.
    const QString tail = editor.textBeforeCursor(4);
    TW_CHECK_EQ(tail, QStringLiteral("END\n"));
}

#endif  // TIME_WARP_HAVE_AI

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
#ifdef TIME_WARP_HAVE_AI
    test_the_ai_page_is_quiet_until_configured();
    test_asking_before_configured_opens_the_settings();
    test_a_local_service_is_ready_without_consent();
    test_a_remote_service_needs_consent();
    test_the_preview_says_what_would_be_sent();
    test_the_settings_dialog_round_trips();
    test_the_editor_shows_and_accepts_a_suggestion();
    test_the_editor_offers_the_text_before_the_caret();
#endif

    return tw::test::summary("assistant");
}
