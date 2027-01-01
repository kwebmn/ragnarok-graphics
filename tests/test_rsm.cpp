#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "core/rsm.hpp"
#include "sample_files.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(rsm_parts_stand_on_the_ground) {
    const std::vector<uint8_t> b = testfiles::rsm();
    rsm::Model m;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), m, error));
    CHECK(m.parts.size() == 2);
    CHECK(m.parts[0].texture == "bark.bmp" && m.parts[0].faces == 2);
    // the bottom (the file's largest y, 10) on the ground: the trunk from 0 up to -10, the crown -8 to -14
    CHECK(std::fabs(m.parts[0].hi[1]) < 1e-4f && std::fabs(m.parts[0].lo[1] + 10.0f) < 1e-4f);
    CHECK(std::fabs(m.parts[1].lo[1] + 14.0f) < 1e-4f && std::fabs(m.parts[1].hi[1] + 8.0f) < 1e-4f);
    CHECK(std::fabs(m.parts[1].hi[0] - m.parts[1].lo[0] - 8.0f) < 1e-4f);
    CHECK(std::fabs((m.lo[0] + m.hi[0]) * 0.5f) < 1e-4f);  // the middle over the place
}

TEST(rsm_faces_whole_as_the_game_stands_the_model) {
    // 3.0.4-beta.14 (the user chose «Дома и деревья вдали»): the faces themselves - their corners where the parts'
    // boxes are (its middle over the place, its bottom on the ground), their texture's coordinates, both sides or one
    const std::vector<uint8_t> b = testfiles::rsmWall();
    rsm::Model m;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), m, error));
    CHECK(m.textures.size() == 1 && m.textures[0] == "wall.bmp");
    CHECK_EQ(m.faces.size(), size_t(2));
    if (m.faces.size() != 2) return;
    const rsm::Face& f = m.faces[0];
    CHECK(f.texture == 0 && !f.twoSided && m.faces[1].twoSided);
    // x 1..5 stood over its middle: -2..2; the bottom (y 0) on the ground, the top at -6
    CHECK(std::fabs(f.pos[0][0] + 2.0f) < 1e-5f && std::fabs(f.pos[1][0] - 2.0f) < 1e-5f);
    CHECK(std::fabs(f.pos[0][1]) < 1e-5f && std::fabs(f.pos[2][1] + 6.0f) < 1e-5f);
    CHECK(f.uv[0][0] == 0.0f && f.uv[0][1] == 1.0f && f.uv[2][0] == 1.0f && f.uv[2][1] == 0.0f);
}

namespace {

// the made-up wall read with some of its numbers changed: its shading, its node's matrix (its first number, along x),
// its scale along x, the depth of its fourth corner (a fold along its diagonal), its second face's smoothing group
rsm::Model wallWith(int32_t shading, float across, float scale, float deep, int32_t group) {
    std::vector<uint8_t> b = testfiles::rsmWall();
    const float mat[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    size_t at = 0;
    while (at + sizeof mat < b.size() && std::memcmp(b.data() + at, mat, sizeof mat)) ++at;
    const auto put = [&](size_t where, const void* value) { std::memcpy(b.data() + where, value, 4); };
    put(10, &shading), put(at, &across), put(at + 76, &scale), put(at + 136, &deep), put(at + 240, &group);
    rsm::Model m;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), m, error));
    CHECK_EQ(m.faces.size(), size_t(2));
    m.faces.resize(2);
    return m;
}
bool alike(const float a[3], const float b[3]) {
    const float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    const float aa = a[0] * a[0] + a[1] * a[1] + a[2] * a[2], bb = b[0] * b[0] + b[1] * b[1] + b[2] * b[2];
    return d > 0.99999f * std::sqrt(aa * bb);
}

}  // namespace

// 3.0.29-beta.67: the way out of each corner, as the game lights it (uaRO.exe FUN_00408700) - a node's mirror turns it
// with the faces, whichever way their corners go round
TEST(rsm_a_mirrored_node_looks_out_of_its_own_side) {
    const rsm::Model plain = wallWith(1, 1.0f, 1.0f, 0.0f, 0);
    const float* out = plain.faces[0].out[0];
    CHECK(std::fabs(out[0]) < 1e-6f && std::fabs(out[1]) < 1e-6f && std::fabs(std::fabs(out[2]) - 1.0f) < 1e-6f);
    for (int k = 1; k < 4; ++k) {  // across x, by its matrix, its scale, both
        const rsm::Model m = wallWith(1, k & 1 ? -1.0f : 1.0f, k & 2 ? -1.0f : 1.0f, 0.0f, 0);
        for (const rsm::Face& f : m.faces)
            for (const auto& way : f.out) CHECK(alike(way, out));
    }
}

// a node turned by its matrix: the corners look where its face does then
TEST(rsm_a_turned_node_looks_where_it_is_turned) {
    std::vector<uint8_t> b = testfiles::rsmWall();
    const float mat[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, turned[9] = {0.6f, 0, 0.8f, 0, 1, 0, -0.8f, 0, 0.6f};
    size_t at = 0;
    while (at + sizeof mat < b.size() && std::memcmp(b.data() + at, mat, sizeof mat)) ++at;
    std::memcpy(b.data() + at, turned, sizeof turned);
    rsm::Model m;
    std::string error;
    CHECK(rsm::parse(b.data(), b.size(), m, error));
    CHECK_EQ(m.faces.size(), size_t(2));
    for (const rsm::Face& f : m.faces) {
        float u[3], v[3];
        for (int a = 0; a < 3; ++a) u[a] = f.pos[1][a] - f.pos[0][a], v[a] = f.pos[2][a] - f.pos[0][a];
        const float face[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        CHECK(std::fabs(face[0]) > 1.0f);
        for (const auto& way : f.out) CHECK(alike(way, face));
    }
}

// a fold: with the file's shading 2 the corners its two faces share look the mean way of both, if they are of one
// smoothing group; each face its own way otherwise, and with shading 1. Shading 0: no light of the map's
TEST(rsm_a_fold_is_smooth_within_its_group) {
    const rsm::Model flat = wallWith(1, 1.0f, 1.0f, -4.0f, 0), apart = wallWith(2, 1.0f, 1.0f, -4.0f, 3);
    const float *one = flat.faces[0].out[0], *other = flat.faces[1].out[0];
    CHECK(!alike(one, other));
    for (const rsm::Model* m : {&flat, &apart})
        for (int k = 0; k < 3; ++k) CHECK(alike(m->faces[0].out[k], one) && alike(m->faces[1].out[k], other));
    const rsm::Model smooth = wallWith(2, 1.0f, 1.0f, -4.0f, 0);
    const float mean[3] = {one[0] + other[0], one[1] + other[1], one[2] + other[2]};
    // the first's corners 0 1 2, the second's 0 2 3: 0 and 2 both's
    for (const float* way : {smooth.faces[0].out[0], smooth.faces[0].out[2], smooth.faces[1].out[0],
                             smooth.faces[1].out[1]})
        CHECK(alike(way, mean));
    CHECK(alike(smooth.faces[0].out[1], one) && alike(smooth.faces[1].out[2], other));
    CHECK(flat.lit && smooth.lit && !wallWith(0, 1.0f, 1.0f, 0.0f, 0).lit);
}

TEST(rsm_refuses_what_is_not_a_model) {
    rsm::Model m;
    std::string error;
    const uint8_t junk[8] = {'G', 'R', 'S', 'W', 1, 4, 0, 0};
    CHECK(!rsm::parse(junk, sizeof junk, m, error));
}
