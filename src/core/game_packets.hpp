#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace uagfx::packets {

// 3.0.4-beta.3 (the user's ideas 2, 4, 8): the zone server's packets the driver reads as uaRO.exe takes them - its
// packet loop's read at 0x579b02 (win/packet_tap.cpp): who whispers, invites, asks to trade or to be a friend, the
// player's status icons, deaths, skills cast without damage (the buffs, with their level). Names and texts in the
// game's code page, as they came.
struct Whisper {  // 0x0097: <len>.W <nick>.24B <text>
    std::string from, text;
};
struct PartyInvite {  // 0x00fe: <account>.L <party>.24B
    uint32_t account = 0;
    std::string party;
};
struct TradeRequest {  // 0x00e5: <nick>.24B
    std::string from;
};
struct GuildInvite {  // 0x016a: <guild id>.L <guild>.24B
    uint32_t id = 0;
    std::string guild;
};
struct AllianceAsk {  // 3.0.27-beta.4: 0x0171 <asker's account>.L <its guild>.24B - another guild asks for an alliance
    uint32_t account = 0;
    std::string guild;
};
struct FriendRequest {  // 0x0207: <account>.L <char>.L <nick>.24B
    uint32_t account = 0;
    std::string from;
};
struct StatusIcon {  // 0x0196: <icon>.W <unit>.L <on>.B
    uint16_t icon = 0;
    uint32_t id = 0;
    bool on = false;
};
struct ItemUsed {  // 3.0.29-beta.1, 0x01c8: <index>.W <item>.W <who>.L <left>.W <done>.B - sent to all around too
    uint16_t item = 0;
    uint32_t id = 0;
    bool ok = false;
};
struct Vanish {  // 0x0080: <unit>.L <type>.B (1: died)
    uint32_t id = 0;
    uint8_t type = 0;
};
struct SkillCast {  // 0x011a: <skill>.W <level>.W <target>.L <source>.L <result>.B
    uint16_t skill = 0, level = 0;
    uint32_t target = 0, source = 0;
};

// 3.0.4-beta.4: a unit hurt - 0x008a (damage, endured, several hits, critical) <source>.L <target>.L .. <damage>.W
// at 22, <type>.B at 26; a skill's 0x01de <damage>.L at 24, 0x0114 <damage>.W at 24. 3.0.7-beta.6: a miss (0, or
// type 11 dodged by luck) an attack too - damage 0
enum class Companion : uint8_t { None, Homun, Merc };
struct Hit {
    uint32_t source = 0, target = 0;
    int32_t damage = 0;
    uint16_t skill = 0;  // 3.0.11-beta.41 (the chat's «Бій»): a skill's (0x01de, 0x0114 <skill>.W at 2); 0 an attack
    // 3.0.11-beta.246 (R-Q2C54N): the attacker's swing, ms - the game shows the hit (and a death it brings) this long
    // after the packet (0x008a <sDelay>.L at 14, 0x01de and 0x0114 at 16); uaRO's server deals it at once
    // (delay_battle_damage: no)
    uint32_t delay = 0;
    // 3.0.29-beta.77 (core/hit_source, told in the packet tap): a ground skill's damage - `source` its caster, not the
    // unit the packet names; `source` one's own homunculus or mercenary
    bool ground = false;
    Companion companion = Companion::None;
};
// 3.0.29-beta.80: a blow of the character's own side - its own, its homunculus', its mercenary's. What they kill gives
// the character its experience: a kill of its own for every counter
inline bool ownSide(const Hit& h, uint32_t me) {
    return me != 0 && (h.source == me || h.companion != Companion::None);
}
// 3.0.7-beta.6 (the user's notifications 6, 7, 8; uAthena clif.c): the party - 0x00fb its list <len>.W <party>.24B
// {<account>.L <nick>.24B <map>.16B <leader>.B <offline>.B}.46B* from 28; 0x01e9 one joining or changed (<account>.L
// at 2, <nick>.24B at 39); 0x0105 one gone <account>.L <nick>.24B <type>.B; 0x0106 one's HP <account>.L <hp>.W
// <most>.W (both a per cent when the most is over 32767), sent to those near
// 3.0.11-beta.39 (the party's panel): each seat's map (without its .gat), whether the leader, whether online - the
// list's <map>.16B at 28, <leader>.B at 44 (0 the leader), <offline>.B at 45 of each; 0x01e9 <leader>.L at 6,
// <offline>.B at 14, <map>.16B at 63
struct PartySeat {
    uint32_t account = 0;
    std::string name, map;
    bool leader = false, online = true;
};
struct PartyList {
    std::vector<PartySeat> seats;
};
struct PartyMember {
    uint32_t account = 0;
    std::string name, map;
    bool leader = false, online = true;
};
struct PartyLeft {
    uint32_t account = 0;
};
// 3.0.18-beta.153: the login server's list of the game's servers (0x0069) - each one's name, its players now
struct ServerList {
    struct Server {
        std::string name;  // as it came (the game's code page)
        int players = 0;
    };
    std::vector<Server> servers;
};
// 3.0.18-beta.143: a thing sold from one's own shop (0x0137 - its place in the shop, how many; no buyer named)
struct ShopSold {
    int index = 0, amount = 0;
};
// 3.0.18-beta.141: the party's experience share (0x0101 - 0 each takes, 1 shared evenly)
struct PartyExp {
    bool even = false;
};
struct PartyHp {
    uint32_t account = 0;
    uint16_t hp = 0, most = 0;
};
// the chat, each text "Name : words": 0x0109 the party's <len>.W <account>.L <text> at 8, 0x017f the guild's <len>.W
// <text> at 4, 0x008d one near <len>.W <unit>.L <text> at 8
struct PartyChat {
    uint32_t account = 0;
    std::string text;
};
struct GuildChat {
    std::string text;
};
struct Chat {
    uint32_t unit = 0;
    std::string text;
};
// 3.0.26-beta.4 (the chat's way B, stage 3): the character's own words and the server's to it - 0x008e <len>.W <text>
// at 4; an announcement - 0x009a <len>.W <text> at 4 («blue» before a blue one's words, uAthena's clif_GMmessage),
// 0x01c3 <len>.W <colour>.L .. <text> at 16; a whisper's result - 0x0098 <result>.B (0 sent, 1 not online, 2 and 3
// refused); the names whose whispers are refused - 0x00d4 <len>.W, 24 bytes a name
struct OwnChat {
    std::string text;
};
struct Announce {
    std::string text;
};
struct WhisperResult {
    uint8_t result = 0;
};
struct WhisperList {
    std::vector<std::string> names;
};
// 3.0.7-beta.7 (the user: «когда хп и сп восстановились»): the character's own status - 0x00b0 <type>.W <value>.L
// (5 HP, 6 its most, 7 SP, 8 its most, ...)
struct Status {
    uint16_t type = 0;
    uint32_t value = 0;
};

// 3.0.11-beta.41 (the chat's «Бій»): an item into the bag - 0x00a0 <index>.W <amount>.W <item>.W .. <result>.B at 22
// (0 taken; 1 the bag full ...); the character's experience - 0x00b1 <type>.W <value>.L (1 base, 2 job, 0x14 zeny)
struct Pickup {
    uint16_t item = 0, amount = 0;
    bool ok = false;
    uint16_t index = 0;  // 3.0.11-beta.107: its place in the bag (at 2) and the server's kind (at 21: 10 the ammo)
    uint8_t type = 0;
    int cards[4] = {};  // 3.0.25-beta.22 (RO Classic+ 3): its slots (at 11, 13, 15, 17) - the collection book's cards
};
struct StatusLong {
    uint16_t type = 0;
    uint32_t value = 0;
    uint32_t gained = 0;  // 3.0.29-beta.78: the experience (types 1, 2) - what this one gave (core/exp_count)
};

// 3.0.11-beta.48 (the cast's label over the hero): a skill's cast begun - 0x013e <source>.L <target>.L <x>.W <y>.W
// <skill>.W <element>.L <time>.L (the game's FUN_0058b560: the caster's gauge for `ms`)
struct Casting {
    uint32_t source = 0, target = 0;
    uint16_t skill = 0;
    uint32_t ms = 0;
};

// 3.0.11-beta.80 (the owner: «иконки можно сделать как лица персонажей?»): a character in sight, as uAthena's
// PACKETVER 7 sends it (clif.c clif_set0078/007b and their spawn): 0x022a standing and 0x022b come in - <unit>.L at 2,
// <class>.W at 16, <hair>.W at 18, <hair colour>.W at 30, <sex>.B at 49, <level>.W at 56 (0x022b: at 55); 0x022c
// walking - the hair colour at 34, the sex at 53, the level at 62. A player's unit is its account
struct Appear {
    uint32_t id = 0;
    uint16_t job = 0, hair = 0, hairColour = 0, level = 0;
    uint8_t sex = 0;
    bool dead = false;  // 3.0.11-beta.81: 0x022a's <dead_sit>.B at 55 is 1 (2: sitting); come in or walking: alive
};

// 3.0.11-beta.82: a party member's cell - 0x0107 <account>.L <x>.W <y>.W (uAthena's clif_party_xy, to the party on
// its map)
struct PartyPos {
    uint32_t account = 0;
    uint16_t x = 0, y = 0;
};

// 3.0.11-beta.95 (the owner: «Полоски HP мобов - всем показывай»): a unit's name line - 0x0195 <unit>.L <name>.24B
// <party>.24B <guild>.24B <title>.24B; for a monster uAthena's show_mob_info 6 puts «Lv. 24 | HP: 57%» in the party's
// place, sent to everyone near on each hit, heal and spawn (status_damage / status_heal)
struct ActorInfo {
    uint32_t id = 0;
    int hp = -1;  // per cent; -1 none (a character's party name)
    // 3.0.27-beta.11 (idea 9, the names on the screen): its name (the game's code page) and a monster's «Lv. N»
    // (0 none)
    std::string name;
    int lv = 0;
};
// 3.0.11-beta.256 (the NPC concept, stage 2): a unit's name - 0x0095 <id>.L <name>.24B (an NPC's, a monster's),
// 0x0195's first name too; in the game's code page
struct ActorName {
    uint32_t id = 0;
    std::string name;
};

// 3.0.11-beta.98 (the NPC talk window): an NPC's words - 0x00b4 <len>.W <npc>.L <text> - and its menu - 0x00b7
// <len>.W <npc>.L <options split by ':'>, in the game's code page with their ^RRGGBB colours
struct NpcSay {
    uint32_t npc = 0;
    std::string text;
};
struct NpcMenu {
    uint32_t npc = 0;
    std::string text;
};

// 3.0.11-beta.115 (the windows plan's stage 6, «Склад»): the storage opened or changed - 0x00f2 <count>.W <most>.W,
// its places used of the most
struct StorageCount {
    int count = 0, most = 0;
};

// 3.0.11-beta.156 («Лавка»): a shop's sign over its merchant - 0x0131 <account>.L <title>.80B; 0x0132 <account>.L
// its sign gone (the title empty)
struct ShopSign {
    uint32_t account = 0;
    std::string title;  // in the game's code page
};

// 3.0.16-beta.7 (the owner: «делай все» - the signs over the characters): a chat room's sign - 0x00d7 <len>.W
// <owner>.L <room>.L <limit>.W <users>.W <type>.B <title> (uAthena's clif_dispchat: type 0 locked, 1 open, 2 and 3 an
// arena's, an NPC's); 0x00d8 <room>.L <owner>.L - it is gone (`gone`)
struct RoomSign {
    uint32_t owner = 0, room = 0;
    int limit = 0, users = 0, type = 1;
    std::string title;  // in the game's code page
    bool gone = false;
};

// 3.0.11-beta.201 (the tester: «ще не видно согільдійців на мінімапі», «була якась команда типу пошук мобів на
// мінімапі»): a mark on the minimap - 0x0144 <npc>.L <type>.L (1 put, 2 taken off) <x>.L <y>.L <id>.B <colour>.L
// (uAthena's clif_viewpoint: an NPC's «viewpoint», @showmobs' monsters for 5 s); a guild mate's cell on the same map -
// 0x01eb <account>.L <x>.W <y>.W (clif_guild_xy)
struct Viewpoint {
    uint32_t npc = 0;
    int type = 0;
    int x = 0, y = 0;
    int id = 0;
    uint32_t colour = 0;  // 0xRRGGBB
};
struct GuildPos {
    uint32_t account = 0;
    uint16_t x = 0, y = 0;
};

// 3.0.24-beta.51 (the audit 28.11, N4: the Kafra's picture over the menu): the NPC's picture - 0x01b3 <image>.64B
// <type>.B (0 bottom left, 1 the bottom's middle, 2 bottom right, 3 and 4 the screen's middle, 255 closed)
struct Cutin {
    std::string image;
    uint8_t type = 255;
};

// 3.0.25-beta.23 (RO Classic+ 7): the making list - 0x018d <len>.W, then 8 bytes a thing (its number .W, 0x12 .W,
// the maker's character .L; clif_skill_produce_mix_list): its things in the list's order
struct ProduceList {
    std::vector<int> items;
};

// 3.0.27-beta.50 (R-B3ECCR): the map server's welcome, 0x0073 - a character let into the world from the characters'
// list. It comes in the login's loop (win/packet_tap takeLogin). What is known of the character before it is not this
// one's: the server tells what it has, not what it has not (a party, a homunculus)
struct LetIn {};
using Event = std::variant<std::monostate, Whisper, PartyInvite, TradeRequest, GuildInvite, FriendRequest, StatusIcon,
                           Vanish, SkillCast, Hit, PartyList, PartyMember, PartyLeft, PartyHp, PartyChat, GuildChat,
                           Chat, Status, Pickup, StatusLong, Casting, Appear, PartyPos, ActorInfo, NpcSay, NpcMenu,
                           StorageCount, ShopSign, Viewpoint, GuildPos, ActorName, RoomSign, PartyExp, ShopSold,
                           ServerList, Cutin, ProduceList, OwnChat, Announce, WhisperResult, WhisperList,
                           AllianceAsk, LetIn, ItemUsed>;

// A packet as the game took it, `size` bytes of it readable: one of the above, or nothing (another packet, one cut
// short or naming more bytes than there are).
Event parse(const uint8_t* p, size_t size);

}  // namespace uagfx::packets
