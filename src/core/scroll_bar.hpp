#pragma once
#include <algorithm>

namespace uagfx::scrollbar {

// 3.0.29-beta.57: a scroll bar of a window's list or sheet - where its thumb begins and how long it is, in shares of
// its track; size 0: all of it is seen
struct Thumb {
    float at = 0, size = 0;
};
constexpr float kLeast = 0.05f;  // ... of the track, however long the list

// `view` of `whole` is seen, from `from` on: rows or pixels
inline Thumb thumb(float from, float view, float whole) {
    const float most = whole - view;
    if (most <= 0) return {};
    const float size = std::clamp(view / whole, kLeast, 1.0f);
    return {(1 - size) * std::clamp(from / most, 0.0f, 1.0f), size};
}
// ... and from where on it is once the thumb's middle is brought to `at`, a share of the track
inline float brought(float at, float view, float whole) {
    const Thumb t = thumb(0, view, whole);
    if (t.size <= 0) return 0;
    return std::clamp((at - t.size / 2) / std::max(0.001f, 1 - t.size), 0.0f, 1.0f) * (whole - view);
}

}  // namespace uagfx::scrollbar
