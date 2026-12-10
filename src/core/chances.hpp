// 3.0.25-beta.23 (RO Classic+ - the owner 10.12 «1, 3,4,5,6,7,8,9», its 7; «нужно сделать так чтобы эту функцию
// можно было включать и выключать»): the chances as the deployed server counts them (uAthena 9e5090d2, 9.12; its
// tables in chance_tables.inc by tools/chance_tables.py). All in hundredths of a per cent (10000 = sure).
//   refine: the blacksmith's [refine20] (status_refine20_chance + refine2_classic_chance) - sure to the kind's safe
//     level, then from the original chance after it falling evenly to the original +10 one at +20; above the safe
//     level +1 % per 13 DEX and per 14 LUK (the full stats), at most sure; +20 the last
//   taming (pet_catch_process2): (capture + (base level - its level) x 30 + LUK x 20) x (200 - its HP %) / 100, at
//     least 1 (pet_catch_rate 100)
//   Pharmacy (skill_produce_mix, AM_PHARMACY): Learning Potion x 100 + Pharmacy x 300 + job level x 20 + INT x 5 +
//     DEX x 10 + LUK x 10, the potion's own +/-, a baby's 80 %, at least 1 (potion_produce_rate 100)
#pragma once

#include <string>

namespace uagfx::chances {

constexpr int kRefineMost = 20;  // REFINE2_MAX (refine_player_max 20)

// A piece of gear's kind by its number: 0 armour, 1-4 a weapon's level; -1 not refinable or not gear
int gearKind(int item);
// To go from `now` to now + 1; -1 when it cannot (+20, or not refinable)
int refine(int kind, int now, int dex, int luk);

int captureOf(int mob);  // pet_db's capture rate, 0 not a pet
// -1 not a pet (capture 0); shown at most 10000
int taming(int capture, int baseLevel, int luk, int mobLevel, int hpPercent);

struct Maker {
    int learning = 0, pharmacy = 0;  // Learning Potion's and Pharmacy's levels
    int jobLevel = 0, intel = 0, dex = 0, luk = 0;  // the full stats
    bool baby = false;
};
int pharmacy(int item, const Maker& m);  // shown at most 10000

std::string percent(int hundredths);  // «60 %», «61.53 %», «22.9 %»

struct RefineTexts {
    std::string to;      // «Заточка до +{1}: {2}»
    std::string breaks;  // «невдача зламає річ» ("" not said: the short line)
    std::string top;     // «Заточка: +{1}, найвища»
};
// "" when not refinable
std::string refineLine(int kind, int now, int dex, int luk, const RefineTexts& t);

}  // namespace uagfx::chances
