#include "core/gear_compare.hpp"

#include <algorithm>
#include <iterator>

namespace uagfx::gearcompare {
namespace {

#include "core/gear_stats.inc"

constexpr int kWeaponPerLevel[5] = {0, 2, 3, 5, 7};
constexpr int kArmourPerLevel100 = 70, kCanon = 10, kOverPercent = 50;
constexpr int kWeapon = 4;  // Gear::type
constexpr uint32_t kRightHand = 0x02, kLeftHand = 0x20, kRightRing = 0x80, kLeftRing = 0x08;  // uAthena's EQP_*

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

// The form without its last word when there is none: «Замість {1}: {2}» -> «Замість {1}»
std::string without(std::string s, const std::string& key) {
    size_t at = s.find(key);
    if (at == std::string::npos) return s;
    const size_t end = at + key.size();
    while (at > 0 && (s[at - 1] == ' ' || s[at - 1] == ':')) --at;
    return s.erase(at, end - at);
}

std::string signedOf(int v) {
    return (v > 0 ? "+" : v < 0 ? "\xE2\x88\x92" : "\xC2\xB1") + std::to_string(v < 0 ? -v : v);
}

std::string dec(int hundredths) {  // 7.7 DEF shown whole as the game shows it (it drops the hundredths)
    return std::to_string(hundredths / 100);
}

// A weapon's ATK, an armour's DEF, in hundredths
int numberOf(const Gear& g, int refine) { return g.type == kWeapon ? atkOf(g, refine) * 100 : defOf100(g, refine); }

std::string changed(const char* what, int from, int to) {  // «ATK 25 → 31 (+6)»
    return what + dec(from) + " \xE2\x86\x92 " + dec(to) + " (" + signedOf(to / 100 - from / 100) + ")";
}

void append(std::string& to, const std::string& part) { to += (to.empty() ? "" : " \xC2\xB7 ") + part; }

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

std::vector<const Thing*> replaced(const Thing& it, const std::vector<Thing>& worn) {
    const auto taken = [&worn](uint32_t place) {
        return std::any_of(worn.begin(), worn.end(), [place](const Thing& w) { return (w.place & place) != 0; });
    };
    uint32_t place = it.place;
    if (place == (kRightRing | kLeftRing)) place = taken(kRightRing) ? kLeftRing : kRightRing;
    const Gear* g = find(it.id);  // a two-hander takes both hands: only the table tells the one from the other
    if (place == (kRightHand | kLeftHand) && g && uint32_t(g->location) == kRightHand)
        place = taken(kRightHand) ? kLeftHand : kRightHand;
    std::vector<const Thing*> out;
    for (const Thing& w : worn)
        if (w.place & place) out.push_back(&w);
    return out;
}

std::string line(const Thing& it, const std::vector<Thing>& worn, const Texts& t) {
    const Gear* g = find(it.id);
    if (!g) return "";
    std::string names;
    int own = 0, other = 0;  // what goes off gives: of its own kind (a weapon's ATK, an armour's DEF), of the other
    bool known = true;
    const Gear* last = nullptr;
    const std::vector<const Thing*> off = replaced(it, worn);
    for (const Thing* w : off) {
        names += (names.empty() ? "" : ", ") + w->name;
        last = find(w->id);
        if (last) (last->type == g->type ? own : other) += numberOf(*last, w->refine);
        else known = false;
    }
    const char *const what = g->type == kWeapon ? "ATK " : "DEF ", *const lost = g->type == kWeapon ? "DEF " : "ATK ";
    const int mine = numberOf(*g, it.refine), least = 100;  // less is shown 0
    std::string numbers;
    if (off.empty() || !known) {
        if (mine >= least) numbers = what + dec(mine);
    } else {
        if (mine >= least || own >= least) append(numbers, changed(what, own, mine));
        if (other >= least) append(numbers, changed(lost, other, 0));
        if (off.size() == 1 && last->type == g->type && last->slots != g->slots)
            append(numbers, t.slots + " " + std::to_string(last->slots) + " \xE2\x86\x92 " + std::to_string(g->slots));
    }
    if (off.empty()) return numbers.empty() ? without(t.none, "{1}") : fill(t.none, numbers);
    return numbers.empty() ? fill(without(t.instead, "{2}"), names) : fill(t.instead, names, numbers);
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

BonusLines bonusLines(const Thing& it, const std::vector<Thing>& worn, const BonusTexts& t) {
    BonusLines out;
    if (!find(it.id)) return out;
    Stats now = bonusesOf(it.id, it.cards);
    for (const Thing* w : replaced(it, worn)) {
        const Stats theirs = bonusesOf(w->id, w->cards);
        for (size_t i = 0; i < kStats; ++i) now[i] -= theirs[i];
    }
    std::string better, worse;
    for (size_t i = 0; i < kStats; ++i) {
        const int by = now[i];
        if (!by) continue;
        const Stat st = Stat(i);
        const std::string one = nameOf(st, t) + " " + signedOf(by) + (rate(st) ? " %" : "");
        append((by < 0) == lessIsBetter(st) ? better : worse, one);
    }
    if (!better.empty()) out.better = fill(t.better, better);
    if (!worse.empty()) out.worse = fill(t.worse, worse);
    return out;
}

}  // namespace uagfx::gearcompare
