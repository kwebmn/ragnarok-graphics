#include "core/ground_cell.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/exe_hot.hpp"

namespace uagfx::groundcell {
namespace {

// A colour's channel by its light as the game cuts it (__ftol, the lowest byte kept)
uint32_t lit(uint32_t channel, float light) { return uint32_t(int32_t(double(channel) * double(light))) & 0xFFu; }

}  // namespace

Seen workOut(const View& view, const uint8_t* face, const float matrix[12], bool cull, uint32_t out[32]) {
    float at[12], shown[32];
    for (int c = 0; c < 4; ++c) std::memcpy(at + 3 * c, face + kCorner * uint32_t(c), 12);
    exehot::projectMany(view.f0, view.f1, view.cx, view.cy, view.nearZ, view.k, at, matrix, shown, 4);
    float least[2] = {shown[0], shown[1]}, most[2] = {shown[0], shown[1]}, sum = 0.0f;
    for (int c = 0; c < 4; ++c) {
        const float* v = shown + 8 * c;
        for (int a = 0; a < 2; ++a) least[a] = std::min(least[a], v[a]), most[a] = std::max(most[a], v[a]);
        sum += (v[0] - v[0]) + (v[1] - v[1]);  // 0 while all are numbers
    }
    if (sum != 0.0f) return Seen::Odd;  // a corner on the eye's own plane: infinite, or no number
    if (cull && (float(view.width) <= least[0] || most[0] < 0.0f || float(view.height) <= least[1] || most[1] < 0.0f))
        return Seen::Off;
    uint32_t raw = 0;
    std::memcpy(&raw, face + kRawColour, 4);
    const bool asIs = raw && !view.always;
    const float* l = view.light;
    const bool day = l[0] == 1.0f && l[1] == 1.0f && l[2] == 1.0f;
    if (!asIs && !day)
        for (int a = 0; a < 3; ++a)
            if (!(std::fabs(l[a]) < 1e6f)) return Seen::Odd;
    for (int c = 0; c < 4; ++c) {
        const uint8_t* from = face + kCorner * uint32_t(c);
        uint32_t* to = out + 8 * c;
        std::memcpy(to, shown + 8 * c, 16);
        uint32_t colour = 0;
        std::memcpy(&colour, from + 0x0C, 4);
        if (asIs)
            colour = (colour & 0x00FFFFFFu) | 0x80000000u;
        else if (!day)
            colour = (colour & 0xFF000000u) | (lit((colour >> 16) & 0xFFu, l[0]) << 16) |
                     (lit((colour >> 8) & 0xFFu, l[1]) << 8) | lit(colour & 0xFFu, l[2]);
        to[4] = colour;
        to[5] = 0xFF000000u;
        std::memcpy(to + 6, from + 0x10, 8);
    }
    return Seen::Drawn;
}

void withLight(const uint32_t in[32], const uint8_t* face, uint32_t out[32]) {
    std::memcpy(out, in, 128);
    for (uint32_t c = 0; c < 4; ++c) std::memcpy(out + 8 * c + 6, face + kCorner * c + 0x18, 8);
}

void withBoth(const uint32_t in[32], const uint8_t* face, uint32_t out[40]) {
    for (uint32_t c = 0; c < 4; ++c) {
        std::memcpy(out + 10 * c, in + 8 * c, 32);
        std::memcpy(out + 10 * c + 8, face + kCorner * c + 0x18, 8);
    }
}

}  // namespace uagfx::groundcell
