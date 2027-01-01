// 3.0.29-beta.63 (the owner 31.12: «там в помещениях и данжах не нравится потолок и стены которые дорисуются»): what
// the walls, ceilings and roofs we give rooms and caves are made of (core/shell_mesh)
#include "core/shell_mesh.hpp"

#include "shell_site.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace shellmesh;
using shellsite::Site;

namespace {

const terrain::Sun kSun;  // the game's own when a map has none

struct Made {
    Site site;
    int white = 0;
    terrain::Atlas atlas;
    std::vector<uint32_t> corners;
    Cells cells;
    Made(int w, int h) : site(w, h) {
        white = addWhite(site.g);
        atlas = terrain::lightmapAtlas(site.g);
        cells.width = w, cells.height = h;
        cells.of.assign(size_t(w) * size_t(h), 1);
        cells.light.assign(size_t(w) * size_t(h) * 3, 0.5f);
    }
    Lights lights() const { return Lights{atlas, white, kSun, corners}; }
};

constexpr float kUv[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
constexpr float kHalf[4][3] = {{0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}};
constexpr int kCorner[4][2] = {{1, 1}, {1, 1}, {1, 1}, {1, 1}};

}  // namespace

// whichever way its corners are told, a face runs so that it is seen from the side it looks to, and covers itself once
TEST(shell_mesh_a_face_runs_as_seen_from_its_room) {
    for (const Way way : {East, West, North, South, Down})
        for (const bool mirrored : {false, true}) {
            Made m(4, 4);
            Maker maker(m.site.g, m.cells, m.lights());
            float pos[4][3];
            for (int k = 0; k < 4; ++k) {
                const float a = float((k & 1) != int(mirrored)) * 10.0f, b = float(k >> 1) * 20.0f;
                pos[k][0] = way == East || way == West ? 3.0f : a;
                pos[k][1] = way == Down ? -30.0f : b - 20.0f;
                pos[k][2] = way == Down ? b : way == East || way == West ? a : 7.0f;
            }
            maker.face(0, 1, 1, way, pos, kUv, kHalf, kCorner);
            const terrain::Mesh mesh = maker.mesh();
            const auto faces = shellsite::trianglesOf(mesh);
            CHECK_EQ(faces.size(), size_t(2));
            float all = 0;
            for (const auto& f : faces) {
                CHECK(shellsite::along(f) > 0.0f);
                all += shellsite::along(f);
            }
            CHECK(std::fabs(all - 400.0f) < 0.1f);  // twice 10 by 20
            CHECK_EQ(int(mesh.batches[0].layer), int(terrain::kShell));
        }
}

TEST(shell_mesh_a_bent_sheets_triangle_by_its_normals) {
    for (const bool turned : {false, true}) {
        Made m(4, 4);
        Maker maker(m.site.g, m.cells, m.lights());
        const float down[3] = {0.1f, 0.99f, 0.0f}, rgb[3] = {1, 1, 1};
        const float at[3][3] = {{0, -20, 0}, {10, -21, 0}, {0, -19, 10}};
        uint32_t v[3];
        for (int k = 0; k < 3; ++k) v[k] = maker.vertex(0, 1, 1, at[k], down, kUv[k], rgb);
        maker.triangle(0, 1, 1, v[0], v[turned ? 2 : 1], v[turned ? 1 : 2]);
        const auto faces = shellsite::trianglesOf(maker.mesh());
        CHECK(faces.size() == 1 && shellsite::along(faces[0]) > 0.0f);
    }
}

// a chunk its own cells' faces: its box, a batch a picture, the vertices and the indices of each together
TEST(shell_mesh_each_chunk_its_own_faces) {
    Made m(terrain::kChunk * 3, terrain::kChunk);
    Maker maker(m.site.g, m.cells, m.lights());
    const auto lay = [&](int texture, int x) {
        float pos[4][3];
        for (int k = 0; k < 4; ++k)
            pos[k][0] = maker.placeX(float(x + (k & 1))), pos[k][1] = -30.0f, pos[k][2] = maker.placeZ(float(k >> 1));
        maker.face(texture, x, 0, Down, pos, kUv, kHalf, kCorner);
    };
    lay(5, 0), lay(2, 1), lay(5, 2), lay(5, terrain::kChunk * 2);
    const terrain::Mesh mesh = maker.mesh();
    CHECK_EQ(mesh.chunks.size(), size_t(2));  // none for the chunk between them
    CHECK(mesh.chunks[0].cellX == 0 && mesh.chunks[1].cellX == terrain::kChunk * 2);
    CHECK(mesh.chunks[0].batchCount == 2 && mesh.chunks[1].batchCount == 1);
    CHECK(mesh.batches[0].texture == 2 && mesh.batches[1].texture == 5 && mesh.batches[2].texture == 5);
    CHECK(mesh.batches[1].indexCount == 12 && mesh.batches[1].vertexCount == 8);
    CHECK(mesh.chunks[0].lo[0] == maker.placeX(0) && mesh.chunks[0].hi[0] == maker.placeX(3));
    CHECK(mesh.chunks[0].lo[1] == -30.0f && mesh.chunks[0].hi[2] == maker.placeZ(1));
    for (const terrain::Batch& b : mesh.batches)
        for (uint32_t i = 0; i < b.indexCount; ++i) CHECK(mesh.indices[b.firstIndex + i] < b.vertexCount);
}

// two rooms that share a square of the grid: each in a chunk of its own - one of them can be left out of the picture -,
// the room's number told beside it; a bent sheet's is nobody's
TEST(shell_mesh_a_rooms_chunks_are_its_own) {
    Made m(terrain::kChunk, terrain::kChunk);
    for (size_t i = 0; i < m.cells.of.size(); ++i) m.cells.of[i] = i % size_t(terrain::kChunk) < 4 ? 7 : 3;
    Maker maker(m.site.g, m.cells, m.lights());
    for (const int x : {1, 6, 2}) {
        float pos[4][3];
        for (int k = 0; k < 4; ++k)
            pos[k][0] = maker.placeX(float(x + (k & 1))), pos[k][1] = -30.0f, pos[k][2] = maker.placeZ(float(k >> 1));
        maker.face(5, x, 0, Down, pos, kUv, kHalf, kCorner);
    }
    std::vector<uint16_t> rooms{1, 2, 3, 4};
    const terrain::Mesh mesh = maker.mesh(&rooms);
    CHECK(rooms == (std::vector<uint16_t>{3, 7}));
    CHECK_EQ(mesh.chunks.size(), size_t(2));
    CHECK(mesh.chunks[0].vertexCount == 4 && mesh.chunks[1].vertexCount == 8);
    CHECK(mesh.chunks[0].lo[0] == maker.placeX(6) && mesh.chunks[1].hi[0] == maker.placeX(3));
    Maker sheet(m.site.g, m.cells, m.lights());
    const float down[3] = {0, 1, 0}, rgb[3] = {1, 1, 1}, at[3][3] = {{0, -20, 0}, {10, -20, 0}, {0, -20, 10}};
    for (int k = 0; k < 3; ++k) sheet.vertex(0, 1, 1, at[k], down, kUv[k], rgb);
    sheet.triangle(0, 1, 1, 0, 1, 2);
    sheet.mesh(&rooms);
    CHECK(rooms == (std::vector<uint16_t>{0}));
}

// its light is its colour's alone: the white lightmap under it, the colour told times the ground's own there
TEST(shell_mesh_the_colour_is_the_whole_light) {
    Made m(4, 4);
    m.corners.assign(25, 0xFF8040FFu);
    Maker maker(m.site.g, m.cells, m.lights());
    const float pos[4][3] = {{0, -30, 0}, {10, -30, 0}, {0, -30, 10}, {10, -30, 10}};
    maker.face(0, 1, 1, Down, pos, kUv, kHalf, kCorner);
    const terrain::Mesh mesh = maker.mesh();
    float white[2];
    terrain::lightmapUv(m.atlas, m.white, 0.5f, 0.5f, white);
    for (const terrain::Vertex& v : mesh.vertices) {
        CHECK(v.lm[0] == white[0] && v.lm[1] == white[1]);
        CHECK_EQ(v.color, 0xFF402080u);
        CHECK(v.plain == v.pos[1]);
    }
    const int tx = int(white[0] * float(m.atlas.width)), ty = int(white[1] * float(m.atlas.height));
    CHECK_EQ(m.atlas.argb[size_t(ty) * size_t(m.atlas.width) + size_t(tx)], 0xFF000000u);  // whole light, no colour
}

// a hole's or a step's dark corner takes the nearest lit one's colour: no black patches over it
TEST(shell_mesh_a_dark_corner_takes_its_neighbours_colour) {
    Made m(6, 6);
    m.corners.assign(49, 0xFFC8C8C8u);
    m.corners[3 * 7 + 3] = 0xFF101010u;
    m.corners[3 * 7 + 4] = 0xFF202020u;
    const Maker maker(m.site.g, m.cells, m.lights());
    for (const float x : {2.0f, 3.0f, 3.5f, 4.0f, 5.0f}) {
        float rgb[3];
        maker.sunAt(x, 3.0f, rgb);
        CHECK(std::fabs(rgb[0] - 200.0f / 255.0f) < 0.01f);
    }
    // a whole room in the dark is that room's own light
    std::fill(m.corners.begin(), m.corners.end(), 0xFF101010u);
    const Maker dark(m.site.g, m.cells, m.lights());
    float rgb[3];
    dark.sunAt(3.0f, 3.0f, rgb);
    CHECK(std::fabs(rgb[0] - 16.0f / 255.0f) < 0.01f);
}

// the light on a floor: the lightmap's brightness, the makers' coloured one within it or by itself; a cell of no room
// none, and nothing of one room over the next
TEST(shell_mesh_the_light_the_makers_laid_on_a_floor) {
    Site s(10, 4);
    const int stone = s.picture("stone", shellsite::flagstones);
    s.floor(0, 0, 10, 4, 0.0f, stone);
    gnd::Lightmap red{};
    std::fill(red.brightness, red.brightness + 64, uint8_t(100));
    for (int i = 0; i < 64; ++i) red.rgb[size_t(i) * 3] = 255;
    s.g.lightmaps.push_back(red);
    Cells c;
    c.width = 10, c.height = 4;
    c.of.assign(40, 0);
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 10; ++x) {
            c.of[size_t(y) * 10 + size_t(x)] = x < 4 ? 1 : x < 6 ? 0 : 2;
            if (x >= 6) s.g.surfaces[size_t(s.cell(x, y).top)].lightmap = 1;
        }
    findLight(s.g, c, true);
    const auto at = [&](const std::vector<float>& of, int x, int q) {
        return of[(size_t(1) * 10 + size_t(x)) * 3 + size_t(q)];
    };
    CHECK(std::fabs(at(c.light, 1, 0) - 200.0f / 255.0f) < 0.01f && at(c.glow, 1, 0) == 0.0f);
    CHECK(at(c.light, 4, 0) == 0.0f);
    CHECK(std::fabs(at(c.light, 7, 0) - 100.0f / 255.0f) < 0.01f && std::fabs(at(c.glow, 7, 0) - 1.0f) < 0.01f);
    CHECK(at(c.glow, 7, 1) == 0.0f);
    findLight(s.g, c);  // together: brighter by it, a little of its colour left
    CHECK(at(c.light, 7, 0) > at(c.light, 7, 1) && at(c.light, 7, 1) > 100.0f / 255.0f + 0.2f);
}

TEST(shell_mesh_what_a_picture_is_like) {
    Site s(1, 1);
    const auto smallBy = [&](const shellsite::Paint& paint) {
        const int at = s.picture("x", paint);
        Pixels p;
        CHECK(s.pictures()(at, p));
        return smallOf(p, 0, 0, 1, 1);
    };
    const Like planks = likeOf(smallBy(shellsite::planks));
    CHECK(planks.lines > 2.0f && !planks.linesDown);
    CHECK(planks.mean[0] > planks.mean[1] && planks.mean[1] > planks.mean[2]);
    const Like turned = likeOf(smallBy([](float u, float v) { return shellsite::planks(v, u); }));
    CHECK(turned.lines > 2.0f && turned.linesDown);
    const float stones = drawnOn(smallBy(shellsite::flagstones));
    // a window in the same wall is much more
    const float window = drawnOn(smallBy([](float u, float v) {
        return u > 0.3f && u < 0.7f && v > 0.3f && v < 0.7f ? shellsite::grey(0.95f) : shellsite::flagstones(u, v);
    }));
    CHECK(window > stones * 3.0f);
}
