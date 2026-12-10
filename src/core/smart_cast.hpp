#pragma once
#include <cstdint>

namespace uagfx::smartcast {

// 3.0.25-beta.24 (RO Classic+ - the owner 10.12 «1, 3,4,5,6,7,8,9», its 5: «Умение сразу по тому, кто под курсором,
// в том числе по участнику в панели группы, без второго клика»; «нужно сделать так чтобы эту функцию можно было
// включать и выключать»): [interface] smart_cast - a skill's key that leaves the game waiting for its target casts it
// at once on what is under the cursor, as a click there would; nothing fit for it under the cursor, or Ctrl held at
// the press: the game's own aim, as before.

// The game mode's wait for a skill's target as a key's press found it (uaRO.exe CGameMode +0x3C4: 1 a place, 2 an
// enemy, 3 an item's, 4 a friend, 5 a trap's; the skill +0x3C8, its level +0x3D0)
struct Wait {
    int kind = 0, skill = 0, level = 0;
};
// The press began a wait: none before it, or another skill's or level's (the same wait going on is not one)
bool began(const Wait& before, const Wait& after);

// What is under the cursor at the press
struct Under {
    uint32_t member = 0;  // the party panel's row (its member's account); 0 none
    uint32_t actor = 0;   // the game's pick under the cursor this frame (none over a window); 0 none
    int actorClass = -1;  // its class: 45 a warp, 46-999 an NPC, 1001-3999 a monster, else a person
    bool cell = false;    // a cell of the ground under it (the world's, not a window's)
    int x = 0, y = 0;
};

enum class Way : uint8_t {
    Game,      // the game's own aim, as before
    OnActor,   // the skill on `id` (the player's message 0x29, as a click on it)
    OnMember,  // on the party's member `id` (the panel's row: on it, a place skill on its cell)
    AtCell,    // a place skill on the cell `x`, `y` (the message 0x41, as a click on the ground)
};
struct Choice {
    Way way = Way::Game;
    uint32_t id = 0;
    int x = 0, y = 0;
};
// A wait a key began: an enemy's skill on a monster or another player under the cursor; a friend's on a person (the
// character itself too), a monster only with Shift (as the game wants it); a place's on the cell under it; a party
// row takes friend and place skills. The homunculus' and the mercenary's own skills, a taming item's catch, a trap's
// and an item's target: the game's. `ctrl` held at the press: the game's aim, by hand
Choice choose(const Wait& w, const Under& u, uint32_t own, bool ctrl, bool shift);

}  // namespace uagfx::smartcast
