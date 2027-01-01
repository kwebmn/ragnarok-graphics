#include "core/window_plan.hpp"

#include <cstdint>

#include "core/config.hpp"

namespace uagfx {

WindowAction windowAction(const Config& config, bool gameFullscreen) {
    switch (config.mode) {
        case DisplayMode::Window: return WindowAction::Window;
        case DisplayMode::Borderless: return WindowAction::Borderless;
        case DisplayMode::Auto: break;
    }
    if (gameFullscreen) return WindowAction::Borderless;
    return config.windowWidth || config.windowHeight ? WindowAction::Window : WindowAction::Leave;
}

ClientSize windowClient(int askedW, int askedH, int gameW, int gameH, int monW, int monH) {
    ClientSize c{askedW > 0 ? askedW : gameW, askedH > 0 ? askedH : gameH};
    if (askedW > 0 || askedH > 0 || monW <= 0 || monH <= 0) return c;
    if (gameW * 100ll <= monW * 95ll && gameH * 100ll <= monH * 92ll) return c;
    const Rect r = fitPicture(gameW, gameH, monW * 2 / 3, monH * 2 / 3);
    return ClientSize{r.right - r.left, r.bottom - r.top};
}

Rect fitPicture(int width, int height, int outWidth, int outHeight) {
    if (width <= 0 || height <= 0 || outWidth <= 0 || outHeight <= 0) return Rect{};
    int w = outWidth;  // full width, unless the height then does not fit
    int h = int((int64_t(height) * outWidth + width / 2) / width);
    if (h > outHeight) {
        h = outHeight;
        w = int((int64_t(width) * outHeight + height / 2) / height);
    }
    const int left = (outWidth - w) / 2;
    const int top = (outHeight - h) / 2;
    return Rect{left, top, left + w, top + h};
}

int monitorIndex(const std::vector<bool>& primary, int wanted) {
    std::vector<int> order;
    for (size_t i = 0; i < primary.size(); ++i)
        if (primary[i]) order.push_back(int(i));
    for (size_t i = 0; i < primary.size(); ++i)
        if (!primary[i]) order.push_back(int(i));
    return wanted >= 0 && size_t(wanted) < order.size() ? order[size_t(wanted)] : -1;
}

}  // namespace uagfx
