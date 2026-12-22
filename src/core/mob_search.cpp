#include "core/mob_search.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace uagfx::mobsearch {
namespace {

// The header's words: English, and uAthena's db/lang_ua, lang_ru, lang_id and lang_ms (22.12; the other dictionaries
// are BornRok's alone)
const char* const kHeaders[] = {"Mob Search... ", "Пошук монстра... ", "Поиск монстра... ", "Cari Monster... "};

std::string lowered(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string plainMap(const std::string& map) {
    std::string m = lowered(map);
    for (const char* ext : {".rsw", ".gat", ".gnd"})
        if (m.size() > 4 && m.compare(m.size() - 4, 4, ext) == 0) m.resize(m.size() - 4);
    return m;
}

// Digits after spaces from `at`; the number in `v`, `at` past them
bool number(const std::string& s, size_t& at, int& v) {
    while (at < s.size() && s[at] == ' ') ++at;
    const size_t from = at;
    v = 0;
    while (at < s.size() && std::isdigit(static_cast<unsigned char>(s[at])) && at - from < 6)
        v = v * 10 + (s[at++] - '0');
    return at > from;
}

// «NAME MAP» - the last word the map
std::optional<std::pair<std::string, std::string>> nameAndMap(const std::string& rest) {
    const size_t last = rest.find_last_of(' ');
    if (last == std::string::npos || last == 0 || last + 1 >= rest.size()) return std::nullopt;
    return std::make_pair(rest.substr(0, last), rest.substr(last + 1));
}

// A map's name as the server writes it: small letters, digits, «_», «-», «@»
bool mapName(const std::string& s) {
    return s.size() >= 3 && s.size() <= 16 && std::all_of(s.begin(), s.end(), [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '@';
    });
}

// A header under words not known: «WORDS... NAME MAP», no player's line («Name : words»)
std::optional<std::pair<std::string, std::string>> headerByShape(const std::string& line) {
    const size_t dots = line.find("... ");
    if (dots == std::string::npos || dots == 0 || line.find(" : ") != std::string::npos) return std::nullopt;
    auto h = nameAndMap(line.substr(dots + 4));
    return h && mapName(h->second) ? h : std::nullopt;
}

}  // namespace

std::optional<std::pair<std::string, std::string>> header(const std::string& line) {
    for (const std::string words : kHeaders)
        if (line.compare(0, words.size(), words) == 0) return nameAndMap(line.substr(words.size()));
    return std::nullopt;
}

std::optional<Point> point(const std::string& line) {
    size_t at = 0;
    Point p;
    if (!number(line, at, p.n) || at >= line.size() || line[at] != '[') return std::nullopt;
    ++at;
    if (!number(line, at, p.x) || at >= line.size() || line[at] != ':') return std::nullopt;
    ++at;
    if (!number(line, at, p.y) || at + 1 >= line.size() || line[at] != ']' || line[at + 1] != ' ') return std::nullopt;
    p.name = line.substr(at + 2);
    if (p.name.empty()) return std::nullopt;
    return p;
}

bool sameMap(const std::string& searched, const std::string& shown) {
    return !searched.empty() && plainMap(searched) == plainMap(shown);
}

bool Reader::line(const std::string& text, uint64_t nowMs) {
    const std::string before = std::exchange(before_, text);
    const uint64_t beforeAt = std::exchange(beforeAt_, nowMs);
    fresh_ = false;
    if (const auto h = header(text)) {
        result_ = Result{h->first, h->second, {}};
        active_ = collecting_ = fresh_ = true;
        lastAt_ = nowMs;
        return true;
    }
    if (const auto p = point(text); p && p->n == 1 && nowMs - beforeAt <= kLineGapMs && !header(before))
        if (const auto h = headerByShape(before)) {
            result_ = Result{h->first, h->second, {*p}};
            active_ = collecting_ = fresh_ = true;
            lastAt_ = nowMs;
            return true;
        }
    if (collecting_ && nowMs - lastAt_ <= kLineGapMs) {
        if (const auto p = point(text)) {
            result_.points.push_back(*p);
            lastAt_ = nowMs;
            return true;
        }
    }
    collecting_ = false;
    return false;
}

void Reader::clear() {
    result_ = Result{};
    active_ = collecting_ = fresh_ = false;
    before_.clear();
}

}  // namespace uagfx::mobsearch
