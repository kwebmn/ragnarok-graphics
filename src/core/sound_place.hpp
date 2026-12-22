#pragma once
#include <string>

#include "core/outdoors.hpp"

namespace uagfx::sound {

// 1.1: what the place sounds like (the new engine's reverberation): a field hardly answers, a town's walls a little,
// a house's room near and short, a dungeon or a cave long.
enum class Room { Open, Town, Indoor, Cave };

inline Room roomOf(const std::string& map) {
    if (map.empty()) return Room::Open;
    const auto has = [&](const char* s) { return map.find(s) != std::string::npos; };
    // 3.0.27-beta.48: the caves' words in an open map's name too (izlu2dun, tur_dun01, the guilds' fields pay_gld)
    if (outdoors(map))
        return has("_fild") || has("_fd") || has("field") || has("beach") || has("mjolnir") || has("dun") || has("gld")
                   ? Room::Open
                   : Room::Town;
    if (has("dun") || has("cave") || has("anthell") || has("gld") || has("gl_") || has("tha_t") || has("ein_d") ||
        has("abyss") || has("mag_d") || has("ice_") || has("thor_") || has("juperos") || has("lhz_d") || has("@") ||
        map == "comodo" ||  // 3.0.24-beta.10: the town in a cave
        map.compare(0, 8, "bossnia_") == 0)  // 3.0.24-beta.143: gef_dun03's files under the server's name
        return Room::Cave;
    return Room::Indoor;
}

}  // namespace uagfx::sound
