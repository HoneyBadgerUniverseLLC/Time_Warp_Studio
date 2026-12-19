// SPDX-License-Identifier: AGPL-3.0-only
// Experimental Scheme-to-C frontend. No interpreter embedding.
#include <charconv>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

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
        constexpr std::string_view prefix = "(display";
        if (!text.starts_with(prefix) || text.size() <= prefix.size() ||
            text[prefix.size()] != ' ') fail("expected (display followed by space");
        const auto pos = text.find_first_not_of(' ', prefix.size());
        if (pos == std::string_view::npos) fail("missing operand");
        std::size_t end_arg = pos;
        if (text[pos] == '"') {
            const auto close = text.find('"', pos + 1);
            if (close == std::string_view::npos) fail("missing closing quote");
            const auto literal = text.substr(pos + 1, close - pos - 1);
            if (literal.find('\\') != std::string_view::npos) fail("unsupported string escape");
            body << "    if (puts(\"" << encode_octal(literal) << "\") == EOF) return 1;\n";
            end_arg = close + 1;
        } else {
            if (text[end_arg] == '-') ++end_arg;
            const auto digit_start = end_arg;
            while (end_arg < text.size() && text[end_arg] >= '0' && text[end_arg] <= '9')
                ++end_arg;
            if (digit_start == end_arg) fail("expected integer or quoted string");
            int value = 0;
            const auto parsed = std::from_chars(text.data() + pos, text.data() + end_arg, value);
            if (parsed.ec != std::errc{} || parsed.ptr != text.data() + end_arg ||
                value < -32768 || value > 32767) fail("integer out of range");
            body << "    if (printf(\"%ld\\n\", (long)(" << value << ")) < 0) return 1;\n";
        }
        // Require exactly the two forms, allowing spaces before display's close.
        const auto close_display = text.find_first_not_of(' ', end_arg);
        if (close_display == std::string_view::npos || text[close_display] != ')')
            fail("expected closing display parenthesis");
        if (close_display + 1 >= text.size() || text[close_display + 1] != ' ')
            fail("expected space before (newline)");
        const auto next = text.find_first_not_of(' ', close_display + 1);
        if (next == std::string_view::npos || text.substr(next) != "(newline)")
            fail("expected (newline) and end of line");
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
    if(argc!=2) { std::cerr<<"usage: native-scheme-compiler SOURCE.scm\n"; return 2; }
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
