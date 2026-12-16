#include "core/party_frames.hpp"

#include <algorithm>

namespace uagfx::partyframes {

bool Popped::toggle(uint32_t account) {
    if (!account) return false;
    const auto it = std::find_if(out.begin(), out.end(), [&](const Out& o) { return o.account == account; });
    if (it != out.end()) {
        out.erase(it);
        return true;
    }
    if (out.size() >= size_t(kMost)) return false;
    int slot = 0;  // the first one free
    while (std::any_of(out.begin(), out.end(), [&](const Out& o) { return o.slot == slot; })) ++slot;
    out.push_back(Out{account, slot});
    return true;
}

bool Popped::has(uint32_t account) const {
    return std::any_of(out.begin(), out.end(), [&](const Out& o) { return o.account == account; });
}

bool Popped::keepOnly(const std::vector<uint32_t>& members) {
    const size_t was = out.size();
    out.erase(std::remove_if(out.begin(), out.end(),
                             [&](const Out& o) {
                                 return std::find(members.begin(), members.end(), o.account) == members.end();
                             }),
              out.end());
    return out.size() != was;
}

std::string hpText(int hp, int most) {
    if (hp < 0 || most <= 0) return {};
    return std::to_string(hp) + " / " + std::to_string(most);
}

Place placeOf(int slot, int right, int top, int w, int h, int gap, int bottom) {
    const int step = std::max(1, h + gap);
    const int rows = std::max(1, (bottom - top + gap) / step);  // a column's frames, one at least
    const int column = std::max(0, slot) / rows, row = std::max(0, slot) % rows;
    Place p;
    p.x = std::max(0, right - w - column * (w + gap));
    p.y = top + row * step;
    return p;
}

}  // namespace uagfx::partyframes
