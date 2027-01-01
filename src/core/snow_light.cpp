#include "core/snow_light.hpp"

#include <algorithm>

namespace uagfx::snowlight {

Size quarterOf(int width, int height) { return {std::max(1, (width + 3) / 4), std::max(1, (height + 3) / 4)}; }

Size wideOf(int width, int height) {
    const Size q = quarterOf(width, height);
    return {std::max(1, (q.width + 7) / 8), std::max(1, (q.height + 7) / 8)};
}

}  // namespace uagfx::snowlight
