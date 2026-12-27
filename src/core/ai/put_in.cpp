#include "core/ai/put_in.hpp"

#include <algorithm>

namespace uagfx::ai::putin {

bool more(const Now& now, double next) {
    if (!now.pause && now.texels < kAlways) return true;
    if (now.texels + next > kMost || now.ms >= now.mostMs) return false;
    return double(now.room) >= next * kBytesATexel + double(now.kept);
}

void Watch::map() { *this = Watch(); }

void Watch::ready(double plainAt, double nowMs) {
    ++(firstMs_ < 0 ? before_ : after_);
    if (plainAt < 0) return;
    ++shown_;
    plainMs_ += nowMs - plainAt;
    plainMost_ = std::max(plainMost_, nowMs - plainAt);
    if (waiting_) --waiting_;
    lastMs_ = nowMs;
}

void Watch::plain(double) {
    ++plain_;
    ++waiting_;
}

bool Watch::due(double nowMs) const {
    if (told_ || firstMs_ < 0) return false;
    if (nowMs - firstMs_ >= 10000) return true;
    return !waiting_ && nowMs - firstMs_ >= 2000 && (lastMs_ < 0 || nowMs - lastMs_ >= 2000);
}

}  // namespace uagfx::ai::putin
