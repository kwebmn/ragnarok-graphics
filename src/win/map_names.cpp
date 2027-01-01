#include "win/map_names.hpp"

#include <windows.h>

#include <cstdint>
#include <vector>

#include "core/reference_index.hpp"
#include "win/game_files.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/updates_hook.hpp"

namespace uagfx::win {

// 3.0.19-beta.1 (the testers: «тут код карти прописує, а встарому назви»): as the game finds the file, else our
// reader of its archives; looked for again in 10 s while none was read (the game's files busy while a map loads)
const std::map<std::string, std::string>& mapNames() {
    static std::map<std::string, std::string> names;
    static ULONGLONG at = 0;
    if (!names.empty() || (at && GetTickCount64() - at < 10000)) return names;
    at = GetTickCount64();
    std::string text;
    if (!readGameFile("data\\mapnametable.txt", text)) {
        gamefiles::Reader files(gameDir());
        std::vector<uint8_t> bytes;
        if (files.read("data\\mapnametable.txt", bytes, nullptr)) text.assign(bytes.begin(), bytes.end());
    }
    names = refindex::mapNames(text);
    LOG_INFO("the maps' names: %zu from the client's mapnametable.txt", names.size());
    return names;
}

}  // namespace uagfx::win
