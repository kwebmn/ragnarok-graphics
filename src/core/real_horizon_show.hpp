#pragma once
// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 6): what a renderer keeps of the real
// horizon's baked strips (both renderers alike) - the one going up into the panorama's two textures a few rows a frame
// (the land's rows, then the light's: no frame's upload past its budget), shown once all are up, faded in over
// kShowFadeMs; shown only while the renderer's ask is still the one it was baked for. No Windows here.
#include <cstdint>
#include <string>

namespace uagfx::realhz {

constexpr uint64_t kShowFadeMs = 500;

struct Show {
    int w = 0, h = 0;
    int rowsUp = 0;  // [0, h) the land's rows, [h, 2h) the light's
    bool uploading = false, shown = false;
    std::string key, shownKey;  // the ask going up, the one shown (its text)
    uint64_t shownAt = 0;

    void start(int width, int height, const std::string& askKey);  // a new strip taken: the old one hidden
    // The rows to send this frame - `rowsAFrame` at most, of one layer; false: none going up
    bool next(int rowsAFrame, int& layer, int& row0, int& rows) const;
    // those rows sent; the last of them: shown from `now` - `unseen` (3.0.27-beta.71: none of the map's pictures seen
    // yet) whole at once
    void advance(int rows, uint64_t now, bool unseen = false);
    float fade(const std::string& askNow, uint64_t now) const;  // 0: not shown
};

}  // namespace uagfx::realhz
