#include "core/theme_colours.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace uagfx::themecolours {
namespace {

constexpr const char* kKeys[kRoles] = {"ground", "cells", "insets", "highlight", "edges", "text",
                                       "muted",  "hp",    "sp",     "danger",    "good",  "info"};

enum class Prop : uint8_t { None, Ground, Border, Words };

Prop propOf(const std::string& p) {
    if (p == "background-color" || p == "background") return Prop::Ground;
    if (p.rfind("border", 0) == 0) return Prop::Border;  // border, border-color, border-left, border-bottom-color...
    if (p == "color") return Prop::Words;
    return Prop::None;  // font-effect, decorator, box-shadow, image-color...: stay
}

bool in(uint32_t rgb, std::initializer_list<uint32_t> list) {
    for (const uint32_t c : list)
        if (c == rgb) return true;
    return false;
}

// the colours of one role whatever the property (our own drawn parts' too)
Role sole(uint32_t rgb) {
    if (in(rgb, {0x10141C, 0x161B22, 0x0B0E14})) return Role::Ground;
    if (rgb == 0x1B1D24) return Role::Cells;
    if (in(rgb, {0xEEF2F8, 0xECEFF5, 0xE9EDF2, 0xD8DDE6})) return Role::Text;
    if (in(rgb, {0x9AA3B5, 0x7E889A, 0x7D8597, 0x8B949E})) return Role::Muted;
    if (in(rgb, {0x5BD36C, 0x4CC777})) return Role::Hp;
    if (in(rgb, {0x388BFD, 0x4F8BFF, 0x3D7EEB, 0x3D8BFD})) return Role::Sp;
    if (in(rgb, {0xE5534B, 0xFF5A4E, 0xFF7D6E, 0xC0392B, 0xFF9A8F})) return Role::Danger;
    if (in(rgb, {0x5FD08A, 0x9FE07C})) return Role::Good;
    if (in(rgb, {0x8CB8FF, 0x7FC4FF, 0x6EA3FF, 0x8CB4DC})) return Role::Info;
    return Role::Count;
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

}  // namespace

const char* keyOf(Role r) { return size_t(r) < kRoles ? kKeys[size_t(r)] : ""; }

Role roleOfKey(const std::string& key) {
    for (size_t i = 0; i < kRoles; ++i)
        if (key == kKeys[i]) return Role(i);
    return Role::Count;
}

Role roleOf(const std::string& property, uint32_t rgb) {
    rgb &= 0xFFFFFF;
    const Prop p = propOf(property);
    if (property.empty()) return sole(rgb);
    if (p == Prop::None) return Role::Count;
    if (rgb == 0xFFFFFF) return p == Prop::Ground ? Role::Highlight : p == Prop::Border ? Role::Edges : Role::Text;
    if (rgb == 0x000000) return p == Prop::Ground ? Role::Insets : Role::Count;
    const Role r = sole(rgb);
    // the grounds' colours as words (a dark word on a light chip) and the words' as grounds keep the theme's
    if ((r == Role::Ground || r == Role::Cells || r == Role::Hp || r == Role::Sp) && p != Prop::Ground)
        return Role::Count;
    if ((r == Role::Text || r == Role::Muted || r == Role::Info) && p != Prop::Words) return Role::Count;
    return r;
}

uint32_t sample(Role r) {
    constexpr uint32_t kSamples[kRoles] = {0x10141C, 0x1B1D24, 0x000000, 0xFFFFFF, 0xFFFFFF, 0xEEF2F8,
                                           0x9AA3B5, 0x5BD36C, 0x4F8BFF, 0xE5534B, 0x5FD08A, 0x8CB8FF};
    return size_t(r) < kRoles ? kSamples[size_t(r)] : 0;
}

uint32_t parse(const std::string& hex) {
    std::string s = trim(hex);
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    if (s.size() != 6) return 0;
    for (const char c : s)
        if (!std::isxdigit(static_cast<unsigned char>(c))) return 0;
    return (uint32_t(std::strtoul(s.c_str(), nullptr, 16)) & 0xFFFFFF) | kSet;
}

std::string hexOf(uint32_t own) {
    if (!(own & kSet)) return "auto";
    char b[8];
    std::snprintf(b, sizeof b, "#%06x", unsigned(own & 0xFFFFFF));
    return b;
}

std::string write(const File& f) {
    std::string out = "# uaRO theme: put it into uaro-graphics\\ui\\themes and take it in Alt+O\r\n";
    out += "tone = " + f.tone + "\r\n";
    out += "accent = " + f.accent + "\r\n";
    if (!f.accentColour.empty()) out += "accent_colour = " + f.accentColour + "\r\n";
    for (size_t i = 0; i < kRoles; ++i) out += std::string(kKeys[i]) + " = " + hexOf(f.own[i]) + "\r\n";
    return out;
}

bool read(const std::string& text, File& f, std::string& bad) {
    bad.clear();
    size_t at = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;  // Notepad's mark: not a part of the first line
    while (at <= text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = trim(text.substr(at, end - at));
        at = end + 1;
        if (line.empty() || line[0] == '#') continue;
        const size_t eq = line.find('=');
        const std::string key = eq == std::string::npos ? line : lower(trim(line.substr(0, eq)));
        const std::string value = eq == std::string::npos ? "" : trim(line.substr(eq + 1));
        bool ok = eq != std::string::npos;
        if (!ok) {
        } else if (key == "tone") {
            f.tone = lower(value) == "light" ? "light" : "dark";
            ok = lower(value) == "light" || lower(value) == "dark";
        } else if (key == "accent") {
            const std::string a = lower(value);
            ok = a == "auto" || a == "gold" || a == "blue" || a == "green" || a == "red" || a == "own";
            if (ok) f.accent = a;
        } else if (key == "accent_colour") {
            ok = parse(value) != 0;
            if (ok) f.accentColour = hexOf(parse(value));
        } else if (const Role r = roleOfKey(key); r != Role::Count) {
            const uint32_t c = parse(value);
            ok = c != 0 || lower(value) == "auto";
            if (ok) f.own[size_t(r)] = c;
        } else {
            ok = false;
        }
        if (!ok && bad.empty()) bad = line;
    }
    return bad.empty();
}

std::vector<std::pair<std::string, std::string>> editsOf(const File& f) {
    std::vector<std::pair<std::string, std::string>> out;
    out.emplace_back("own_colours", "1");
    out.emplace_back("theme", f.tone);
    out.emplace_back("accent", f.accent);
    if (!f.accentColour.empty()) out.emplace_back("accent_colour", f.accentColour);
    for (size_t i = 0; i < kRoles; ++i) out.emplace_back(std::string("colour_") + kKeys[i], hexOf(f.own[i]));
    return out;
}

std::string fileName(int year, int month, int day, int hour, int minute) {
    char b[48];
    std::snprintf(b, sizeof b, "theme %04d-%02d-%02d %02d-%02d.txt", year, month, day, hour, minute);
    return b;
}

bool themeFile(const std::string& name) {
    if (name.size() < 5 || name.find_first_of("\\/:") != std::string::npos) return false;  // no folder
    return lower(name.substr(name.size() - 4)) == ".txt";
}

}  // namespace uagfx::themecolours
