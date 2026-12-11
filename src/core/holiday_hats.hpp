#pragma once
#include <cstddef>
#include <cstdint>
#include <set>

namespace uagfx::holiday {

// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 6; [effects] holiday_hats): in the holiday's
// days the characters with nothing on top of the head wear the game's Santa Hat - on this client alone: the packets
// that tell a character's look (uAthena PACKETVER 7) changed as they come in, before uaRO.exe reads them
// (win/holiday_hats). Item 2236 Santa's_Hat's view (the server's item_db, its last number)
constexpr uint16_t kSantaHatView = 20;
// The Christmas outfit's class (JOB_XMAS, Santa's Bag): a hat of its own - none put on it
constexpr uint16_t kXmasClass = 26;

// A player the hat goes on: an account's unit (uAthena's 2000000 to 100000000 - the NPCs' and monsters' past it, some
// in a player's look) of a player's class (JOB_NOVICE to JOB_NINJA, JOB_NOVICE_HIGH to JOB_SOUL_LINKER)
bool hatWearer(uint32_t unit, uint16_t job);

// The units in the Christmas outfit now - their top's change (0x01d7) tells no class
struct Outfits {
    std::set<uint32_t> xmas;
};

// The packet `id` (its bytes `p`, `size` of them readable) with the hat put on where the top is empty: a unit in sight
// - 0x022a standing, 0x022b come in (clif.c clif_set0078: <unit>.L at 2, <class>.W at 16, <top>.W at 26), 0x022c
// walking (clif_set007b: <top>.W at 30); a look changed - 0x01d7 (clif_changelook: <unit>.L at 2, <look>.B at 6 - 4
// the top, 0 the class - <value>.W at 7); the own characters - their list 0x006b (char.c mmo_char_send006b: <len>.W,
// from 24 one each 106 or 108 bytes - <class>.W at 52, <top>.W at 66) and one just made 0x006d (from 2). How many hats
// were put on
int withHats(uint16_t id, uint8_t* p, size_t size, Outfits& outfits);

}  // namespace uagfx::holiday
