#pragma once
#include <cstddef>
#include <cstdint>

namespace uagfx::buffs {

// 3.0.4-beta.6 (the user's idea 4): how long the server's buffs last - generated from its own data by
// tools/buff_durations.py (core/buff_table_data.cpp): the status icon a skill gives and its time by level (ms, 1-10),
// and an item's (potions, food) icon and the longest time an item gives it.
struct SkillBuff {
    uint16_t icon, skill;
    uint32_t ms[10];
    const char* name;  // 3.0.7-beta.6: the skill's words in skill_db ("Blessing")
};
struct ItemBuff {
    uint16_t icon;
    uint32_t ms;
    const char* name;  // the item's of the longest time ("Concentration Potion")
};
extern const SkillBuff kSkillBuffs[];
extern const size_t kSkillBuffCount;
extern const ItemBuff kItemBuffs[];
extern const size_t kItemBuffCount;
// 3.0.29-beta.1 (R-DT7NNB: Halohalo eaten, +3 to all for ten minutes, and nothing shown): what each item gives for how
// long - a status of the server's (SC_*), its icon when it has one. The server tells no icon of a status without one:
// the item used (0x01c8) is all there is to go by
struct ItemEffect {
    uint16_t item, status;
    int16_t icon;  // -1 none
    uint32_t ms;
    int value;       // a weaker one does not take a stronger one's place ...
    uint8_t flags;   // ... but for kAlways; kKeepsDispell, kKeepsDeath: what does not end it
    const char* name;   // the item's words in the server's list
    const char* words;  // "STR +10"; "" no number to tell
};
constexpr uint8_t kAlways = 1, kKeepsDispell = 2, kKeepsDeath = 4;
extern const ItemEffect kItemEffects[];
extern const size_t kItemEffectCount;

}  // namespace uagfx::buffs
