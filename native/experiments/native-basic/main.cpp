// SPDX-License-Identifier: AGPL-3.0-only
// Experimental BASIC-to-C frontend. No interpreter embedding.
#include <charconv>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <vector>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
constexpr std::size_t max_source = 1024 * 1024;
bool digit(char c) { return c >= '0' && c <= '9'; }
bool alpha(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
std::string upper(std::string s) {
    for (char& c : s) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return s;
}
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
    std::string word() {
        space(); const auto begin=pos;
        if(pos==line.size() || !alpha(line[pos])) fail("expected identifier");
        while(pos<line.size() && (alpha(line[pos]) || digit(line[pos]))) ++pos;
        return upper(std::string(line.substr(begin,pos-begin)));
    }
    std::int64_t number(bool signed_value) {
        space(); const auto begin=pos;
        if(signed_value && pos<line.size() && line[pos]=='-') ++pos;
        const auto digits=pos;
        while(pos<line.size() && digit(line[pos])) ++pos;
        if(pos==digits) fail("expected decimal integer");
        std::int64_t value{};
        auto r=std::from_chars(line.data()+begin,line.data()+pos,value);
        if(r.ec!=std::errc{} || r.ptr!=line.data()+pos) fail("integer out of range");
        return value;
    }
    std::string string_literal() {
        if(!take('"')) fail("expected quoted text");
        std::string result;
        while(pos<line.size() && line[pos]!='"') {
            const unsigned char c=line[pos++];
            if(c<32 || c>126) fail("text must be printable ASCII");
            // Encode each character as fixed three-digit octal; no C injection.
            result += '\\';
            result += static_cast<char>('0'+((c>>6)&7));
            result += static_cast<char>('0'+((c>>3)&7));
            result += static_cast<char>('0'+(c&7));
        }
        if(pos==line.size()) fail("unterminated quoted text");
        ++pos;
        return "\"" + result + "\"";
    }
    void finish() { if(!done()) fail("unexpected trailing input"); }
};
std::string integer_c(std::int64_t n) {
    if(n==INT64_MIN) return "INT64_MIN";
    if(n<0) return "(-INT64_C(" + std::to_string(-n) + "))";
    return "INT64_C(" + std::to_string(n) + ")";
}
using Symbols = std::map<std::string,std::string>;
bool reserved(const std::string& w) {
    return w=="REM" || w=="LET" || w=="PRINT" || w=="END" || w=="GOTO" || w=="IF" || w=="THEN";
}
std::string atom(Parser& p,const Symbols& vars,bool& read) {
    p.space();
    if(p.pos==p.line.size()) p.fail("expected integer or variable");
    if(alpha(p.line[p.pos])) {
        auto w=p.word();
        auto it=vars.find(w);
        if(it==vars.end()) p.fail("undefined variable " + w);
        read = true;
        return "tw_read(" + it->second + ", init_" + it->second + ", " + std::to_string(p.physical) + ")";
    }
    return integer_c(p.number(true));
}
std::string expr(Parser& p,const Symbols& vars,bool& add,bool& sub,bool& read) {
    auto a=atom(p,vars,read);
    if(p.take('+')) { add=true; return "tw_add("+a+", "+atom(p,vars,read)+", "+std::to_string(p.physical)+")"; }
    if(p.take('-')) { sub=true; return "tw_sub("+a+", "+atom(p,vars,read)+", "+std::to_string(p.physical)+")"; }
    return a;
}
std::string compare(Parser& p) {
    p.space();
    if (p.pos == p.line.size()) p.fail("expected comparison operator");
    const char op = p.line[p.pos++];
    if (op == '=') return "==";
    if (op != '<' && op != '>') p.fail("expected comparison operator");
    if (p.pos < p.line.size()) {
        const char next = p.line[p.pos];
        if (next == '=') { ++p.pos; return std::string(1, op) + "="; }
        if (op == '<' && next == '>') { ++p.pos; return "!="; }
    }
    return std::string(1, op);
}
struct Statement { std::int64_t address; int physical; std::string code; };

std::string compile(std::istream& input) {
    Symbols vars;
    std::vector<Statement> statements;
    std::set<std::int64_t> addresses, targets;
    std::vector<std::pair<std::int64_t,int>> branches;
    bool ended=false, add=false, sub=false, read=false;
    std::int64_t previous=0;
    std::string line;
    int physical=0;
    while(std::getline(input,line)) {
        ++physical;
        if(!line.empty() && line.back()=='\r') line.pop_back();
        Parser p{line,0,physical};
        for(char c : line) if(c!='\t' && (static_cast<unsigned char>(c)<32 || static_cast<unsigned char>(c)>126)) p.fail("non-ASCII or control byte");
        if(p.done()) continue;
        if(ended) p.fail("statement after END");
        auto number=p.number(false);
        if(number<=previous || number>2147483647) p.fail("line numbers must be positive, increasing and at most 2147483647");
        previous=number;
        addresses.insert(number);
        if(p.pos==p.line.size() || (p.line[p.pos]!=' ' && p.line[p.pos]!='\t')) p.fail("expected whitespace after line number");
        auto op=p.word();
        std::ostringstream code;
        const auto target = [&]() {
            const auto n=p.number(false);
            p.finish();
            if(n<=0 || n>2147483647) p.fail("invalid target line number");
            targets.insert(n);
            branches.emplace_back(n, physical);
            return "line_" + std::to_string(n);
        };
        if(op=="REM") {
            // A branch to a remark naturally continues to the following line.
        } else if(op=="END") {
            p.finish(); ended=true;
            code << "    return fflush(stdout) == EOF ? 1 : 0;\n";
        } else if(op=="LET") {
            auto name=p.word();
            if(reserved(name)) p.fail("reserved variable name");
            if(!p.take('=')) p.fail("expected =");
            auto value=expr(p,vars,add,sub,read);
            p.finish();
            const auto [it, inserted] = vars.try_emplace(name, "v"+std::to_string(vars.size()));
            (void)inserted;
            code << "    " << it->second << " = " << value << ";\n"
                 << "    init_" << it->second << " = 1;\n";
        } else if(op=="PRINT") {
            p.space();
            if(p.pos<p.line.size() && p.line[p.pos]=='"') {
                auto literal=p.string_literal();
                p.finish();
                code << "    if (puts(" << literal << ") == EOF) return 1;\n";
            } else {
                auto value=expr(p,vars,add,sub,read);
                p.finish();
                code << "    if (printf(\"%\" PRId64 \"\\n\", " << value << ") < 0) return 1;\n";
            }
        } else if(op=="GOTO") {
            code << "    goto " << target() << ";\n";
        } else if(op=="IF") {
            const auto left=expr(p,vars,add,sub,read);
            const auto comparison=compare(p);
            const auto right=expr(p,vars,add,sub,read);
            if(p.word()!="THEN") p.fail("expected THEN");
            code << "    if (" << left << " " << comparison << " " << right << ") goto " << target() << ";\n";
        } else p.fail("unsupported statement "+op);
        statements.push_back({number,physical,code.str()});
    }
    if(input.bad()) throw std::runtime_error("source read failed");
    if(!ended) throw std::runtime_error("line "+std::to_string(physical+1)+": missing END");
    for(const auto& [address, source_line] : branches) {
        if (!addresses.contains(address))
            throw std::runtime_error("line " + std::to_string(source_line) + ": undefined branch target");
    }
    std::ostringstream out;
    out<<"#include <stdint.h>\n#include <inttypes.h>\n#include <stdio.h>\n#include <stdlib.h>\n";
    if(add || sub) out<<
        "static void tw_overflow(int line) { fprintf(stderr, \"line %d: integer overflow\\n\", line); exit(1); }\n";
    if(add) out<<
        "static int64_t tw_add(int64_t a, int64_t b, int line) {\n"
        "    if ((b > 0 && a > INT64_MAX-b) || (b < 0 && a < INT64_MIN-b)) tw_overflow(line);\n"
        "    return a+b;\n}\n";
    if(sub) out<<
        "static int64_t tw_sub(int64_t a, int64_t b, int line) {\n"
        "    if ((b > 0 && a < INT64_MIN+b) || (b < 0 && a > INT64_MAX+b)) tw_overflow(line);\n"
        "    return a-b;\n}\n";
    if(read) out <<
        "static int64_t tw_read(int64_t value, int initialized, int line) {\n"
        "    if (!initialized) { fprintf(stderr, \"line %d: uninitialized variable\\n\", line); exit(1); }\n"
        "    return value;\n}\n";
    out << "int main(void) {\n";
    // All storage is initialized before any label: a GOTO may skip a LET,
    // but reads then fail explicitly instead of accessing indeterminate data.
    for(const auto& entry:vars) {
        out << "    int64_t " << entry.second << " = 0;\n"
            << "    int init_" << entry.second << " = 0;\n"
            << "    (void)" << entry.second << "; (void)init_" << entry.second << ";\n";
    }
    if(!targets.empty()) out << "    unsigned steps = 0;\n";
    for(const auto& statement:statements) {
        if(targets.contains(statement.address)) out << "line_" << statement.address << ":\n";
        if(!targets.empty()) {
            out << "    if (++steps > 1000000U) { fprintf(stderr, \"line %d: execution step limit\\n\", "
                << statement.physical << "); return 1; }\n";
        }
        out << statement.code;
    }
    out << "}\n";
    return out.str();
}
}
int main(int argc,char** argv) {
    if(argc!=2) { std::cerr<<"usage: native-basic-compiler SOURCE.bas\n"; return 2; }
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
