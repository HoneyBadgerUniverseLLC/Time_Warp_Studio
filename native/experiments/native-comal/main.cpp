// SPDX-License-Identifier: AGPL-3.0-only
// Experimental COMAL-to-C frontend. No interpreter embedding.
#include <charconv>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>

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
    std::unordered_map<std::string, std::size_t> names;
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
        std::size_t pos = 0;
        while (pos < text.size() && digit(text[pos])) ++pos;
        int address = 0;
        const auto loc = std::from_chars(text.data(), text.data() + pos, address);
        if (loc.ec != std::errc{} || loc.ptr != text.data() + pos ||
            address < 1 || address > 99999 || pos == text.size() || text[pos] != ' ')
            fail("expected line number 1..99999 followed by space");
        const auto skip = [&]() {
            while (pos < text.size() && text[pos] == ' ') ++pos;
        };
        skip();
        const auto letter = [](char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); };
        const auto name = [&]() {
            const auto begin = pos;
            if (pos == text.size() || !letter(text[pos])) fail("expected variable name");
            while (pos < text.size() && (letter(text[pos]) || digit(text[pos]) || text[pos] == '_')) ++pos;
            if (pos - begin > 32) fail("variable name exceeds 32 characters");
            std::string result(text.substr(begin, pos - begin));
            for (char& c : result) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            return result;
        };
        const auto first_name = name();
        const bool print = first_name == "PRINT";
        if (print && (pos == text.size() || text[pos] != ' ')) fail("expected PRINT and operand");
        skip();
        if (!print) {
            if (text.substr(pos, 2) != ":=") fail("expected := assignment");
            pos += 2; skip();
        }
        if (pos == text.size()) fail("missing operand");
        if (print && text[pos] == '"') {
            const auto close = text.find('"', pos + 1);
            if (close == std::string_view::npos) fail("missing closing quote");
            if (close != text.size() - 1) fail("trailing token");
            body << "    if (puts(\"" << encode_octal(text.substr(pos + 1, close - pos - 1))
                 << "\") == EOF) return 1;\n";
            continue;
        }
        const auto operand = [&]() -> std::string {
            if (pos < text.size() && letter(text[pos])) {
                const auto n = name();
                const auto it = names.find(n);
                if (it == names.end()) fail("undefined variable " + n);
                return "tw_v" + std::to_string(it->second);
            }
            const auto begin = pos;
            if (pos < text.size() && text[pos] == '-') ++pos;
            const auto digits = pos;
            while (pos < text.size() && digit(text[pos])) ++pos;
            if (digits == pos) fail("expected decimal integer or variable");
            int value = 0;
            const auto parsed = std::from_chars(text.data() + begin, text.data() + pos, value);
            if (parsed.ec != std::errc{} || parsed.ptr != text.data() + pos ||
                value < -32768 || value > 32767) fail("integer out of range");
            return "(" + std::to_string(value) + "LL)";
        };
        std::string expr = operand();
        skip();
        if (pos < text.size()) {
            const char op = text[pos++];
            if (op != '+' && op != '-') fail("unsupported arithmetic operator");
            skip();
            expr += " "; expr += op; expr += " " + operand();
            skip();
            if (pos != text.size()) fail("trailing token");
        }
        const auto check = [&](const std::string& variable) {
            body << "    if (" << variable << " < -2147483648LL || " << variable
                 << " > 2147483647LL) { fputs(\"COMAL integer overflow\\n\", stderr); return 1; }\n";
        };
        if (print) {
            body << "    { long long tw_result = " << expr << ";\n";
            check("tw_result");
            body << "    if (printf(\"%lld\\n\", tw_result) < 0) return 1; }\n";
        } else {
            if (names.size() >= 1024 && names.find(first_name) == names.end()) fail("too many variables");
            const auto [it, fresh] = names.emplace(first_name, names.size());
            const auto id = "tw_v" + std::to_string(it->second);
            body << "    " << (fresh ? "long long " : "") << id << " = " << expr << ";\n";
            check(id);
            body << "    (void)" << id << ";\n";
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
    if(argc!=2) { std::cerr<<"usage: native-comal-compiler SOURCE.comal\n"; return 2; }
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
