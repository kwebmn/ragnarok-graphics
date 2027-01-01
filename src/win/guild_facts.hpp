#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/guild_card.hpp"

namespace uagfx::win::guildfacts {

// 3.0.29-beta.58 (out of win/guild_card): the player's guild as uaRO.exe keeps it - its numbers (the server's 0x01b6),
// its members (0x0154) and its skills (0x0162). On the game's thread
uint32_t id();          // 0: in none
uint32_t emblem();      // its emblem's number, another with each change
uint32_t rights();      // the tabs the player may open, the master's work (core guildcard allowed, isMaster)
uint32_t ownAccount();  // the player's
int points();           // its skills' points not spent yet
guildcard::Info info(unsigned codePage);
std::vector<guildcard::Member> members(unsigned codePage);

struct Skill {
    uint32_t record = 0, name = 0;  // where the game keeps it and its name: what its own messages take
    int id = 0, inf = 0, level = 0, sp = 0;
    bool up = false;
};
std::vector<Skill> skills();

// 3.0.11-beta.219 (the tester: «на великій мапі ... пишіть нік замість "Член гільдії"»): a guild mate's name by its
// account (0x01eb's) or its character; "" when the guild has none such
std::string mateName(uint32_t account);
// 3.0.11-beta.263 (the tester: «в список гільдії беремо портрети без необхідності бачити согільдійця, чому б просто не
// перевикористати логіку?»): ... and its looks; false: none such
struct MateLook {
    int sex = 0, hair = 0, colour = 0, job = 0, level = 0;
};
bool mateLook(uint32_t account, MateLook& out);

}  // namespace uagfx::win::guildfacts
