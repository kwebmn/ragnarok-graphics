#pragma once
#include <cstdint>
#include <vector>

namespace uagfx::healpick {

// 3.0.27-beta.10 (#291, RO Classic+'s heal key; the owner 16.12 «можно», «приступай»): [interface] heal_lowest -
// Heal or Aid Potion from a key or a button with no one of the party picked goes on the party's most hurt in its
// reach, without a click; none hurt - the key as before.

// Heal (AL_HEAL 28) and Aid Potion (AM_POTIONPITCHER 231)
bool healing(int skill);

// A party member (the character too) as the party panel and the world know it
struct Member {
    uint32_t id = 0;
    int percent = -1;  // its HP per cent; -1 not known, 0 dead
    int x = 0, y = 0;  // its cell
};
// The most hurt one alive and known, under 100 %, within `reach` RO steps (the larger of the two sides, as the
// server's skill range) of the cell (x, y); a tie - the nearer one, then the lower id. 0: none
uint32_t whom(const std::vector<Member>& party, int x, int y, int reach);

}  // namespace uagfx::healpick
