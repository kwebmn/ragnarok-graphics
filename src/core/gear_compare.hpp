#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::gearcompare {

// 3.0.11-beta.285 (the owner's feature 13): a weapon or an armour of the bag against the one worn where it goes, by
// the server's numbers (db/item_db*.txt - tools/gear_stats.py -> core/gear_stats.inc) and its refine rules
// (db/refine_db.txt, src/map/status.c): a weapon's refine ATK 2, 3, 5, 7 a level by its weapon level, an armour's 0.7
// DEF a level (the server keeps hundredths); past +10 half as much (refine_over_bonus_percent 50). Cards and scripts
// not counted.
struct Gear {
    int id, type, atk, def, slots, location, weaponLevel, levelNeeded;
};
const Gear* find(int id);

int atkOf(const Gear& g, int refine);    // a weapon's ATK with its refine
int defOf100(const Gear& g, int refine); // an armour's DEF with its refine, in hundredths

struct Worn {
    int id = 0, refine = 0;
    std::string name;  // as shown, «+4 Knife»
    std::array<int, 4> cards{};  // 3.0.27-beta.13: its cards (the first 255, 254 or 0xFF00: forged, made, an egg)
};
struct Texts {
    std::string instead, none, slots;  // «Замість {1}: {2}», «Нічого не вдягнуто: {1}», «слоти»
};
// The tip's line: «Замість +4 Knife: ATK 25 → 31 (+6) · слоти 3 → 1»; "" none (not gear, or no numbers)
std::string line(int id, int refine, const std::vector<Worn>& worn, const Texts& t);

// ---- 3.0.27-beta.13 (RO Classic+ idea 18, «что прибавится, что убавится»; [interface] gear_bonuses): the bonuses
// a thing gives always - its script's and its cards' `bonus bX,N;` with no condition (db/item_db*.txt by
// tools/gear_stats.py: bAllStats, bAgiVit and bAgiDexStr into their stats; under an if, a refine or a pair not
// counted) - against the worn one's, the better and the worse in two lines ----
enum class Stat : uint8_t {
    Str, Agi, Vit, Int, Dex, Luk,
    Atk, AtkRate, Matk, MatkRate, Def, Mdef, Hit, Flee, PerfectDodge, Crit, CritDamage, AspdRate, RangedRate,
    MaxHp, MaxHpRate, MaxSp, MaxSpRate, CastRate, HealPower, HpRegen, SpRegen,
    Count
};
constexpr size_t kStats = size_t(Stat::Count);
using Stats = std::array<int, kStats>;
struct Bonus {
    int id;
    Stat stat;
    int value;
};
// The thing's own and its cards' (none on a forged, a made one or an egg); all 0 when not known
Stats bonusesOf(int id, const std::array<int, 4>& cards);
bool lessIsBetter(Stat s);  // a cast's time
struct BonusTexts {
    std::string better, worse;  // «Краще: {1}», «Гірше: {1}»
    // the words of those the game has no short name for (STR, ATK, MaxHP, ... are its own)
    std::string perfectDodge, critDamage, ranged, cast, heal, hpRegen, spRegen;
};
struct BonusLines {
    std::string better, worse;  // «Краще: LUK +4 · MDEF +5», «Гірше: STR −2»; "" none
};
// Wearing `id` with its cards instead of the worn one where it goes (as line() finds it; nothing: against none)
BonusLines bonusLines(int id, const std::array<int, 4>& cards, const std::vector<Worn>& worn, const BonusTexts& t);

}  // namespace uagfx::gearcompare
