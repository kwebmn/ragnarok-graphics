#include <windows.h>

#include <d3d12.h>

#include <algorithm>

#include "core/town_windows.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {

// 3.0.29-beta.36, [effects] night_windows: the towns' windows marked on the game's textures (core/town_windows). As
// the night comes a wall's draw asks for its texture's marks; they go up before the next draw, two a frame, and are
// read with the wall's material or its drawing (t5, shaders.cpp townWindows). By day and on the next map: let go.

namespace {
constexpr int kAFrame = 2;
}

float Renderer::Impl::windowsLit() const {
    // 1.21: as the night comes (night_windows; outdoors); 3.0.25-beta.6 (the seasons page's 24): in winter at dusk
    // already (season_windows) - their threshold lower by the snow lying
    if (!effects.nightWindows || !mapOutdoors) return 0.0f;
    return townwin::lit(effects.nightNow, effects.nightStrength,
                        effects.seasons && effects.seasonWindows, mapYear.snow);
}

void Renderer::Impl::windowPicturesFrame() {
    windowsLeft = kAFrame;
    if (windowPics.empty() || (windowsMap == mapName && windowsLit() > 0.0f)) return;
    for (const auto& w : windowPics)
        if (w.second) dying.push_back(w.second);  // the draws recorded with it first
    windowPics.clear();
    windowsAsked.clear();
}

UINT Renderer::Impl::windowsOf(const Texture& t) {
    if (!townwin::burning(t.windows) || windowsLit() <= 0.0f) return kNoSrv;
    const auto it = windowPics.find(t.windows);
    if (it == windowPics.end()) {
        if (std::find(windowsAsked.begin(), windowsAsked.end(), int(t.windows)) == windowsAsked.end())
            windowsAsked.push_back(t.windows);
        return kNoSrv;
    }
    const auto pic = textures.find(it->second);
    if (pic == textures.end()) return kNoSrv;
    transition(pic->second.resource, pic->second.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    return pic->second.srv;
}

void Renderer::Impl::makeWindowPictures() {  // before a draw looks its textures up: one more goes among them
    while (!windowsAsked.empty() && windowsLeft > 0) {
        --windowsLeft;
        const int index = windowsAsked.back();
        windowsAsked.pop_back();
        townwin::Picture made;
        if (!townwin::picture(index, made)) continue;
        OwnGround::Picture p;
        p.width = made.width;
        p.height = made.height;
        p.levels = std::move(made.levels);
        const uint32_t id = ownTexture(p.width, p.height, int(p.levels.size()));
        windowPics[index] = id;  // 0: the card had no room - not asked for again on this map
        uploadLevels(id, p, true);
        if (windowPics.size() == 1) {
            windowsMap = mapName;
            LOG_INFO("night windows: the marked ones of %s's houses lit (%d textures known)", mapName.c_str(),
                     townwin::count());
        }
    }
}

}  // namespace uagfx::gpu
