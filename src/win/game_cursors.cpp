#include "win/game_cursors.hpp"

#include <string>

#include "win/log.hpp"
#include "win/updates_hook.hpp"

namespace uagfx::win::gamecursors {

const std::vector<spr::Image>* frames() {
    static std::vector<spr::Image> pictures;
    static int state = 0;  // 0 not tried, 1 read, -1 not there
    if (state == 0) {
        std::string file, error;
        state = -1;
        if (!readGameFile("data\\sprite\\cursors.spr", file)) {
            LOG_INFO("game cursors: data\\sprite\\cursors.spr not found - the 3D view's crosshair as the shapes");
        } else {
            pictures = spr::decode(std::vector<uint8_t>(file.begin(), file.end()), error);
            if (pictures.size() > 23) {
                state = 1;
                LOG_INFO("game cursors: cursors.spr read - %zu pictures (the 3D view's crosshair and marks)",
                         pictures.size());
            } else {
                LOG_INFO("game cursors: cursors.spr not used - %zu pictures%s%s", pictures.size(),
                         error.empty() ? "" : ", ", error.c_str());
                pictures.clear();
            }
        }
    }
    return state == 1 ? &pictures : nullptr;
}

}  // namespace uagfx::win::gamecursors
