// SPDX-License-Identifier: AGPL-3.0-only
// Experimental Logo-to-C11 frontend. No interpreter embedding.
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <charconv>
#include <cstdlib>

namespace {
constexpr std::size_t max_source = 1024 * 1024;

// Check if a character is valid for Logo word (ASCII letters, digits, hyphen, underscore)
bool is_valid_logo_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '-' || c == '_';
}

// Check if a string is a valid Logo word
bool is_valid_logo_word(const std::string_view& word) {
    if(word.empty()) return false;
    for(char c : word) {
        if(!is_valid_logo_char(c)) return false;
    }
    return true;
}

// Parse integer with bounds checking
int parse_int(const std::string_view& str, int line) {
    int result = 0;
    auto [ptr, ec] = std::from_chars(str.data(), str.data() + str.size(), result);
    if(ec != std::errc{} || ptr != str.data() + str.size()) {
        throw std::runtime_error("line " + std::to_string(line) + ": invalid integer");
    }
    if(result < -32768 || result > 32767) {
        throw std::runtime_error("line " + std::to_string(line) + ": integer out of range");
    }
    return result;
}

std::string upper(std::string_view text) {
    std::string name(text);
    for (char& c : name) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return name;
}
bool variable_name(std::string_view name) {
    return !name.empty() && name.size() <= 32 &&
           ((name.front() >= 'A' && name.front() <= 'Z') ||
            (name.front() >= 'a' && name.front() <= 'z')) && is_valid_logo_word(name);
}
std::string compile(std::istream& input) {
    std::ostringstream body;
    std::string line;
    int physical=0;
    unsigned statements=0;
    std::map<std::string, std::size_t> variables;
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

        if (++statements > 4096) fail("statement limit exceeds 4096");
        std::istringstream operands{std::string(text)};
        std::string command, first, second, third, extra;
        if (!(operands >> command >> first)) fail("expected command and operand");
        command = upper(command);

        const auto numeric = [&](std::string_view token) -> std::string {
            if (!token.empty() && token.front() == ':') {
                const auto name = token.substr(1);
                if (!variable_name(name)) fail("invalid numeric variable name");
                const auto it = variables.find(upper(name));
                if (it == variables.end()) fail("undefined numeric variable");
                return "v" + std::to_string(it->second);
            }
            return "(long)(" + std::to_string(parse_int(token, physical)) + ")";
        };

        if (command == "MAKE") {
            if (first.front() != '"' || !variable_name(std::string_view(first).substr(1)) ||
                !(operands >> second) || (operands >> extra)) {
                fail("expected MAKE quoted-name and one integer literal or :variable");
            }
            const auto name = upper(std::string_view(first).substr(1));
            const auto value = numeric(second);
            const auto it = variables.find(name);
            if (it == variables.end()) {
                if (variables.size() >= 1024) fail("too many numeric variables");
                const auto id = variables.size();
                variables.emplace(name, id);
                body << "    long v" << id << " = " << value << ";\n"
                     << "    (void)v" << id << ";\n";
            } else {
                body << "    v" << it->second << " = " << value << ";\n"
                     << "    (void)v" << it->second << ";\n";
            }
        } else if (command == "PRINT") {
            const auto operation = upper(first);
            if (operation == "SUM" || operation == "DIFFERENCE" || operation == "PRODUCT") {
                if (!(operands >> second >> third) || (operands >> extra))
                    fail("expected exactly two integer operands");
                // Variables can only hold bounded literals/copies, so all
                // results, including products, fit in a portable C long.
                const auto a = numeric(second), b = numeric(third);
                const char op = operation == "SUM" ? '+' : operation == "DIFFERENCE" ? '-' : '*';
                body << "    if (printf(\"%ld\\n\", " << a << " " << op << " " << b
                     << ") < 0) return 1;\n";
            } else {
                if (operands >> extra) fail("trailing token");
                if (first.front() == '"') {
                    const std::string_view literal(first.data()+1, first.size()-1);
                    if (literal.size() > 128 || !is_valid_logo_word(literal))
                        fail("invalid Logo word");
                    // Strict ASCII word alphabet excludes C metacharacters.
                    body << "    if (puts(\"" << literal << "\") == EOF) return 1;\n";
                } else {
                    body << "    if (printf(\"%ld\\n\", " << numeric(first) << ") < 0) return 1;\n";
                }
            }
        } else {
            fail("expected PRINT or MAKE followed by space");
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
    if(argc!=2) { std::cerr<<"usage: native-logo-compiler SOURCE.logo\n"; return 2; }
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
