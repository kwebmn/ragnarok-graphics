#include "core/collection_book.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

#include "core/reference_index.hpp"

namespace uagfx::collection {
namespace {

std::string spaced(const std::string& name) {  // a name's spaces as %20, a line's two fields apart
    std::string out;
    for (const char c : name) out += c == ' ' ? std::string("%20") : std::string(1, c);
    return out;
}

std::string unspaced(const std::string& field) {
    std::string out;
    for (size_t i = 0; i < field.size(); ++i) {
        if (field.compare(i, 3, "%20") == 0) {
            out += ' ';
            i += 2;
        } else {
            out += field[i];
        }
    }
    return out;
}

bool number(const std::string& s, int& out) {  // a whole positive number, nothing else
    if (s.empty() || s.size() > 9 || !std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; }))
        return false;
    out = std::atoi(s.c_str());
    return out > 0;
}

// a line's two fields: the owner (its spaces as %20) and the list after the last space
bool fields(const std::string& line, std::string& owner, std::string& list) {
    const size_t cut = line.rfind(' ');
    if (cut == std::string::npos || cut == 0) return false;
    owner = unspaced(line.substr(0, cut));
    list = line.substr(cut + 1);
    return !owner.empty() && !list.empty();
}

std::vector<std::string> split(const std::string& s, char by) {
    std::vector<std::string> out;
    std::string part;
    std::istringstream in(s);
    while (std::getline(in, part, by)) out.push_back(part);
    return out;
}

void byName(std::vector<Line>& lines) {
    std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) {
        return a.name != b.name ? a.name < b.name : a.id < b.id;
    });
}

}  // namespace

void Kills::kill(const std::string& character, int mob) {
    if (character.empty() || mob <= 0) return;
    ++counts_[character][mob];
}

int Kills::count(const std::string& character, int mob) const {
    const auto c = counts_.find(character);
    if (c == counts_.end()) return 0;
    const auto m = c->second.find(mob);
    return m == c->second.end() ? 0 : m->second;
}

long long Kills::total(const std::string& character) const {
    long long sum = 0;
    if (const auto c = counts_.find(character); c != counts_.end())
        for (const auto& [mob, n] : c->second) sum += n;
    return sum;
}

std::vector<std::pair<int, int>> Kills::of(const std::string& character) const {
    std::vector<std::pair<int, int>> out;
    if (const auto c = counts_.find(character); c != counts_.end()) out.assign(c->second.begin(), c->second.end());
    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    return out;
}

std::string Kills::text() const {
    std::string out;
    for (const auto& [character, mobs] : counts_) {
        if (mobs.empty()) continue;
        out += spaced(character) + ' ';
        bool first = true;
        for (const auto& [mob, n] : mobs) {
            out += (first ? "" : ",") + std::to_string(mob) + ':' + std::to_string(n);
            first = false;
        }
        out += '\n';
    }
    return out;
}

Kills Kills::parse(const std::string& text) {
    Kills k;
    for (std::string line : split(text, '\n')) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string owner, list;
        if (!fields(line, owner, list)) continue;
        for (const std::string& pair : split(list, ',')) {
            const size_t colon = pair.find(':');
            int mob = 0, n = 0;
            if (colon == std::string::npos || !number(pair.substr(0, colon), mob) || !number(pair.substr(colon + 1), n))
                continue;
            k.counts_[owner][mob] = n;
        }
    }
    return k;
}

bool Book::note(const std::string& account, const std::vector<int>& items) {
    if (account.empty()) return false;
    bool added = false;
    for (const int id : items) {
        if (id <= 0) continue;
        added = held_[account].insert(id).second || added;
    }
    return added;
}

bool Book::has(const std::string& account, int item) const {
    const auto a = held_.find(account);
    return a != held_.end() && a->second.count(item) > 0;
}

std::string Book::text() const {
    std::string out;
    for (const auto& [account, items] : held_) {
        if (items.empty()) continue;
        out += spaced(account) + ' ';
        bool first = true;
        for (const int id : items) {
            out += (first ? "" : ",") + std::to_string(id);
            first = false;
        }
        out += '\n';
    }
    return out;
}

Book Book::parse(const std::string& text) {
    Book b;
    for (std::string line : split(text, '\n')) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string owner, list;
        if (!fields(line, owner, list)) continue;
        for (const std::string& id : split(list, ',')) {
            int n = 0;
            if (number(id, n)) b.held_[owner].insert(n);
        }
    }
    return b;
}

Shown cards(const refindex::Index& ix, const Book& book, const std::string& account) {
    Shown s;
    for (const auto& [id, item] : ix.items) {
        if (item.type != 6 || !refindex::obtainable(ix, id)) continue;
        Line l;
        l.id = id;
        l.name = item.name;
        l.have = book.has(account, id);
        s.have += l.have ? 1 : 0;
        s.lines.push_back(l);
    }
    byName(s.lines);
    s.of = int(s.lines.size());
    return s;
}

Shown pets(const refindex::Index& ix, const Book& book, const std::string& account) {
    Shown s;
    for (const refindex::Pet& p : ix.pets) {
        if (p.egg <= 0) continue;
        Line l;
        l.id = p.egg;
        const auto m = ix.mobs.find(p.mob);
        l.name = m != ix.mobs.end() ? m->second.name : "#" + std::to_string(p.mob);
        l.have = book.has(account, p.egg);
        s.have += l.have ? 1 : 0;
        s.lines.push_back(l);
    }
    byName(s.lines);
    s.of = int(s.lines.size());
    return s;
}

Shown kills(const refindex::Index& ix, const Kills& kills, const std::string& character) {
    Shown s;
    for (const auto& [mob, n] : kills.of(character)) {
        Line l;
        l.id = mob;
        const auto m = ix.mobs.find(mob);
        l.name = m != ix.mobs.end() ? m->second.name : "#" + std::to_string(mob);
        l.have = true;
        l.count = n;
        s.of += n;
        s.lines.push_back(l);
    }
    s.have = int(s.lines.size());
    return s;
}

std::vector<int> slotCards(const int cards[4], const refindex::Index& ix) {
    std::vector<int> out;
    if (cards[0] == 0xFF || cards[0] == 0xFE || cards[0] == 0xFF00 || cards[0] < 0) return out;
    for (int i = 0; i < 4; ++i) {
        const auto it = ix.items.find(cards[i]);
        if (cards[i] > 0 && it != ix.items.end() && it->second.type == 6) out.push_back(cards[i]);
    }
    return out;
}

Layout layout(int targetWidth, int targetHeight, float scale) {
    Layout L;
    const float s = scale > 0 ? scale : 1.0f;
    constexpr float kW = 360, kPad = 10, kRowH = 19;
    L.s = s;
    L.w = int(std::lround(kW * s));
    L.rowH = kRowH * s;
    L.close = panel::Box{(kW - kPad - 22) * s, kPad * s, 22 * s, 20 * s};
    const float tabW = (kW - 2 * kPad) / 3;
    for (int i = 0; i < 3; ++i) L.tabs[i] = panel::Box{(kPad + tabW * float(i)) * s, 36 * s, tabW * s, 22 * s};
    L.listTop = 64 * s;
    const float foot = 64 + kRowH * kRows + 4;
    L.up = panel::Box{(kW - kPad - 48) * s, foot * s, 22 * s, 20 * s};
    L.down = panel::Box{(kW - kPad - 22) * s, foot * s, 22 * s, 20 * s};
    L.h = int(std::lround((foot + 20 + kPad) * s));
    L.x = (targetWidth - L.w) / 2;
    L.y = int(float(targetHeight) * 0.14f);
    return L;
}

Hit hitTest(const Layout& L, float lx, float ly) {
    Hit h;
    if (lx < 0 || ly < 0 || lx >= float(L.w) || ly >= float(L.h)) return h;
    if (L.close.contains(lx, ly)) h.part = Part::Close;
    else if (L.up.contains(lx, ly)) h.part = Part::Up;
    else if (L.down.contains(lx, ly)) h.part = Part::Down;
    for (int i = 0; i < 3 && h.part == Part::None; ++i)
        if (L.tabs[i].contains(lx, ly)) h.part = Part::Tab, h.index = i;
    const float row = L.rowH > 0 ? (ly - L.listTop) / L.rowH : -1;
    if (h.part == Part::None && row >= 0 && row < float(kRows)) h.part = Part::Row, h.index = int(row);
    return h;
}

int scrolled(int top, int steps, int lines) {
    const int most = std::max(0, lines - kRows);
    return std::clamp(top + steps, 0, most);
}

}  // namespace uagfx::collection
