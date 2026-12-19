// SPDX-License-Identifier: AGPL-3.0-only
// FOCAL text-output compiler frontend.
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <charconv>

namespace {
constexpr std::size_t max_source = 1024 * 1024;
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
std::string compile(std::istream& input) {
    std::ostringstream body;
    std::string line;
    int physical=0;
    while(std::getline(input,line)) {
        ++physical;
        if(!line.empty() && line.back()=='\r') line.pop_back();
        const auto fail=[physical](const std::string& message) {
            throw std::runtime_error("line "+std::to_string(physical)+": "+message);
        };
        for(unsigned char c : line)
            if(c<32 || c>126) fail("non-ASCII or control byte");
        const auto start=line.find_first_not_of(' ');
        if(start==std::string::npos) continue;
        const auto end=line.find_last_not_of(' ');
        const auto text=std::string_view(line).substr(start,end-start+1);

        const auto digit = [](char c) { return c >= '0' && c <= '9'; };
        if (text.size() < 8 || !digit(text[0]) || !digit(text[1]) ||
            text[2] != '.' || !digit(text[3]) || !digit(text[4]) || text[5] != ' ')
            fail("expected DD.DD line address and space");
        const auto cmd_start = text.find_first_not_of(' ', 5);
        if (cmd_start == std::string_view::npos) fail("missing command");
        const auto cmd_end = text.find(' ', cmd_start);
        if (cmd_end == std::string_view::npos) fail("missing operand");
        std::string command(text.substr(cmd_start, cmd_end - cmd_start));
        for (char& c : command)
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        if (command != "T" && command != "TYPE") fail("expected T or TYPE command");

        const auto operand_start = text.find_first_not_of(' ', cmd_end);
        if (operand_start == std::string_view::npos) fail("missing operand");
        if (text[operand_start] == '"') {
            const auto quote_end = text.find('"', operand_start + 1);
            if (quote_end == std::string_view::npos) fail("missing closing quote");
            if (quote_end != text.size() - 1) fail("trailing tokens not allowed");
            const auto literal = text.substr(operand_start + 1, quote_end - operand_start - 1);
            body<<"    if (puts(\""<<encode_octal(literal)<<"\") == EOF) return 1;\n";
        } else {
            std::size_t pos = operand_start;
            const auto skip_spaces = [&] {
                while (pos < text.size() && text[pos] == ' ') ++pos;
            };
            const auto integer = [&]() -> long {
                skip_spaces();
                const bool negative = pos < text.size() && text[pos] == '-';
                if (pos < text.size() && (text[pos] == '-' || text[pos] == '+')) ++pos;
                const std::size_t first = pos;
                while (pos < text.size() && digit(text[pos])) ++pos;
                if (first == pos) fail("expected signed decimal integer");
                long magnitude = 0;
                const auto result = std::from_chars(text.data() + first, text.data() + pos,
                                                    magnitude);
                if (result.ec != std::errc{} || result.ptr != text.data() + pos ||
                    magnitude > (negative ? 32768L : 32767L)) {
                    fail("integer operand outside -32768..32767");
                }
                return negative ? -magnitude : magnitude;
            };
            const long left = integer();
            skip_spaces();
            std::ostringstream expression;
            expression << "(long)(" << left << ")";
            if (pos != text.size()) {
                const char op = text[pos++];
                if (op != '+' && op != '-') fail("expected + or -");
                const long right = integer();
                skip_spaces();
                if (pos != text.size()) fail("trailing tokens not allowed");
                // Both bounded operands fit every result in a C long.
                expression << " " << op << " (long)(" << right << ")";
            }
            body << "    if (printf(\"%ld.00\\n\", " << expression.str() << ") < 0) return 1;\n";
        }
    }
    if(input.bad()) throw std::runtime_error("source read failed");
    std::ostringstream out;
    out<<"#include <stdio.h>\n#include <stdlib.h>\n";
    out<<"int main(void) {\n"<<body.str();
    out<<"    return fflush(stdout) == EOF ? 1 : 0;\n}\n";
    return out.str();
}
}
int main(int argc,char** argv) {
    if(argc!=2) { std::cerr<<"usage: native-focal-compiler SOURCE.focal\n"; return 2; }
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
