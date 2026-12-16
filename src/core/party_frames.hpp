#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::partyframes {

// 3.0.27-beta.13 (RO Classic+ idea 16; the owner 16.12 «идеи хорошие, можно сделать все»): [interface] party_frames -
// a party member's own frame anywhere on the screen, for the healers (win/party_frames): a right click on its row in
// the party's panel puts it out, again takes it back; its name, HP in numbers and buffs with their time; a press on
// it as on its row (the skill waited for cast on it), a press moved drags it, a right click or its ✕ takes it back.
// No Windows here.
constexpr int kMost = 8;  // frames at once

struct Out {
    uint32_t account = 0;
    int slot = 0;  // its place in the column before it is moved: the first one free when it came out
};

struct Popped {
    std::vector<Out> out;  // in the order put out
    // out when in, in when out; false: no one, or kMost out already - nothing changed
    bool toggle(uint32_t account);
    bool has(uint32_t account) const;
    // the members gone from the party take their frames with them; true when any went
    bool keepOnly(const std::vector<uint32_t>& members);
};

// The HP over a frame's bar: «3749 / 5120»; "" while the server told none
std::string hpText(int hp, int most);

// A slot's place before its frame is moved (the target's pixels): a column with its right edge at `right` from `top`
// down, each `h` + `gap` under the one before; past `bottom` the next column to its left, never past the screen's left
struct Place {
    int x = 0, y = 0;
};
Place placeOf(int slot, int right, int top, int w, int h, int gap, int bottom);

}  // namespace uagfx::partyframes
