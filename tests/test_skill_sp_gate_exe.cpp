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
