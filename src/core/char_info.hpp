#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace uagfx::charinfo {

// 3.0.27-beta.77: a character's record in the list the character server sends at the login (CHARACTER_INFO, 108 bytes;
// uAthena's char_sql/char.c mmo_char_tobuf), as the game keeps it for its character select: what the character is and
// how it looks now, one never played on this computer too.
constexpr size_t kSize = 108;
struct Info {
    std::string name;  // the game's bytes (its code page); "" - no character
    int job = 0, level = 0, jobLevel = 0, hp = 0, maxHp = 0, sp = 0, maxSp = 0;
    int stats[6] = {0, 0, 0, 0, 0, 0};  // STR AGI VIT INT DEX LUK
    int hair = 0, hairColour = 0, clothes = 0;
    int low = 0, top = 0, middle = 0;  // its headgears
    uint32_t options = 0;              // 0x20 riding, 0x10 a falcon, 0x08 0x80 0x100 0x200 0x400 its cart
};
Info read(const uint8_t* record);  // kSize bytes

}  // namespace uagfx::charinfo
