#include "core/real_horizon_show.hpp"

#include <algorithm>

namespace uagfx::realhz {

void Show::start(int width, int height, const std::string& askKey) {
    w = width, h = height;
    rowsUp = 0;
    uploading = w > 0 && h > 0;
    shown = false;  // its textures hold the old rows half overwritten
    key = askKey;
    shownKey.clear();
}

bool Show::next(int rowsAFrame, int& layer, int& row0, int& rows) const {
    if (!uploading || rowsUp >= 2 * h) return false;
    layer = rowsUp / h;
    row0 = rowsUp % h;
    rows = std::min(std::max(1, rowsAFrame), h - row0);
    return true;
}

void Show::advance(int rows, uint64_t now, bool unseen) {
    if (!uploading) return;
    rowsUp = std::min(2 * h, rowsUp + std::max(0, rows));
    if (rowsUp < 2 * h) return;
    uploading = false;
    shown = true;
    shownKey = key;
    shownAt = unseen ? 0 : now;
}

float Show::fade(const std::string& askNow, uint64_t now) const {
    if (!shown || askNow != shownKey || now <= shownAt) return 0.0f;
    return std::min(1.0f, float(now - shownAt) / float(kShowFadeMs));
}

}  // namespace uagfx::realhz
