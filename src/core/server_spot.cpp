#include "core/server_spot.hpp"

#include <algorithm>
#include <cstdlib>

namespace uagfx::serverspot {

int apart(int ax, int ay, int bx, int by) { return std::max(std::abs(ax - bx), std::abs(ay - by)); }

bool Watch::frame(int sx, int sy, int vx, int vy, bool serverWalking, uint32_t cellMs, uint64_t nowMs) {
    if (!known_ || sx != lastX_ || sy != lastY_) {
        known_ = true;
        lastX_ = sx;
        lastY_ = sy;
        stillSince_ = nowMs;
    }
    const int n = apart(sx, sy, vx, vy);
    const uint64_t still = std::max<uint64_t>(kStillMinMs, 2ull * cellMs);
    if (serverWalking || n <= 0 || nowMs - stillSince_ < still) {
        shown_ = told_ = false;
        most_ = 0;
        return false;
    }
    if (!shown_) {
        shown_ = true;
        since_ = nowMs;
        most_ = 0;
    }
    most_ = std::max(most_, n);
    last_ = nowMs;
    return true;
}

bool Watch::tell(int& cells, uint64_t& ms) {
    if (!shown_ || told_ || most_ < kLongCells || last_ - since_ < kLongMs) return false;
    told_ = true;
    cells = most_;
    ms = last_ - since_;
    return true;
}

}  // namespace uagfx::serverspot
