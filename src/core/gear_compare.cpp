#include "core/gear_compare.hpp"

#include <algorithm>
#include <iterator>

namespace uagfx::gearcompare {
namespace {

#include "core/gear_stats.inc"

constexpr int kWeaponPerLevel[5] = {0, 2, 3, 5, 7};
constexpr int kArmourPerLevel100 = 70, kCanon = 10, kOverPercent = 50;

int refined(int perLevel, int refine) {
    refine = std::max(0, refine);
    if (refine <= kCanon) return refine * perLevel;
    return kCanon * perLevel + (refine - kCanon) * (perLevel * kOverPercent / 100);
}

std::string fill(std::string s, const std::string& a, const std::string& b = "") {
    const std::string args[2] = {a, b};
    for (int i = 0; i < 2; ++i) {
        const std::string key = "{" + std::to_string(i + 1) + "}";
        const size_t at = s.find(key);
        if (at != std::string::npos) s.replace(at, key.size(), args[i]);
    }
    return s;
}

std::string signedOf(int v) {
    return (v > 0 ? "+" : v < 0 ? "\xE2\x88\x92" : "\xC2\xB1") + std::to_string(v < 0 ? -v : v);
}

std::string dec(int hundredths) {  // 7.7 DEF shown whole as the game shows it (it drops the hundredths)
    return std::to_string(hundredths / 100);
}

// 3.0.27-beta.13: the first card's ids of a thing with no cards in its four (eAthena's CARD0_FORGE, CARD0_CREATE and
// CARD0_PET: its maker's or its pet's numbers in them)
bool noCards(int first) { return first == 0x00FF || first == 0x00FE || first == -256 || first == 0xFF00; }

void add(Stats& to, int id) {
    const auto from = std::lower_bound(std::begin(kBonus), std::end(kBonus), id,
                                       [](const Bonus& b, int v) { return b.id < v; });
    for (auto b = from; b != std::end(kBonus) && b->id == id; ++b) to[size_t(b->stat)] += b->value;
}

bool rate(Stat s) {
    switch (s) {
        case Stat::AtkRate: case Stat::MatkRate: case Stat::CritDamage: case Stat::AspdRate: case Stat::RangedRate:
        case Stat::MaxHpRate: case Stat::MaxSpRate: case Stat::CastRate: case Stat::HealPower: case Stat::HpRegen:
        case Stat::SpRegen: return true;
        default: return false;
    }
}

std::string nameOf(Stat s, const BonusTexts& t) {
    static const char* const kGame[kStats] = {"STR", "AGI", "VIT", "INT", "DEX", "LUK", "ATK", "ATK", "MATK", "MATK",
                                              "DEF", "MDEF", "HIT", "FLEE", "", "CRIT", "", "ASPD", "", "MaxHP",
                                              "MaxHP", "MaxSP", "MaxSP", "", "", "", ""};
    switch (s) {
        case Stat::PerfectDodge: return t.perfectDodge;
        case Stat::CritDamage: return t.critDamage;
        case Stat::RangedRate: return t.ranged;
        case Stat::CastRate: return t.cast;
        case Stat::HealPower: return t.heal;
        case Stat::HpRegen: return t.hpRegen;
        case Stat::SpRegen: return t.spRegen;
        default: return kGame[size_t(s)];
    }
}

// the worn one where `g` goes (the first: two rings, the left's), null none
const Worn* wornFor(const Gear& g, const std::vector<Worn>& worn) {
    for (const Worn& w : worn) {
        const Gear* o = find(w.id);
        if (o && o->type == g.type && (o->location & g.location)) return &w;
    }
    return nullptr;
}

}  // namespace

const Gear* find(int id) {
    const auto at =
        std::lower_bound(std::begin(kGear), std::end(kGear), id, [](const Gear& g, int v) { return g.id < v; });
    return at != std::end(kGear) && at->id == id ? &*at : nullptr;
}

int atkOf(const Gear& g, int refine) {
    return g.atk + refined(kWeaponPerLevel[std::clamp(g.weaponLevel, 0, 4)], refine);
}

int defOf100(const Gear& g, int refine) { return g.def * 100 + refined(kArmourPerLevel100, refine); }

std::string line(int id, int refine, const std::vector<Worn>& worn, const Texts& t) {
    const Gear* g = find(id);
    if (!g) return "";
    const bool weapon = g->type == 4;
    const auto value = [&](const Gear& x, int r) { return weapon ? atkOf(x, r) * 100 : defOf100(x, r); };
    const std::string what = weapon ? "ATK " : "DEF ";
    const int mine = value(*g, refine);
    if (const Worn* w = wornFor(*g, worn)) {
        const Gear* o = find(w->id);
        const int theirs = value(*o, w->refine);
        std::string s = what + dec(theirs) + " \xE2\x86\x92 " + dec(mine) + " (" + signedOf(mine / 100 - theirs / 100) +
                        ")";
        if (o->slots != g->slots)
            s += " \xC2\xB7 " + t.slots + " " + std::to_string(o->slots) + " \xE2\x86\x92 " +
                 std::to_string(g->slots);
        return fill(t.instead, w->name, s);
    }
    return fill(t.none, what + dec(mine));
}

Stats bonusesOf(int id, const std::array<int, 4>& cards) {
    Stats s{};
    if (!find(id)) return s;  // gear only: a thing's «cards» elsewhere are not its cards
    add(s, id);
    if (!noCards(cards[0]))
        for (const int c : cards)
            if (c > 0) add(s, c);
    return s;
}

bool lessIsBetter(Stat s) { return s == Stat::CastRate; }

BonusLines bonusLines(int id, const std::array<int, 4>& cards, const std::vector<Worn>& worn, const BonusTexts& t) {
    BonusLines out;
    const Gear* g = find(id);
    if (!g) return out;
    const Stats mine = bonusesOf(id, cards);
    const Worn* w = wornFor(*g, worn);
    const Stats theirs = w ? bonusesOf(w->id, w->cards) : Stats{};
    std::string better, worse;
    for (size_t i = 0; i < kStats; ++i) {
        const int by = mine[i] - theirs[i];
        if (!by) continue;
        const Stat st = Stat(i);
        const std::string one = nameOf(st, t) + " " + signedOf(by) + (rate(st) ? " %" : "");
        std::string& to = (by < 0) == lessIsBetter(st) ? better : worse;
        to += (to.empty() ? "" : " \xC2\xB7 ") + one;
    }
    if (!better.empty()) out.better = fill(t.better, better);
    if (!worse.empty()) out.worse = fill(t.worse, worse);
    return out;
}

}  // namespace uagfx::gearcompare
