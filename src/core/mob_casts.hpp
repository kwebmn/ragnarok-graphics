#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace uagfx::mobcasts {

// 3.0.27-beta.9 (#293, RO Classic+'s cast bars for all; the owner 16.12 «можно», «приступай»): [interface]
// monster_casts - a monster's or a boss's cast over it as the hero's own (core/cast_bar): the skill's icon, its words
// and the seconds left where the game's own small gauge stood (win/mob_casts). The server's 0x013e, sent to everyone
// near the caster, names the skill; the gauge (made by the game for any actor) tells the time. The parts that need no
// Windows.

constexpr uint32_t kKeepMs = 60000;  // a caster's skill kept this long when its gauge was never seen to end

// The skill each caster's last 0x013e named, by its id
class Casts {
public:
    void begin(uint32_t id, uint16_t skill, uint32_t nowMs);
    uint16_t skillOf(uint32_t id) const;  // 0 none
    void forget(uint32_t id);
    void prune(uint32_t nowMs);  // the ones older than kKeepMs let go
    size_t size() const { return byId_.size(); }

private:
    struct Cast {
        uint16_t skill = 0;
        uint32_t at = 0;
    };
    std::unordered_map<uint32_t, Cast> byId_;
};

// A class the game names as a monster's (1001-3999): not a player, a homunculus, a mercenary or an NPC
bool monster(int cls);

// The words of a cast's skill: the client's (`words`, from its data\skillnametable.txt - the name itself when it has no
// line), else the server's skill_db's for a monster's own NPC_ skill (core/monster_skill_names.inc), else the name made
// readable ("XX_TWO_WORDS" -> "Two Words")
std::string nameOf(const std::string& words, const std::string& aegis);

}  // namespace uagfx::mobcasts
