// SPDX-License-Identifier: AGPL-3.0-only
// Strict Forth-to-C11 experimental frontend; no embedded interpreter.
#include <charconv>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
constexpr std::size_t max_source = 1024 * 1024;
constexpr std::size_t max_depth = 256;
constexpr std::size_t max_tokens = 1024;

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
    while (pos < source.size()) {
        if (whitespace(source[pos])) {
            if (source[pos] == '\n') ++line;
            ++pos;
            continue;
        }
        const auto start = pos;
        while (pos < source.size() && !whitespace(source[pos])) ++pos;
        if (++count > max_tokens) fail("token count exceeds 1024");
        const auto token = source.substr(start, pos - start);
        const auto word = uppercase(token);
        if (word == "+" || word == "-") {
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
            std::int64_t value = 0;
            const auto parsed = std::from_chars(token.data(), token.data() + token.size(), value);
            if (parsed.ec == std::errc::result_out_of_range) fail("number out of range");
            if (parsed.ec != std::errc{} || parsed.ptr != token.data() + token.size())
                fail("unsupported token " + std::string(token));
            if (value < -32768 || value > 32767) fail("number out of range -32768..32767");
            room();
            body << "    " << slot(depth) << " = " << value << ";\n";
            ++depth;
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
