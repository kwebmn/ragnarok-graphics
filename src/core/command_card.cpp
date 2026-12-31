#include "core/command_card.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::commandcard {

void markStates(std::vector<Entry>& entries, const std::vector<std::pair<int, int>>& states) {
    for (Entry& e : entries) {
        e.state = -1;
        for (const auto& [state, code] : states)
            if (code == e.code) {
                e.state = state != 0 ? 1 : 0;
                break;
            }
    }
}

std::string keyName(int vk) {
    if (vk < 'A' || vk > 'Z') return "";
    return std::string("Alt+") + char(vk);
}

int heightOf(size_t most, float scale) {
    // at scale 1: 18 in; its title 30, 4 under it; the tabs 30, 10 under them; a row 28, 4 apart
    const size_t rows = (std::max<size_t>(most, 1) + 1) / 2;
    return int(std::ceil(float(18 + 30 + 4 + 30 + 10 + 32 * rows - 4 + 18) * (scale > 0 ? scale : 1.0f)));
}

}  // namespace uagfx::commandcard
