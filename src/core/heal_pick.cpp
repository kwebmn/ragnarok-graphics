#include "core/heal_pick.hpp"

#include <cstdlib>
#include <tuple>

namespace uagfx::healpick {

bool healing(int skill) { return skill == 28 || skill == 231; }

uint32_t whom(const std::vector<Member>& party, int x, int y, int reach) {
    std::tuple<int, int, uint32_t> best{101, 0, 0};  // per cent, steps, id
    for (const Member& m : party) {
        if (m.id == 0 || m.percent <= 0 || m.percent >= 100) continue;
        const int dx = std::abs(m.x - x), dy = std::abs(m.y - y);
        const int steps = dx > dy ? dx : dy;
        if (steps > reach) continue;
        const std::tuple<int, int, uint32_t> key{m.percent, steps, m.id};
        if (key < best) best = key;
    }
    return std::get<2>(best);
}

}  // namespace uagfx::healpick
