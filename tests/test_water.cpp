#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "core/quad_batch.hpp"
#include "core/water.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// Four TL1 vertices (32 bytes each) as the game's ground renderer fills them for the cell (x, y).
std::vector<uint8_t> cell(int x, int y, uint32_t diffuse = water::kDiffuse) {
    std::vector<uint8_t> v(4 * 32, 0);
    const float u = float(x % 4) * 0.25f, w = float(y % 4) * 0.25f;
    const float uv[4][2] = {{u, w}, {u + 0.25f, w}, {u, w + 0.25f}, {u + 0.25f, w + 0.25f}};
    for (int i = 0; i < 4; ++i) {
        const float xyzw[4] = {100.0f + 20.0f * float(i & 1), 200.0f + 15.0f * float(i >> 1), 0.9f, 0.004f};
        std::memcpy(v.data() + i * 32, xyzw, sizeof xyzw);
        std::memcpy(v.data() + i * 32 + 16, &diffuse, 4);
        const uint32_t specular = 0xFF000000;
        std::memcpy(v.data() + i * 32 + 20, &specular, 4);
        std::memcpy(v.data() + i * 32 + 24, uv[i], sizeof uv[i]);
    }
    return v;
}

}  // namespace

TEST(water_quad_is_every_cell_of_the_grid) {
    for (int x = 0; x < 4; ++x)
        for (int y = 0; y < 4; ++y) CHECK(water::isWaterQuad(cell(x, y).data(), 32, 4, 0, true));
}

TEST(water_quad_wants_the_games_strip_of_four) {
    const std::vector<uint8_t> v = cell(1, 2);
    CHECK(!water::isWaterQuad(v.data(), 32, 4, 0, false));  // a list
    CHECK(!water::isWaterQuad(v.data(), 32, 4, 6, true));   // indexed
    CHECK(!water::isWaterQuad(v.data(), 32, 3, 0, true));
    CHECK(!water::isWaterQuad(v.data(), 24, 4, 0, true));   // no room for the UV
    CHECK(!water::isWaterQuad(nullptr, 32, 4, 0, true));
}

TEST(water_quad_is_not_lava_nor_another_picture) {
    CHECK(!water::isWaterQuad(cell(0, 0, 0xFFFFFFFF).data(), 32, 4, 0, true));  // opaque: lava, or anything else
    CHECK(!water::isWaterQuad(cell(0, 0, 0x90FFFFFE).data(), 32, 4, 0, true));
    std::vector<uint8_t> v = cell(2, 1);
    const float off = 0.3f;  // a UV off the quarter grid: a sprite or a model with alpha 0x90
    std::memcpy(v.data() + 3 * 32 + 24, &off, 4);
    CHECK(!water::isWaterQuad(v.data(), 32, 4, 0, true));
    std::vector<uint8_t> turned = cell(2, 1);  // corners in another order: not the ground renderer's
    std::memcpy(turned.data() + 24, cell(2, 1).data() + 32 + 24, 8);
    std::memcpy(turned.data() + 32 + 24, cell(2, 1).data() + 24, 8);
    CHECK(!water::isWaterQuad(turned.data(), 32, 4, 0, true));
}

TEST(lava_quad_is_an_opaque_cell_in_the_maps_light) {
    // 0.31: lava (water type 4) - the same cells, opaque, every corner in the map's light (one colour).
    CHECK(water::isLavaQuad(cell(0, 0, 0xFFC8A078).data(), 32, 4, 0, true));
    CHECK(water::isLavaQuad(cell(3, 2, 0xFFFFFFFF).data(), 32, 4, 0, true));
    CHECK(!water::isLavaQuad(cell(1, 1).data(), 32, 4, 0, true));               // water
    CHECK(!water::isLavaQuad(cell(1, 1, 0xC0FFFFFF).data(), 32, 4, 0, true));  // not opaque
    std::vector<uint8_t> v = cell(2, 3, 0xFF806040);
    const uint32_t other = 0xFF806041;  // corners of another colour: lit, a model's face
    std::memcpy(v.data() + 2 * 32 + 16, &other, 4);
    CHECK(!water::isLavaQuad(v.data(), 32, 4, 0, true));
    CHECK(!water::isLavaQuad(cell(1, 1, 0xFF808080).data(), 32, 4, 0, false));  // a list
}

TEST(water_waves_as_the_game_lifts_them) {
    // 3.0.4-beta.23 (R-W7A5XC «полоска стала меньше»): uaRO.exe's water rises and falls a cell corner at a time
    // (0x4e59d0): its level plus the sine of (gx + gy - 1) * pitch + phase whole degrees times the waves' height - the
    // own far water flat beside it left a broken line where the two met. The game's sine (FUN_0040ae60, a table filled
    // by 0x40ad90): whole degrees, past +-360 their remainder, below 0 one degree off (its table read a place late)
    const float d = 3.14159265f / 180.0f;
    CHECK(std::fabs(water::gameSin(0)) < 1e-6f && std::fabs(water::gameSin(90) - 1.0f) < 1e-6f);
    CHECK(std::fabs(water::gameSin(450) - 1.0f) < 1e-6f);             // 450 % 360
    CHECK(std::fabs(water::gameSin(-90) - std::sin(-89.0f * d)) < 1e-6f);  // one degree off below 0
    CHECK(std::fabs(water::gameSin(-1)) < 1e-6f);
    CHECK(std::fabs(water::gameSin(-360) - std::sin(1.0f * d)) < 1e-6f);
    // a corner's height: level 43, pitch 50, phase 30, waves 0.6 - the corner (3, 4): (3 + 4 - 1) * 50 + 30 = 330
    CHECK(std::fabs(water::waveAt(3, 4, 50, 30, 43.0f, 0.6f) - (43.0f + 0.6f * std::sin(330.0f * d))) < 1e-5f);
    CHECK(water::waveAt(3, 4, 50, 30, 43.0f, 0.0f) == 43.0f);  // no waves: flat
    // the phase back from the heights of a quad's corners as the game drew them
    for (int phase : {-180, -91, -1, 0, 37, 179}) {
        const int gx[4] = {10, 11, 10, 11}, gy[4] = {20, 20, 21, 21};
        float h[4];
        for (int k = 0; k < 4; ++k) h[k] = water::waveAt(gx[k], gy[k], 50, phase, 43.0f, 0.6f) + 0.0005f;
        CHECK_EQ(water::wavePhaseOf(gx, gy, h, 4, 50, 43.0f, 0.6f), phase);
    }
    // the phase on: its speed a game tick (16 ms), past 180 a turn back (FUN_004e3b80)
    CHECK_EQ(water::phaseAfter(170, 3, 4), -178);
    CHECK_EQ(water::phaseAfter(10, 3, 2), 16);
}


// 3.0.24-beta.44 (the laptop's effects run: the water ~14 ms of a Radeon 610M's frame in Alberta - more than its shader
// alone explains): a water cell's face on the screen, for the log's water line (its draws and how much of the picture
// they cover - over the water seen: drawn more than once)
TEST(water_quad_screen_area) {
    const std::vector<uint8_t> v = cell(3, 5);
    CHECK(std::abs(water::quadArea(v.data(), 32, 4, 0, true) - 300.0f) < 0.01f);  // 20 x 15 pixels
    CHECK_EQ(water::quadArea(v.data(), 32, 3, 0, true), 0.0f);                    // not a quad of four
    CHECK_EQ(water::quadArea(v.data(), 32, 4, 6, false), 0.0f);                   // by index: not the game's
}

// 3.0.24-beta.78 (the owner: «и 7» - gef_fild07 far out: «water: 6065 draws a frame», 7.1 ms): the game's water
// cells gathered as the ground's (core/quad_batch: quads in a row, 6 indices each) are water cells all the same - by
// the first; their face the sum of theirs; a cell drawn alone as before; lava and other batches not water
TEST(water_cells_gathered_are_water) {
    std::vector<uint8_t> v;
    std::vector<uint16_t> idx;
    for (int k = 0; k < 3; ++k) quadbatch::append(v, idx, cell(k, 1).data(), 32);
    CHECK(water::isWaterCells(v.data(), 32, 12, uint32_t(idx.size()), false));
    CHECK(water::isWaterCells(cell(2, 2).data(), 32, 4, 0, true));    // one alone, as before
    CHECK(!water::isWaterCells(cell(2, 2).data(), 32, 4, 0, false));  // not the game's strip
    CHECK(!water::isWaterCells(v.data(), 32, 12, 17, false));         // not a gathering of quads
    std::vector<uint8_t> lava;
    std::vector<uint16_t> lavaIdx;
    for (int k = 0; k < 2; ++k) quadbatch::append(lava, lavaIdx, cell(k, 0, 0xFF808080u).data(), 32);
    CHECK(!water::isWaterCells(lava.data(), 32, 8, uint32_t(lavaIdx.size()), false));
    CHECK(water::isLavaCells(lava.data(), 32, 8, uint32_t(lavaIdx.size()), false));
    const float one = water::quadArea(cell(0, 1).data(), 32, 4, 0, true);
    CHECK(one > 0.0f);
    CHECK(std::fabs(water::cellsArea(v.data(), 32, 12, uint32_t(idx.size()), false) - 3.0f * one) < 1e-3f);
    CHECK(std::fabs(water::cellsArea(cell(0, 1).data(), 32, 4, 0, true) - one) < 1e-3f);
}

// 3.0.24-beta.107 (the owner 30.11: «когда двигаешься то трава мигает» - payon's south bridge: the world in the water
// dropping and coming back from frame to frame as the camera moved): the plane the world is mirrored about is the map's
// still water (its file's level), not the first corner the frame's water was seen at - two corners the waves lift
// apart give one plane; the frame's water far from the file's (another map's, a level the file does not tell) its own
TEST(water_mirror_plane_is_the_maps_still_level) {
    CHECK(water::mirrorPlane(10.9f, true, 10.0f, 1.0f) == 10.0f);
    CHECK(water::mirrorPlane(9.1f, true, 10.0f, 1.0f) == 10.0f);
    CHECK(water::mirrorPlane(11.9f, true, 10.0f, 1.0f) == 10.0f);  // the waves' height and a unit
    CHECK(water::mirrorPlane(-3.5f, true, -3.0f, 0.0f) == -3.0f);  // no waves: still within a unit
    CHECK(water::mirrorPlane(30.0f, true, 10.0f, 1.0f) == 30.0f);   // not the file's water: the corner seen
    CHECK(water::mirrorPlane(10.9f, false, 10.0f, 1.0f) == 10.9f);  // no file: the corner seen
    CHECK(water::mirrorPlane(7.0f, true, 10.0f, -2.5f) == 10.0f);   // a height given below 0: its size
}

// 3.0.25-beta.43 (the desktop check 11.12: drops flying up from steps on prt_fild00's dry road, its ground 9 units over
// its water at 12 - drawn at the level they were given, not hidden under the ground): with the map's file read, a water
// draw's corner far from its level is not its water - nothing noted from that draw (the level, the grass's line); no
// file read yet: the corner as seen
TEST(water_a_corner_far_from_the_files_level_is_not_its_water) {
    CHECK(water::ofMapsWater(12.6f, true, 12.0f, 0.6f));
    CHECK(water::ofMapsWater(11.4f, true, 12.0f, 0.6f));
    CHECK(water::ofMapsWater(13.5f, true, 12.0f, 0.6f));   // the waves' height and a unit
    CHECK(!water::ofMapsWater(3.5f, true, 12.0f, 0.6f));   // the road's height: not the water
    CHECK(!water::ofMapsWater(30.0f, true, 10.0f, 1.0f));
    CHECK(water::ofMapsWater(3.5f, false, 0.0f, 0.0f));    // no file read: the corner seen
    CHECK(water::ofMapsWater(7.0f, true, 10.0f, -2.5f));   // a height given below 0: its size
}

// 3.0.25-beta.43 (the players' reports: 129 of 324 maps' first water noted before the map's file was read - kept till
// the game draws water again, on prt_fild00's dry road none): a level noted, or the highest corner, not the map's water
// once its file is read - the note dropped; the file not read, nothing noted, or both its water: kept
TEST(water_a_note_not_the_maps_water_dropped_once_its_file_is_read) {
    CHECK(water::staleNote(true, 3.5f, 3.5f, true, 12.0f, 0.6f));     // the road's height noted
    CHECK(water::staleNote(true, 12.0f, 3.5f, true, 12.0f, 0.6f));    // the highest corner far
    CHECK(!water::staleNote(true, 12.6f, 11.4f, true, 12.0f, 0.6f));  // the water's own
    CHECK(!water::staleNote(true, 3.5f, 3.5f, false, 0.0f, 0.0f));    // the file not read: kept
    CHECK(!water::staleNote(false, 3.5f, 3.5f, true, 12.0f, 0.6f));   // nothing noted
}

// 3.0.25-beta.11 (the desktop check 9.12: Izlude's sea white under the winter's snow): the living ground's snow none
// under the water - the game's water writes no depth, and the pass saw the sea's floor under it, flat and facing up.
// Its line the grass's (the waves' highest crest and 0.05, up is -y); none known: far below
TEST(water_snow_line_is_the_grass_line) {
    CHECK(water::snowWaterLine(false, 45.0f) >= 1e8f);  // no water on the map yet: none taken away
    CHECK(std::fabs(water::snowWaterLine(true, 44.0f) - 44.05f) < 1e-4f);
    CHECK(std::fabs(water::snowWaterLine(true, -12.0f) - (-11.95f)) < 1e-4f);
}

// 3.0.25-beta.34 (hugel's sea past its edge bare after «Своя земля» was switched, the camera on the open sea): a run of
// the game's cells gathered by the driver has the cells' shape as one cell has - the own water's look ahead for the
// game's water took one cell alone, and since 3.0.24-beta.78 its water comes in runs: the far water waited for a model
TEST(water_a_run_of_cells_has_the_shape_of_cells_as_one_has) {
    CHECK(water::cellsShaped(4, 0));      // one cell: a strip of 4 corners
    CHECK(water::cellsShaped(4, 6));      // a run of one
    CHECK(water::cellsShaped(400, 600));  // a run of 100
    CHECK(!water::cellsShaped(6, 0));     // two triangles of a list
    CHECK(!water::cellsShaped(8, 6));     // not 6 indices a cell
    CHECK(!water::cellsShaped(3, 0));
}
