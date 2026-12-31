#pragma once
#include <algorithm>

// 3.0.29-beta.50: from 0 to 1 with a soft start and a soft end (HLSL's smoothstep)
namespace uagfx::ease {

inline float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline float smooth(float from, float to, float x) { return smooth((x - from) / (to - from)); }

}  // namespace uagfx::ease
