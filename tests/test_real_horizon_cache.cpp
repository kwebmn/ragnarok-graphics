// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 4): the real horizon's strip kept on disk -
// read back whole under its own key, refused under another (an older bake, another K, a neighbour's file changed)
#include <string>
#include <vector>

#include "core/real_horizon_cache.hpp"
#include "core/real_horizon_raster.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::realhz;

namespace {

Strip sample() {
    Strip s;
    begin(s, 64, 8);
    for (size_t k = 0; k < s.land.size(); ++k) s.land[k] = uint8_t(k * 7 % 251), s.light[k] = uint8_t(k * 13 % 241);
    return s;
}

}  // namespace

TEST(real_horizon_cache_round_trip) {
    const Strip s = sample();
    const std::string key = cacheKey(1, 4.0f, 0x1234abcdull, {"geffen 1726102", "gef_fild00 4264222"}, 64, 8);
    const std::string bytes = encode(key, s);
    CHECK(bytes.size() > 16 && bytes.size() < s.land.size() * 2 + 512);
    Strip back;
    CHECK(decode(bytes, key, back));
    CHECK_EQ(back.w, 64);
    CHECK_EQ(back.h, 8);
    CHECK(back.land == s.land);
    CHECK(back.light == s.light);
}

TEST(real_horizon_cache_key_misses) {
    const Strip s = sample();
    const std::string key = cacheKey(1, 4.0f, 7ull, {"geffen 1726102"}, 64, 8);
    const std::string bytes = encode(key, s);
    Strip back;
    CHECK(!decode(bytes, cacheKey(2, 4.0f, 7ull, {"geffen 1726102"}, 64, 8), back));  // another bake
    CHECK(!decode(bytes, cacheKey(1, 3.0f, 7ull, {"geffen 1726102"}, 64, 8), back));  // another K
    CHECK(!decode(bytes, cacheKey(1, 4.0f, 8ull, {"geffen 1726102"}, 64, 8), back));  // another sheet
    CHECK(!decode(bytes, cacheKey(1, 4.0f, 7ull, {"geffen 1726103"}, 64, 8), back));  // a neighbour changed
    CHECK(!decode(bytes, cacheKey(1, 4.0f, 7ull, {"geffen 1726102"}, 128, 8), back));  // another size
    CHECK(!decode("garbage", key, back));
    CHECK(!decode(bytes.substr(0, bytes.size() / 2), key, back));  // cut short
}
