#pragma once
#include <cstddef>
#include <cstdint>
#include <unordered_map>

#include "core/game_packets.hpp"

namespace uagfx::hitsource {

// 3.0.29-beta.77: whose a blow is. The server deals a ground skill's damage from the skill's own unit - Storm Gust,
// Meteor Storm, Arrow Shower, a Fire Wall, a trap (uAthena skill.c: skill_attack's dsrc) - and its packet names that
// unit where a blow names the attacker. Whose the unit is the client is told by 0x011f («otherwise the client will not
// know who caused the attack», clif.c). Without it a wizard's hunt counted nothing: no experience over the monsters, no
// kills in «Колекція» and «Полювання», no line of the fight. One's own homunculus (0x0230) and mercenary (0x029b) are
// told too: the experience of what they kill is their master's (mob.c: mob_log_damage)
class Sources {
public:
    void packet(uint16_t id, const uint8_t* p, size_t size);
    // A unit's damage its caster's, told as such; a blow of one's own companion told as such
    void whose(packets::Hit& h) const;
    size_t size() const { return casters_.size(); }

private:
    // By the unit. One gone keeps its line: its damage may come last, and its number is another's only with a line anew
    std::unordered_map<uint32_t, uint32_t> casters_;
    uint32_t homun_ = 0, merc_ = 0;
};

constexpr size_t kMostUnits = 8192;  // (a siege's: some thousands stand at once)

}  // namespace uagfx::hitsource
