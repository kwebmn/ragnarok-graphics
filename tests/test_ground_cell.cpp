// 3.0.28-beta.21 (core/ground_cell): a cell of the game's ground by ours - checked to the bit against uaRO.exe's own
// FUN_004E5E20 run beside it by an emulator (20 000 cells, 28.12); here the same rules kept
#include <cstdint>
#include <cstring>
#include <vector>

#include "core/config.hpp"
#include "core/exe_hot.hpp"
#include "core/ground_cell.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;
using groundcell::Seen;

namespace {
const float kAhead[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 100};  // the eye 100 before the origin

std::vector<uint8_t> faceAt(float x, float y, uint32_t colour, uint32_t raw) {
    std::vector<uint8_t> face(groundcell::kFaceBytes, 0);
    for (uint32_t c = 0; c < 4; ++c) {
        const float p[3] = {x + float(c & 1) * 10.0f, y + float(c >> 1) * 10.0f, 0.0f};
        const float uv[4] = {float(c), 10.0f + float(c), 20.0f + float(c), 30.0f + float(c)};
        std::memcpy(&face[c * 0x20], p, 12);
        std::memcpy(&face[c * 0x20 + 0x0C], &colour, 4);
        std::memcpy(&face[c * 0x20 + 0x10], uv, 16);
    }
    std::memcpy(&face[groundcell::kRawColour], &raw, 4);
    return face;
}

groundcell::View view() {
    groundcell::View v;
    v.f0 = v.f1 = 500.0f, v.cx = 400, v.cy = 300, v.nearZ = 10.0f, v.k = exehot::depthScale(10.0f, 1500.0f);
    v.width = 800, v.height = 600;
    return v;
}
}  // namespace

TEST(ground_cell_off_the_screen_is_left_there) {
    uint32_t out[32];
    const auto seen = [&](float x, float y, bool cull) {
        return groundcell::workOut(view(), faceAt(x, y, 0, 0).data(), kAhead, cull, out);
    };
    CHECK(seen(0, 0, true) == Seen::Drawn);
    CHECK(seen(80, 0, true) == Seen::Off);   // its left edge on the screen's right one
    CHECK(seen(79, 0, true) == Seen::Drawn);
    CHECK(seen(-91, 0, true) == Seen::Off);
    CHECK(seen(-90, 0, true) == Seen::Drawn);  // its right edge at 0
    CHECK(seen(0, 60, true) == Seen::Off);
    CHECK(seen(0, -71, true) == Seen::Off);
    CHECK(seen(80, 0, false) == Seen::Drawn);  // not asked to look
}

TEST(ground_cell_colours_and_places) {
    uint32_t out[32], light[32], both[40];
    groundcell::View v = view();
    v.light[0] = 0.5f, v.light[1] = 0.25f, v.light[2] = 1.0f;
    const auto face = faceAt(0, 0, 0xC0FF8041u, 0), raw = faceAt(0, 0, 0xC0FF8041u, 1);
    CHECK(groundcell::workOut(v, face.data(), kAhead, true, out) == Seen::Drawn);
    CHECK_EQ(out[4], 0xC07F2041u);  // each channel by its light, cut; the alpha its own
    CHECK_EQ(out[5], 0xFF000000u);
    const float p[3] = {10.0f, 10.0f, 0.0f};
    float place[4], uv[2];
    exehot::project(v.f0, v.f1, v.cx, v.cy, v.nearZ, v.k, p, kAhead, place);
    CHECK(std::memcmp(out + 24, place, 16) == 0);
    groundcell::withLight(out, face.data(), light);
    std::memcpy(uv, light + 30, 8);
    CHECK(uv[0] == 23.0f && uv[1] == 33.0f && std::memcmp(light, out, 24) == 0);
    groundcell::withBoth(out, face.data(), both);
    std::memcpy(uv, both + 38, 8);
    CHECK(uv[0] == 23.0f && uv[1] == 33.0f && std::memcmp(both + 30, out + 24, 32) == 0);
    CHECK(groundcell::workOut(v, raw.data(), kAhead, true, out) == Seen::Drawn);
    CHECK_EQ(out[4], 0x80FF8041u);  // a cell with its own colour, half seen through
    v.always = true;
    CHECK(groundcell::workOut(v, raw.data(), kAhead, true, out) == Seen::Drawn);
    CHECK_EQ(out[4], 0xC07F2041u);
}

TEST(ground_cell_odd_numbers_are_the_games_own) {
    uint32_t out[32];
    const float onTheEye[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};  // no depth: nothing to divide by
    CHECK(groundcell::workOut(view(), faceAt(0, 0, 0, 0).data(), onTheEye, true, out) == Seen::Odd);
}

TEST(config_frames_fast_cells_on_by_default) {
    CHECK(parseConfig("").fastCells);
    CHECK(!parseConfig("[frames]\nfast_cells = 0\n").fastCells);
    const settings::IniSetting* row = settings::findSetting("frames.fast_cells");
    CHECK(row && settings::tokenOf(*row, parseConfig("")) == "1");
    CHECK(appliesNow("frames.fast_cells"));
    CHECK(!liveUpdate(parseConfig(""), parseConfig("[frames]\nfast_cells = 0\n")).next.fastCells);
}
