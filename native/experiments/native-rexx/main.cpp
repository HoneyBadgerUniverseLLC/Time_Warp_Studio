// SPDX-License-Identifier: AGPL-3.0-only
// Experimental REXX-to-C frontend. No interpreter embedding.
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
        if(text.size()<5 || (text[0]!='S' && text[0]!='s') ||
           (text[1]!='A' && text[1]!='a') || (text[2]!='Y' && text[2]!='y') ||
           text[3]!=' ') fail("expected SAY followed by space and literal");
        const auto pos=text.find_first_not_of(' ',4);
        if(pos==std::string_view::npos || (text[pos]!=39 && text[pos]!=34))
            fail("expected single or double quoted literal");
        const auto close=text.find(text[pos],pos+1);
        if(close==std::string_view::npos) fail("missing closing quote");
        if(close!=text.size()-1) fail("trailing token or doubled quote");
        const auto literal=text.substr(pos+1,close-pos-1);
        body<<"    if (puts(\""<<encode_octal(literal)<<"\") == EOF) return 1;\n";
    }
    if(input.bad()) throw std::runtime_error("source read failed");
    std::ostringstream out;
    out<<"#include <stdio.h>\n#include <stdlib.h>\n";
    out<<"int main(void) {\n"<<body.str();
    out<<"    return 0;\n}\n";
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
