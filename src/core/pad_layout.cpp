#include "core/pad_layout.hpp"

namespace uagfx::padlayout {

bool Side::pad(bool padShown, uint64_t nowMs) {
    if (padShown == side_) {
        counting_ = false;
        return side_;
    }
    if (!counting_) {  // the other side from now on
        counting_ = true;
        since_ = nowMs;
    }
    if (nowMs - since_ >= kSettleMs) {
        side_ = padShown;
        counting_ = false;
    }
    return side_;
}

std::string padPath(const std::string& path) {
    const size_t slash = path.find_last_of("\\/"), dot = path.rfind('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return path + "-pad";
    return path.substr(0, dot) + "-pad" + path.substr(dot);
}

float bigger(float size, bool padSide) { return padSide ? size * kBigger : size; }

}  // namespace uagfx::padlayout
