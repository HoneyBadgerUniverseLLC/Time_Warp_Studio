// SPDX-License-Identifier: AGPL-3.0-only
// Strict Forth-to-C11 experimental frontend; no embedded interpreter.
#include <charconv>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <vector>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
constexpr std::size_t max_source = 1024 * 1024;
constexpr std::size_t max_depth = 256;
constexpr std::size_t max_tokens = 1024;
constexpr std::size_t max_words = 256;
constexpr std::size_t max_stored_ops = 8192;

bool whitespace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
std::string uppercase(std::string_view token) {
    std::string result(token);
    for (char& c : result)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return result;
}
std::string slot(std::size_t i) { return "stack[" + std::to_string(i) + "]"; }
std::string compile(std::string_view source) {
    std::ostringstream body;
    std::size_t depth = 0, count = 0, pos = 0, line = 1;
    const auto fail = [&line](const std::string& message) {
        throw std::runtime_error("line " + std::to_string(line) + ": " + message);
    };
    const auto need = [&depth, &fail](std::size_t n) {
        if (depth < n) fail("stack underflow");
    };
    const auto room = [&depth, &fail]() {
        if (depth >= max_depth) fail("stack depth exceeds 256");
    };
    for (unsigned char c : source)
        if (!whitespace(static_cast<char>(c)) && (c < 33 || c > 126))
            throw std::runtime_error("non-ASCII or control byte");
    struct Token { std::string_view text; std::size_t line; };
    std::vector<Token> tokens;
    while (pos < source.size()) {
        if (whitespace(source[pos])) {
            if (source[pos] == '\n') ++line;
            ++pos;
            continue;
        }
        const auto start = pos;
        while (pos < source.size() && !whitespace(source[pos])) ++pos;
        if (tokens.size() >= max_tokens) fail("token count exceeds 1024");
        tokens.push_back({source.substr(start, pos-start), line});
    }
    const auto number = [&fail](std::string_view token) -> std::int64_t {
        std::int64_t value = 0;
        const auto parsed = std::from_chars(token.data(), token.data()+token.size(), value);
        if (parsed.ec == std::errc::result_out_of_range) fail("number out of range");
        if (parsed.ec != std::errc{} || parsed.ptr != token.data()+token.size())
            fail("unsupported token " + std::string(token));
        if (value < -32768 || value > 32767) fail("number out of range -32768..32767");
        return value;
    };
    const auto builtin = [](std::string_view word) {
        return word=="+" || word=="-" || word=="*" || word=="DUP" ||
               word=="DROP" || word=="SWAP" || word=="." || word=="CR";
    };
    const auto name_ok = [](std::string_view name) {
        if (name.empty() || name.size() > 32 || name.front() < 'A' || name.front() > 'Z')
            return false;
        for (char c : name) {
            if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
                return false;
        }
        return true;
    };
    std::map<std::string, std::vector<Token>> words;
    std::size_t stored = 0;
    // Expansion is flattened at definition time with a hard per-definition
    // and aggregate cap. It never recursively traverses an unbounded DAG.
    const auto expand = [&](const Token& token, std::vector<Token>& into) {
        const auto word = uppercase(token.text);
        const auto it = words.find(word);
        if (it != words.end()) {
            if (it->second.size() > max_tokens - into.size()) fail("expanded token count exceeds 1024");
            into.insert(into.end(), it->second.begin(), it->second.end());
        } else {
            if (!builtin(word)) (void)number(token.text);
            if (into.size() >= max_tokens) fail("expanded token count exceeds 1024");
            into.push_back(token);
        }
    };
    const auto emit = [&](std::string_view token) {
        if (++count > max_tokens) fail("expanded instruction count exceeds 1024");
        const auto word = uppercase(token);
        if (word == "*") {
            need(2);
            const auto a = slot(depth-2), b = slot(depth-1);
            // Guard division by zero and INT64_MIN/-1: every divisor in
            // these sign-specific bounds is nonzero and safe for its numerator.
            body << "    if ((" << a << " > 0 && " << b << " > 0 && " << a << " > INT64_MAX / " << b
                 << ") || (" << a << " > 0 && " << b << " < 0 && " << b << " < INT64_MIN / " << a
                 << ") || (" << a << " < 0 && " << b << " > 0 && " << a << " < INT64_MIN / " << b
                 << ") || (" << a << " < 0 && " << b << " < 0 && " << a << " < INT64_MAX / " << b
                 << ")) { fputs(\"integer overflow\\n\", stderr); return 1; }\n";
            body << "    " << a << " *= " << b << ";\n";
            --depth;
        } else if (word == "+" || word == "-") {
            need(2);
            const auto a = slot(depth - 2);
            const auto b = slot(depth - 1);
            if (word == "+")
                body << "    if ((" << b << " > 0 && " << a << " > INT64_MAX - " << b
                     << ") || (" << b << " < 0 && " << a << " < INT64_MIN - " << b
                     << ")) { fputs(\"integer overflow\\n\", stderr); return 1; }\n";
            else
                body << "    if ((" << b << " > 0 && " << a << " < INT64_MIN + " << b
                     << ") || (" << b << " < 0 && " << a << " > INT64_MAX + " << b
                     << ")) { fputs(\"integer overflow\\n\", stderr); return 1; }\n";
            body << "    " << a << " " << word << "= " << b << ";\n";
            --depth;
        } else if (word == "DUP") {
            need(1); room();
            body << "    " << slot(depth) << " = " << slot(depth - 1) << ";\n";
            ++depth;
        } else if (word == "DROP") {
            need(1); --depth;
        } else if (word == "SWAP") {
            need(2);
            const auto a = slot(depth - 2), b = slot(depth - 1);
            body << "    { int64_t temp = " << a << "; " << a << " = " << b
                 << "; " << b << " = temp; }\n";
        } else if (word == ".") {
            need(1); --depth;
            body << "    if (printf(\"%\" PRId64 \" \", " << slot(depth)
                 << ") < 0) return 1;\n";
        } else if (word == "CR") {
            body << "    if (putchar('\\n') == EOF) return 1;\n";
        } else {
            const auto value = number(token);
            room();
            body << "    " << slot(depth) << " = " << value << ";\n";
            ++depth;
        }
    };
    for (std::size_t i=0; i<tokens.size(); ++i) {
        line = tokens[i].line;
        const auto word = uppercase(tokens[i].text);
        if (word == ":") {
            if (++i >= tokens.size()) fail("missing definition name");
            const auto name = uppercase(tokens[i].text);
            if (!name_ok(name) || builtin(name) || words.contains(name))
                fail("invalid, builtin or duplicate definition name");
            if (words.size() >= max_words) fail("too many word definitions");
            std::vector<Token> expanded;
            bool finished = false;
            for (++i; i<tokens.size(); ++i) {
                line = tokens[i].line;
                if (tokens[i].text == ";") { finished = true; break; }
                if (tokens[i].text == ":") fail("nested definitions are unsupported");
                // The new word is not registered until its entire body has
                // been validated, so self/forward references fail closed.
                expand(tokens[i], expanded);
            }
            if (!finished) fail("missing ;");
            if (expanded.size() > max_stored_ops - stored) fail("stored definition expansion limit exceeded");
            stored += expanded.size();
            words.emplace(name, std::move(expanded));
        } else {
            if (word == ";") fail("unexpected ;");
            std::vector<Token> expanded;
            expand(tokens[i], expanded);
            // Attribute stack errors to the caller line, not the definition.
            for (const auto& instruction : expanded) emit(instruction.text);
        }
    }
    std::ostringstream out;
    out << "#include <stdint.h>\n#include <inttypes.h>\n#include <stdio.h>\n"
           "int main(void) {\n    int64_t stack[256] = {0};\n    (void)stack;\n";
    out << body.str() << "    return fflush(stdout) == EOF ? 1 : 0;\n}\n";
    return out.str();
}
}
int main(int argc, char** argv) {
    if (argc != 2) { std::cerr << "usage: native-forth-compiler SOURCE.fth\n"; return 2; }
    try {
        std::ifstream file(argv[1], std::ios::binary);
        if (!file) throw std::runtime_error("cannot open source");
        std::string source(max_source + 1, '\0');
        file.read(source.data(), static_cast<std::streamsize>(source.size()));
        const auto count = file.gcount();
        if (file.bad()) throw std::runtime_error("source read failed");
        if (count > static_cast<std::streamsize>(max_source))
            throw std::runtime_error("source exceeds 1 MiB");
        source.resize(static_cast<std::size_t>(count));
        const auto generated = compile(source);
        std::cout << generated;
        return std::cout ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
