// SPDX-License-Identifier: AGPL-3.0-only
// Experimental Scheme-to-C frontend. No interpreter embedding.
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
constexpr std::size_t max_bindings = 1024;
constexpr int max_depth = 32;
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

bool letter(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}
bool digit(char c) { return c >= '0' && c <= '9'; }

class LineParser {
public:
    LineParser(std::string_view text, int line,
               std::unordered_map<std::string, std::size_t>& bindings, bool& arithmetic)
        : text_(text), line_(line), bindings_(bindings), arithmetic_(arithmetic) {}

    void emit(std::ostringstream& body) {
        if (text_.starts_with("(define ")) {
            pos_ = 8;
            spaces();
            const std::string name = identifier();
            require_space();
            const std::string value = expr(0);
            close();
            spaces();
            if (pos_ != text_.size()) fail("trailing forms after define");
            if (bindings_.contains(name)) fail("duplicate binding is not supported");
            if (bindings_.size() >= max_bindings) fail("too many bindings");
            const auto id = bindings_.size();
            bindings_.emplace(name, id);
            body << "    long long v" << id << " = " << value << ";\n"
                 << "    (void)v" << id << ";\n";
            return;
        }
        if (!text_.starts_with("(display ")) fail("expected display or numeric define");
        pos_ = 9;
        spaces();
        if (pos_ < text_.size() && text_[pos_] == '"') {
            const auto end = text_.find('"', pos_ + 1);
            if (end == std::string_view::npos) fail("missing closing quote");
            const auto literal = text_.substr(pos_ + 1, end - pos_ - 1);
            if (literal.find('\\') != std::string_view::npos) fail("unsupported string escape");
            body << "    if (puts(\"" << encode_octal(literal) << "\") == EOF) return 1;\n";
            pos_ = end + 1;
        } else {
            const std::string value = expr(0);
            body << "    if (printf(\"%lld\\n\", " << value << ") < 0) return 1;\n";
        }
        close();
        require_space();
        if (text_.substr(pos_) != "(newline)") fail("expected (newline) and end of line");
    }
private:
    std::string_view text_;
    int line_;
    std::unordered_map<std::string, std::size_t>& bindings_;
    bool& arithmetic_;
    std::size_t pos_ = 0;

    [[noreturn]] void fail(const std::string& message) const {
        throw std::runtime_error("line " + std::to_string(line_) + ": " + message);
    }
    void spaces() { while (pos_ < text_.size() && text_[pos_] == ' ') ++pos_; }
    void require_space() {
        if (pos_ >= text_.size() || text_[pos_] != ' ') fail("expected separating space");
        spaces();
    }
    void close() {
        spaces();
        if (pos_ == text_.size() || text_[pos_] != ')') fail("expected closing parenthesis");
        ++pos_;
    }
    std::string identifier() {
        if (pos_ == text_.size() || !letter(text_[pos_])) fail("expected binding identifier");
        const std::size_t first = pos_++;
        while (pos_ < text_.size() &&
               (letter(text_[pos_]) || digit(text_[pos_]) || text_[pos_] == '-')) ++pos_;
        if (pos_ - first > 32) fail("binding identifier exceeds 32 characters");
        const std::string name(text_.substr(first, pos_ - first));
        if (name == "define" || name == "display" || name == "newline") fail("reserved binding name");
        return name;
    }
    std::string expr(int depth) {
        if (depth > max_depth) fail("expression nesting exceeds 32");
        spaces();
        if (pos_ == text_.size()) fail("missing numeric expression");
        if (text_[pos_] == '(') {
            ++pos_;
            if (pos_ == text_.size()) fail("missing operator");
            const char op = text_[pos_++];
            if (op != '+' && op != '-' && op != '*') fail("unsupported numeric operator");
            require_space();
            const std::string left = expr(depth + 1);
            require_space();
            const std::string right = expr(depth + 1);
            close();
            arithmetic_ = true;
            return "checked(" + left + " " + op + " " + right + ")";
        }
        if (letter(text_[pos_])) {
            const std::string name = identifier();
            const auto binding = bindings_.find(name);
            if (binding == bindings_.end()) fail("undefined numeric binding: " + name);
            return "v" + std::to_string(binding->second);
        }
        const std::size_t first = pos_;
        if (text_[pos_] == '-') ++pos_;
        const std::size_t digits = pos_;
        while (pos_ < text_.size() && digit(text_[pos_])) ++pos_;
        if (digits == pos_) fail("expected bounded integer");
        int value = 0;
        const auto parsed = std::from_chars(text_.data() + first, text_.data() + pos_, value);
        if (parsed.ec != std::errc{} || parsed.ptr != text_.data() + pos_ ||
            value < -32768 || value > 32767) fail("integer outside -32768..32767");
        return std::to_string(value) + "LL";
    }
};

std::string compile(std::istream& input) {
    std::ostringstream body;
    std::unordered_map<std::string, std::size_t> bindings;
    bool arithmetic = false;
    std::string line;
    int physical = 0;
    while (std::getline(input,line)) {
        ++physical;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        for (unsigned char c : line) {
            if (c < 32 || c > 126) throw std::runtime_error(
                "line " + std::to_string(physical) + ": non-ASCII or control byte");
        }
        const auto start = line.find_first_not_of(' ');
        if (start == std::string::npos) continue;
        const auto end = line.find_last_not_of(' ');
        LineParser(std::string_view(line).substr(start,end-start+1), physical, bindings, arithmetic).emit(body);
    }
    if (input.bad()) throw std::runtime_error("source read failed");
    std::ostringstream out;
    out << "#include <stdio.h>\n#include <stdlib.h>\n";
    if (arithmetic) {
        // Operands are always signed-32-bit. Their product fits a signed
        // long long before the explicit range check.
        out << "static long long checked(long long value) {\n"
               "    if (value < -2147483648LL || value > 2147483647LL) {\n"
               "        fputs(\"numeric result outside signed 32-bit range\\n\", stderr);\n"
               "        exit(1);\n    }\n    return value;\n}\n";
    }
    out << "int main(void) {\n" << body.str()
        << "    return fflush(stdout) == EOF ? 1 : 0;\n}\n";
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
