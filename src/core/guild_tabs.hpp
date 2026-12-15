#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::guildtabs {

// 3.0.11-beta.220 (the owner «1-3 делай»: the guild's tabs 2-5 in the new look): what those tabs show, read from the
// server's packets as the game asks for them on a tab's switch (0x014f) - the positions (0x0166 their names, 0x0160
// their rights: 0x01 invite, 0x10 expel, and tax), the guild's skills (0x0162: the points left, each one's id, level,
// whether it can rise), the expelled (0x0163: name, account, reason, 88 bytes each) and the notice (0x016f: subject 60,
// body 120). Names in the game's code page.
struct Position {
    int id = 0;
    std::string name;
    bool invite = false, expel = false;
    int tax = 0;
};
struct Skill {
    int id = 0, lv = 0;
    bool up = false;
    int inf = 0, sp = 0, range = 0;  // 3.0.22-beta.26: its kind (4 used on oneself), SP, range
};
// 3.0.22-beta.26 (docs/superpowers/plans/2026-11-19-guild-window.md): an alliance (0x014c: opposition 0 an ally, 1 an
// enemy) and a member as the server lists them (0x0154, 104 bytes: the class, the level, the experience given to the
// guild, online, the position)
struct Alliance {
    bool enemy = false;
    int guild = 0;
    std::string name;  // the game's code page
};
struct Member {
    uint32_t account = 0, character = 0, exp = 0;
    int job = 0, level = 0, position = -1;
    bool online = false;
    std::string name;  // the game's code page
};
struct Expelled {
    std::string name, account, reason;
};
struct Data {
    std::vector<Position> positions;
    std::vector<Skill> skills;
    int points = 0;
    std::vector<Expelled> expelled;
    std::string subject, body;
    std::vector<Alliance> alliances;  // 3.0.22-beta.26
    std::vector<Member> members;
    bool alliancesSeen = false, membersSeen = false;
    bool rightsSeen = false;  // 3.0.27-beta.2: 0x0160 came (0x0166 names the positions alone)
};
// One of those packets (and 3.0.22-beta.26: 0x014c, 0x0154) taken in; false for another. 3.0.27-beta.4: the server's
// answers to the window's own packets too - a member's position changed (0x0156), one left (0x015a) or expelled
// (0x015c, by name), a position's name, rights and tax (0x0174), an alliance gone (0x0184)
bool read(Data& d, const uint8_t* packet, size_t size);
bool watched(uint16_t id);  // the ids `read` takes
// A watched packet's whole length: the fixed ones' as the server's packet_db has them (0x015a 66, 0x015c 90, 0x0184
// 10, 0x016f 182), the others' at +2
size_t lengthOf(const uint8_t* packet);
std::string skillName(int id);
// 3.0.27-beta.2: the request for the positions' rights and tax (0x014f, its kind 2 - what the game's «Посади» asks;
// the server answers 0x0166 and 0x0160)
std::vector<uint8_t> rightsAsk();  // the guild's skills (10000-10014) as the server's skill_db names them; "" else
// 3.0.27-beta.4 (the owner 15.12: «делай на своих пакетах, чтобы не зависить от старого интерфейса»): the window's
// own packets as uAthena's clif.c reads them - a member's position (0x0155, the master's), expelling one (0x015b, a
// position with the right) and leaving (0x0159, one's own) with a reason: 40 bytes, the server ends them at the 40th
constexpr size_t kReasonMost = 39;
// A position's name, rights and tax (0x0161, the master's): 4 + 40 as clif_parse_GuildChangePositionInfo reads them;
// none past the server's 20 positions (guild_position_changed takes the number unchecked); the name 23 bytes the most
constexpr int kPositionsMost = 20;
constexpr size_t kNameMost = 23;
std::vector<uint8_t> positionInfo(int position, bool invite, bool expel, int tax, const std::string& name);
// An alliance asked for answered (0x0172: the asker's account, 1 yes / 0 no); an alliance or an enmity ended by the
// master (0x0183: the other guild, 0 ally / 1 enemy)
std::vector<uint8_t> allianceAnswer(uint32_t asker, bool yes);
std::vector<uint8_t> relationEnd(int guild, bool enemy);
// The master's emblem: 0x0153 <len>.W <the whole .bmp zlib-packed, as the game's own window packs it>; nothing past
// the server's 2000 packed bytes (intif_guild_emblem drops those unsaid)
constexpr size_t kEmblemMost = 2000;
std::vector<uint8_t> emblemSet(const std::string& bmp);
std::vector<uint8_t> positionSet(uint32_t account, uint32_t character, int position);
std::vector<uint8_t> expel(uint32_t guild, uint32_t account, uint32_t character, const std::string& reason);
std::vector<uint8_t> leave(uint32_t guild, uint32_t account, uint32_t character, const std::string& reason);

}  // namespace uagfx::guildtabs
