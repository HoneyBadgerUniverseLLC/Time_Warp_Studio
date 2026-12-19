// SPDX-License-Identifier: AGPL-3.0-only
// Experimental Smalltalk-to-C frontend. No interpreter embedding.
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
    bool numeric=false, echo=false, need_end=false;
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
        if (need_end) fail("missing period between statements");
        constexpr std::string_view prefix = "Transcript show:";
        const bool transcript = text.starts_with(prefix);
        std::size_t pos = 0;
        if (transcript) {
            if (text.size() <= prefix.size() || text[prefix.size()] != ' ')
                fail("expected Transcript show: followed by a space");
            pos = text.find_first_not_of(' ', prefix.size());
            if (pos == std::string_view::npos) fail("expected operand");
        }
        if (!transcript || text[pos] != '\'') {
            const auto skip = [&]() { while (pos < text.size() && text[pos] == ' ') ++pos; };
            const auto operand = [&]() {
                const auto begin = pos;
                while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') ++pos;
                long long value = 0;
                const auto parsed = std::from_chars(text.data() + begin, text.data() + pos, value);
                if (begin == pos || parsed.ec != std::errc{} || parsed.ptr != text.data() + pos ||
                    value > 2147483647LL) fail("expected bounded nonnegative integer literal");
                return std::to_string(value) + "LL";
            };
            numeric = true;
            body << "    tw_value = " << operand() << ";\n";
            skip();
            std::size_t steps = 0;
            while (pos < text.size() && (text[pos] == '+' || text[pos] == '-' || text[pos] == '*')) {
                if (++steps > 256) fail("too many arithmetic messages");
                const char op = text[pos++]; skip();
                body << "    tw_value = tw_value " << op << " " << operand() << ";\n"
                     << "    if (tw_value < -2147483648LL || tw_value > 2147483647LL) "
                        "{ fputs(\"Smalltalk integer overflow\\n\", stderr); return 1; }\n";
                skip();
            }
            if (transcript) {
                if (pos == text.size() || text[pos++] != ';') fail("expected ; cr.");
                skip();
                if (text.substr(pos,2) != "cr") fail("expected cr");
                pos += 2; skip();
                if (pos == text.size() || text[pos++] != '.' || pos != text.size())
                    fail("expected final period and no trailing tokens");
                body << "    if (printf(\"%lld\\n\", tw_value) < 0) return 1;\n";
                echo = false;
            } else {
                if (pos < text.size()) {
                    if (text[pos++] != '.' || pos != text.size()) fail("unexpected token");
                } else need_end = true;
                echo = true;
            }
            continue;
        }
        echo = false;
        ++pos;
        std::string literal;
        bool closed = false;
        while (pos < text.size()) {
            if (text[pos] == '\'') {
                if (pos + 1 < text.size() && text[pos + 1] == '\'') {
                    literal += '\''; pos += 2;
                } else {
                    ++pos; closed = true; break;
                }
            } else {
                literal += text[pos++];
            }
        }
        if (!closed) fail("missing closing quote");
        const auto skip_spaces = [&]() {
            while (pos < text.size() && text[pos] == ' ') ++pos;
        };
        skip_spaces();
        if (pos == text.size() || text[pos++] != ';') fail("expected ; cr.");
        skip_spaces();
        if (text.substr(pos, 2) != "cr") fail("expected cr");
        pos += 2;
        skip_spaces();
        if (pos == text.size() || text[pos++] != '.' || pos != text.size())
            fail("expected final period and no trailing tokens");
        body << "    if (puts(\"" << encode_octal(literal) << "\") == EOF) return 1;\n";
    }
    if (echo) body << "    if (printf(\"%lld\\n\", tw_value) < 0) return 1;\n";
    if(input.bad()) throw std::runtime_error("source read failed");
    std::ostringstream out;
    out<<"#include <stdio.h>\n#include <stdlib.h>\n";
    out<<"int main(void) {\n";
    if (numeric) out << "    long long tw_value = 0;\n    (void)tw_value;\n";
    out << body.str();
    out<<"    return fflush(stdout) == EOF ? 1 : 0;\n}\n";
    return out.str();
}
}
int main(int argc,char** argv) {
    if(argc!=2) { std::cerr<<"usage: native-smalltalk-compiler SOURCE.st\n"; return 2; }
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
