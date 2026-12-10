#include "core/chances.hpp"

#include <algorithm>
#include <iterator>

namespace uagfx::chances {

namespace {

struct GearKind {
    int item, kind;
};
struct PetCapture {
    int mob, capture;
};
#include "core/chance_tables.inc"

std::string replaced(std::string s, const std::string& one, const std::string& two) {
    if (const size_t at = s.find("{1}"); at != std::string::npos) s.replace(at, 3, one);
    if (const size_t at = s.find("{2}"); at != std::string::npos) s.replace(at, 3, two);
    return s;
}

}  // namespace

int gearKind(int item) {
    const auto* end = std::end(kGear);
    const auto* at =
        std::lower_bound(std::begin(kGear), end, item, [](const GearKind& g, int v) { return g.item < v; });
    return at != end && at->item == item ? at->kind : -1;
}

int refine(int kind, int now, int dex, int luk) {
    if (kind < 0 || now < 0 || now + 1 > kRefineMost) return -1;
    const int k = std::min(kind, 4), n = now + 1, safe = kRefineSafe[k];
    if (n <= safe) return 10000;
    const int first = kRefineRates[k][std::min(safe, 9)] * 100, last = kRefineRates[k][9] * 100;
    int c = safe + 1 >= kRefineMost ? first : first - (first - last) * (n - (safe + 1)) / (kRefineMost - (safe + 1));
    if (c > 0 && c < 10000) c = std::min(c + dex * 100 / 13 + luk * 100 / 14, 10000);
    return c;
}

int captureOf(int mob) {
    const auto* end = std::end(kCapture);
    const auto* at =
        std::lower_bound(std::begin(kCapture), end, mob, [](const PetCapture& p, int v) { return p.mob < v; });
    return at != end && at->mob == mob ? at->capture : 0;
}

int taming(int capture, int baseLevel, int luk, int mobLevel, int hpPercent) {
    if (capture <= 0) return -1;
    const int hp = std::clamp(hpPercent, 0, 100);
    const int rate = (capture + (baseLevel - mobLevel) * 30 + luk * 20) * (200 - hp) / 100;
    return std::clamp(rate, 1, 10000);
}

int pharmacy(int item, const Maker& m) {
    int per = m.learning * 100 + m.pharmacy * 300 + m.jobLevel * 20 + m.intel * 5 + m.dex * 10 + m.luk * 10;
    switch (item) {
        case 501: case 503: case 504: case 605: case 606: per += 2000; break;  // the herbs' potions, Anodyne, Aloevera
        case 505: per -= 500; break;                                            // Blue Potion
        case 545: case 546: case 547: case 7139: per -= 1000; break;  // the condensed ones, Glistening Coat
        case 970: per += 1000; break;                                 // Alcohol
        default: break;
    }
    if (m.baby) per = per * 80 / 100;
    return std::clamp(per, 1, 10000);
}

std::string percent(int hundredths) {
    const int v = std::max(hundredths, 0);
    std::string out = std::to_string(v / 100);
    if (const int part = v % 100; part != 0) {
        out += '.';
        out += char('0' + part / 10);
        if (part % 10) out += char('0' + part % 10);
    }
    return out + " %";
}

std::string refineLine(int kind, int now, int dex, int luk, const RefineTexts& t) {
    if (kind < 0) return {};
    const int c = refine(kind, now, dex, luk);
    if (c < 0) return now >= kRefineMost ? replaced(t.top, std::to_string(now), "") : std::string();
    std::string line = replaced(t.to, std::to_string(now + 1), percent(c));
    if (c < 10000 && !t.breaks.empty()) line += " \xC2\xB7 " + t.breaks;
    return line;
}

}  // namespace uagfx::chances
