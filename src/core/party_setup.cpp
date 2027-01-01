#include "core/party_setup.hpp"

#include <algorithm>

namespace uagfx::partysetup {

bool rowMade(uint32_t mode, int row) { return row == 0 ? mode == kModeSettings : row == 1 || row == 2; }

bool changeable(const Show& sh, int row) { return sh.canChange && (row == 0 || !sh.thingsFixed); }

std::vector<int> rows(const Show& sh) {
    std::vector<int> out;
    for (int r = 0; r < (sh.thingsFixed ? 1 : 3); ++r)
        if (sh.present[r]) out.push_back(r);
    return out;
}

int stepped(const Show& sh, int by) {
    const std::vector<int> all = rows(sh);
    if (all.empty()) return -1;
    const auto at = std::find(all.begin(), all.end(), sh.focus);
    if (at == all.end()) return by < 0 ? all.back() : all.front();
    const int n = int(all.size());
    return all[size_t((int(at - all.begin()) + by % n + n) % n)];
}

}  // namespace uagfx::partysetup
