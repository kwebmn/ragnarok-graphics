#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/actor_shadows.hpp"
#include "core/breath.hpp"
#include "core/frame.hpp"

namespace uagfx::gait {

// 3.0.25-beta.42 (the owner 11.12: «ходят монстры по снегу и видно там следы от ног, а у некоторых мобов нету ног»;
// the footprints page's 2, «так норм»): how a character goes over the ground - its prints by it (core/footsteps):
// known by its sprite's file as the game loads it (win/sprite_hook), each frame's, its cell's (SpriteCell::gait).
enum class Gait : uint8_t {
    Unknown = 0,  // not told: nobody's sprite, or no layer found on its round shadow this frame
    Feet = 1,     // legs: a foot's print, left and right by turns - the players, the NPCs, a monster in no list
    Hop = 2,      // hoppers (porings, mimics, frogs, rabbits): a round dent where they land
    Crawl = 3,    // crawlers (snakes, snails, worms, caterpillars): one furrow along their way, swaying
    None = 4,     // flyers and ghosts: nothing
};
const char* name(Gait g);  // for the log: "feet", "hop", ...

// A sprite's file (the game's path, cp949): a monster's (몬스터, homun, mercenary) by its file's name in the lists -
// the game's copies of one taken back to it (e_, g_, n_, i_, em_, xm_, xmas_, mutant_ before its name; a Korean word
// after it), Feet in none; a player's, an NPC's Feet; the rest Unknown
Gait ofSprite(const char* path);

// Each round shadow's (actor_shadows::Blob): the layers standing on it (actor_shadows::standsOn) - the most telling
// of their gaits (None over Crawl over Hop over Feet: a poring's hat is a player's sprite, the poring hops); Unknown
// with none
std::vector<Gait> ofShadows(const std::vector<actor_shadows::Blob>& blobs,
                            const std::vector<actor_shadows::Layer>& layers);

// The frame's round shadows with their gaits, by their draws in its record (breath::charactersOf from `from`: the
// monsters', the players' and the NPCs' layers), in the order drawn
struct ShadowGait {
    uint32_t draw = 0;
    Gait gait = Gait::Unknown;
};
std::vector<ShadowGait> shadowsOf(const FrameRecord& rec, size_t from, const breath::TextureOf& texture);
Gait at(const std::vector<ShadowGait>& shadows, uint32_t draw);  // the shadow drawn as `draw`'s; Unknown none

}  // namespace uagfx::gait
