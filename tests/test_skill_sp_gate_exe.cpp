#include <cstdint>

#include "core/skill_sp_gate_exe.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// A skill's record as uaRO.exe keeps the 0x010F skill list's (FUN_005891e0): 1, id, type, level, SP, upgradable,
// range, name - its usable rule at a site: the level and the dword the site's instruction reads both not 0
bool usableBy(const int32_t (&record)[8], int field) {
    return field >= 0 && field < 8 && record[skillgate_exe::kLevelField] != 0 && record[field] != 0;
}

}  // namespace

TEST(skill_gate_sites_read_the_records_sp_in_this_build) {
    CHECK_EQ(sizeof(skillgate_exe::kSites) / sizeof(skillgate_exe::kSites[0]), skillgate_exe::kSiteCount);
    for (const skillgate_exe::Site& s : skillgate_exe::kSites) {
        CHECK_EQ(s.game[1] & 0xC7, 0x45);  // [ebp + disp8]
        CHECK_EQ(skillgate_exe::fieldOf(s, s.game), skillgate_exe::kSpField);
    }
}

TEST(skill_gate_patch_reads_the_records_type_instead) {
    for (const skillgate_exe::Site& s : skillgate_exe::kSites) {
        uint8_t ours[3] = {};
        skillgate_exe::patched(s, ours);
        CHECK(ours[0] == s.game[0] && ours[1] == s.game[1]);  // the same instruction, its displacement alone moved
        CHECK_EQ(skillgate_exe::fieldOf(s, ours), skillgate_exe::kTypeField);
    }
}

TEST(skill_gate_item_appraisal_at_0_sp_usable_passive_not) {
    // the owner 6.12: «скил мерчанта говорят не работает» - uAthena ef036d2b (22.11) made Item Appraisal and Prepare
    // Potion cost 0 SP; the game took a skill with 0 SP for a passive one: its bar slot not a skill, its F-key dead
    const int32_t appraisal[8] = {1, 40, 4, 1, 0, 0, 1, 0};   // MC_IDENTIFY: on itself, level 1, 0 SP
    const int32_t pharmacy[8] = {1, 228, 4, 10, 0, 0, 1, 0};  // AM_PHARMACY
    const int32_t passive[8] = {1, 1, 0, 9, 0, 0, 0, 0};      // NV_BASIC: type 0
    const int32_t bash[8] = {1, 5, 1, 10, 15, 0, 1, 0};       // SM_BASH
    const int32_t unlearned[8] = {1, 40, 4, 0, 0, 1, 1, 0};
    for (const skillgate_exe::Site& s : skillgate_exe::kSites) {
        uint8_t ours[3] = {};
        skillgate_exe::patched(s, ours);
        const int was = skillgate_exe::fieldOf(s, s.game), now = skillgate_exe::fieldOf(s, ours);
        CHECK(!usableBy(appraisal, was) && usableBy(appraisal, now));
        CHECK(!usableBy(pharmacy, was) && usableBy(pharmacy, now));
        CHECK(!usableBy(passive, was) && !usableBy(passive, now));
        CHECK(usableBy(bash, was) && usableBy(bash, now));
        CHECK(!usableBy(unlearned, now));
    }
}

// 3.0.26-beta.24 (a player 14.12: «Item Appraisal ... can't be placed on the hotbar»): the bar's own drop (FUN_0046dae0,
// its vtable + 0x2C - the driver's hotbar and the Skills window let go through it too) wants the dropped skill's SP not
// 0 as well, in its three kinds of drag: the character's skills (8), the homunculus's (0xF), the mercenary's (0x11).
// A census of uaRO.exe (every copy of a skill's record - the nine lookups, 0x642860 ... 0x642d80, and the 8-dword
// copies) finds the SP read before a jump at these seven places alone; the bar's tip and the description's «(Sp : %d)»
// read it for the text only
TEST(skill_gate_the_bars_drop_takes_a_skill_at_0_sp) {
    const uint32_t drops[3] = {0x46DB8A, 0x46DC83, 0x46DD84};
    for (const uint32_t at : drops) {
        const skillgate_exe::Site* site = nullptr;
        for (const skillgate_exe::Site& s : skillgate_exe::kSites)
            if (s.at == at) site = &s;
        CHECK(site != nullptr);
        if (!site) continue;
        CHECK(site->game[0] == 0x8B && site->game[1] == 0x45 && site->game[2] == 0xD4);  // mov eax, [ebp-0x2c]
        CHECK_EQ(int(site->copy), -0x3C);  // the lookup's record written at ebp-0x3c
    }
    CHECK_EQ(skillgate_exe::kSiteCount, size_t(7));
}
