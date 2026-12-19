// SPDX-License-Identifier: AGPL-3.0-only
// Experimental PILOT-to-C frontend. No interpreter embedding.
#include <fstream>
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
    std::string word() {
        space(); const auto begin=pos;
        if(pos==line.size()) fail("expected identifier");
        while(pos<line.size() && (((line[pos]>='A' && line[pos]<='Z') || (line[pos]>='a' && line[pos]<='z')))) ++pos;
        std::string s(std::string(line.substr(begin,pos-begin)));
        for(char& c : s) if(c>='a' && c<='z') c = static_cast<char>(c - 'a' + 'A');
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
std::string compile(std::istream& input) {
    std::ostringstream body;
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
        auto cmd=p.word();
        if(cmd=="T") {
            if(!p.take(':')) p.fail("expected colon after T");
            p.space();
            const auto end = line.find_last_not_of(' ');
            const auto text = end == std::string::npos || end < p.pos
                ? std::string_view{} : p.line.substr(p.pos, end-p.pos+1);
            if(text.find_first_of("$#") != std::string_view::npos)
                p.fail("variable substitution is unsupported");
            body<<"    if (puts(\""<<encode_octal(text)<<"\") == EOF) return 1;\n";
        } else if(cmd=="R") {
            if(!p.take(':')) p.fail("expected colon after R");
            // Remarks are ignored, just consume the line
        } else if(cmd=="E") {
            if(!p.take(':')) p.fail("expected colon after E");
            p.finish();
            ended=true;
        } else {
            p.fail("unsupported statement " + cmd);
        }
    }
    if(input.bad()) throw std::runtime_error("source read failed");
    if(!ended) throw std::runtime_error("line "+std::to_string(physical+1)+": missing END");
    std::ostringstream out;
    out<<"#include <stdio.h>\n#include <stdlib.h>\n";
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
