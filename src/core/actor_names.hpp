#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace uagfx::actornames {

// 3.0.27-beta.11 (RO Classic+ idea 9, «Всегда показывать имена»; the owner 16.12 «идеи хорошие, можно сделать все»):
// [interface] names_monsters / names_npcs / names_players / names_pets - every actor's name on the screen, not only
// the one under the cursor (win/actor_names draws them). The names are the server's answers to the game's own name
// request (0x0094): 0x0095 <id> <name> for an NPC, a pet, a homunculus, a mercenary and a player alone; 0x0195 <id>
// <name> <party> <guild> <position> for a player in a party or a guild and for a monster (uAthena's show_mob_info: its
// HP in the party's place) - uAthena src/map/clif.c clif_charnameack.
enum class Kind : uint8_t { None, Monster, Npc, Player, Pet };

// What the answers made of an actor: its name (UTF-8, the server's), whether a 0x0195 came, its HP % (-1 none)
struct Entry {
    std::string name;
    bool info = false;
    int hp = -1;
    int lv = 0;  // the line's «Lv. N» (0 none)
};

// The kind by its class (the game's pick list: 45 a warp, 46-999 an NPC, 1001-3999 a monster's look, 6001-6052 a
// homunculus or a mercenary, below 45 and 4000-5999 a player) and the answer: a monster's look answered by 0x0095 alone
// is a pet (or an NPC wearing a monster - shown with the pets); not answered yet - None (asked first)
Kind kindOf(int cls, const Entry* e);

// The name as the game shows it: the part before '#' (an NPC's hidden suffix, «Kafra Employee#prt»), trimmed
std::string shown(const std::string& name);

// A monster's line: «Poring · Lv 3 · 85%» (a level 0 or an HP -1 left out)
std::string monsterLine(const std::string& name, int lv, int hp);

struct Switches {
    bool monsters = false, npcs = false, players = false, pets = false;
    bool any() const { return monsters || npcs || players || pets; }
    bool on(Kind k) const;
};

constexpr uint32_t kAskAgainMs = 5000;  // an unanswered request again after
constexpr size_t kMostShown = 60;       // the nearest ones in a crowded town
constexpr size_t kMostAsked = 8;        // asked in one frame

class Book {
public:
    // An answer: 0x0095 (`info` false) gives the name only; 0x0195 the name, the line, the HP
    void heard(uint32_t id, const std::string& name, bool info, int hp, int lv = 0);
    const Entry* find(uint32_t id) const;
    // Of `ids` (the nearest first) the ones to ask the server: no answer yet, not asked for kAskAgainMs; at most `most`
    std::vector<uint32_t> due(const std::vector<uint32_t>& ids, uint64_t nowMs, size_t most);
    void clear();
    size_t size() const { return names_.size(); }

private:
    std::unordered_map<uint32_t, Entry> names_;
    std::unordered_map<uint32_t, uint64_t> asked_;
};

}  // namespace uagfx::actornames
