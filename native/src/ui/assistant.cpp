// SPDX-License-Identifier: AGPL-3.0-only

#include "timewarp/ui/assistant.hpp"

#include <QMap>
#include <QStringList>

#include <algorithm>

#include "timewarp/ui/syntax_highlighter.hpp"

namespace timewarp::ui {

namespace {

// ---------------------------------------------------------------------------
// Line reading
// ---------------------------------------------------------------------------

/// A statement word and where it starts on its line.
struct Statement {
    QString word;  // folded to upper case for a case-insensitive language
    int column = 1;
    bool empty = false;
};

/// The first word of `line` that carries the statement, with BASIC-style line
/// numbers and PILOT's unit letters taken off first. Comment lines answer
/// `empty`, so a caller can skip them rather than explain a remark.
Statement firstStatement(const QString& line, bool case_insensitive) {
    Statement statement;
    QString text = line;
    const auto fold = [case_insensitive](QString value) {
        return case_insensitive ? value.toUpper() : value;
    };

    // BASIC, COMAL and FOCAL number their lines. A leading number is the label,
    // not the statement.
    int offset = 0;
    while (offset < text.size() && text.at(offset).isSpace()) {
        ++offset;
    }
    int digits = offset;
    while (digits < text.size() && text.at(digits).isDigit()) {
        ++digits;
    }
    if (digits > offset &&
        (digits == text.size() || text.at(digits).isSpace())) {
        offset = digits;
        while (offset < text.size() && text.at(offset).isSpace()) {
            ++offset;
        }
    }
    text = text.mid(offset);
    statement.column = offset + 1;
    if (text.trimmed().isEmpty()) {
        statement.empty = true;
        return statement;
    }

    // PILOT: the unit letter before the colon is the statement. A `*` remark is
    // not a statement.
    if (text.size() >= 2 && text.at(0).isLetter() && text.at(1) == QLatin1Char(':')) {
        statement.word = fold(text.left(2));
        return statement;
    }
    if (text.at(0) == QLatin1Char('*')) {
        statement.empty = true;
        return statement;
    }

    // Scheme: a form opens with `(`; the first atom inside is the statement.
    if (text.at(0) == QLatin1Char('(')) {
        int begin = 1;
        while (begin < text.size() && text.at(begin).isSpace()) {
            ++begin;
        }
        int end = begin;
        while (end < text.size() && (text.at(end).isLetterOrNumber() ||
                                     text.at(end) == QLatin1Char('-') ||
                                     text.at(end) == QLatin1Char('_') ||
                                     text.at(end) == QLatin1Char('!') ||
                                     text.at(end) == QLatin1Char('?') ||
                                     text.at(end) == QLatin1Char('>'))) {
            ++end;
        }
        if (end > begin) {
            statement.word = fold(text.mid(begin, end - begin));
            statement.column += begin;
            return statement;
        }
    }

    // APL: the symbol is the statement. The assignment arrow and the del carry
    // the meaning, so a line is explained by whichever comes first.
    const int arrow = text.indexOf(QChar{0x2190});  // ←
    const int del = text.indexOf(QChar{0x2207});    // ∇
    const int symbol = arrow >= 0 ? arrow : del;
    if (symbol >= 0) {
        statement.word = fold(text.mid(symbol, 1));
        statement.column = offset + symbol + 1;
        return statement;
    }

    // Everything else: the first word.
    int begin = 0;
    while (begin < text.size() && !text.at(begin).isLetter() &&
           text.at(begin) != QLatin1Char(':') && text.at(begin) != QLatin1Char('~')) {
        ++begin;
    }
    int end = begin;
    if (end < text.size() && text.at(end) == QLatin1Char(':')) {
        // A Forth definition or an APL delimiter.
        statement.word = fold(text.mid(end, 1));
        statement.column += end;
        return statement;
    }
    while (end < text.size() && (text.at(end).isLetterOrNumber() ||
                                 text.at(end) == QLatin1Char('-') ||
                                 text.at(end) == QLatin1Char('_') ||
                                 text.at(end) == QChar{0x2207} ||
                                 text.at(end) == QChar{0x2190} ||
                                 text.at(end) == QLatin1Char(':'))) {
        ++end;
    }
    if (end == begin) {
        statement.empty = true;
        return statement;
    }
    statement.word = fold(text.mid(begin, end - begin));
    statement.column += begin;
    return statement;
}

// ---------------------------------------------------------------------------
// The diagnostics the checker already has
// ---------------------------------------------------------------------------

/// The long reading of a lint rule id, so Analyze Code can say more than "fix
/// it". Unknown rules answer an empty string, which the caller reports as the
/// finding's own message rather than padding.
QString ruleDetail(const QString& rule) {
    static const QMap<QString, QString> details = {
        {"strings.unterminated",
         QStringLiteral("A string was opened and never closed. Close the quote on "
                        "the same line; the engine reads to the end of the line.")},
        {"comments.unterminated",
         QStringLiteral("A comment was opened and never closed. Close the comment "
                        "where it should end, or the engine reads the rest of the "
                        "program as a remark.")},
        {"pilot.missing-unit",
         QStringLiteral("PILOT reads a line by its unit letter. Write the unit "
                        "letter, a colon and the rest, for example T: for text.")},
    };
    // Block rules all say the same thing, keyed by language.
    if (rule.endsWith(QLatin1String("-without-next")) ||
        rule.endsWith(QLatin1String("-without-wend")) ||
        rule.endsWith(QLatin1String("-without-loop")) ||
        rule.endsWith(QLatin1String("-without-end"))) {
        return QStringLiteral("A block was opened and never closed. Add the closing "
                              "word the message names.");
    }
    if (rule.endsWith(QLatin1String("if-without-then"))) {
        return QStringLiteral("IF needs a THEN before the statement to run when the "
                              "condition is true.");
    }
    if (rule.startsWith(QLatin1String("typo."))) {
        return QStringLiteral("The word is not in this language's command table. "
                              "The suggestion is the nearest real command.");
    }
    const auto found = details.constFind(rule);
    return found == details.cend() ? QString{} : found.value();
}

// ---------------------------------------------------------------------------
// Explanations
// ---------------------------------------------------------------------------

/// One command and its one-line reading.
struct Gloss {
    const char* word;
    const char* reading;
};

/// The common commands a beginner meets first, per language. A statement not
/// listed here is reported as unexplained, which is the assistant being honest
/// rather than guessing at a word it does not know.
const Gloss* glossesFor(Language language, int* count) {
    static const Gloss basic[] = {
        {"PRINT", "Prints the text or numbers that follow to the console."},
        {"LET", "Assigns a value to a variable."},
        {"INPUT", "Asks for a line of input and stores it in the variable."},
        {"IF", "Chooses the next statement by a condition."},
        {"FOR", "Begins a loop that counts from one value to another."},
        {"NEXT", "Ends a FOR loop and advances its counter."},
        {"GOTO", "Jumps to the numbered line."},
        {"GOSUB", "Jumps to a subroutine and remembers where to come back."},
        {"RETURN", "Comes back from a GOSUB subroutine."},
        {"END", "Stops the program."},
        {"REM", "A remark: the line is not run."},
        {"CLS", "Clears the console or the screen."},
        {"CIRCLE", "Draws a circle on the canvas."},
        {"LINE", "Draws a line on the canvas."},
        {"PSET", "Sets one pixel on a fixed screen."},
        {"WHILE", "Begins a loop that runs while a condition is true."},
        {"WEND", "Ends a WHILE loop."},
        {"SELECT", "Begins a SELECT CASE choice."},
        {"CASE", "One branch of a SELECT CASE."},
        {"DIM", "Declares an array with a size."},
        {"SOUND", "Plays a note or a tone."},
        {"SCREEN", "Chooses a screen mode, or 0 for the fitted canvas."},
        {"COLOR", "Chooses the drawing or text colour."},
    };
    static const Gloss pilot[] = {
        {"T:", "Prints the text that follows to the console."},
        {"A:", "Asks for a line of input, stored for the match or the variable."},
        {"M:", "One accepted answer for the A: question above."},
        {"Y:", "Runs what follows when the last answer matched."},
        {"N:", "Runs what follows when the last answer did not match."},
        {"J:", "Jumps to the named label."},
        {"U:", "Stores a value in a variable."},
        {"C:", "Computes an expression into a variable."},
        {"L:", "Names a label that J: can jump to."},
        {"E:", "Ends a Y:/N: block."},
        {"R:", "A remark: the line is not run."},
        {"END", "Stops the program."},
        {"B:", "Chooses a jump by a computed condition."},
        {"JY:", "Jumps to the label when the answer matched."},
        {"JN:", "Jumps to the label when the answer did not match."},
    };
    static const Gloss logo[] = {
        {"FORWARD", "Moves the turtle forward by the number of steps."},
        {"BACK", "Moves the turtle backward."},
        {"RIGHT", "Turns the turtle right by the number of degrees."},
        {"LEFT", "Turns the turtle left by the number of degrees."},
        {"PENUP", "Lifts the pen so moving draws nothing."},
        {"PENDOWN", "Lowers the pen so moving draws again."},
        {"REPEAT", "Runs the bracketed commands the given number of times."},
        {"MAKE", "Stores a value in a name."},
        {"PRINT", "Prints the value that follows."},
        {"TO", "Begins a procedure definition."},
        {"END", "Ends a procedure definition or the program."},
        {"CIRCLE", "Draws a circle around the turtle."},
        {"SETXY", "Moves the turtle to the given coordinates."},
        {"SETPENCOLOR", "Chooses the colour the pen draws in."},
        {"HOME", "Returns the turtle to the centre, heading north."},
        {"CLEARSCREEN", "Clears the canvas."},
        {"HIDETURTLE", "Hides the turtle marker."},
        {"SHOWTURTLE", "Shows the turtle marker."},
        {"IF", "Runs the bracketed commands when the condition is true."},
    };
    static const Gloss comal[] = {
        {"PRINT", "Prints the text or numbers that follow."},
        {"INPUT", "Asks for input and stores it in the variable."},
        {"FOR", "Begins a loop that counts from one value to another."},
        {"NEXT", "Ends a FOR loop."},
        {"WHILE", "Begins a loop that runs while a condition is true."},
        {"ENDWHILE", "Ends a WHILE loop."},
        {"REPEAT", "Begins a loop that runs until UNTIL is true."},
        {"UNTIL", "Ends a REPEAT loop when the condition is true."},
        {"IF", "Chooses the next statement by a condition."},
        {"ENDIF", "Ends an IF block."},
        {"PROC", "Begins a procedure definition."},
        {"ENDPROC", "Ends a procedure definition."},
        {"FUNC", "Begins a function definition."},
        {"ENDFUNC", "Ends a function definition."},
        {"END", "Stops the program."},
        {"REM", "A remark: the line is not run."},
        {"DIM", "Declares an array."},
        {"ELSE", "The branch that runs when the IF condition is false."},
    };
    static const Gloss rexx[] = {
        {"SAY", "Prints the expression that follows."},
        {"PULL", "Reads a line of input into the variable."},
        {"IF", "Chooses the next statement by a condition."},
        {"THEN", "What IF runs when the condition is true."},
        {"ELSE", "What IF runs when the condition is false."},
        {"DO", "Begins a loop or a grouped block."},
        {"END", "Ends a DO block."},
        {"SELECT", "Begins a multi-way choice."},
        {"WHEN", "One branch of a SELECT."},
        {"OTHERWISE", "The SELECT branch that runs when nothing else matches."},
        {"EXIT", "Leaves the program or the loop."},
        {"PARSE", "Reads apart a string or the input."},
        {"/*", "A comment that runs to its closing marker."},
        {"CALL", "Calls a subroutine."},
    };
    static const Gloss scheme[] = {
        {"define", "Defines a name, usually as a function."},
        {"lambda", "Makes an anonymous function."},
        {"print", "Prints the value."},
        {"display", "Prints the value, with its type for strings."},
        {"if", "Chooses between two expressions by a condition."},
        {"cond", "Chooses the first expression whose condition is true."},
        {"let", "Binds names in a local scope."},
        {"let*", "Binds names in order, each seeing the ones before."},
        {"begin", "Runs the expressions in order and answers the last."},
        {"quote", "Answers the expression as data, not a call."},
        {"cons", "Builds a pair."},
        {"car", "The first part of a pair."},
        {"cdr", "The rest of a pair."},
        {"list", "Builds a list of the values."},
        {"map", "Applies a function to each element of a list."},
        {"define-syntax", "Defines a macro."},
        {"set!", "Changes the value of a name."},
        {"+", "Adds the numbers."},
        {"-", "Subtracts the numbers."},
        {"*", "Multiplies the numbers."},
        {"/", "Divides the numbers."},
        {"=", "Compares the numbers for equality."},
    };
    static const Gloss focal[] = {
        {"TYPE", "Prints the expression that follows."},
        {"SET", "Assigns a value to a variable."},
        {"ASK", "Asks for input and stores it in the variable."},
        {"IF", "Chooses the next statement by a condition."},
        {"GOTO", "Jumps to the named group or line."},
        {"DO", "Runs the named group and returns at its RETURN."},
        {"RETURN", "Returns from a DO group."},
        {"FOR", "Begins a loop over a variable and its bounds."},
        {"QUIT", "Stops the program."},
        {"C", "A remark: the line is not run."},
        {"WRITE", "Writes to a file."},
        {"READ", "Reads from a file."},
    };
    static const Gloss apl[] = {
        {"←", "Assigns the value on the right to the name on the left."},
        {"∇", "Begins or ends a function definition."},
        {"⍳", "Generates the integers from 1 to the value."},
        {"⍴", "Shapes or reshapes an array."},
        {"+", "Adds the arrays."},
        {"-", "Subtracts the arrays."},
        {"×", "Multiplies the arrays."},
        {"÷", "Divides the arrays."},
        {"/", "Compresses or reduces the array."},
    };
    static const Gloss smalltalk[] = {
        {"Transcript", "The transcript window, printed to with show:."},
        {"show:", "Prints the argument to the transcript."},
        {"new", "Makes a new instance of the class."},
        {"ifTrue:", "Runs the block when the receiver is true."},
        {"ifFalse:", "Runs the block when the receiver is false."},
        {"whileTrue:", "Runs the block while the receiver is true."},
        {"do:", "Runs the block for each element."},
        {"timesRepeat:", "Runs the block the receiver's number of times."},
        {"printString", "Answers the printable form of the receiver."},
    };
    static const Gloss forth[] = {
        {":", "Begins a word definition, ending at ;."},
        {";", "Ends a word definition."},
        {".", "Prints the top of the stack."},
        {".s", "Prints the whole stack."},
        {"DUP", "Duplicates the top of the stack."},
        {"DROP", "Drops the top of the stack."},
        {"SWAP", "Swaps the top two stack items."},
        {"OVER", "Copies the second item to the top."},
        {"ROT", "Rotates the top three items."},
        {"+", "Adds the top two items."},
        {"-", "Subtracts the top two items."},
        {"*", "Multiplies the top two items."},
        {"/", "Divides the top two items."},
        {"VARIABLE", "Declares a variable that answers its address."},
        {"@", "Fetches the value at an address."},
        {"!", "Stores a value at an address."},
        {"IF", "Chooses by a flag."},
        {"THEN", "Ends an IF."},
        {"DO", "Begins a counted loop."},
        {"LOOP", "Ends a counted loop."},
        {"BEGIN", "Begins an indefinite loop."},
        {"UNTIL", "Ends a BEGIN loop when the flag is true."},
        {"AGAIN", "Ends a BEGIN loop unconditionally."},
    };

    switch (language) {
        case Language::Basic:
            *count = static_cast<int>(std::size(basic));
            return basic;
        case Language::Pilot:
            *count = static_cast<int>(std::size(pilot));
            return pilot;
        case Language::Logo:
            *count = static_cast<int>(std::size(logo));
            return logo;
        case Language::Comal:
            *count = static_cast<int>(std::size(comal));
            return comal;
        case Language::Rexx:
            *count = static_cast<int>(std::size(rexx));
            return rexx;
        case Language::Scheme:
            *count = static_cast<int>(std::size(scheme));
            return scheme;
        case Language::Focal:
            *count = static_cast<int>(std::size(focal));
            return focal;
        case Language::Apl:
            *count = static_cast<int>(std::size(apl));
            return apl;
        case Language::Smalltalk:
            *count = static_cast<int>(std::size(smalltalk));
            return smalltalk;
        case Language::Forth:
            *count = static_cast<int>(std::size(forth));
            return forth;
        case Language::Unknown:
            *count = 0;
            return nullptr;
    }
    *count = 0;
    return nullptr;
}

QString glossFor(Language language, const QString& word) {
    int count = 0;
    const Gloss* glosses = glossesFor(language, &count);
    for (int index = 0; index < count; ++index) {
        if (word == QLatin1String(glosses[index].word)) {
            return QString::fromUtf8(glosses[index].reading);
        }
    }
    return {};
}

// ---------------------------------------------------------------------------
// Error help
// ---------------------------------------------------------------------------

/// One error shape and its reading, matched case-insensitively on a substring
/// of the engine's message.
struct ErrorGloss {
    const char* shape;
    const char* reading;
};

QString helpForError(Language language, const QString& error) {
    const QString message = error.trimmed();
    const QString folded = message.toUpper();
    // Longest shapes first, so "Array index out of bounds" wins over "Array".
    static const ErrorGloss general[] = {
        {"DIVISION BY ZERO", "The program divided by zero. Guard the division, or check the divisor is not zero before dividing."},
        {"ARRAY INDEX OUT OF BOUNDS", "The program read or wrote past the array's declared size. Check the index against the DIM size."},
        {"ARRAY NOT DEFINED", "The array is used before it is declared. Add a DIM for it first."},
        {"ARRAY TOO LARGE", "The array asks for more than the engine allows. Use a smaller size."},
        {"CANNOT ASSIGN TO CONSTANT", "The name is a CONST, which cannot be changed. Use another name, or make it a variable."},
        {"EXPECTED A NUMBER", "The engine expected a number where it found something else. Check the spelling of the value."},
        {"EXPECTED NUMERIC VALUE", "A numeric argument was expected. Write a number where the message points."},
        {"TIMEOUT", "The run used its time budget. The loop is probably not terminating."},
        {"STATEMENT", "The run stopped after too many statements. Check for a loop that never ends."},
        {"REQUIRES", "A command is missing an argument or has too many. The message names the command; check its arguments."},
        {"WITHOUT", "A closing word is missing for a block that was opened. Add the closer the message names."},
        {"NEVER CLOSED", "A string or comment was opened and not closed. Close it."},
        {"NOT DEFINED", "The program names something that has not been defined yet."},
        {"UNKNOWN", "The engine did not recognise a command. Check the spelling against the reference."},
        {"INVALID", "An argument is the wrong shape for the command. Check what the message names."},
        {"FILE NOT OPEN", "The program read a file before opening it. Open it first."},
        {"CANNOT OPEN", "The file could not be opened. Check the path and that it exists."},
        {"ERROR AT LINE", "The engine reports the line where the run failed. Look at that line in the editor."},
    };
    QString best;
    for (const ErrorGloss& entry : general) {
        if (folded.contains(QLatin1String(entry.shape)) &&
            QString::fromUtf8(entry.shape).size() > best.size()) {
            best = QString::fromUtf8(entry.reading);
        }
    }
    if (best.isEmpty() && language == Language::Pilot &&
        folded.contains(QLatin1String("UNIT"))) {
        best = QStringLiteral(
            "PILOT reads a line by its unit letter. Start the line with a unit "
            "letter and a colon, such as T: for text.");
    }
    if (best.isEmpty()) {
        best = QStringLiteral(
            "No specific help is recorded for this message. Read the command in "
            "the language reference, and check the line the message names.");
    }
    return best;
}

// ---------------------------------------------------------------------------
// The four tasks
// ---------------------------------------------------------------------------

AssistantReport analyze(const QString& language_name, Language language,
                        const QString& text) {
    AssistantReport report;
    report.language = language_name;
    const QList<Diagnostic> diagnostics = lintText(language, text);
    for (const Diagnostic& diagnostic : diagnostics) {
        AssistantFinding finding;
        finding.kind = AssistantFinding::Kind::Issue;
        finding.line = diagnostic.line;
        finding.column = diagnostic.column;
        finding.length = diagnostic.length;
        finding.severity = diagnostic.severity;
        finding.title = diagnostic.message;
        finding.detail = ruleDetail(diagnostic.rule);
        finding.rule = diagnostic.rule;
        report.findings.append(std::move(finding));
    }
    if (report.findings.isEmpty()) {
        report.summary = QStringLiteral("No problems found.");
    } else {
        report.summary = QStringLiteral("%1 problem(s) found.").arg(report.findings.size());
    }
    return report;
}

AssistantReport explain(const QString& language_name, Language language,
                        const QString& text, std::atomic_bool* cancelled) {
    AssistantReport report;
    report.language = language_name;
    const LanguageSyntax syntax = syntaxOf(language);
    const bool case_insensitive = syntax.case_insensitive || language == Language::Apl;

    const QStringList raw = text.split(QLatin1Char('\n'));
    int explained = 0;
    int statements = 0;
    for (int index = 0; index < raw.size(); ++index) {
        if (cancelled != nullptr && cancelled->load()) {
            report.cancelled = true;
            break;
        }
        const QString line = raw.at(index).endsWith(QLatin1Char('\r'))
                                 ? raw.at(index).chopped(1)
                                 : raw.at(index);
        const Statement statement = firstStatement(line, case_insensitive);
        if (statement.empty) {
            continue;
        }
        ++statements;
        AssistantFinding finding;
        finding.kind = AssistantFinding::Kind::Note;
        finding.line = index + 1;
        finding.column = statement.column;
        finding.length = std::max<qsizetype>(1, statement.word.size());
        const QString gloss = glossFor(language, statement.word);
        if (!gloss.isEmpty()) {
            ++explained;
            finding.title = QStringLiteral("Line %1: %2").arg(index + 1).arg(statement.word);
            finding.detail = gloss;
            finding.rule = QStringLiteral("assistant.explained");
        } else {
            finding.title = QStringLiteral("Line %1: %2").arg(index + 1).arg(statement.word);
            finding.detail = QStringLiteral(
                "No automatic explanation is recorded for this statement.");
            finding.rule = QStringLiteral("assistant.unexplained");
        }
        report.findings.append(std::move(finding));
    }
    if (report.cancelled) {
        report.summary = QStringLiteral("Stopped early.");
    } else if (statements == 0) {
        report.summary = QStringLiteral("No statements to explain.");
    } else {
        report.summary = QStringLiteral("Explained %1 of %2 statement(s).")
                             .arg(explained)
                             .arg(statements);
    }
    return report;
}

AssistantReport explainError(const QString& language_name, Language language,
                             const QString& text) {
    AssistantReport report;
    report.language = language_name;
    AssistantFinding finding;
    finding.kind = AssistantFinding::Kind::ErrorHelp;
    finding.title = QStringLiteral("About this error");
    finding.detail = helpForError(language, text);
    finding.rule = QStringLiteral("assistant.error-help");
    report.findings.append(std::move(finding));
    report.summary = QStringLiteral("Read the error as %1.").arg(language_name);
    return report;
}

/// The source text between a 1-based line/column and a length, so a suggestion
/// can show exactly what it would replace.
QString originalTextAt(const QString& text, int line, int column, int length) {
    const QStringList raw = text.split(QLatin1Char('\n'));
    if (line < 1 || line > raw.size()) {
        return {};
    }
    QString source_line = raw.at(line - 1);
    if (source_line.endsWith(QLatin1Char('\r'))) {
        source_line.chop(1);
    }
    const int start = std::max(0, column - 1);
    if (start >= source_line.size()) {
        return {};
    }
    return source_line.mid(start, std::max(1, length));
}

AssistantReport suggest(const QString& language_name, Language language,
                        const QString& text) {
    AssistantReport report;
    report.language = language_name;
    const QList<Diagnostic> diagnostics = lintText(language, text);
    for (const Diagnostic& diagnostic : diagnostics) {
        AssistantFinding finding;
        finding.kind = AssistantFinding::Kind::Suggestion;
        finding.line = diagnostic.line;
        finding.column = diagnostic.column;
        finding.length = diagnostic.length;
        finding.severity = diagnostic.severity;
        finding.title = diagnostic.message;
        finding.detail = ruleDetail(diagnostic.rule);
        finding.rule = diagnostic.rule;
        if (!diagnostic.suggestion.isEmpty()) {
            finding.original = originalTextAt(text, diagnostic.line, diagnostic.column,
                                              diagnostic.length);
            finding.replacement = diagnostic.suggestion;
            finding.reason = QStringLiteral(
                "The nearest command in the language's own table is `%1`.")
                                  .arg(diagnostic.suggestion);
        } else {
            finding.reason = QStringLiteral(
                "This is guidance rather than a single edit: the message names "
                "what to change.");
        }
        report.findings.append(std::move(finding));
    }
    if (report.findings.isEmpty()) {
        report.summary = QStringLiteral("No suggestions.");
    } else {
        report.summary = QStringLiteral("%1 suggestion(s).").arg(report.findings.size());
    }
    return report;
}

}  // namespace

AssistantReport runAssistant(AssistantTask task, Language language, const QString& text,
                             std::atomic_bool* cancelled) {
    const QString language_name = displayName(language);
    switch (task) {
        case AssistantTask::Analyze:
            return analyze(language_name, language, text);
        case AssistantTask::Explain:
            return explain(language_name, language, text, cancelled);
        case AssistantTask::ExplainError:
            return explainError(language_name, language, text);
        case AssistantTask::Suggest:
            return suggest(language_name, language, text);
    }
    return analyze(language_name, language, text);
}

bool canAssist(Language language) {
    return language != Language::Unknown;
}

}  // namespace timewarp::ui
