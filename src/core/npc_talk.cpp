#include "core/npc_talk.hpp"

#include <algorithm>
#include <cstdio>

#include "core/game_colours.hpp"

namespace uagfx::npctalk {
namespace {

constexpr uint32_t kCard = 0x10141C;  // the window's ground

int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// 3.0.27-beta.85: by the one rule of the game's colours (before, only the very dark ones were lit: ^3355FF, 3.4 : 1)
uint32_t readable(uint32_t rgb, uint32_t base) { return gamecolour::onGround(rgb, kCard, base); }

// 3.0.27-beta.40 (R-6KZVVN: the Prontera guide's «^FFFFFF33333^000000» read on our dark window): white - the game's
// window is white too, a script hides words with it; nothing of them shown
constexpr uint32_t kHidden = 0xFF000000u;

// A line's runs from the colour `now` on (left at the line's last colour)
std::vector<Run> runsFrom(const std::string& utf8, uint32_t base, uint32_t& now) {
    std::vector<Run> out;
    std::string run;
    for (size_t i = 0; i < utf8.size();) {
        if (utf8[i] == '^' && i + 6 < utf8.size() + 0 && i + 7 <= utf8.size()) {
            uint32_t v = 0;
            bool ok = true;
            for (size_t k = 1; k <= 6 && ok; ++k) {
                const int h = hex(utf8[i + k]);
                ok = h >= 0;
                v = v << 4 | uint32_t(h < 0 ? 0 : h);
            }
            if (ok) {
                if (!run.empty() && now != kHidden) out.push_back(Run{run, now});
                run.clear();
                now = v == 0xFFFFFFu ? kHidden : readable(v, base);
                i += 7;
                continue;
            }
        }
        run += utf8[i++];
    }
    if (now == kHidden) run.clear();
    if (!run.empty() || out.empty()) out.push_back(Run{run, now == kHidden ? base : now});
    return out;
}

}  // namespace

std::vector<Run> colours(const std::string& utf8, uint32_t base) {
    uint32_t now = base;
    return runsFrom(utf8, base, now);
}

namespace {

// 3.0.24-beta.51: the runs without the leading dashes, bullets and spaces - none taken when nothing else is left
void bare(std::vector<Run>& runs) {
    const auto lead = [](const std::string& t, size_t at) -> size_t {  // the decoration's bytes at `at`, else 0
        if (at < t.size() && (t[at] == '-' || t[at] == ' ' || t[at] == '*')) return 1;
        if (t.compare(at, 3, "\xE2\x80\xA2") == 0 || t.compare(at, 3, "\xE2\x80\x93") == 0) return 3;  // • –
        if (t.compare(at, 2, "\xC2\xB7") == 0) return 2;                                          // ·
        return 0;
    };
    std::string all;
    for (const Run& r : runs) all += r.text;
    size_t cut = 0;
    for (size_t n = 0; (n = lead(all, cut)) > 0;) cut += n;
    if (cut == 0 || cut >= all.size()) return;
    for (Run& r : runs) {
        const size_t take = std::min(cut, r.text.size());
        r.text.erase(0, take);
        cut -= take;
        if (cut == 0) break;
    }
    runs.erase(std::remove_if(runs.begin(), runs.end(), [](const Run& r) { return r.text.empty(); }), runs.end());
}

}  // namespace

std::vector<std::vector<Run>> optionRuns(const std::vector<std::string>& options, uint32_t base) {
    std::vector<std::vector<Run>> out;
    uint32_t now = base;
    for (const std::string& o : options) {
        out.push_back(runsFrom(o, base, now));
        bare(out.back());
    }
    return out;
}

int topOf(Steady& st, int bottom, int h) {
    st.tallest = std::max(st.tallest, h);
    return bottom - st.tallest;
}

Talk named(Talk t) {
    if (t.lines.empty()) return t;
    std::string plain;  // 3.0.11-beta.117 (R-2YRWU2): the line's words without its ^RRGGBB colours
    for (const Run& r : colours(t.lines[0], 0)) plain += r.text;
    const size_t from = plain.find_first_not_of(' '), to = plain.find_last_not_of(' ');
    plain = from == std::string::npos ? std::string() : plain.substr(from, to - from + 1);
    if (plain.size() > 2 && plain.front() == '[' && plain.back() == ']') {
        t.name = plain.substr(1, plain.size() - 2);
        t.lines.erase(t.lines.begin());
    }
    return t;
}

int moved(int selected, int count, Move m) {
    if (count <= 0) return -1;
    const int at = std::clamp(selected, 0, count - 1);
    int to = at;
    switch (m) {
        case Move::Up: to = at - 1; break;
        case Move::Down: to = at + 1; break;
        case Move::PageUp: to = at - kPage; break;
        case Move::PageDown: to = at + kPage; break;
    }
    return std::clamp(to, 0, count - 1);
}

int mostTalk(int foot, float dp) {
    constexpr int kRest = 134, kOverIt = 10, kLeast = 100;  // the window without its words; from the picture's top
    return std::max(kLeast, int(float(foot) / dp) - kRest - kOverIt);
}

float waiting(uint64_t changedMs, uint64_t nowMs) {
    if (!changedMs || nowMs >= changedMs + kGuardMs) return 0;
    if (nowMs <= changedMs) return 1;
    return 1.0f - float(nowMs - changedMs) / float(kGuardMs);
}

std::string menuKey(const Talk& t) {
    std::string key = t.name + '\x1F' + t.place;
    for (const std::string& o : t.options) key += '\x1F' + o;
    for (char& c : key)
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    return key;
}

std::map<std::string, int> readChoices(const std::string& text) {
    std::map<std::string, int> out;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(at, end - at);
        const size_t tab = line.find('\t');
        if (tab != std::string::npos && tab > 0) {
            int index = -1;
            if (std::sscanf(line.c_str(), "%d", &index) == 1 && index >= 0 && index < 1000)
                out[line.substr(tab + 1)] = index;
        }
        at = end + 1;
    }
    return out;
}

std::string writeChoices(const std::map<std::string, int>& choices) {
    std::string out;
    for (const auto& [key, index] : choices) out += std::to_string(index) + '\t' + key + '\n';
    return out;
}

}  // namespace uagfx::npctalk
