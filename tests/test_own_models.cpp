#include <cmath>
#include <string>
#include <vector>

#include "core/own_models.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"
#include "sample_files.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.4-beta.14 (the user chose «Дома и деревья вдали»): the map's models placed as the game places them, in chunks for
// the renderer to draw past the game's far plane
TEST(own_models_stand_where_the_map_puts_them) {
    const std::vector<uint8_t> b = testfiles::rsmWall();
    rsm::Model wall;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), wall, error));
    rsw::Model at;
    at.file = "wall.rsm";
    at.pos[0] = 100.0f, at.pos[1] = -3.0f, at.pos[2] = 50.0f;
    at.rot[1] = 90.0f;  // turned about the up axis: its x along the map's z
    std::vector<std::string> textures;
    const terrain::Mesh m = own_models::place({at}, {&wall}, 200, 200, 10.0f, textures);
    CHECK(textures.size() == 1 && textures[0] == "wall.bmp");
    CHECK_EQ(m.chunks.size(), size_t(1));
    CHECK_EQ(m.indices.size(), size_t(6));
    if (m.chunks.empty()) return;
    const terrain::Chunk& c = m.chunks[0];
    // the wall's x -2..2 now along z about 50, at x 100, from its place's height (-3) up to -9
    CHECK(std::fabs(c.lo[0] - 100.0f) < 1e-4f && std::fabs(c.hi[0] - 100.0f) < 1e-4f);
    CHECK(std::fabs(c.lo[2] - 48.0f) < 1e-4f && std::fabs(c.hi[2] - 52.0f) < 1e-4f);
    CHECK(std::fabs(c.hi[1] + 3.0f) < 1e-4f && std::fabs(c.lo[1] + 9.0f) < 1e-4f);
    // its faces' normals across the wall (along x), unit
    for (const terrain::Vertex& v : m.vertices) CHECK(std::fabs(std::fabs(v.normal[0]) - 1.0f) < 1e-4f);
    // its texture's coordinates kept, the batch its texture's
    CHECK(m.batches.size() == 1 && m.batches[0].texture == 0);
    // the corners the two faces share are one vertex each: 4, not 6 (each projected once a picture)
    CHECK_EQ(m.vertices.size(), size_t(4));
}

// 3.0.27-beta.58 (F121; core/ground_steps: what closes a step without a wall): a face's front alone is there for the
// game - a wall seen from behind closes nothing (alberta 182,90: two houses' backs, 68 % of the looks go through)
TEST(own_models_tell_from_which_side_a_face_is_seen) {
    const std::vector<uint8_t> b = testfiles::rsmWall();
    rsm::Model wall;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), wall, error));
    CHECK_EQ(wall.faces.size(), size_t(2));
    if (wall.faces.size() != 2) return;
    wall.faces[0].twoSided = true, wall.faces[1].twoSided = false;
    rsw::Model at[2];
    at[0].pos[0] = 100.0f, at[0].pos[2] = 50.0f;
    at[1].pos[0] = -300.0f, at[1].scale[0] = -1.0f;  // mirrored: its corners the other way round; another chunk
    std::vector<std::string> textures;
    std::vector<uint8_t> sides(3, 9);
    const terrain::Mesh m = own_models::place({at[0], at[1]}, {&wall, &wall}, 200, 200, 10.0f, textures, &sides);
    CHECK_EQ(m.indices.size(), size_t(12));
    CHECK_EQ(sides.size(), size_t(4));  // a triangle's, in the indices' order
    if (sides.size() != 4) return;
    const size_t mirrored = m.vertices[m.batches[0].firstVertex].pos[0] < 0 ? 0 : 2, plain = 2 - mirrored;
    CHECK_EQ(int(sides[plain]), int(own_models::kBothSides));
    CHECK_EQ(int(sides[plain + 1]), int(own_models::kFront));
    CHECK_EQ(int(sides[mirrored]), int(own_models::kBothSides));
    CHECK_EQ(int(sides[mirrored + 1]), int(own_models::kFrontMirrored));
}

TEST(own_models_leave_out_what_is_not_read) {
    rsw::Model at;
    std::vector<std::string> textures;
    const terrain::Mesh m = own_models::place({at}, {nullptr}, 200, 200, 10.0f, textures);
    CHECK(m.chunks.empty() && textures.empty());
}

TEST(own_models_learn_the_game_s_colours) {
    // the game's own draws of its models near: a triangle of theirs where one of ours lies gives its corners' colours;
    // the rest lit as the game lights those seen, by how much they face the map's light
    const std::vector<uint8_t> b = testfiles::rsmWall();
    rsm::Model wall;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), wall, error));
    rsw::Model at;
    at.pos[0] = 100.0f, at.pos[2] = 50.0f;
    std::vector<std::string> textures;
    const terrain::Mesh m = own_models::place({at}, {&wall}, 200, 200, 10.0f, textures);
    const float toLight[3] = {0.0f, -1.0f, 0.0f};  // straight above
    own_models::Learning l;
    const float ambient[3] = {0.3f, 0.3f, 0.3f}, diffuse[3] = {1.0f, 1.0f, 1.0f};
    l.reset(m, toLight, ambient, diffuse);
    CHECK(m.vertices.size() == 4 && m.indices.size() == 6);
    if (m.vertices.size() != 4 || m.indices.size() != 6) return;
    // the game's first triangle of the wall, as it reached the screen and back (a hair off)
    float corners[3][3];
    uint32_t colours[3] = {0xFF102030u, 0xFF405060u, 0xFF708090u};
    for (int k = 0; k < 3; ++k)
        for (int a = 0; a < 3; ++a) corners[k][a] = m.vertices[m.indices[k]].pos[a] + (a == 0 ? 0.04f : -0.03f);
    CHECK(l.note(corners, colours));
    for (int k = 0; k < 3; ++k) CHECK_EQ(l.colourOf(m.indices[k]), colours[k]);
    CHECK(l.seen() == 1 && l.matched() == 1);
    // 3.0.4-beta.20: the same triangle again - matched, nothing learnt anew (the renderer's record drawn again then;
    // R-35N5QN: matched() grew every picture, and the record was never drawn again)
    const size_t learnt = l.changes();
    CHECK(learnt == 3);
    CHECK(l.note(corners, colours));
    CHECK(l.matched() == 2 && l.changes() == learnt);
    // one where none of ours lies: not ours, yet lit as the map lights - a flat face (facing up) bright, an upright
    // one dim
    float flat[3][3] = {{0, 0, 0}, {10, 0, 0}, {0, 0, 10}}, upright[3][3] = {{0, 0, 0}, {10, 0, 0}, {0, -10, 0}};
    const uint32_t bright[3] = {0xFFC8C8C8u, 0xFFC8C8C8u, 0xFFC8C8C8u};
    const uint32_t dim[3] = {0xFF505050u, 0xFF505050u, 0xFF505050u};
    for (int i = 0; i < 20; ++i) {
        CHECK(!l.note(flat, bright));
        CHECK(!l.note(upright, dim));
    }
    l.fit();
    // the wall's second triangle's own corner (upright, never seen): as the game lit the upright ones
    uint32_t unseen = 0;
    for (int k = 3; k < 6; ++k)
        if (m.indices[k] != m.indices[0] && m.indices[k] != m.indices[1] && m.indices[k] != m.indices[2])
            unseen = m.indices[k];
    const uint32_t c = l.colourOf(unseen);
    CHECK(std::abs(int(c & 0xFF) - 0x50) <= 2);
}

// 3.0.27-beta.69 (TestHD 26.12, mjolnir_07 215,370 N): ours are drawn before the game has drawn any model of its own on
// the map - in the map's light by its file till one is seen, not all white
TEST(own_models_in_the_maps_light_before_the_games_first) {
    const std::vector<uint8_t> b = testfiles::rsmWall();
    rsm::Model wall;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), wall, error));
    rsw::Model at;
    at.pos[0] = 100.0f, at.pos[2] = 50.0f;
    std::vector<std::string> textures;
    const terrain::Mesh m = own_models::place({at}, {&wall}, 200, 200, 10.0f, textures);
    CHECK(m.vertices.size() == 4);
    if (m.vertices.size() != 4) return;
    const float* n = m.vertices[0].normal;
    const float ambient[3] = {0.2f, 0.4f, 0.6f}, diffuse[3] = {0.4f, 0.2f, 1.0f};  // red, green, blue
    own_models::Learning l;
    // the light straight on its face: what is round it and the whole of the light, a channel each (blue past white)
    const float on[3] = {n[0], n[1], n[2]};
    l.reset(m, on, ambient, diffuse);
    l.fit();
    CHECK_EQ(l.colourOf(0), 0xFF9999FFu);
    // from behind: what is round it alone
    const float behind[3] = {-n[0], -n[1], -n[2]};
    l.reset(m, behind, ambient, diffuse);
    l.fit();
    CHECK_EQ(l.colourOf(0), 0xFF336699u);
    // the game's first models seen: as it lights them, whatever the map's file says - here from under them, and those
    // lit seen through (a floor, the same from below, a wall as ours)
    const float up[3] = {0, -1, 0};
    const float seen[3][3][3] = {
        {{0, 0, 0}, {10, 0, 0}, {0, 0, 10}}, {{0, 0, 0}, {0, 0, 10}, {10, 0, 0}}, {{0, 0, 0}, {10, 0, 0}, {0, 10, 0}}};
    const uint32_t dark[3] = {0xC0202020u, 0xC0202020u, 0xC0202020u}, lit[3] = {0x80E0E0E0u, 0x80E0E0E0u, 0x80E0E0E0u};
    l.reset(m, up, ambient, diffuse);
    CHECK(!l.note(seen[0], dark) && !l.note(seen[1], lit) && !l.note(seen[2], dark));
    l.fit();
    CHECK_EQ(l.colourOf(0), 0xC0202020u);
    // another map: its own light again, nothing of the last one's kept
    l.reset(m, behind, ambient, diffuse);
    l.fit();
    CHECK_EQ(l.colourOf(0), 0xFF336699u);
    l.reset(m, up, ambient, diffuse);
    CHECK(!l.note(seen[0], dark) && !l.note(seen[1], lit) && !l.note(seen[2], dark));
    l.fit();
    l.reset(m, on, ambient, diffuse);
    CHECK_EQ(l.colourOf(0), 0xFF9999FFu);
}

TEST(own_models_note_the_game_s_triangles_in_turn) {
    // 3.0.4-beta.33 (R-5ZC9JX, a minute still in prontera: «noted 360600, 0 (0 %) where ours lie»): at most
    // kMostNoted of the game's model triangles a picture, the same first ones every picture while the camera stood -
    // none of them ours, nothing learnt. Now in turn: the next picture from where this one stopped, from the first
    // again once this one reached the game's last
    using own_models::kMostNoted;
    CHECK_EQ(own_models::nextNotedFrom(0, kMostNoted), kMostNoted);  // on to the next ones
    CHECK_EQ(own_models::nextNotedFrom(3 * kMostNoted, kMostNoted), 4 * kMostNoted);
    CHECK_EQ(own_models::nextNotedFrom(4 * kMostNoted, 250), 0u);  // the last reached: the first again
    CHECK_EQ(own_models::nextNotedFrom(9 * kMostNoted, 0), 0u);    // fewer this picture: the first
}

TEST(own_models_keep_their_turn_over_the_pictures) {
    // 3.0.4-beta.34 (R-37HNEB: beta.33's turn never moved - «noted 360600», 600 every picture): the renderer starts a
    // picture at the present and again at the game's clear right after it; the second, with none of the game's model
    // triangles seen, put the turn back to the first. A picture that saw none leaves it as it was
    using own_models::kMostNoted;
    own_models::NotingTurn turn;
    turn.noted = kMostNoted, turn.passed = kMostNoted;  // a picture noted its 600
    turn.next();
    turn.next();  // the clear right after: nothing seen
    CHECK_EQ(turn.from, kMostNoted);
    CHECK_EQ(turn.noted, 0u);
    turn.noted = 250, turn.passed = kMostNoted + 250;  // the rest: the game's last reached
    turn.next();
    CHECK_EQ(turn.from, 0u);
    CHECK_EQ(turn.rounds, 1u);
    CHECK_EQ(turn.most, kMostNoted + 250);
}

// 3.0.24-beta.77 (the owner: «делать» - the far models kept on the card): a leaf vertex's shade (trees::shadeAt's
// tint) packed once, 10 bits a channel by 512, its colour shaded by it as drawOwnModels shaded it - each channel
// times the tint, kept to 255, rounded; the alpha kept; no shade (0) leaves the colour as it is
TEST(own_models_a_leafs_shade_packed) {
    const float none[3] = {1.0f, 1.0f, 1.0f};
    const uint32_t same = own_models::packShade(none);
    CHECK(same != 0u);
    for (const uint32_t c : {0x00000000u, 0x80C86432u, 0xFFFFFFFFu, 0x7F010203u})
        CHECK_EQ(own_models::shaded(c, same), c);
    CHECK_EQ(own_models::shaded(0x80C86432u, 0u), 0x80C86432u);  // not a leaf's
    const float tint[3] = {0.9f, 1.1f, 0.85f};
    const uint32_t packed = own_models::packShade(tint);
    const uint32_t colour = 0x80C86432u;  // a 0x80, r 0xC8, g 0x64, b 0x32
    const uint32_t out = own_models::shaded(colour, packed);
    CHECK_EQ(out >> 24, 0x80u);
    const int want[3] = {int(200 * 0.9f + 0.5f), int(100 * 1.1f + 0.5f), int(50 * 0.85f + 0.5f)};
    const int got[3] = {int((out >> 16) & 0xFF), int((out >> 8) & 0xFF), int(out & 0xFF)};
    for (int n = 0; n < 3; ++n) CHECK(std::abs(got[n] - want[n]) <= 1);
    const float bright[3] = {1.2f, 1.2f, 1.2f};
    CHECK_EQ(own_models::shaded(0xFFFFFFFFu, own_models::packShade(bright)), 0xFFFFFFFFu);  // kept to 255
}
