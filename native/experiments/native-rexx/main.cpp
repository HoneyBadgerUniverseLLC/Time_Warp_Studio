// SPDX-License-Identifier: AGPL-3.0-only
// Experimental REXX-to-C frontend. No interpreter embedding.
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <algorithm>
#include <array>
#include <charconv>
#include <unordered_map>

namespace {
constexpr std::size_t max_source = 1024 * 1024;
constexpr std::size_t max_variables = 1024;

std::string encode_octal(std::string_view s) {
    std::string result;
    for(char c : s) {
        result += '\\';
        result += static_cast<char>('0'+((static_cast<unsigned char>(c)>>6)&7));
        result += static_cast<char>('0'+((static_cast<unsigned char>(c)>>3)&7));
        result += static_cast<char>('0'+(static_cast<unsigned char>(c)&7));
    }
    return result;
}

bool letter(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}
bool digit(char c) { return c >= '0' && c <= '9'; }
bool name_char(char c) { return letter(c) || digit(c) || c == '_'; }
std::string upper(std::string_view s) {
    std::string result(s);
    for (char& c : result) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return result;
}

std::string compile(std::istream& input) {
    std::ostringstream body;
    std::unordered_map<std::string, std::size_t> variables;
    bool arithmetic = false;
    std::string line;
    int physical = 0;
    while (std::getline(input, line)) {
        ++physical;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto fail = [physical](const std::string& message) {
            throw std::runtime_error("line " + std::to_string(physical) + ": " + message);
        };
        for (unsigned char c : line) if (c < 32 || c > 126) fail("non-ASCII or control byte");
        const auto start = line.find_first_not_of(' ');
        if (start == std::string::npos) continue;
        const auto end = line.find_last_not_of(' ');
        const auto text = std::string_view(line).substr(start, end - start + 1);
        std::size_t pos = 0;
        const auto spaces = [&] { while (pos < text.size() && text[pos] == ' ') ++pos; };
        const auto identifier = [&]() -> std::string {
            const std::size_t first = pos;
            if (pos == text.size() || !letter(text[pos])) fail("expected ASCII identifier");
            while (pos < text.size() && name_char(text[pos])) ++pos;
            if (pos - first > 32) fail("identifier exceeds 32 characters");
            return upper(text.substr(first, pos - first));
        };
        const auto operand = [&]() -> std::string {
            spaces();
            if (pos == text.size()) fail("missing numeric operand");
            if (letter(text[pos])) {
                const std::string name = identifier();
                const auto found = variables.find(name);
                if (found == variables.end()) fail("undefined numeric variable: " + name);
                return "v" + std::to_string(found->second);
            }
            const bool negative = text[pos] == '-';
            if (text[pos] == '-' || text[pos] == '+') ++pos;
            const std::size_t first = pos;
            while (pos < text.size() && digit(text[pos])) ++pos;
            if (pos == first) fail("expected decimal integer");
            long magnitude = 0;
            const auto result = std::from_chars(text.data() + first, text.data() + pos, magnitude);
            if (result.ec != std::errc{} || result.ptr != text.data() + pos ||
                magnitude > (negative ? 32768L : 32767L)) {
                fail("integer literal outside -32768..32767");
            }
            return std::to_string(negative ? -magnitude : magnitude) + "LL";
        };
        const auto expression = [&]() -> std::string {
            const std::string left = operand();
            spaces();
            if (pos == text.size()) return left;
            const char op = text[pos++];
            if (op != '+' && op != '-') fail("expected + or -");
            const std::string right = operand();
            spaces();
            if (pos != text.size()) fail("trailing tokens");
            arithmetic = true;
            return "checked(" + left + " " + op + " " + right + ")";
        };

        const std::string command = identifier();
        const auto command_end = pos;
        spaces();
        if (pos < text.size() && text[pos] == '=') {
            // The interpreter recognizes certain statement prefixes before
            // assignments. Reject reserved or ambiguous names in this subset.
            constexpr std::array<std::string_view, 39> keywords{
                "IF", "DO", "EXIT", "STOP", "PARSE", "WHEN", "OTHERWISE", "CALL",
                "RETURN", "LEAVE", "ITERATE", "SELECT", "NOP", "END", "FORWARD",
                "FD", "MOVE", "BACK", "BK", "RIGHT", "RT", "TURN", "LEFT", "LT",
                "PENUP", "PENDOWN", "HOME", "AND", "OR", "NOT", "THEN", "TO",
                "BY", "FOR", "WHILE", "UNTIL", "OVER", "TRUE", "FALSE"};
            if (command.starts_with("SAY") || command.starts_with("PULL") ||
                command.starts_with("ELSE") ||
                std::find(keywords.begin(), keywords.end(), command) != keywords.end()) {
                fail("reserved or ambiguous numeric variable name");
            }
            ++pos;
            // Parse first: a new variable cannot reference itself before assignment.
            const std::string value = expression();
            const auto found = variables.find(command);
            if (found == variables.end()) {
                if (variables.size() >= max_variables) fail("too many numeric variables");
                const std::size_t id = variables.size();
                variables.emplace(command, id);
                body << "    long long v" << id << " = " << value << ";\n"
                     << "    (void)v" << id << ";\n";
            } else {
                body << "    v" << found->second << " = " << value << ";\n"
                     << "    (void)v" << found->second << ";\n";
            }
        } else {
            if (command != "SAY" || command_end == pos || pos == text.size())
                fail("expected SAY and operand, or assignment");
            if (text[pos] == 39 || text[pos] == 34) {
                const auto close = text.find(text[pos], pos + 1);
                if (close == std::string_view::npos) fail("missing closing quote");
                if (close != text.size() - 1) fail("trailing token or doubled quote");
                const auto literal = text.substr(pos + 1, close - pos - 1);
                body << "    if (puts(\"" << encode_octal(literal) << "\") == EOF) return 1;\n";
            } else {
                const std::string value = expression();
                body << "    if (printf(\"%lld\\n\", " << value << ") < 0) return 1;\n";
            }
        }
    }
    if (input.bad()) throw std::runtime_error("source read failed");
    std::ostringstream out;
    out << "#include <stdio.h>\n#include <stdlib.h>\n";
    if (arithmetic) {
        // Every operand is limited to signed 32-bit, hence long long addition /
        // subtraction is safe before the range check, even at the extremes.
        out << "static long long checked(long long value) {\n"
               "    if (value < -2147483648LL || value > 2147483647LL) {\n"
               "        fputs(\"numeric result outside signed 32-bit range\\n\", stderr);\n"
               "        exit(1);\n    }\n    return value;\n}\n";
    }
    out << "int main(void) {\n" << body.str() << "    return 0;\n}\n";
    return out.str();
}
}
int main(int argc,char** argv) {
    if(argc!=2) { std::cerr<<"usage: native-rexx-compiler SOURCE.rexx\n"; return 2; }
    try {
        std::ifstream file(argv[1],std::ios::binary);
        if(!file) throw std::runtime_error("cannot open source");
        // Bound allocation before getline; do not read unbounded source.
        std::string source(max_source+1,'\0');
        file.read(source.data(),static_cast<std::streamsize>(source.size()));
        const auto count=file.gcount();
        if(file.bad()) throw std::runtime_error("source read failed");
        if(count>static_cast<std::streamsize>(max_source)) throw std::runtime_error("source exceeds 1 MiB");
        source.resize(static_cast<std::size_t>(count));
        std::istringstream input(source);
        const auto output=compile(input);
        std::cout<<output;
        return std::cout ? 0 : 1;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
