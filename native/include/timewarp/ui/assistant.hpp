// SPDX-License-Identifier: AGPL-3.0-only
//
// The offline Code Assistant: deterministic analysis, explanation and
// suggestions for a program, answered from the text alone.
//
// The historical assistant was a Python module of hand-written per-language
// rules. This is the same idea, built on the pieces the native product already
// has: `lintText` for diagnostics, the syntax highlighter's keyword table for
// vocabulary, and the engine's own message prefixes for error help. Nothing
// here runs a program, reads the network, or claims to understand semantics
// beyond what the rules can establish. A line the rules cannot explain is
// reported as unexplained rather than guessed at.
//
// The service is pure -- no widget, no document, no clock -- which is what lets
// the fixture tests assert its answers and the panel run it on a worker thread
// without the GUI blocking.

#pragma once

#include <QList>
#include <QString>

#include <atomic>

#include "timewarp/ui/language.hpp"
#include "timewarp/ui/lint.hpp"

namespace timewarp::ui {

/// The four things the assistant is asked to do.
enum class AssistantTask {
    /// List what is wrong, from the same checker the editor squiggles use.
    Analyze,
    /// A line-by-line reading of what the program does.
    Explain,
    /// Decode one error message the engine produced.
    ExplainError,
    /// Improvements with locations and, where safe, an inline replacement.
    Suggest,
};

/// One answer inside a report.
struct AssistantFinding {
    enum class Kind {
        /// A problem found in the source.
        Issue,
        /// An explanation of a line or of the whole program.
        Note,
        /// Help for one error message.
        ErrorHelp,
        /// An improvement, with a preview and possibly a replacement.
        Suggestion,
    };

    Kind kind = Kind::Issue;
    /// 1-based source line, or 0 for a finding about the whole program.
    int line = 0;
    /// 1-based column where the finding starts.
    int column = 1;
    /// How many characters on `line` to underline. At least 1.
    int length = 1;
    Diagnostic::Severity severity = Diagnostic::Severity::Warning;
    /// The short headline.
    QString title;
    /// The longer reading, when one exists.
    QString detail;
    /// Stable id for tests and for future rule waivers.
    QString rule;
    /// Suggestion only: the text as it is now.
    QString original;
    /// Suggestion only: the text to put there instead, when an inline fix is
    /// safe. Empty means the suggestion is guidance, not an edit.
    QString replacement;
    /// Why the suggestion says this.
    QString reason;

    /// Whether Apply can act on this finding as one inline edit.
    [[nodiscard]] bool isReplaceable() const {
        return kind == Kind::Suggestion && !replacement.isEmpty();
    }
};

/// The whole answer to one question.
struct AssistantReport {
    /// The headline: how many problems, lines explained, suggestions, and so on.
    QString summary;
    /// The language's display name, for a panel that persists across documents.
    QString language;
    /// The findings, in reading order.
    QList<AssistantFinding> findings;
    /// True when the worker stopped early because the user cancelled it.
    bool cancelled = false;
};

/// Answers `task` for `text` as `language`.
///
/// `cancelled`, when given, is consulted between lines so a long document can be
/// stopped without the GUI waiting. The returned report then carries
/// `cancelled == true` and the findings found so far.
[[nodiscard]] AssistantReport runAssistant(AssistantTask task, Language language,
                                           const QString& text,
                                           std::atomic_bool* cancelled = nullptr);

/// Whether the assistant has anything to say for `language`. All ten languages
/// are served; a line a language cannot explain is reported as unexplained.
[[nodiscard]] bool canAssist(Language language);

}  // namespace timewarp::ui
