// 3.0.29-beta.60 (the code audit's task 18): the shaders' own formulas for the tests. The functions named in a list -
// and those they call - are taken out of the HLSL in src/win/gpu/shaders.cpp and written as C++: the members of
// tests/shader_text.hpp's Shader, beside the shaders' constants and pictures for a test to set. So a check runs the
// very text the card compiles; until now it ran a copy kept by hand, and a copy gone its own way was never seen.
//   shader_functions SHADERS.cpp NAMES.txt OUT.inc
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

bool read(const char* path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

bool space(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }
bool digit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool letter(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; }

// The shaders' text without its comments, as the usual build compiles it: of its #if's the sides taken with none of
// the driver's UAGFX_ words given (#ifdef: none of them; #ifndef, #if !defined: the first side)
std::string shaderText(const std::string& source) {
    const size_t from = source.find("R\"HLSL("), to = source.find(")HLSL\"");
    if (from == std::string::npos || to == std::string::npos) return {};
    std::string plain, out;
    for (size_t i = from + 7; i < to; ++i) {
        if (source.compare(i, 2, "//") == 0) i = source.find('\n', i);
        if (source.compare(i, 2, "/*") == 0) i = source.find("*/", i) + 2;
        plain += source[i];
    }
    std::vector<bool> taken;  // the #if's we are in
    const auto all = [&] {
        for (const bool t : taken)
            if (!t) return false;
        return true;
    };
    for (size_t at = 0; at < plain.size();) {
        size_t end = plain.find('\n', at);
        end = end == std::string::npos ? plain.size() : end + 1;
        const std::string line = plain.substr(at, end - at);
        at = end;
        if (line[0] != '#') {
            if (all()) out += line;
        } else if (line.compare(0, 6, "#endif") == 0) {
            taken.pop_back();
        } else if (line.compare(0, 5, "#else") == 0) {
            taken.back() = !taken.back();
        } else if (line.compare(0, 3, "#if") == 0) {
            taken.push_back(line.compare(0, 6, "#ifdef") != 0);
        }
    }
    return out;
}

struct Token {
    enum class Kind { Word, Number, Sign, Gap } kind;
    std::string text;
};

std::vector<Token> tokens(const std::string& s) {
    std::vector<Token> out;
    for (size_t i = 0; i < s.size();) {
        const size_t at = i;
        if (space(s[i])) {
            while (i < s.size() && space(s[i])) ++i;
            out.push_back({Token::Kind::Gap, s.substr(at, i - at)});
        } else if (digit(s[i]) || (s[i] == '.' && i + 1 < s.size() && digit(s[i + 1]))) {
            const bool hex = s.compare(i, 2, "0x") == 0;
            const auto power = [&] { return !hex && (s[i - 1] == 'e' || s[i - 1] == 'E'); };
            while (i < s.size() && (letter(s[i]) || s[i] == '.' || ((s[i] == '+' || s[i] == '-') && power()))) ++i;
            out.push_back({Token::Kind::Number, s.substr(at, i - at)});
        } else if (letter(s[i])) {
            while (i < s.size() && letter(s[i])) ++i;
            out.push_back({Token::Kind::Word, s.substr(at, i - at)});
        } else {
            out.push_back({Token::Kind::Sign, s.substr(i++, 1)});
        }
    }
    return out;
}

// A swizzle's places: "xz" -> {0, 2}; none: another word
std::vector<int> places(const std::string& word) {
    std::vector<int> out;
    for (const char c : word) {
        const size_t at = std::string("xyzwrgba").find(c);
        if (at == std::string::npos || word.size() > 4) return {};
        out.push_back(int(at % 4));
    }
    return out;
}

// HLSL to C++: its numbers' f, its swizzles, its out arguments; what only tells the card how to compile left out
std::string asCpp(const std::string& hlsl) {
    static const std::set<std::string> how = {"unroll", "loop", "branch", "flatten"};
    static const std::set<std::string> dropped = {"precise", "in", "static", "nointerpolation"};
    const std::vector<Token> t = tokens(hlsl);
    const auto next = [&](size_t i) {
        for (++i; i < t.size() && t[i].kind == Token::Kind::Gap; ++i) {}
        return i;
    };
    const auto sign = [&](size_t i, char c) {
        return i < t.size() && t[i].kind == Token::Kind::Sign && t[i].text[0] == c;
    };
    std::string out;
    for (size_t i = 0; i < t.size(); ++i) {
        const Token& k = t[i];
        if (k.kind == Token::Kind::Number) {
            const bool hex = k.text.compare(0, 2, "0x") == 0;
            const bool broken = !hex && k.text.find_first_of(".eE") != std::string::npos;
            out += broken && k.text.back() != 'f' ? k.text + 'f' : k.text;
        } else if (sign(i, '[') && i + 1 < t.size() && how.count(t[i + 1].text)) {
            while (i < t.size() && !sign(i, ']')) ++i;
        } else if (sign(i, '.') && i + 1 < t.size() && !sign(next(i + 1), '(') && !places(t[i + 1].text).empty()) {
            const std::vector<int> at = places(t[i + 1].text);
            const size_t after = next(i + 1);
            const bool sum = sign(after + 1, '=') && (sign(after, '+') || sign(after, '-') || sign(after, '*') ||
                                                      sign(after, '/'));
            const bool written = sum || (sign(after, '=') && !sign(after + 1, '='));
            if (at.size() == 1) {
                out += std::string(".") + "xyzw"[at[0]];
            } else {
                out += written ? ".part<" : ".sw<";
                for (size_t n = 0; n < at.size(); ++n) out += (n ? ", " : "") + std::to_string(at[n]);
                out += ">()";
            }
            ++i;
        } else if (k.text == "out" || k.text == "inout") {
            i = next(i);  // its type, then the reference
            if (i < t.size()) out += t[i].text + "&";
        } else if (dropped.count(k.text)) {
            i = next(i) - 1;
        } else if (k.text == "discard") {
            out += "throw Discarded{}";
        } else {
            out += k.text;
        }
    }
    return out;
}

// ": SV_Target" and the like out of a struct's members or a function's head: a name after a colon before ; or , or )
std::string withoutSemantics(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != ':') {
            out += s[i];
            continue;
        }
        while (!out.empty() && space(out.back())) out.pop_back();
        for (++i; i < s.size() && (space(s[i]) || letter(s[i])); ++i) {}
        --i;
    }
    return out;
}

// What stands at the top of the shaders' text: its head up to the body or the semicolon, and the body with its braces
struct Part {
    std::string head, body;
};
std::vector<Part> parts(const std::string& text) {
    std::vector<Part> out;
    for (size_t at = 0; at < text.size();) {
        while (at < text.size() && (space(text[at]) || text[at] == ';')) ++at;
        size_t i = at;
        while (i < text.size() && text[i] != ';' && text[i] != '{') ++i;
        Part p;
        p.head = text.substr(at, i - at);
        if (i < text.size() && text[i] == '{') {
            const size_t from = i;
            int deep = 0;
            do deep += text[i] == '{' ? 1 : text[i] == '}' ? -1 : 0;
            while (++i < text.size() && deep > 0);
            p.body = text.substr(from, i - from);
            if (p.head.find('=') != std::string::npos) p.head += p.body, p.body.clear();  // a row of numbers
        }
        at = i;
        if (!p.head.empty()) out.push_back(p);
    }
    return out;
}

// The last word before the first `mark` of a head: a function's, a struct's, a number's name
std::string nameBefore(const std::string& head, const char* marks) {
    size_t to = head.find_first_of(marks);
    if (to == std::string::npos) to = head.size();
    while (to > 0 && space(head[to - 1])) --to;
    size_t from = to;
    while (from > 0 && letter(head[from - 1])) --from;
    return head.substr(from, to - from);
}

bool begins(const std::string& s, const std::string& with) { return s.compare(0, with.size(), with) == 0; }

// "float a, b[4];" of the constants or of a struct: each nothing until it is set
std::string members(const std::string& body) {
    std::string out;
    for (const char c : asCpp(withoutSemantics(body.substr(1, body.size() - 2))))
        out += c == ';' ? std::string("{};") : c == ',' ? std::string("{},") : std::string(1, c);
    return out;
}

}  // namespace

int main(int argc, char** argv) {
    std::string source, list;
    if (argc != 4 || !read(argv[1], source) || !read(argv[2], list)) {
        std::fprintf(stderr, "shader_functions SHADERS.cpp NAMES.txt OUT.inc\n");
        return 2;
    }
    const std::vector<Part> all = parts(shaderText(source));
    std::map<std::string, std::vector<const Part*>> functions, numbers, structs;
    std::string given = "// made by tools/shader_functions.cpp from src/win/gpu/shaders.cpp\n";
    for (const Part& p : all) {
        if (begins(p.head, "cbuffer ")) {
            given += members(p.body) + "\n";
        } else if (begins(p.head, "struct ")) {
            structs[nameBefore(p.head, "{")].push_back(&p);
        } else if (begins(p.head, "static const ")) {
            for (size_t at = 13; at != std::string::npos; at = p.head.find(',', at + 1))
                numbers[nameBefore(p.head.substr(at), "=[")].push_back(&p);
        } else if (begins(p.head, "SamplerState ")) {
            given += "Sampler " + nameBefore(p.head, ":") + ";\n";
        } else if (begins(p.head, "Texture2D<float> ")) {
            given += "Texture<float> " + nameBefore(p.head, ":") + ";\n";
        } else if (begins(p.head, "Texture2D ")) {
            given += "Texture<float4> " + nameBefore(p.head, ":") + ";\n";
        } else if (begins(p.head, "Buffer<")) {
            given += p.head.substr(0, p.head.find('>') + 2) + nameBefore(p.head, ":") + ";\n";
        } else if (!p.body.empty()) {
            functions[nameBefore(p.head, "(")].push_back(&p);
        }
    }
    // the named ones, and every one a word of theirs names
    std::set<const Part*> wanted;
    std::vector<std::string> ask;
    int missing = 0;
    for (size_t at = 0; at < list.size();) {
        size_t end = list.find('\n', at);
        end = end == std::string::npos ? list.size() : end;
        std::string line = list.substr(at, end - at);
        at = end + 1;
        for (const Token& t : tokens(line.substr(0, line.find('#')))) {
            if (t.kind != Token::Kind::Word) continue;
            if (!functions.count(t.text) && !numbers.count(t.text))
                std::fprintf(stderr, "%s: no such function in the shaders: %s\n", argv[2], t.text.c_str()), ++missing;
            ask.push_back(t.text);
        }
    }
    if (missing) return 1;
    std::set<std::string> seen;
    while (!ask.empty()) {
        const std::string name = ask.back();
        ask.pop_back();
        if (!seen.insert(name).second) continue;
        for (const auto* from : {&functions, &numbers, &structs}) {
            const auto it = from->find(name);
            if (it == from->end()) continue;
            for (const Part* p : it->second) {
                wanted.insert(p);
                for (const Token& t : tokens(p->head + p->body))
                    if (t.kind == Token::Kind::Word) ask.push_back(t.text);
            }
        }
    }
    std::string types, code;
    for (const Part& p : all) {
        if (!wanted.count(&p)) continue;
        if (begins(p.head, "struct "))
            types += asCpp(p.head) + "{" + members(p.body) + "};\n";
        else if (p.body.empty())
            types += asCpp(p.head) + ";\n";
        else
            code += asCpp(withoutSemantics(p.head)) + "const " + asCpp(p.body) + "\n";  // what it reads it never sets
    }
    std::ofstream f(argv[3], std::ios::binary);
    f << given << types << code;
    return f ? 0 : 1;
}
