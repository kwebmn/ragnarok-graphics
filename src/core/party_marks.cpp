#include "core/party_marks.hpp"

#include <algorithm>

#include "core/settings/strings.hpp"

namespace uagfx::partymarks {
namespace {

constexpr const char* kSign = "\xC2\xBB ";       // «» »
constexpr const char* kBetween = " \xC2\xB7 ";   // « · »
constexpr settings::Lang kLangs[] = {settings::Lang::En, settings::Lang::Uk, settings::Lang::Ru};

bool mapName(const std::string& s) {
    if (s.empty() || s.size() > 15) return false;
    for (const char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '@' || c == '.' || c == '-'))
            return false;
    return true;
}

bool number(const std::string& s, int& out) {
    if (s.empty() || s.size() > 3) return false;
    out = 0;
    for (const char c : s) {
        if (c < '0' || c > '9') return false;
        out = out * 10 + (c - '0');
    }
    return true;
}

// «<map> <x>, <y>» whole
bool place(const std::string& s, Mark& m) {
    const size_t sp = s.find(' ');
    if (sp == std::string::npos) return false;
    const size_t comma = s.find(", ", sp + 1);
    if (comma == std::string::npos) return false;
    m.map = s.substr(0, sp);
    return mapName(m.map) && number(s.substr(sp + 1, comma - sp - 1), m.x) && number(s.substr(comma + 2), m.y);
}

bool startsWith(const std::string& s, size_t at, const std::string& head) {
    return s.size() >= at + head.size() && s.compare(at, head.size(), head) == 0;
}

settings::Text wordOf(Kind k) {
    return k == Kind::Target ? settings::Text::PartyMarkTarget : settings::Text::PartyMarkHere;
}

}  // namespace

std::string line(const Mark& m, settings::Lang lang) {
    std::string out = std::string(kSign) + settings::tr(lang, wordOf(m.kind)) + ": ";
    if (m.kind == Kind::Target) out += m.target + kBetween;
    return out + m.map + " " + std::to_string(m.x) + ", " + std::to_string(m.y);
}

std::optional<Mark> parse(const std::string& text) {
    const size_t colon = text.find(" : ");
    if (colon == std::string::npos || colon == 0) return std::nullopt;
    size_t at = colon + 3;
    if (!startsWith(text, at, kSign)) return std::nullopt;
    at += std::string(kSign).size();
    Mark m;
    m.from = text.substr(0, colon);
    for (const Kind kind : {Kind::Here, Kind::Target})
        for (const settings::Lang l : kLangs) {
            const std::string word = std::string(settings::tr(l, wordOf(kind))) + ": ";
            if (!startsWith(text, at, word)) continue;
            std::string rest = text.substr(at + word.size());
            m.kind = kind;
            if (kind == Kind::Target) {
                const size_t between = rest.rfind(kBetween);
                if (between == std::string::npos) return std::nullopt;
                m.target = rest.substr(0, between);
                if (m.target.find_first_not_of(' ') == std::string::npos) return std::nullopt;
                rest = rest.substr(between + std::string(kBetween).size());
            }
            if (!place(rest, m)) return std::nullopt;
            return m;
        }
    return std::nullopt;
}

bool Limiter::allow(uint64_t nowMs) {
    if (!sent_.empty() && nowMs - sent_.back() < kGapMs) return false;
    while (!sent_.empty() && nowMs - sent_.front() >= kBurstMs) sent_.pop_front();
    if (sent_.size() >= kBurst) return false;
    sent_.push_back(nowMs);
    return true;
}

void Board::add(const Mark& m, uint64_t nowMs) {
    if (hidden(m.from)) return;
    held_.erase(std::remove_if(held_.begin(), held_.end(), [&](const Held& h) { return h.mark.from == m.from; }),
                held_.end());
    held_.push_back(Held{m, nowMs});
}

void Board::hide(const std::string& from, bool on) {
    hidden_.erase(std::remove(hidden_.begin(), hidden_.end(), from), hidden_.end());
    if (!on) return;
    hidden_.push_back(from);
    held_.erase(std::remove_if(held_.begin(), held_.end(), [&](const Held& h) { return h.mark.from == from; }),
                held_.end());
}

bool Board::hidden(const std::string& from) const {
    return std::find(hidden_.begin(), hidden_.end(), from) != hidden_.end();
}

std::vector<Shown> Board::live(const std::string& map, uint64_t nowMs) const {
    std::vector<Shown> out;
    for (const Held& h : held_)
        if (h.mark.map == map && nowMs >= h.at && nowMs - h.at < kShowMs)
            out.push_back(Shown{h.mark, float(double(nowMs - h.at) / double(kShowMs))});
    return out;
}

Bytes packet(const std::string& gameText) {
    const size_t len = 4 + gameText.size() + 1;
    Bytes b(len, 0);  // sized at once: the words copied in, the closing 0 there (no GCC 12 -Warray-bounds on insert)
    b[0] = 0x08;
    b[1] = 0x01;
    b[2] = uint8_t(len & 0xFF);
    b[3] = uint8_t(len >> 8);
    std::copy(gameText.begin(), gameText.end(), b.begin() + 4);
    return b;
}

}  // namespace uagfx::partymarks
