// SPDX-License-Identifier: AGPL-3.0-only
// Experimental PILOT-to-C frontend. No interpreter embedding.
#include <charconv>
#include <fstream>
#include <map>
#include <vector>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
constexpr std::size_t max_source = 1024 * 1024;
struct Parser {
    std::string_view line;
    std::size_t pos = 0;
    int physical;
    [[noreturn]] void fail(const std::string& message) const {
        throw std::runtime_error("line " + std::to_string(physical) + ", column " +
                                 std::to_string(pos+1) + ": " + message);
    }
    void space() { while(pos < line.size() && (line[pos]==' ' || line[pos]=='\t')) ++pos; }
    bool done() { space(); return pos == line.size(); }
    bool take(char c) { space(); if(pos < line.size() && line[pos]==c){++pos;return true;} return false; }
    std::string word(bool fold=true) {
        space(); const auto begin=pos;
        if(pos==line.size()) fail("expected identifier");
        while(pos<line.size() && (((line[pos]>='A' && line[pos]<='Z') || (line[pos]>='a' && line[pos]<='z')))) ++pos;
        std::string s(std::string(line.substr(begin,pos-begin)));
        for(char& c : s) if(fold && c>='a' && c<='z') c = static_cast<char>(c - 'a' + 'A');
        return s;
    }
    void finish() { if(!done()) fail("unexpected trailing input"); }
};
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
enum class Kind { Text, Jump, Label, End, Compute };
struct Instruction {
    Kind kind;
    std::string value;
    int physical;
};

std::string label_name(Parser& p) {
    auto name = p.word(false);
    if(name.empty()) p.fail("expected label name");
    p.finish();
    return name;
}

bool letter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
bool digit(char c) { return c >= '0' && c <= '9'; }
bool name_start(char c) { return letter(c) || c == '_'; }
bool name_char(char c) { return name_start(c) || digit(c); }
std::string upper(std::string_view text) {
    std::string name(text);
    for (char& c : name) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return name;
}
std::string numeric_name(Parser& p) {
    if (p.pos >= p.line.size() || !name_start(p.line[p.pos])) p.fail("expected numeric variable name");
    const auto first = p.pos++;
    while (p.pos < p.line.size() && name_char(p.line[p.pos])) ++p.pos;
    if (p.pos - first > 32) p.fail("numeric variable name exceeds 32 characters");
    return upper(p.line.substr(first, p.pos - first));
}
using Variables = std::map<std::string, std::size_t>;
std::string operand(Parser& p, const Variables& vars) {
    p.space();
    if (p.pos == p.line.size()) p.fail("missing numeric operand");
    if (p.line[p.pos] == '#') {
        ++p.pos;
        const auto name = numeric_name(p);
        const auto it = vars.find(name);
        if (it == vars.end()) p.fail("undefined numeric variable: " + name);
        return "v" + std::to_string(it->second);
    }
    const bool negative = p.line[p.pos] == '-';
    if (negative || p.line[p.pos] == '+') ++p.pos;
    const auto first = p.pos;
    while (p.pos < p.line.size() && digit(p.line[p.pos])) ++p.pos;
    if (p.pos == first) p.fail("expected bounded decimal integer or #variable");
    long magnitude = 0;
    const auto result = std::from_chars(p.line.data()+first, p.line.data()+p.pos, magnitude);
    if (result.ec != std::errc{} || result.ptr != p.line.data()+p.pos ||
        magnitude > (negative ? 32768L : 32767L)) p.fail("integer operand outside -32768..32767");
    return std::to_string(negative ? -magnitude : magnitude) + "LL";
}
std::string expression(Parser& p, const Variables& vars, bool& arithmetic) {
    const auto left = operand(p, vars);
    if (p.done()) return left;
    const char op = p.line[p.pos++];
    if (op != '+' && op != '-') p.fail("expected + or -");
    const auto right = operand(p, vars);
    p.finish();
    arithmetic = true;
    return "checked(" + left + " " + op + " " + right + ")";
}
std::string output_text(std::string_view text, const Variables& vars) {
    std::ostringstream body;
    const auto literal = [&body](std::string_view part) {
        if (!part.empty()) body << "    if (fputs(\"" << encode_octal(part)
                                << "\", stdout) == EOF) return 1;\n";
    };
    std::size_t pos = 0, first = 0;
    while (pos < text.size()) {
        if (text[pos] != '#' || pos + 1 >= text.size() || !name_start(text[pos+1])) {
            ++pos;
            continue;
        }
        auto end = pos + 2;
        while (end < text.size() && name_char(text[end])) ++end;
        const auto it = vars.find(upper(text.substr(pos+1,end-pos-1)));
        if (it != vars.end()) {
            literal(text.substr(first,pos-first));
            body << "    if (printf(\"%lld\", v" << it->second << ") < 0) return 1;\n";
            first = end;
        }
        pos = end;
    }
    literal(text.substr(first));
    body << "    if (putchar('\\n') == EOF) return 1;\n";
    return body.str();
}

std::string compile(std::istream& input) {
    std::vector<Instruction> code;
    std::map<std::string, std::size_t> labels;
    Variables vars;
    bool arithmetic = false, numeric = false, flow = false;
    bool ended=false;
    std::string line;
    int physical=0;
    while(std::getline(input,line)) {
        ++physical;
        if(!line.empty() && line.back()=='\r') line.pop_back();
        Parser p{line,0,physical};
        p.line=line;
        for(char c : line) if(static_cast<unsigned char>(c)<32 || static_cast<unsigned char>(c)>126)
            p.fail("non-ASCII or control byte");
        if(p.done()) continue;
        if(ended) p.fail("statement after END");
        if(p.take('*')) {
            flow = true;
            auto name = label_name(p);
            if(!labels.emplace(name, code.size()).second) p.fail("duplicate label");
            code.push_back({Kind::Label, name, physical});
            continue;
        }
        auto cmd=p.word();
        if(cmd=="T") {
            if(!p.take(':')) p.fail("expected colon after T");
            p.space();
            const auto end = line.find_last_not_of(' ');
            const auto text = end == std::string::npos || end < p.pos
                ? std::string_view{} : p.line.substr(p.pos, end-p.pos+1);
            if (text.find('$') != std::string_view::npos)
                p.fail("string variable substitution is unsupported");
            numeric = numeric || text.find('#') != std::string_view::npos;
            code.push_back({Kind::Text, output_text(text, vars), physical});
        } else if(cmd=="J") {
            if(!p.take(':')) p.fail("expected colon after J");
            flow = true;
            code.push_back({Kind::Jump, label_name(p), physical});
        } else if(cmd=="R") {
            if(!p.take(':')) p.fail("expected colon after R");
            // Remarks are ignored, just consume the line
        } else if(cmd=="C") {
            if (!p.take(':') || !p.take('#')) p.fail("expected C: #variable = expression");
            const auto name = numeric_name(p);
            if (!p.take('=')) p.fail("expected =");
            const auto value = expression(p, vars, arithmetic);
            numeric = true;
            std::ostringstream generated;
            const auto it = vars.find(name);
            if (it == vars.end()) {
                if (vars.size() >= 1024) p.fail("too many numeric variables");
                const auto id = vars.size();
                vars.emplace(name, id);
                generated << "    long long v" << id << " = " << value << ";\n"
                          << "    (void)v" << id << ";\n";
            } else {
                generated << "    v" << it->second << " = " << value << ";\n"
                          << "    (void)v" << it->second << ";\n";
            }
            code.push_back({Kind::Compute, generated.str(), physical});
        } else if(cmd=="E") {
            if(!p.take(':')) p.fail("expected colon after E");
            p.finish();
            ended=true;
            code.push_back({Kind::End, "", physical});
        } else {
            p.fail("unsupported statement " + cmd);
        }
    }
    if(input.bad()) throw std::runtime_error("source read failed");
    if(!ended) throw std::runtime_error("line "+std::to_string(physical+1)+": missing END");
    if (numeric && flow)
        throw std::runtime_error("line " + std::to_string(physical) +
            ": numeric computation/substitution cannot be mixed with jumps or labels");
    // Every statement, even unreachable ones, must be valid.
    for(std::size_t i=0; i<code.size(); ++i) {
        const auto& op=code[i];
        if(op.kind!=Kind::Jump) continue;
        const auto target=labels.find(op.value);
        const auto prefix="line "+std::to_string(op.physical)+": ";
        if(target==labels.end()) throw std::runtime_error(prefix+"missing label");
        if(target->second<=i) throw std::runtime_error(prefix+"backward jump is unsupported");
    }
    // All branches are unconditional and strictly forward, so lower the reachable
    // path directly; no labels or source text are interpolated into C identifiers.
    std::ostringstream body;
    for(std::size_t i=0; i<code.size();) {
        const auto& op=code[i];
        if(op.kind==Kind::End) break;
        if(op.kind==Kind::Jump) { i=labels.at(op.value); continue; }
        if(op.kind==Kind::Text || op.kind==Kind::Compute) body << op.value;
        ++i;
    }
    std::ostringstream out;
    out<<"#include <stdio.h>\n#include <stdlib.h>\n";
    if (arithmetic) {
        out << "static long long checked(long long value) {\n"
               "    if (value < -2147483648LL || value > 2147483647LL) {\n"
               "        fputs(\"numeric result outside signed 32-bit range\\n\", stderr);\n"
               "        exit(1);\n    }\n    return value;\n}\n";
    }
    out<<"int main(void) {\n"<<body.str();
    out<<"    return 0;\n}\n";
    return out.str();
}
}
int main(int argc,char** argv) {
    if(argc!=2) { std::cerr<<"usage: native-pilot-compiler SOURCE.pilot\n"; return 2; }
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
