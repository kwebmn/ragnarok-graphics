#include "core/hotbar_bars.hpp"

#include <cstdlib>
#include <sstream>
#include <utility>
#include <vector>

namespace uagfx::hotbar {
namespace {

std::string hex(const std::string& s) {
    static const char* const kDigits = "0123456789abcdef";
    std::string out;
    for (const unsigned char c : s) {
        out += kDigits[c >> 4];
        out += kDigits[c & 15];
    }
    return out;
}

bool unhex(const std::string& h, std::string& out) {
    if (h.size() % 2) return false;
    out.clear();
    for (size_t i = 0; i < h.size(); i += 2) {
        int v = 0;
        for (size_t j = i; j < i + 2; ++j) {
            const char c = h[j];
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
            if (d < 0) return false;
            v = v * 16 + d;
        }
        out += char(v);
    }
    return true;
}

// A file's lines, each «<the name's hex>\t» and N cells «<the value's hex>,<level>» («-,0» none): by the name, the
// lines with N cells it can read (3.0.27-beta.15: the bars' 27 and the own cells' 13 alike)
template <size_t N, class Cells>
std::map<std::string, Cells> parseLines(const std::string& text) {
    std::map<std::string, Cells> out;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        std::vector<std::string> fields;
        std::istringstream cells(line);
        for (std::string f; std::getline(cells, f, '\t');) fields.push_back(f);
        std::string name;
        if (fields.size() != N + 1 || !unhex(fields[0], name) || name.empty()) continue;
        Cells bar;
        bool ok = true;
        for (size_t j = 0; j < N && ok; ++j) {  // "<hex>,<level>" or "-,0"
            const std::string& f = fields[j + 1];
            const size_t comma = f.find(',');
            if (comma == std::string::npos) {
                ok = false;
                break;
            }
            const std::string value = f.substr(0, comma);
            if (value != "-" && !unhex(value, bar.slots[j])) ok = false;
            if (bar.slots[j] == "nothing") bar.slots[j].clear();
            bar.levels[j] = std::atoi(f.c_str() + comma + 1);
        }
        if (ok) out[name] = bar;
    }
    return out;
}

template <size_t N, class Cells>
std::string linesOf(const std::map<std::string, Cells>& bars) {
    std::string out;
    for (const auto& [name, bar] : bars) {
        out += hex(name);
        for (size_t j = 0; j < N; ++j) {
            const std::string& v = bar.slots[j];
            out += '\t';
            out += v.empty() || v == "nothing" ? "-" : hex(v);
            out += ',' + std::to_string(bar.levels[j]);
        }
        out += '\n';
    }
    return out;
}

}  // namespace

Bars parseBars(const std::string& text) { return parseLines<size_t(kBarSlots), Bar>(text); }
std::string barsText(const Bars& bars) { return linesOf<size_t(kBarSlots), Bar>(bars); }
Owns parseOwns(const std::string& text) { return parseLines<size_t(kOwnCells), Own>(text); }  // 3.0.27-beta.15
std::string ownsText(const Owns& owns) { return linesOf<size_t(kOwnCells), Own>(owns); }

int dropUnlearned(Bar& bar, const std::set<std::string>& learned) {
    int dropped = 0;
    for (int j = 0; j < kBarSlots; ++j) {
        std::string& v = bar.slots[size_t(j)];
        if (v.size() > 2 && v[0] == '#' && v[1] == '#' && !learned.count(v.substr(2))) {
            v.clear();
            bar.levels[size_t(j)] = 0;
            ++dropped;
        }
    }
    return dropped;
}

void swapSlots(Bar& bar, int a, int b) {
    if (a < 0 || b < 0 || a >= kBarSlots || b >= kBarSlots) return;
    std::swap(bar.slots[size_t(a)], bar.slots[size_t(b)]);
    std::swap(bar.levels[size_t(a)], bar.levels[size_t(b)]);
}

void emptySlot(Bar& bar, int slot) {
    if (slot < 0 || slot >= kBarSlots) return;
    bar.slots[size_t(slot)].clear();
    bar.levels[size_t(slot)] = 0;
}

bool BarOwner::cameIn(bool world, const std::string& name) {
    if (!world) {  // the login screens: the game reads its F-row anew at the next entry
        of_.clear();
        return false;
    }
    if (name.empty() || name == of_) return false;
    of_ = name;
    return true;
}

}  // namespace uagfx::hotbar
