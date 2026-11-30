// 3.0.24-beta.59 (the owner on beta.58: «смотрится квадратно»; R-GARWWB, R-3G7PXB): the far land's textures - each
// picture kept small (kTexSide square and its levels) with its see-through (the magenta key, a TGA's alpha), sampled
// by the strip's texels so the far land shows its pictures, not one colour a face, and leaves are leaves
#include <cstdint>
#include <vector>

#include "core/real_horizon_texture.hpp"
#include "test.hpp"

using namespace uagfx::realhz;

TEST(real_horizon_texture_levels_and_key) {
    // 64 x 64: the left half red, the right half the game's magenta (see-through)
    std::vector<uint32_t> argb(64 * 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) argb[size_t(y) * 64 + size_t(x)] = x < 32 ? 0xFFC03020u : 0xFFFF00FFu;
    FarTexture t;
    CHECK(farTextureOf(argb, 64, 64, false, t));
    CHECK_EQ(t.levels.size(), size_t(6));  // 32, 16, 8, 4, 2, 1
    CHECK(t.cut);
    float c[4];
    sample(t, 0, 0.1f, 0.5f, c);
    CHECK(c[3] > 0.99f && c[0] > 0.5f && c[1] < 0.05f);  // red, linear (0.75 squared)
    sample(t, 0, 0.9f, 0.5f, c);
    CHECK(c[3] < 0.01f);  // the key: see-through
    sample(t, 5, 0.5f, 0.5f, c);  // the last level: half covered, its colour the red's alone (no magenta in it)
    CHECK(c[3] > 0.45f && c[3] < 0.55f && c[0] > 0.5f && c[2] < 0.05f);
    CHECK(t.mean[0] > 0.5f && t.mean[2] < 0.05f);
    sample(t, 0, 1.1f, 0.5f, c);  // wrapped
    CHECK(c[3] > 0.99f);
}

TEST(real_horizon_texture_small_and_alpha) {
    std::vector<uint32_t> argb = {0x00FFFFFFu, 0xFF00FF00u, 0xFF00FF00u, 0x00FFFFFFu};  // 2 x 2, TGA alpha
    FarTexture t;
    CHECK(farTextureOf(argb, 2, 2, true, t));
    float c[4];
    sample(t, 0, 0.75f, 0.25f, c);
    CHECK(c[3] > 0.99f && c[1] > 0.99f);
    sample(t, 0, 0.25f, 0.25f, c);
    CHECK(c[3] < 0.01f);
    CHECK(!farTextureOf({}, 0, 0, false, t));
}

// 3.0.24-beta.102 (the desktop check 30.11: magenta squares on a far tower over geffen's north - the far landmarks'
// pictures keyed by 0xFF00FF exactly; the game's (and full_colour::keyMagenta's) all but magenta too): the same key
TEST(real_horizon_texture_near_magenta_cut) {
    std::vector<uint32_t> argb(16 * 16, 0xFFFE01FEu);  // all but magenta, as the game's flags' pictures have it
    FarTexture t;
    CHECK(farTextureOf(argb, 16, 16, false, t));
    CHECK(t.cut);
    CHECK_EQ(int(t.levels[0][3]), 0);  // its alpha: cut
    std::vector<uint32_t> pink(16 * 16, 0xFFF080F0u);  // a pink that is no key
    FarTexture p;
    CHECK(farTextureOf(pink, 16, 16, false, p) && !p.cut);
}
