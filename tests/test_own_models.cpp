#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core/own_models.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"
#include "sample_files.hpp"
#include "several_threads.hpp"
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

namespace {

using Triangle = own_models::Middles::Triangle;
// a map's light with nothing of its ground's
own_models::Light lightFrom(const float to[3], const float ambient[3], const float diffuse[3]) {
    own_models::Light out;
    std::copy(to, to + 3, out.to);
    std::copy(ambient, ambient + 3, out.ambient);
    std::copy(diffuse, diffuse + 3, out.diffuse);
    return out;
}
// the first triangle of the wall standing there (the mesh's vertices; of the first one, a failed check, if none does)
Triangle wallAt(const terrain::Mesh& m, float x) {
    for (const terrain::Batch& b : m.batches) {
        Triangle t{{0, 0, 0}};
        for (uint32_t k = 0; k + 3 <= b.indexCount; k += 3) {
            for (uint32_t c = 0; c < 3; ++c) t.v[c] = b.firstVertex + m.indices[b.firstIndex + k + c];
            if (std::fabs(m.vertices[t.v[0]].pos[0] - x) < 20.0f) return t;
        }
    }
    CHECK(!"no wall there");
    return Triangle{{0, 0, 0}};
}
const float kFull[3] = {1.0f, 1.0f, 1.0f};
// the game's draw of it in these colours, in the factors of that moment
bool drawn(own_models::Learning& l, const terrain::Mesh& m, const Triangle& t, const uint32_t colours[3],
           const float factors[3] = kFull) {
    float corners[3][3];
    for (size_t k = 0; k < 3; ++k) std::copy(m.vertices[t.v[k]].pos, m.vertices[t.v[k]].pos + 3, corners[k]);
    return l.note(corners, colours, factors);
}

}  // namespace

TEST(own_models_learn_the_game_s_colours) {
    // the game's own draws of its models near: a triangle of theirs where one of ours lies gives its corners' colours;
    // the rest by the game's rule (3.0.29-beta.68: a line through those seen before)
    const std::vector<uint8_t> b = testfiles::rsmWall();
    rsm::Model wall;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), wall, error));
    rsw::Model at;
    at.pos[0] = 100.0f, at.pos[2] = 50.0f;
    std::vector<std::string> textures;
    terrain::Mesh m = own_models::place({at}, {&wall}, 200, 200, 10.0f, textures);
    const own_models::Middles middles(m);
    own_models::Learning l;
    l.reset(m, middles);
    CHECK(m.vertices.size() == 4 && m.indices.size() == 6);
    if (m.vertices.size() != 4 || m.indices.size() != 6) return;
    // the game's first triangle of the wall, as it reached the screen and back (a hair off)
    float corners[3][3];
    uint32_t colours[3] = {0xFF102030u, 0xFF405060u, 0xFF708090u};
    for (int k = 0; k < 3; ++k)
        for (int a = 0; a < 3; ++a) corners[k][a] = m.vertices[m.indices[k]].pos[a] + (a == 0 ? 0.04f : -0.03f);
    CHECK(l.note(corners, colours, kFull));
    for (int k = 0; k < 3; ++k) CHECK_EQ(l.colourOf(m.indices[k]), colours[k]);
    CHECK(l.seen() == 1 && l.matched() == 1);
    // 3.0.4-beta.20: the same triangle again - matched, nothing learnt anew (the renderer's record drawn again then;
    // R-35N5QN: matched() grew every picture, and the record was never drawn again)
    const size_t learnt = l.changes();
    CHECK(learnt == 3);
    CHECK(l.note(corners, colours, kFull));
    CHECK(l.matched() == 2 && l.changes() == learnt);
    // one where none of ours lies: not ours
    const float none[3][3] = {{0, 0, 0}, {10, 0, 0}, {0, 0, 10}};
    const uint32_t bright[3] = {0xFFC8C8C8u, 0xFFC8C8C8u, 0xFFC8C8C8u};
    const uint32_t dim[3] = {0xFF505050u, 0xFF505050u, 0xFF505050u};
    CHECK(!l.note(none, bright, kFull));
    // a wall lying on its back (facing up), an upright one and two more never seen: these in the map's light
    rsw::Model lying = at, unseen = at, unseenLying = at;
    lying.pos[0] = 200.0f, lying.rot[0] = 90.0f;
    unseen.pos[0] = 300.0f;
    unseenLying.pos[0] = 400.0f, unseenLying.rot[0] = 90.0f;
    const std::vector<rsw::Model> four = {at, lying, unseen, unseenLying};
    const std::vector<const rsm::Model*> walls(four.size(), &wall);
    m = own_models::place(four, walls, 200, 200, 10.0f, textures);
    const float up = m.vertices[wallAt(m, 200.0f).v[0]].normal[1];  // whichever side it lies on
    const float fromAbove[3] = {0.0f, up < 0.0f ? -1.0f : 1.0f, 0.0f};
    const float ambient[3] = {0.3f, 0.3f, 0.3f}, diffuse[3] = {1.0f, 1.0f, 1.0f};
    m = own_models::place(four, walls, 200, 200, 10.0f, textures, nullptr, {},
                          lightFrom(fromAbove, ambient, diffuse));
    const own_models::Middles more(m);
    const Triangle stands = wallAt(m, 100.0f), lies = wallAt(m, 200.0f);
    l.reset(m, more);
    CHECK(drawn(l, m, lies, bright) && drawn(l, m, stands, dim));
    CHECK_EQ(l.colourOf(lies.v[0]), bright[0]);
    CHECK_EQ(l.colourOf(stands.v[0]), dim[0]);
    CHECK_EQ(l.colourOf(wallAt(m, 300.0f).v[0]), 0xFF4C4C4Cu);
    CHECK_EQ(l.colourOf(wallAt(m, 400.0f).v[0]), 0xFFFFFFFFu);
}

// 3.0.29-beta.68 (Direct3D 11, 1.01: Prontera's east gate a third as bright as the game draws it): the game adds to
// each corner's light that of a cell, 255 at the most - not of the one under it: the model's place counted twice, as
// far again from the map's middle; white past the ground's edges, so whatever stands in its outer half is white
TEST(own_models_in_the_light_of_a_cell_as_far_again_from_the_middle) {
    const std::vector<uint8_t> b = testfiles::rsmWall();
    rsm::Model wall;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), wall, error));
    // five cells by three of 10 units: x from -20 on (the middle of an odd width, two whole cells aside), z from -10 on
    const float toLight[3] = {0.0f, -1.0f, 0.0f};  // straight above: the walls in what is round them alone
    const float ambient[3] = {0.2f, 0.4f, 0.6f}, diffuse[3] = {1.0f, 1.0f, 1.0f};
    own_models::Light light = lightFrom(toLight, ambient, diffuse);
    light.cells.assign(15, 0u);
    light.cells[1 * 5 + 2] = 0x102030u;  // x 0..10, z 0..10
    light.cells[1 * 5 + 3] = 0xC0C0C0u;  // x 10..20
    light.cells[2 * 5 + 0] = 0x000050u;  // x -20..-10, z 10..20
    std::vector<rsw::Model> at(6);
    const float places[6][2] = {{2.5f, 2.5f},  {7.5f, 2.5f},   {-7.5f, 7.5f},
                                {2.5f, 12.5f}, {-12.5f, 2.5f}, {12.5f, 2.5f}};
    for (size_t k = 0; k < at.size(); ++k) {
        at[k].pos[0] = places[k][0], at[k].pos[2] = places[k][1];
        for (float& s : at[k].scale) s = 0.05f;  // well within its cell
    }
    const std::vector<const rsm::Model*> files(at.size(), &wall);
    std::vector<std::string> textures;
    const terrain::Mesh m = own_models::place(at, files, 5, 3, 10.0f, textures, nullptr, {}, light);
    const auto vertexAt = [&](size_t k) {
        for (uint32_t v = 0; v < m.vertices.size(); ++v)
            if (std::hypot(m.vertices[v].pos[0] - places[k][0], m.vertices[v].pos[2] - places[k][1]) < 2.0f) return v;
        CHECK(!"no wall there");
        return 0u;
    };
    const own_models::Middles middles(m);
    own_models::Learning l;
    l.reset(m, middles);
    CHECK_EQ(l.colourOf(vertexAt(0)), 0xFF4386C9u);  // 51 + 16, 102 + 32, 153 + 48
    CHECK_EQ(l.colourOf(vertexAt(1)), 0xFFF3FFFFu);  // 51 + 192; the others over their full
    CHECK_EQ(l.colourOf(vertexAt(2)), 0xFF3366E9u);
    CHECK_EQ(l.colourOf(vertexAt(3)), 0xFFFFFFFFu);  // over the ground, but past its edges as far again
    CHECK_EQ(l.colourOf(vertexAt(4)), 0xFFFFFFFFu);
    CHECK_EQ(l.colourOf(vertexAt(5)), 0xFF336699u);  // x 25: the last cell of an odd width's longer side
    // the game's factors of the moment (Comodo's own darkness) after the sum is cut, in whole numbers
    const float dark[3] = {0.5f, 0.72f, 1.0f};
    const size_t before = l.changes();
    l.setFactors(dark);
    CHECK_EQ(l.colourOf(vertexAt(0)), 0xFF2160C9u);
    CHECK_EQ(l.colourOf(vertexAt(1)), 0xFF79B7FFu);
    CHECK(l.changes() == before + 1);
    l.setFactors(dark);  // the same ones: nothing to send to the card again
    CHECK(l.changes() == before + 1);
    // the next map: its factors stand till they move
    l.reset(m, middles);
    CHECK_EQ(l.colourOf(vertexAt(0)), 0xFF2160C9u);
    // no light told (an airship by itself): white
    const terrain::Mesh alone = own_models::place(at, files, 5, 3, 10.0f, textures);
    for (const terrain::Vertex& v : alone.vertices) CHECK_EQ(v.color, 0xFFFFFFFFu);
}

// a map's darkness that moved (the night): what was learnt in the one before is let go, the rest in the new one
TEST(own_models_learnt_colours_go_with_their_moment) {
    const std::vector<uint8_t> b = testfiles::rsmWall();
    rsm::Model wall;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), wall, error));
    std::vector<rsw::Model> at(2);
    at[1].pos[0] = 100.0f;
    std::vector<std::string> textures;
    const float toLight[3] = {0.0f, -1.0f, 0.0f}, half[3] = {0.5f, 0.5f, 0.5f}, none[3] = {0.0f, 0.0f, 0.0f};
    const terrain::Mesh m = own_models::place(at, {&wall, &wall}, 200, 200, 10.0f, textures, nullptr, {},
                                              lightFrom(toLight, half, none));
    const own_models::Middles middles(m);
    own_models::Learning l;
    l.reset(m, middles);
    const Triangle seen = wallAt(m, 0.0f), other = wallAt(m, 100.0f);
    const uint32_t day[3] = {0xFF7F7F7Fu, 0xFF7F7F7Fu, 0xFF7F7F7Fu}, odd[3] = {0xFF7F7F9Fu, 0xFF7F7F7Fu, 0xFF807F7Fu};
    CHECK(drawn(l, m, seen, day) && l.ruled().corners == 3 && l.ruled().apart == 0 && l.ruled().mean() == 0.0);
    l.setFactors(half);
    CHECK_EQ(l.colourOf(seen.v[0]), 0xFF3F3F3Fu);
    CHECK_EQ(l.colourOf(other.v[0]), 0xFF3F3F3Fu);
    // how far the game's colours are from ours: each corner as it is learnt, once
    l.reset(m, middles), l.setFactors(kFull);
    CHECK(drawn(l, m, seen, odd) && drawn(l, m, seen, odd));
    CHECK(l.ruled().corners == 3 && l.ruled().apart == 1);
    CHECK(std::fabs(l.ruled().mean() - (32.0 / 3.0 + 1.0 / 3.0) / 3.0) < 1e-9);
}

// 3.0.29-beta.69 (1.01.2027, live in Geffen's tower: 410 of 1108 corners 58 of 255 off, the difference of its darkness
// and Geffen's): the game draws its models before its ground, where a picture's factors are told - a map's first ones
// are noted in their own all the same
TEST(own_models_noted_in_the_factors_they_were_drawn_in) {
    const std::vector<uint8_t> b = testfiles::rsmWall();
    rsm::Model wall;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), wall, error));
    std::vector<rsw::Model> at(3);
    at[1].pos[0] = 100.0f, at[2].pos[0] = 200.0f;
    std::vector<std::string> textures;
    const float toLight[3] = {0.0f, -1.0f, 0.0f}, ambient[3] = {0.5f, 0.5f, 0.5f}, none[3] = {0.0f, 0.0f, 0.0f};
    const terrain::Mesh m = own_models::place(at, {&wall, &wall, &wall}, 300, 300, 10.0f, textures, nullptr, {},
                                              lightFrom(toLight, ambient, none));
    const own_models::Middles middles(m);
    own_models::Learning l;
    l.reset(m, middles);
    const Triangle first = wallAt(m, 0.0f), second = wallAt(m, 100.0f), unseen = wallAt(m, 200.0f);
    const float tower[3] = {0.5f, 0.5f, 0.5f}, later[3] = {0.502f, 0.5f, 0.5f}, night[3] = {0.25f, 0.25f, 0.25f};
    const uint32_t dark[3] = {0xFF3F3F3Fu, 0xFF3F3F3Fu, 0xFF3F3F3Fu};
    const uint32_t black[3] = {0xFF1F1F1Fu, 0xFF1F1F1Fu, 0xFF1F1F1Fu};
    CHECK(drawn(l, m, first, dark, tower));
    CHECK(l.ruled().corners == 3 && l.ruled().apart == 0 && l.ruled().mean() == 0.0);
    CHECK_EQ(l.colourOf(unseen.v[0]), 0xFF3F3F3Fu);
    // told at the ground then: the same, what was learnt stands; a hair more in the next picture too
    const size_t changes = l.changes();
    l.setFactors(tower);
    CHECK(drawn(l, m, first, dark, later) && l.changes() == changes);
    CHECK(drawn(l, m, second, dark, later) && l.changes() == changes + 3 && l.ruled().corners == 6);
    // and darker on: nothing of the moment before is left
    CHECK(drawn(l, m, first, black, night) && l.ruled().corners == 9 && l.ruled().mean() == 0.0);
    CHECK_EQ(l.colourOf(second.v[0]), 0xFF1F1F1Fu);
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
    const auto placed = [&](const std::vector<rsw::Model>& models, const float to[3]) {
        const float ambient[3] = {0.2f, 0.4f, 0.6f}, diffuse[3] = {0.4f, 0.2f, 1.0f};  // red, green, blue
        return own_models::place(models, std::vector<const rsm::Model*>(models.size(), &wall), 200, 200, 10.0f,
                                 textures, nullptr, {}, lightFrom(to, ambient, diffuse));
    };
    const float up[3] = {0.0f, -1.0f, 0.0f};
    const terrain::Mesh m = placed({at}, up);
    CHECK(m.vertices.size() == 4);
    if (m.vertices.size() != 4) return;
    const float* n = m.vertices[0].normal;
    own_models::Learning l;
    // the light straight on its face: what is round it and the whole of the light, a channel each (blue past white)
    const float on[3] = {n[0], n[1], n[2]};
    const terrain::Mesh before = placed({at}, on);
    const own_models::Middles middles(before);
    l.reset(before, middles);
    CHECK_EQ(l.colourOf(0), 0xFF9999FFu);
    // from behind: what is round it alone
    const float behind[3] = {-n[0], -n[1], -n[2]};
    CHECK_EQ(placed({at}, behind).vertices[0].color, 0xFF336699u);
    // the game's first models seen: those as it lights them, the rest in the map's light
    rsw::Model other = at;
    other.pos[0] = 300.0f;
    const terrain::Mesh two = placed({at, other}, on);
    const own_models::Middles both(two);
    const uint32_t dark[3] = {0xC0202020u, 0xC0202020u, 0xC0202020u};
    l.reset(two, both);
    CHECK(drawn(l, two, wallAt(two, 100.0f), dark));
    CHECK_EQ(l.colourOf(wallAt(two, 100.0f).v[0]), dark[0]);
    CHECK_EQ(l.colourOf(wallAt(two, 300.0f).v[0]), 0xFF9999FFu);
    // another map: its own light again, nothing of the last one's kept
    l.reset(before, middles);
    CHECK_EQ(l.colourOf(0), 0xFF9999FFu);
}

namespace {

// a model's way turned as the map places it: where its tip goes, less where its root does
void turnedBy(const rsw::Model& at, const float way[3], float out[3]) {
    const rsw::Placing placing(at);
    float root[3] = {0, 0, 0};
    std::copy(way, way + 3, out);
    placing.put(out), placing.put(root);
    float l = 0.0f;
    for (int a = 0; a < 3; ++a) out[a] -= root[a], l += out[a] * out[a];
    for (int a = 0; a < 3; ++a) out[a] /= std::sqrt(l);
}
rsm::Model wallOf(const std::vector<uint8_t>& b) {
    rsm::Model wall;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), wall, error));
    return wall;
}
// the made-up wall's file with one of its numbers changed: its shading, its node's matrix (the first of its nine), its
// scale along x
std::vector<uint8_t> wallFile(int32_t shading, float across, float scale) {
    std::vector<uint8_t> b = testfiles::rsmWall();
    const float mat[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    size_t at = 0;
    while (at + sizeof mat < b.size() && std::memcmp(b.data() + at, mat, sizeof mat)) ++at;
    std::memcpy(b.data() + 10, &shading, 4);
    std::memcpy(b.data() + at, &across, 4);
    std::memcpy(b.data() + at + 76, &scale, 4);  // past the matrix, the offset, the place, the turn and its axis
    return b;
}

}  // namespace

// 3.0.29-beta.67 (Direct3D 11, 1.01, prt_fild08: Prontera's south gate and every second piece of its wall nearly
// black): a house the map mirrors - its corners go round the other way - looks out of its own sides, as the game turns
// it; one its own file mirrors likewise
TEST(own_models_a_mirrored_house_looks_out_of_its_own_sides) {
    const rsm::Model plain = wallOf(testfiles::rsmWall()), turned = wallOf(wallFile(1, -1.0f, 1.0f));
    std::vector<std::string> textures;
    const terrain::Mesh straight = own_models::place({rsw::Model{}}, {&plain}, 200, 200, 10.0f, textures);
    const float out[3] = {straight.vertices[0].normal[0], straight.vertices[0].normal[1],
                          straight.vertices[0].normal[2]};
    CHECK(std::fabs(std::fabs(out[2]) - 1.0f) < 1e-5f);
    for (int k = 0; k < 16; ++k) {
        rsw::Model at;
        at.pos[0] = 100.0f, at.pos[2] = 50.0f;
        for (int a = 0; a < 3; ++a) at.scale[a] = (k >> a) & 1 ? -1.04f : 1.04f;
        at.rot[1] = k & 8 ? 60.0f : 0.0f, at.rot[0] = k & 8 ? 20.0f : 0.0f;
        float its[3];
        turnedBy(at, out, its);
        for (const rsm::Model* file : {&plain, &turned})  // the wall's own mirror: across x, its outer side the same
            for (const terrain::Vertex& v : own_models::place({at}, {file}, 200, 200, 10.0f, textures).vertices)
                for (int a = 0; a < 3; ++a) CHECK(std::fabs(v.normal[a] - its[a]) < 1e-4f);
    }
}

// a corner whose faces look different ways has a vertex for each (the game lights each face's corner by itself); one
// whose faces look the same way one for all
TEST(own_models_a_corner_s_faces_that_look_apart_have_their_own) {
    rsm::Model wall = wallOf(testfiles::rsmWall());
    std::vector<std::string> textures;
    CHECK_EQ(own_models::place({rsw::Model{}}, {&wall}, 200, 200, 10.0f, textures).vertices.size(), size_t(4));
    const float side[3] = {1.0f, 0.0f, 0.0f};
    for (float(&way)[3] : wall.faces[1].out) std::copy(side, side + 3, way);
    const terrain::Mesh m = own_models::place({rsw::Model{}}, {&wall}, 200, 200, 10.0f, textures);
    CHECK_EQ(m.vertices.size(), size_t(6));
    for (size_t k = 0; k < m.indices.size() && m.indices.size() == 6; ++k)
        CHECK(std::fabs(m.vertices[m.indices[k]].normal[0] - (k < 3 ? 0.0f : 1.0f)) < 1e-6f);
}

// a town's wall of pieces in turn mirrored and not (prontera's, 40 units each): one light on all of it
TEST(own_models_a_wall_of_mirrored_pieces_in_one_light) {
    const rsm::Model wall = wallOf(testfiles::rsmWall());
    std::vector<rsw::Model> at(8);
    for (size_t k = 0; k < at.size(); ++k) at[k].pos[0] = float(k) * 4.0f, at[k].scale[0] = k % 2 ? 1.0f : -1.0f;
    const std::vector<const rsm::Model*> files(at.size(), &wall);
    std::vector<std::string> textures;
    const float n = own_models::place(at, files, 200, 200, 10.0f, textures).vertices[0].normal[2];
    const float ambient[3] = {0.3f, 0.3f, 0.3f}, diffuse[3] = {1.0f, 1.0f, 1.0f};
    for (const float side : {1.0f, -1.0f}) {
        const float toLight[3] = {0.0f, -0.8f, 0.6f * side * n};
        const terrain::Mesh m = own_models::place(at, files, 200, 200, 10.0f, textures, nullptr, {},
                                                  lightFrom(toLight, ambient, diffuse));
        CHECK_EQ(m.vertices.size(), size_t(18));  // each two that meet with two corners for both
        for (const terrain::Vertex& v : m.vertices) CHECK_EQ(v.color, side > 0 ? 0xFFE5E5E5u : 0xFF4C4C4Cu);
    }
}

// two pieces of it that meet where the light of one's cell ends: their corners stay apart, each in its own
TEST(own_models_pieces_that_meet_each_in_its_own_light) {
    const rsm::Model wall = wallOf(testfiles::rsmWall());
    std::vector<rsw::Model> at(2);
    at[0].pos[0] = 8.0f, at[1].pos[0] = 12.0f, at[1].scale[0] = -1.0f;  // they meet at x 10
    at[0].pos[2] = at[1].pos[2] = 3.0f;
    own_models::Light light;
    std::fill(light.ambient, light.ambient + 3, 0.2f);
    for (const bool apart : {false, true}) {
        light.cells.assign(100, 0x101010u);  // the first one's from x 14 to 18, the second's from 22 to 26
        if (apart) light.cells[5 * 10 + 7] = 0x202020u;
        std::vector<std::string> textures;
        const terrain::Mesh m =
            own_models::place(at, {&wall, &wall}, 10, 10, 10.0f, textures, nullptr, {}, light);
        CHECK_EQ(m.vertices.size(), size_t(apart ? 8 : 6));
        size_t dim = 0, bright = 0;
        for (const terrain::Vertex& v : m.vertices) dim += v.color == 0xFF434343u, bright += v.color == 0xFF535353u;
        CHECK(dim == (apart ? 4u : 6u) && bright == (apart ? 4u : 0u));
    }
}

// the game's own draws of houses, half of them mirrored, against the rule: none of them off it, and those not seen as
// the game would light them
TEST(own_models_mirrored_houses_by_the_rule_as_the_game_s) {
    const rsm::Model wall = wallOf(testfiles::rsmWall());
    std::vector<rsw::Model> at(64);
    for (size_t k = 0; k < at.size(); ++k) {
        at[k].pos[0] = float(k % 8) * 20.0f, at[k].pos[2] = float(k / 8) * 20.0f;
        at[k].rot[1] = float(k * 45 % 360) + float(k / 8) * 7.0f;
        at[k].scale[k % 3 ? 0 : 2] = k % 2 ? -1.0f : 1.0f;
    }
    std::vector<std::string> textures;
    const float toLight[3] = {-0.48f, -0.6f, 0.64f}, ambient[3] = {0.2f, 0.2f, 0.2f}, diffuse[3] = {0.7f, 0.7f, 0.7f};
    const terrain::Mesh m = own_models::place(at, std::vector<const rsm::Model*>(at.size(), &wall), 200, 200, 10.0f,
                                              textures, nullptr, {}, lightFrom(toLight, ambient, diffuse));
    const own_models::Middles middles(m);
    const rsw::Model still;
    const float out[3] = {0.0f, 0.0f, own_models::place({still}, {&wall}, 1, 1, 10.0f, textures).vertices[0].normal[2]};
    const auto gives = [&](const rsw::Model& one) {
        float its[3];
        turnedBy(one, out, its);
        const float x = its[0] * toLight[0] + its[1] * toLight[1] + its[2] * toLight[2];
        return uint32_t(255.0f * (0.2f + 0.7f * std::max(0.0f, x))) * 0x010101u | 0xFF000000u;
    };
    own_models::Learning l;
    l.reset(m, middles);
    for (size_t k = 0; k < at.size(); ++k) {
        if (k % 4 == 1) continue;  // not seen
        const rsw::Placing placing(at[k]);
        for (const rsm::Face& f : wall.faces) {
            float corners[3][3];
            for (int c = 0; c < 3; ++c) std::copy(f.pos[c], f.pos[c] + 3, corners[c]), placing.put(corners[c]);
            const uint32_t given = gives(at[k]), colours[3] = {given, given, given};
            CHECK(l.note(corners, colours, kFull));
        }
    }
    CHECK(l.ruled().corners > 150 && l.ruled().apart == 0 && l.ruled().mean() < 0.5);
    for (size_t k = 1; k < at.size(); k += 4)
        for (uint32_t v = 0; v < m.vertices.size(); ++v) {
            const float dx = m.vertices[v].pos[0] - at[k].pos[0], dz = m.vertices[v].pos[2] - at[k].pos[2];
            if (dx * dx + dz * dz > 25.0f) continue;
            CHECK(std::abs(int(l.colourOf(v) & 0xFF) - int(gives(at[k]) & 0xFF)) <= 1);
        }
}

// a house its file gives no light (shading 0: cliffs of Juno, 310 of its 2429 models) is white for the game whichever
// way it looks, in the night as dark as all the rest
TEST(own_models_a_house_without_light_is_white) {
    const rsm::Model lit = wallOf(testfiles::rsmWall()), bare = wallOf(wallFile(0, 1.0f, 1.0f));
    CHECK(lit.lit && !bare.lit);
    std::vector<rsw::Model> at(4);
    for (size_t k = 0; k < at.size(); ++k) at[k].pos[0] = float(k) * 20.0f;
    std::vector<std::string> textures;
    const float toLight[3] = {0.0f, -1.0f, 0.0f}, ambient[3] = {0.4f, 0.4f, 0.4f}, diffuse[3] = {1.0f, 1.0f, 1.0f};
    const terrain::Mesh m = own_models::place(at, {&bare, &bare, &lit, &lit}, 200, 200, 10.0f, textures, nullptr, {},
                                              lightFrom(toLight, ambient, diffuse));
    const auto vertexAt = [&](size_t k) {
        for (uint32_t v = 0; v < m.vertices.size(); ++v)
            if (std::fabs(m.vertices[v].pos[0] - at[k].pos[0]) < 5.0f) return v;
        return 0u;
    };
    const own_models::Middles middles(m);
    own_models::Learning l;
    l.reset(m, middles);
    CHECK_EQ(l.colourOf(vertexAt(1)), 0xFFFFFFFFu);
    CHECK_EQ(l.colourOf(vertexAt(3)), 0xFF666666u);  // upright under a light from above: what is round it alone
    const float night[3] = {0.5f, 0.5f, 0.5f};
    l.setFactors(night);
    CHECK_EQ(l.colourOf(vertexAt(1)), 0xFF7F7F7Fu);
    CHECK_EQ(l.colourOf(vertexAt(3)), 0xFF333333u);
}

// 3.0.27-beta.73 (F176): a map's 200 thousand triangles are found by one table made at its change - each of a great
// many, of two on one place the first, none of the map before's
TEST(own_models_find_each_of_a_great_many) {
    const auto some = [](int count, float from) {  // each its own corners, 3 units from the next one
        terrain::Mesh m;
        for (int k = 0; k < count; ++k)
            for (int c = 0; c < 3; ++c) {
                terrain::Vertex v{};
                v.pos[0] = from + float(k % 80) * 3.0f + (c == 1 ? 1.0f : 0.0f);
                v.pos[1] = -float(k / 80 % 20) * 3.0f;
                v.pos[2] = float(k / 1600) * 3.0f - from + (c == 2 ? 1.0f : 0.0f);
                m.vertices.push_back(v);
                m.indices.push_back(uint32_t(m.vertices.size() - 1));
            }
        return m;
    };
    const auto batch = [](terrain::Mesh& m) {  // two of them: the triangles' corners are counted from their batch's
        terrain::Batch b{};
        b.vertexCount = b.indexCount = uint32_t(m.vertices.size() / 6 * 3);
        m.batches.push_back(b);
        b.firstVertex = b.firstIndex = b.vertexCount;
        b.vertexCount = b.indexCount = uint32_t(m.vertices.size()) - b.firstVertex;
        for (uint32_t i = b.firstIndex; i < m.indices.size(); ++i) m.indices[i] -= b.firstVertex;
        m.batches.push_back(b);
    };
    const auto noted = [](own_models::Learning& l, const terrain::Mesh& m, uint32_t k, uint32_t colour) {
        float corners[3][3];
        for (int c = 0; c < 3; ++c) std::copy(m.vertices[k * 3 + c].pos, m.vertices[k * 3 + c].pos + 3, corners[c]);
        const uint32_t colours[3] = {colour, colour, colour};
        return l.note(corners, colours, kFull);
    };
    constexpr uint32_t kMany = 9000;
    terrain::Mesh first = some(int(kMany), -700.0f), second = some(512, 100000.0f);
    // the last thousand over again where the first ones lie
    for (uint32_t v = 0; v < 3000; ++v) first.vertices[(kMany - 1000) * 3 + v] = first.vertices[v];
    batch(first), batch(second);
    const own_models::Middles middles(first), after(second);
    own_models::Learning l;
    l.reset(first, middles);
    uint32_t found = 0, right = 0;
    for (uint32_t k = 0; k < kMany - 1000; ++k) found += noted(l, first, k, 0xFF000000u + k) ? 1u : 0u;
    for (uint32_t k = 0; k < kMany - 1000; ++k) right += l.colourOf(k * 3 + 2) == 0xFF000000u + k ? 1u : 0u;
    CHECK_EQ(found, kMany - 1000);
    CHECK_EQ(right, kMany - 1000);
    CHECK(l.colourOf((kMany - 1000) * 3) != 0xFF000000u);  // the second one there learns nothing
    CHECK(!noted(l, second, 7, 0xFF112233u));              // the next map's: not here yet
    l.reset(second, after);
    CHECK(l.colourOf(3 * 3) != 0xFF000003u);  // learnt on the map before
    CHECK(noted(l, second, 7, 0xFF112233u) && l.colourOf(7 * 3) == 0xFF112233u);
    CHECK(!noted(l, first, 7, 0xFF445566u));
    const terrain::Mesh none;  // a map of no models of ours
    const own_models::Middles empty;
    l.reset(none, empty);
    CHECK(!noted(l, second, 7, 0xFF112233u) && l.seen() == 1 && l.matched() == 0);
    // small tables of many sizes: a row of taken places goes on from the table's last at its first
    uint32_t wrong = 0;
    for (int count = 1; count <= 128; ++count) {
        terrain::Mesh m = some(count, float(count) * 37.0f);
        batch(m);
        const own_models::Middles its(m);
        l.reset(m, its);
        for (uint32_t k = 0; k < uint32_t(count); ++k) wrong += noted(l, m, k, 0xFF000001u + k) ? 0u : 1u;
        for (uint32_t k = 0; k < uint32_t(count); ++k) wrong += l.colourOf(k * 3) == 0xFF000001u + k ? 0u : 1u;
        wrong += noted(l, second, 7, 0xFF112233u) ? 1u : 0u;
    }
    CHECK_EQ(wrong, 0u);
    second.indices[10] = 0x10000000u;  // no such corner: that triangle alone is left out
    const own_models::Middles damaged(second);
    l.reset(second, damaged);
    CHECK(!noted(l, second, 3, 0xFF112233u) && noted(l, second, 4, 0xFF112233u));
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
    size_t pictures = 0;  // each learnt a lot
    turn.noted = kMostNoted, turn.passed = kMostNoted;  // a picture noted its 600
    ++pictures, turn.next(1000 * pictures, 1000 * pictures);
    ++pictures, turn.next(1000 * pictures, 1000 * pictures);  // the clear right after: nothing seen
    CHECK_EQ(turn.from, kMostNoted);
    CHECK_EQ(turn.noted, 0u);
    turn.noted = 250, turn.passed = kMostNoted + 250;  // the rest: the game's last reached
    ++pictures, turn.next(1000 * pictures, 1000 * pictures);
    CHECK_EQ(turn.from, 0u);
    CHECK_EQ(turn.rounds, 1u);
    CHECK_EQ(turn.most, kMostNoted + 250);
}

// 3.0.28-beta.17: a turn that learnt nothing - the next pictures note few, all of them in turn; something new, and
// the full number again
TEST(own_models_noting_slows_once_all_is_learnt) {
    using own_models::kMostNoted;
    using own_models::kQuietNoted;
    own_models::NotingTurn turn;
    size_t changes = 0;
    const uint32_t triangles = 1500;
    const auto picture = [&](size_t learnt) {
        const uint32_t left = triangles - turn.from;
        turn.noted = std::min(turn.limit, left), turn.passed = turn.from + turn.noted;
        changes += learnt;
        const uint32_t noted = turn.noted;
        turn.next(changes, changes);
        return noted;
    };
    CHECK_EQ(picture(900), kMostNoted);
    CHECK_EQ(picture(900), kMostNoted);
    picture(300);  // the turn's end: much learnt
    CHECK_EQ(turn.rounds, 1u);
    CHECK_EQ(turn.limit, kMostNoted);
    for (int n = 0; n < 3; ++n) picture(n == 1 ? 20 : 0);  // 20 of 1500: under one of 64
    CHECK_EQ(turn.rounds, 2u);
    CHECK_EQ(turn.limit, kQuietNoted);
    uint32_t all = 0, most = 0;
    for (int n = 0; n < 40 && turn.rounds == 2; ++n) {
        const uint32_t noted = picture(0);
        all += noted, most = std::max(most, noted);
    }
    CHECK_EQ(all, triangles);  // none left out
    CHECK_EQ(most, kQuietNoted);
    picture(200);  // the camera moved on: new ones
    CHECK_EQ(turn.limit, kMostNoted);
    CHECK_EQ(turn.from, kQuietNoted);  // from where it was
}

// 3.0.28-beta.20: two of the game's triangles on one of ours, each in its own colour, change it for ever - no news:
// quiet all the same; a season's or an hour's new colours, or a new model, and the full number again
TEST(own_models_noting_slows_where_colours_swing) {
    using own_models::kMostNoted;
    using own_models::kQuietNoted;
    own_models::NotingTurn turn;
    size_t changes = 0, fresh = 0;
    const uint32_t triangles = 6000;
    const auto picture = [&](double swings, double news) {
        turn.noted = std::min(turn.limit, triangles - turn.from), turn.passed = turn.from + turn.noted;
        changes += size_t((swings + news) * turn.noted), fresh += size_t(news * turn.noted);
        turn.next(changes, fresh);
    };
    const auto turnsOf = [&](uint32_t n, double swings, double news) {
        for (const uint32_t till = turn.rounds + n; turn.rounds < till;) picture(swings, news);
    };
    turnsOf(1, 0.4, 1.0);  // the map's first turn: all new
    CHECK_EQ(turn.limit, kMostNoted);
    turnsOf(2, 0.4, 0.0);
    CHECK_EQ(turn.limit, kQuietNoted);
    turnsOf(3, 0.4, 0.0);
    CHECK_EQ(turn.limit, kQuietNoted);  // and stays so
    for (int n = 0; n < 8; ++n) picture(3.0, 0.0);  // the colours of all change
    CHECK_EQ(turn.limit, kMostNoted);
    turnsOf(3, 0.4, 0.0);
    CHECK_EQ(turn.limit, kQuietNoted);
    for (int n = 0; n < 8; ++n) picture(0.4, 0.5);  // the camera on new models
    CHECK_EQ(turn.limit, kMostNoted);
    turnsOf(4, 0.4, 0.3);  // walking on, new ones all the time
    CHECK_EQ(turn.limit, kMostNoted);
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

// 3.0.29-beta.46: a town's models placed by several threads, so many chunks each - the very same mesh, its triangles'
// sides and its pictures' names
TEST(own_models_the_very_same_by_several_threads) {
    const std::vector<uint8_t> b = testfiles::rsmWall();
    rsm::Model wall, other, bare;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), wall, error));
    other = bare = wall;
    other.textures = {"Roof.bmp", "WALL.BMP", "never.bmp"};  // the second the first model's, one no face names
    for (size_t f = 0; f < other.faces.size(); ++f)
        other.faces[f].texture = int(f % 2), other.faces[f].twoSided = f % 2 != 0;
    for (rsm::Face& f : bare.faces) f.texture = 7;  // no such picture of its own: nothing of it is drawn
    std::vector<rsw::Model> at(6000);
    std::vector<const rsm::Model*> files;
    for (size_t k = 0; k < at.size(); ++k) {
        rsw::Model& m = at[k];
        m.pos[0] = float(int(k * 37 % 2000) - 1000), m.pos[2] = float(int(k * 91 % 1600) - 800);
        m.pos[1] = -float(k % 13);
        m.rot[k % 3] = float(k % 360);
        m.scale[0] = k % 5 ? 1.0f : -1.0f;
        files.push_back(k % 11 == 3 ? nullptr : k % 11 == 5 ? &bare : k % 2 ? &wall : &other);
    }
    std::vector<std::string> names;
    std::vector<uint8_t> sides;
    own_models::Light light;  // 3.0.29-beta.68: each corner's of its own cell
    std::fill(light.ambient, light.ambient + 3, 0.1f), std::fill(light.diffuse, light.diffuse + 3, 0.5f);
    for (uint32_t i = 0; i < 200 * 160; ++i) light.cells.push_back(i * 7919u & 0x7F7F7Fu);
    const terrain::Mesh one = own_models::place(at, files, 200, 160, 10.0f, names, &sides, {}, light);
    CHECK(names.size() == 2 && names[0] == "Roof.bmp" && names[1] == "WALL.BMP");
    CHECK(one.chunks.size() > 100 && sides.size() == one.indices.size() / 3);
    int rounds = 0;
    for (const parallel::For& run : {backwards(&rounds), parallel::For(hostPool(4))}) {
        std::vector<std::string> itsNames;
        std::vector<uint8_t> itsSides(5, 1);
        CHECK(sameMesh(own_models::place(at, files, 200, 160, 10.0f, itsNames, &itsSides, run, light), one));
        CHECK(itsNames == names && itsSides == sides);
    }
    CHECK_EQ(rounds, 1);
}
