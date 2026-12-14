#pragma once
#include <cstddef>
#include <cstdint>

namespace uagfx::skillgate_exe {

// 3.0.24-beta.161 (the owner 6.12: «с определением вещей не вылазит диалог», «скил мерчанта говорят не работает»):
// uaRO.exe takes a skill whose SP is 0 for a passive one in four places - each copies the skill's record (the 0x010F
// skill list's, FUN_005891e0: 1, id, type, level, SP, upgradable, range, name - 8 dwords) to its stack and wants its
// level and its SP not 0. Since uAthena ef036d2b (22.11) Item Appraisal and Prepare Potion cost 0 SP: on the bar
// their slot was no skill (its icon there, its F-key dead), the skill tree's double click and «use» did nothing, the
// bar's slot could not be dragged off. A passive skill's type is 0: each place reads the record's type instead.
// 3.0.26-beta.24 (a player 14.12: «it can't be placed on the hotbar»): three more in the bar's drop - the census
// of every copy of a skill's record in uaRO.exe finds the SP read before a jump at these seven alone.
constexpr int kTypeField = 2, kLevelField = 3, kSpField = 4;  // the record's dwords

struct Site {
    uint32_t at;      // the instruction: cmp dword [ebp + disp8], esi / mov eax, [ebp + disp8]
    uint8_t game[3];  // this build's bytes there
    int16_t copy;     // where its function keeps the record's copy: ebp + copy
    const char* what;
};
constexpr size_t kSiteCount = 7;  // 3.0.26-beta.24: the bar's drop's three (a census of uaRO.exe)
extern const Site kSites[kSiteCount];

// The site's instruction reading the copy's type: its displacement 8 lower
void patched(const Site& s, uint8_t out[3]);
// The dword of the record's copy `code` reads at the site (-1: none of it)
int fieldOf(const Site& s, const uint8_t code[3]);

}  // namespace uagfx::skillgate_exe
