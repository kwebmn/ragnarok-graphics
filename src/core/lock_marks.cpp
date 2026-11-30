#include "core/lock_marks.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::lockmarks {

Place placeOf(const std::array<float, 4>& box, double seconds) {
    Place p;
    const float mid = (box[0] + box[2]) / 2.0f;
    p.ringW = std::max(40.0f, (box[2] - box[0]) * 1.25f);
    p.ringH = p.ringW * 20.0f / 35.0f;
    p.ringX = mid;
    p.ringY = box[3] - 2.0f;
    p.gemW = 28.0f;
    p.gemH = 20.0f;
    p.gemX = mid;
    p.gemY = box[1] - 20.0f - 3.0f * float(std::sin(2.0 * 3.14159265358979 * 1.5 * seconds));
    return p;
}

}  // namespace uagfx::lockmarks
