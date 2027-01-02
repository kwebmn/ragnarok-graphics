#pragma once
#include <array>

#include "core/exp_digits.hpp"

// The experience digits' glyphs for the tests (core/exp_digits, core/exp_sheet): as large as the client's file has them
// (이팩트\숫자.spr), each digit a stand-in - a white box with a black rim - and the signs of ours
namespace expglyphs {

inline std::array<uagfx::spritefile::Image, uagfx::expdigits::kGlyphs> images() {
    namespace digits = uagfx::expdigits;
    std::array<uagfx::spritefile::Image, digits::kGlyphs> all;
    for (int g = 0; g < digits::kGlyphs; ++g) {
        uagfx::spritefile::Image& i = all[size_t(g)];
        if (g >= digits::kPlus) {
            i = digits::sign(g);
            continue;
        }
        i.w = g == 0 || g == 2 ? 8 : g == 1 ? 6 : 10, i.h = g < 3 ? 11 : 13;
        i.argb.assign(size_t(i.w) * size_t(i.h), 0xFF000000u);
        for (int y = 1; y < i.h - 1; ++y)
            for (int x = 1; x < i.w - 1; ++x) i.argb[size_t(y) * size_t(i.w) + size_t(x)] = 0xFFFFFFFFu;
    }
    return all;
}

inline uagfx::expdigits::Dots dots() {
    uagfx::expdigits::Dots d{};
    const auto all = images();
    for (size_t g = 0; g < all.size(); ++g) d[g] = {all[g].w, all[g].h};
    return d;
}

}  // namespace expglyphs
