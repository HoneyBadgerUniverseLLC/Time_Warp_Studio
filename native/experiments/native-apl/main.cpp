// SPDX-License-Identifier: AGPL-3.0-only
// Experimental APL-to-C frontend. No interpreter embedding.
#include <charconv>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
constexpr std::size_t max_source = 1024 * 1024;
std::string compile(std::istream& input) {
    std::ostringstream body;
    std::string line;
    std::size_t physical = 0;
    while (std::getline(input, line)) {
        ++physical;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto fail = [physical](const std::string& message) {
            throw std::runtime_error("line " + std::to_string(physical) + ": " + message);
        };
        // Normalize only the two explicitly supported UTF-8 symbols.
        std::string text;
        for (std::size_t i = 0; i < line.size(); ++i) {
            const auto c = static_cast<unsigned char>(line[i]);
            if (c == 0xc2 && i + 1 < line.size() &&
                static_cast<unsigned char>(line[i + 1]) == 0xaf) {
                text += '~'; ++i;
            } else if (c == 0xc3 && i + 1 < line.size() &&
                       static_cast<unsigned char>(line[i + 1]) == 0x97) {
                text += '*'; ++i;
            } else if (c < 32 || c > 126 || c == '~' || c == '*') {
                fail("unsupported input byte or symbol");
            } else {
                text += c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : static_cast<char>(c);
            }
        }
        std::size_t pos = 0;
        const auto skip = [&]() {
            while (pos < text.size() && text[pos] == ' ') ++pos;
        };
        const auto digit = [](char c) { return c >= '0' && c <= '9'; };
        skip();
        if (pos == text.size()) continue;
        // A leading ASCII minus negates the whole remaining expression.
        const bool monadic = text[pos] == '-';
        if (monadic) ++pos;
        const auto strand = [&](bool allow_extra_positive) {
            std::vector<int> values;
            for (;;) {
                bool negative = false;
                if (pos < text.size() && text[pos] == '~') { negative = true; ++pos; }
                const auto begin = pos;
                while (pos < text.size() && digit(text[pos])) ++pos;
                if (begin == pos) fail("expected integer");
                int value = 0;
                const auto parsed = std::from_chars(text.data() + begin, text.data() + pos, value);
                if (parsed.ec != std::errc{} || parsed.ptr != text.data() + pos ||
                    value > ((negative || (allow_extra_positive && values.empty())) ? 32768 : 32767))
                    fail("integer out of range");
                values.push_back(negative ? -value : value);
                if (values.size() > 1024) fail("vector exceeds 1024 elements");
                const auto end = pos;
                skip();
                if (pos == end || pos == text.size() || (!digit(text[pos]) && text[pos] != '~')) break;
            }
            return values;
        };
        if (monadic && (pos == text.size() || !digit(text[pos]))) fail("expected decimal digits after monadic minus");
        const auto left = strand(monadic);
        char op = '\0';
        bool right_negative = false;
        std::vector<int> right;
        if (pos < text.size()) {
            op = text[pos];
            if (op == '+' || op == '-' || op == '*') ++pos;
            else if (pos > 0 && text[pos - 1] == ' ' && text.compare(pos, 5, "TIMES") == 0 &&
                     pos + 5 < text.size() && text[pos + 5] == ' ') {
                op = '*'; pos += 5;
            } else fail("expected +, -, or TIMES");
            skip();
            right_negative = pos < text.size() && text[pos] == '-';
            if (right_negative) ++pos;
            right = strand(right_negative);
            if (pos != text.size()) fail("unsupported chained operation or trailing token");
            if (left.size() != right.size() && left.size() != 1 && right.size() != 1)
                fail("vector length mismatch");
        }
        const auto count = left.size() > right.size() ? left.size() : right.size();
        const auto emit_array = [&](char id, const std::vector<int>& v) {
            body << "    const long long " << id << "[" << v.size() << "] = {";
            for (std::size_t i = 0; i < v.size(); ++i) {
                if (i) body << ", ";
                body << v[i] << "LL";
            }
            body << "};\n";
        };
        body << "    {\n";
        emit_array('a', left);
        if (op) emit_array('b', right);
        std::string expr = left.size() == 1 ? "a[0]" : "a[i]";
        if (op) {
            expr += " "; expr += op; expr += " ";
            if (right_negative) expr += "-";
            expr += right.size() == 1 ? "b[0]" : "b[i]";
        }
        if (monadic) expr = "-(" + expr + ")";
        body << "    for (size_t i = 0; i < " << count << "; ++i) {\n"
             << "        if (i && putchar(' ') == EOF) return 1;\n"
             << "        if (tw_print(" << expr << ")) return 1;\n"
             << "    }\n    if (putchar('\\n') == EOF) return 1;\n    }\n";
    }
    if (input.bad()) throw std::runtime_error("source read failed");
    std::ostringstream out;
    out << "#include <stdio.h>\n";
    const auto code = body.str();
    if (!code.empty())
        out << "static int tw_print(long long v) {\n"
               "    if (v < 0) { if (fputs(\"\\302\\257\", stdout) == EOF) return 1; v = -v; }\n"
               "    return printf(\"%lld\", v) < 0;\n}\n";
    out << "int main(void) {\n" << code << "    return fflush(stdout) == EOF ? 1 : 0;\n}\n";
    return out.str();
}
}

int main(int argc,char** argv) {
    if(argc!=2) { std::cerr<<"usage: native-apl-compiler SOURCE.apl\n"; return 2; }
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
