// 3.0.20-beta.23 (the owner's «берем», item 1 - «Своя земля» on the card): a map's own ground kept on the card once -
// the smooth mesh's vertices, then the plain one's, the colours and the strips' blends after them; a picture sends
// only its chunks' indices, by layer and texture, on each side of the squeeze
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <vector>

#include "core/own_ground_card.hpp"
#include "shader_text.hpp"
#include "test.hpp"
#include "win/gpu/draw_constants.hpp"

using namespace uagfx;
namespace card = uagfx::own_ground::card;

namespace {

uint32_t bitsOf(float f) {
    uint32_t u;
    std::memcpy(&u, &f, sizeof u);
    return u;
}

terrain::Vertex vertexOf(float x, float plain, uint32_t blend) {
    terrain::Vertex v{};
    v.pos[0] = x, v.pos[1] = -2.0f * x, v.pos[2] = 3.0f * x;
    v.uv[0] = x + 0.25f, v.uv[1] = x + 0.5f;
    v.lm[0] = x + 0.75f, v.lm[1] = x + 1.0f;
    v.blend = blend;
    v.plain = plain;
    return v;
}

terrain::Batch batchOf(int texture, uint8_t layer, uint32_t firstVertex, uint32_t vertexCount, uint32_t firstIndex,
                       uint32_t indexCount) {
    terrain::Batch b;
    b.texture = texture;
    b.layer = layer;
    b.firstVertex = firstVertex, b.vertexCount = vertexCount;
    b.firstIndex = firstIndex, b.indexCount = indexCount;
    return b;
}

terrain::Chunk chunkOf(uint32_t firstVertex, uint32_t vertexCount, uint32_t firstBatch, uint32_t batchCount) {
    terrain::Chunk c;
    c.firstVertex = firstVertex, c.vertexCount = vertexCount;
    c.firstBatch = firstBatch, c.batchCount = batchCount;
    return c;
}

// the smooth mesh: chunk 0 - a ground of texture 1 (vertices 0-2), a neighbour's strip of texture 0 (3-5); chunk 1 - a
// ground of a texture the map has none of (6-8)
terrain::Mesh fineMesh() {
    terrain::Mesh m;
    for (int i = 0; i < 9; ++i) m.vertices.push_back(vertexOf(float(i), float(i) + 0.5f, 0x00A0B0C0u + uint32_t(i)));
    m.indices = {0, 1, 2, 2, 1, 0, 0, 2, 1, 0, 1, 2};
    m.batches = {batchOf(1, terrain::kGround, 0, 3, 0, 6), batchOf(0, terrain::kNeighbour, 3, 3, 6, 3),
                 batchOf(7, terrain::kGround, 6, 3, 9, 3)};
    m.chunks = {chunkOf(0, 6, 0, 2), chunkOf(6, 3, 2, 1)};
    return m;
}

// the plain mesh: chunk 0 and chunk 1 - a ground of texture 1 each (vertices 0-2, 3-5)
terrain::Mesh plainMesh() {
    terrain::Mesh m;
    for (int i = 0; i < 6; ++i) m.vertices.push_back(vertexOf(100.0f + float(i), 0.0f, 0x00010203u * uint32_t(i)));
    m.indices = {0, 1, 2, 2, 0, 1};
    m.batches = {batchOf(1, terrain::kGround, 0, 3, 0, 3), batchOf(1, terrain::kGround, 3, 3, 3, 3)};
    m.chunks = {chunkOf(0, 3, 0, 1), chunkOf(3, 3, 1, 1)};
    return m;
}

const card::ParallelFor kBackwards = [](size_t count, const std::function<void(size_t)>& body) {
    for (size_t i = count; i-- > 0;) body(i);
};

}  // namespace

TEST(own_ground_card_lays_the_vertices_then_the_colours_and_the_blends) {
    const terrain::Mesh fine = fineMesh(), plain = plainMesh();
    const card::Layout l = card::layoutOf(card::Meshes{&fine, &plain, nullptr});
    CHECK(l.fine == 9 && l.all == 15 && l.baseOf(1) == 9 && l.baseOf(2) == 15);
    CHECK(l.coloursAt() == 30 && l.blendsAt() == 34 && l.size() == 38);  // 15 colours: four uint4
    const terrain::Mesh empty;
    const card::Layout none = card::layoutOf(card::Meshes{&empty, &empty, nullptr});
    CHECK(none.all == 0 && none.size() == 0);
    // 3.0.20-beta.30: the outskirts (core/outskirts.hpp) a third mesh after the two
    const card::Layout three = card::layoutOf(card::Meshes{&fine, &plain, &plain});
    CHECK(three.all == 21 && three.baseOf(2) == 15);
}

TEST(own_ground_card_keeps_a_vertex_as_two_uint4) {
    const terrain::Mesh fine = fineMesh(), plain = plainMesh();
    std::vector<uint32_t> w(2 * card::kVertexWords, 0u);
    card::vertexWords(card::Meshes{&fine, &plain, nullptr}, 8, 2, w.data());  // the smooth mesh's last, the plain's first
    CHECK(w[0] == bitsOf(8.0f) && w[1] == bitsOf(-16.0f) && w[2] == bitsOf(24.0f) && w[3] == bitsOf(8.5f));
    CHECK(w[4] == bitsOf(8.25f) && w[5] == bitsOf(8.5f) && w[6] == bitsOf(8.75f) && w[7] == bitsOf(9.0f));
    CHECK(w[8] == bitsOf(100.0f) && w[11] == bitsOf(0.0f) && w[12] == bitsOf(100.25f));
    std::vector<uint32_t> b(15, 0u);
    card::blendWords(card::Meshes{&fine, &plain, nullptr}, 0, 15, b.data());
    CHECK(b[0] == 0x00A0B0C0u && b[8] == 0x00A0B0C8u && b[10] == 0x00010203u && b[14] == 0x00010203u * 5u);
    uint32_t piece[2] = {0, 0};
    card::blendWords(card::Meshes{&fine, &plain, nullptr}, 8, 2, piece);  // a piece of them, as the card's are put up
    CHECK(piece[0] == 0x00A0B0C8u && piece[1] == 0u);
}

TEST(own_ground_card_sides_of_the_squeeze_with_a_margin) {
    CHECK(card::hasNear(1400.0f, 1490.0f) && card::hasNear(1495.0f, 1490.0f) && !card::hasNear(1500.0f, 1490.0f));
    CHECK(card::hasPast(1600.0f, 1490.0f) && card::hasPast(1485.0f, 1490.0f) && !card::hasPast(1480.0f, 1490.0f));
}

// a picture's draws: the ground's textures, then the strips', each texture's near side before its past one, a draw's
// batches in the chunks' order; the indices the vertices' numbers on the card (the plain mesh's after the smooth one's)
TEST(own_ground_card_lists_a_pictures_chunks_by_layer_texture_and_side) {
    const terrain::Mesh fine = fineMesh(), plain = plainMesh();
    card::Lists lists;
    lists.begin(2, true);  // the map's two textures; the strips too
    lists.add(fine, 0, 0, true, false);
    lists.add(plain, 1, 1, true, true);  // across the squeeze: on both sides
    lists.add(fine, 0, 1, false, true);
    CHECK(lists.chunks() == 3);
    const std::vector<card::Draw>& d = lists.plan();
    CHECK(d.size() == 4);
    CHECK(d[0].layer == terrain::kGround && d[0].texture == 1 && !d[0].past && d[0].count == 9);  // fine 0, plain 1
    CHECK(d[1].layer == terrain::kGround && d[1].texture == 1 && d[1].past && d[1].count == 3);   // plain 1
    CHECK(d[2].layer == terrain::kGround && d[2].texture == 2 && d[2].past && d[2].count == 3);   // none: white
    CHECK(d[3].layer == terrain::kNeighbour && d[3].texture == 0 && !d[3].past && d[3].count == 3);
    std::vector<std::vector<uint32_t>> into(d.size());
    for (size_t k = 0; k < d.size(); ++k) into[k].assign(d[k].count, 999u);
    lists.fill(card::layoutOf(card::Meshes{&fine, &plain, nullptr}), [&into](size_t k) { return into[k].data(); },
               kBackwards);
    CHECK(into[0] == (std::vector<uint32_t>{0, 1, 2, 2, 1, 0, 14, 12, 13}));  // plain chunk 1: 9 + 3 + its own
    CHECK(into[1] == (std::vector<uint32_t>{14, 12, 13}));
    CHECK(into[2] == (std::vector<uint32_t>{6, 7, 8}));
    CHECK(into[3] == (std::vector<uint32_t>{3, 5, 4}));
}

TEST(own_ground_card_lists_leave_the_strips_out_without_the_blends) {
    const terrain::Mesh fine = fineMesh(), plain = plainMesh();
    card::Lists lists;
    lists.begin(2, false);
    lists.add(fine, 0, 0, true, true);
    const std::vector<card::Draw>& d = lists.plan();
    CHECK(d.size() == 2 && d[0].layer == terrain::kGround && !d[0].past && d[1].past && d[1].count == 6);
    lists.begin(2, true);
    CHECK(lists.chunks() == 0 && lists.plan().empty());
}

namespace {

// the camera 300 above the ground looking down along the world's y at 45 degrees, as the game's own view
constexpr float kAcross = 0.70710678f;
constexpr float kLooking[12] = {1, 0, 0, 0, kAcross, -kAcross, 0, kAcross, kAcross, 50, -300, -40};  // x, y down, z on
card::Putting puttingOf() {
    card::Putting pu;
    CHECK(own_ground::viewOf(kLooking, pu.view));
    pu.p.f0 = pu.p.f1 = 900.0f;
    pu.p.cx = 400.0f, pu.p.cy = 300.0f;
    pu.axes = map::Axes{1, -1, 1};
    pu.morphFrom = 400.0f, pu.fineDepth = 600.0f;
    pu.fogA = 250.0f, pu.fogB = -0.1f, pu.fogRgb = 0x00203040u;
    return pu;
}

uint32_t lcg(uint32_t& s) { return s = s * 1664525u + 1013904223u; }
float unit(uint32_t& s) { return float(lcg(s) >> 8) / 16777216.0f; }

terrain::Mesh oneOf(const terrain::Vertex& v) {
    terrain::Mesh m;
    m.vertices.push_back(v);
    return m;
}

// the card's own way: ground_vs with the meshes laid out in its buffer and its constants told as both renderers do, a
// layer's draw on one side of the squeeze of a picture 800 by 600
struct OnCard : hlsl::Shader {
    OnCard(const card::Putting& pu, const card::Meshes& meshes, uint8_t layer, bool past,
           const std::vector<uint32_t>& colours = {}, uint32_t more = 0, uint32_t own = 0, float ownFrom = 0.0f) {
        const card::Layout l = card::layoutOf(meshes);
        gpu::GroundOnCard g;
        g.viewToWorld = kLooking;
        g.p = pu.p;
        g.fog[0] = pu.fogA, g.fog[1] = pu.fogB, g.fogRgb = pu.fogRgb;
        g.vertices = l.all, g.eased = l.fine;
        g.morph[0] = pu.morphFrom, g.morph[1] = pu.fineDepth;
        g.bits = card::drawBits(layer, past, pu.axes) | more;
        g.bend = pu.bend;
        g.own = own, g.ownFrom = ownFrom;
        gpu::Constants c{};
        c.targetSize[0] = 800.0f, c.targetSize[1] = 600.0f, c.scale = 1.0f;
        gpu::tellGround(g, c);
        hlsl::tell(*this, c);
        std::vector<uint32_t> w(size_t(l.size()) * 4, 0u);
        card::vertexWords(meshes, 0, l.all, w.data());
        std::copy(colours.begin(), colours.end(), w.begin() + l.coloursAt() * 4);
        card::blendWords(meshes, 0, l.all, w.data() + l.blendsAt() * 4);
        for (size_t k = 0; k < w.size(); k += 4) seamVertices.elements.push_back({w[k], w[k + 1], w[k + 2], w[k + 3]});
    }
    struct Put {
        float x, y, z, w;  // the game's screen place, the depth, the view's depth
        float cut[3];      // kept where none is below 0: the squeeze's side, the near plane, the near ring's
        uint32_t specular;
    };
    Put put(uint32_t id) const {
        const GroundOut o = ground_vs(id);
        const auto byte = [](float f) { return uint32_t(std::lround(f * 255.0f)); };
        return {(o.pos.x / o.pos.w + 1.0f) * 400.0f - 0.5f, (1.0f - o.pos.y / o.pos.w) * 300.0f - 0.5f,
                o.pos.z / o.pos.w, o.pos.w, {o.cut.x, o.cut.y, o.cut.z},
                byte(o.specular.w) << 24 | byte(o.specular.x) << 16 | byte(o.specular.y) << 8 | byte(o.specular.z)};
    }
};
// ... a mesh of one vertex, the smooth one or the plain
OnCard::Put cardPuts(const card::Putting& pu, const terrain::Vertex& v, bool smooth, uint8_t layer, bool past) {
    const terrain::Mesh one = oneOf(v), none;
    return OnCard(pu, smooth ? card::Meshes{&one, &none, nullptr} : card::Meshes{&none, &one, nullptr}, layer, past)
        .put(0);
}

}  // namespace

// the processor's way of putting a vertex (ownChunk's, now in core): where the game would put it, the smooth ground
// eased onto the plain one past morphFrom, the strips' depth a little nearer, the fog by the line
TEST(own_ground_card_puts_a_vertex_as_the_processor_did) {
    const card::Putting pu = puttingOf();
    terrain::Vertex v = vertexOf(0.0f, 0.0f, 0x00112233u);
    v.pos[0] = 60.0f, v.pos[1] = 10.0f, v.pos[2] = 200.0f, v.plain = 10.0f;
    own_ground::Tl2 t{}, want{};
    CHECK(card::putVertex(pu, v, true, terrain::kGround, t));
    CHECK(own_ground::place(pu.view, pu.p, pu.axes, v.pos, want));
    CHECK(t.x == want.x && t.y == want.y && t.z == want.z && t.rhw == want.rhw);
    CHECK(t.u0 == v.uv[0] && t.v1 == v.lm[1]);
    const float zd = 1.0f / want.rhw;
    const int fog = std::clamp(int(std::lround(250.0f - 0.1f * zd)), 0, 255);
    CHECK(t.specular == (uint32_t(fog) << 24 | 0x00203040u));
    own_ground::Tl2 strip{};
    CHECK(card::putVertex(pu, v, true, terrain::kNeighbour, strip));
    CHECK(strip.x == want.x && strip.z == own_ground::depthOf(pu.p, zd - 0.05f));
    CHECK(strip.specular == (uint32_t(fog) << 24 | 0x00112233u));
    // 3.0.27-beta.46: a soft picture over another of the land's at its very depth (the same triangles), in the ground's
    // own fog
    own_ground::Tl2 soft{};
    CHECK(card::putVertex(pu, v, true, terrain::kSoft, soft));
    CHECK(soft.x == t.x && soft.y == t.y && soft.z == t.z && soft.rhw == t.rhw);
    CHECK(soft.specular == t.specular);
    // far off (past fineDepth): on the plain height - the plain mesh's own never eased
    terrain::Vertex far = v;
    far.pos[2] = 2000.0f, far.pos[1] = 10.0f, far.plain = 30.0f;
    own_ground::Tl2 flat{};
    CHECK(card::putVertex(pu, far, false, terrain::kGround, flat));  // the plain mesh's: never eased
    CHECK(own_ground::place(pu.view, pu.p, pu.axes, far.pos, want) && flat.y == want.y);
    CHECK(card::putVertex(pu, far, true, terrain::kGround, flat));
    CHECK(flat.y != want.y);
    terrain::Vertex behind = v;
    behind.pos[2] = -500.0f;
    CHECK(!card::putVertex(pu, behind, true, terrain::kGround, t));
}

// the card's way (ground_vs): the same place, depth and fog as the processor's for any vertex in front, on its side of
// the squeeze; the other side's draw cuts it away
TEST(own_ground_card_clips_a_vertex_where_the_processor_puts_it) {
    const card::Putting pu = puttingOf();
    const float from = own_ground::ownFrom(pu.p);
    uint32_t s = 7;
    int checked = 0, past = 0, drawn = 0;
    for (int n = 0; n < 4000; ++n) {
        terrain::Vertex v = vertexOf(0.0f, 0.0f, lcg(s) & 0xFFFFFFu);
        v.pos[0] = unit(s) * 2400.0f - 1200.0f;
        v.pos[1] = unit(s) * 60.0f - 30.0f;
        v.pos[2] = unit(s) * 3200.0f - 200.0f;
        v.plain = v.pos[1] + unit(s) * 8.0f - 4.0f;
        const bool smooth = (n & 1) != 0;
        const uint8_t layer = uint8_t(n % terrain::kLayers);
        if (layer == terrain::kShell) {  // a beam, its ceiling from 50 units over the eye (at 300) to some under it
            v.pos[1] += 285.0f, v.plain += 285.0f;
            const float under = 300.0f - v.plain;
            drawn += under > card::kBeamGone && under < card::kBeamWhole ? 1 : 0;
        }
        own_ground::Tl2 t{};
        if (!card::putVertex(pu, v, smooth, layer, t)) continue;
        const float zd = 1.0f / t.rhw;
        if (std::fabs(zd - from) < 1.0f || zd - 0.2f < pu.p.nearZ) continue;  // on the cut, or by the near plane
        const bool beyond = zd > from;
        const OnCard::Put c = cardPuts(pu, v, smooth, layer, beyond);
        CHECK(std::fabs(c.w - zd) <= 1e-3f * zd);
        CHECK(std::fabs(c.x - t.x) < 0.02f && std::fabs(c.y - t.y) < 0.02f);
        CHECK(std::fabs(c.z - t.z) < 2e-6f);
        // the fog's alpha by a step at most (the card's depth not the processor's 1 / rhw), its colour the same
        CHECK(std::abs(int(c.specular >> 24) - int(t.specular >> 24)) <= 1);
        CHECK_EQ(c.specular & 0xFFFFFFu, t.specular & 0xFFFFFFu);
        CHECK(c.cut[0] > 0.0f && c.cut[1] > 0.0f);
        CHECK(cardPuts(pu, v, smooth, layer, !beyond).cut[0] < 0.0f);
        ++checked;
        past += beyond ? 1 : 0;
    }
    CHECK(checked > 1500 && past > 300 && drawn > 50);
    terrain::Vertex behind = vertexOf(0.0f, 0.0f, 0u);
    behind.pos[2] = -500.0f;
    CHECK(cardPuts(pu, behind, true, terrain::kGround, false).cut[1] < 0.0f);
}

// each vertex of the meshes laid out on the card read back by its number: its place in the texture and in the lightmap,
// its colour, a strip's blend; the near ring alone (64): the map's own cut nearer than where the game's end, the rest
// whole
TEST(own_ground_card_reads_each_vertex_by_its_number) {
    const terrain::Mesh fine = fineMesh(), plain = plainMesh(), ring = oneOf(vertexOf(5.0f, 5.0f, 0x00778899u));
    const card::Meshes meshes{&fine, &plain, &ring};
    std::vector<uint32_t> colours;
    for (uint32_t i = 0; i < 16; ++i) colours.push_back(0xFF000000u | i << 20 | (255u - i) << 8 | i * 3u);
    const card::Putting pu = puttingOf();
    const OnCard whole(pu, meshes, terrain::kNeighbour, false, colours);
    const OnCard alone(pu, meshes, terrain::kGround, false, colours, 64u, 15u, 5000.0f);
    for (uint32_t id = 0; id < 16; ++id) {
        const terrain::Vertex& v = id < 9 ? fine.vertices[id] : id < 15 ? plain.vertices[id - 9] : ring.vertices[0];
        const hlsl::Shader::GroundOut o = whole.ground_vs(id);
        CHECK(o.uv0.x == v.uv[0] && o.uv0.y == v.uv[1] && o.uv1.x == v.lm[0] && o.uv1.y == v.lm[1]);
        CHECK_EQ(std::lround(o.diffuse.x * 255.0f), long(colours[id] >> 16 & 255u));
        CHECK_EQ(std::lround(o.diffuse.y * 255.0f), long(colours[id] >> 8 & 255u));
        CHECK_EQ(std::lround(o.diffuse.z * 255.0f), long(colours[id] & 255u));
        CHECK_EQ(o.diffuse.w, 1.0f);
        CHECK_EQ(whole.put(id).specular & 0xFFFFFFu, v.blend & 0xFFFFFFu);
        CHECK(whole.put(id).cut[2] == 1.0f && (alone.put(id).cut[2] < 0.0f) == (id < 15));
    }
}

// 3.0.20-beta.30 (the owner's «6,7,8,9», 6: the land past a map's edges, core/outskirts.hpp): a third mesh's chunks
// drawn with the others, their vertices' numbers after the smooth and the plain ones'
TEST(own_ground_card_lists_take_the_outskirts_after_the_two) {
    const terrain::Mesh fine = fineMesh(), plain = plainMesh();
    const terrain::Mesh outskirts = plainMesh();
    card::Lists lists;
    lists.begin(2, true);
    lists.add(outskirts, 2, 0, true, false);
    const std::vector<card::Draw>& d = lists.plan();
    CHECK(d.size() == 1 && d[0].texture == 1 && d[0].count == 3);
    std::vector<uint32_t> into(3, 999u);
    lists.fill(card::layoutOf(card::Meshes{&fine, &plain, &outskirts}), [&into](size_t) { return into.data(); },
               kBackwards);
    CHECK(into == (std::vector<uint32_t>{15, 16, 17}));  // 9 + 6 + its own 0 1 2
    std::vector<uint32_t> w(card::kVertexWords, 0u);
    card::vertexWords(card::Meshes{&fine, &plain, &outskirts}, 15, 1, w.data());  // the outskirts' first
    CHECK(w[0] == bitsOf(100.0f));
}

// 3.0.27-beta.46 (hard steps between the land's pictures): one laid softly over another (terrain::kSoft) drawn after
// the ground's draws and the strips', whatever the strips are
TEST(own_ground_card_lists_the_soft_pictures_last_whatever_the_strips) {
    const terrain::Mesh fine = fineMesh(), plain = plainMesh();
    terrain::Mesh land;  // one chunk: a ground of texture 1, then of texture 0, texture 1 again softly over that
    for (int i = 0; i < 9; ++i) land.vertices.push_back(vertexOf(200.0f + float(i), 0.0f, 0u));
    land.indices = {0, 1, 2, 0, 2, 1, 2, 1, 0};
    land.batches = {batchOf(1, terrain::kGround, 0, 3, 0, 3), batchOf(0, terrain::kGround, 3, 3, 3, 3),
                    batchOf(1, terrain::kSoft, 6, 3, 6, 3)};
    land.chunks = {chunkOf(0, 9, 0, 3)};
    for (const bool strips : {false, true}) {
        card::Lists lists;
        lists.begin(2, strips);
        lists.add(fine, 0, 0, true, false);
        lists.add(land, 2, 0, true, true);
        const std::vector<card::Draw>& d = lists.plan();
        CHECK(d.size() == size_t(strips ? 7 : 6));
        CHECK(d[0].layer == terrain::kGround && d[0].texture == 0 && !d[0].past && d[0].count == 3);
        CHECK(d[2].layer == terrain::kGround && d[2].texture == 1 && !d[2].past && d[2].count == 9);
        if (strips) CHECK(d[4].layer == terrain::kNeighbour && d[4].texture == 0);
        const card::Draw &nearSoft = d[d.size() - 2], &pastSoft = d[d.size() - 1];
        CHECK(nearSoft.layer == terrain::kSoft && nearSoft.texture == 1 && !nearSoft.past && nearSoft.count == 3);
        CHECK(pastSoft.layer == terrain::kSoft && pastSoft.texture == 1 && pastSoft.past && pastSoft.count == 3);
        std::vector<std::vector<uint32_t>> into(d.size());
        for (size_t k = 0; k < d.size(); ++k) into[k].assign(d[k].count, 999u);
        lists.fill(card::layoutOf(card::Meshes{&fine, &plain, &land}), [&into](size_t k) { return into[k].data(); },
                   kBackwards);
        CHECK(into.back() == (std::vector<uint32_t>{23, 22, 21}));  // 9 + 6 + its own 6 on
    }
}

// 3.0.20-beta.48 (the audit's question 3; the owner's «делай 1-9», 6): the makers' filler round a map's ground
// (BACKSIDE.BMP, BLACK.BMP: a black ring between the ground and the 3D view's land past it) is the land's own there -
// its textures' batches of the map's two meshes left out of the picture's draws, the strips of them too; never the
// outskirts' own
TEST(own_ground_card_lists_leave_the_fillers_textures_out) {
    const terrain::Mesh fine = fineMesh(), plain = plainMesh();
    card::Lists lists;
    lists.begin(2, true);
    lists.add(fine, 0, 0, true, false);
    lists.add(plain, 1, 1, true, true);
    lists.add(fine, 0, 1, false, true);
    const size_t all = lists.plan().size();
    CHECK(all == 4);
    const std::vector<uint8_t> out = {0, 1};  // the map's texture 1 the filler's
    lists.begin(2, true, &out);
    lists.add(fine, 0, 0, true, false);
    lists.add(plain, 1, 1, true, true);
    lists.add(fine, 0, 1, false, true);
    const std::vector<card::Draw>& d = lists.plan();
    // texture 1's two draws gone: the one with no picture (white) and the strip of texture 0 left
    CHECK(d.size() == 2);
    CHECK(d[0].layer == terrain::kGround && d[0].texture == 2 && d[0].past && d[0].count == 3);
    CHECK(d[1].layer == terrain::kNeighbour && d[1].texture == 0 && !d[1].past && d[1].count == 3);
    std::vector<std::vector<uint32_t>> into(d.size());
    for (size_t k = 0; k < d.size(); ++k) into[k].assign(d[k].count, 999u);
    lists.fill(card::layoutOf(card::Meshes{&fine, &plain, nullptr}), [&into](size_t k) { return into[k].data(); },
               kBackwards);
    CHECK(into[0] == (std::vector<uint32_t>{6, 7, 8}) && into[1] == (std::vector<uint32_t>{3, 5, 4}));
    // the outskirts (the third mesh) keep theirs whatever the number
    lists.begin(2, true, &out);
    lists.add(plain, 2, 1, true, false);
    CHECK(lists.plan().size() == 1 && lists.plan()[0].texture == 1);
}

// 3.0.24-beta.78 (the owner: «дымка - ее надо убрать»): with the far land bent (Putting::bend) a vertex past its
// `from` is put and clipped as the unbent one lowered by its drop (the plain height alike) - before `from` as ever
TEST(own_ground_card_puts_and_clips_the_far_land_bent) {
    card::Putting pu = puttingOf();
    const float eye[3] = {50.0f, 300.0f, -40.0f};  // the file's places (axes y -1: the world's -300)
    pu.bend = own_ground::bendFor(eye, 320.0f, 150.0f, 900.0f);
    CHECK(pu.bend.k > 0.0f);
    terrain::Vertex v = vertexOf(0.0f, 0.0f, 0x00112233u);
    v.pos[0] = 60.0f, v.pos[1] = 10.0f, v.pos[2] = 600.0f, v.plain = 14.0f;
    const float drop = own_ground::bendDrop(pu.bend, v.pos[0], v.pos[2]);
    CHECK(drop > 1.0f);
    terrain::Vertex low = v;
    low.pos[1] += drop, low.plain += drop;
    card::Putting flat = pu;
    flat.bend = own_ground::Bend{};
    own_ground::Tl2 t{}, want{};
    CHECK(card::putVertex(pu, v, false, terrain::kGround, t));
    CHECK(card::putVertex(flat, low, false, terrain::kGround, want));
    CHECK(std::fabs(t.x - want.x) < 1e-3f && std::fabs(t.y - want.y) < 1e-3f && std::fabs(t.z - want.z) < 1e-6f);
    const OnCard::Put c = cardPuts(pu, v, true, terrain::kGround, false);
    const OnCard::Put d = cardPuts(flat, low, true, terrain::kGround, false);
    CHECK(std::fabs(c.x - d.x) < 1e-3f && std::fabs(c.y - d.y) < 1e-3f && std::fabs(c.w - d.w) < 1e-3f);
    terrain::Vertex nearV = v;  // before `from`: as ever
    nearV.pos[2] = -30.0f;
    CHECK(own_ground::bendDrop(pu.bend, nearV.pos[0], nearV.pos[2]) == 0.0f);
    own_ground::Tl2 a{}, b{};
    const bool bentPut = card::putVertex(pu, nearV, false, terrain::kGround, a);
    CHECK(bentPut == card::putVertex(flat, nearV, false, terrain::kGround, b));
    CHECK(a.x == b.x && a.y == b.y && a.z == b.z);
}

// 3.0.29-beta.64: a room's beam, its corner's plain height its ceiling's: whole from well under that, drawn up into it
// as the eye comes there, no more than a line on it from just under it and from above - the shader's sum and the
// processor's the same. What keeps its own height for the plain one - a wall, a roof of rock - never moves
TEST(own_ground_card_draws_a_beam_up_as_the_eye_comes_to_the_ceiling) {
    const hlsl::Shader s;
    const float ceiling = -30.0f, foot = -27.0f;  // the file's heights go down
    float before = ceiling;
    for (float eye = -60.0f; eye <= 0.0f; eye += 0.25f) {
        const float at = card::beamDrawn(foot, ceiling, eye);
        CHECK(std::fabs(at - s.beamDrawn(foot, ceiling, eye)) < 1e-5f);
        CHECK(at >= before && at <= foot);
        CHECK(card::beamDrawn(foot, foot, eye) == foot);
        if (eye - ceiling <= card::kBeamGone) CHECK(at == ceiling);
        if (eye - ceiling >= card::kBeamWhole) CHECK(at == foot);
        before = at;
    }
    CHECK(before == foot);
    // on the card: seen from over the ceiling its corner lies where the ceiling's does
    const card::Putting pu = puttingOf();
    terrain::Vertex beam = vertexOf(0.0f, 0.0f, 0u);
    beam.pos[0] = 20.0f, beam.pos[1] = 313.0f, beam.pos[2] = 90.0f, beam.plain = 310.0f;  // the eye at 300: 10 over it
    terrain::Vertex planks = beam;
    planks.pos[1] = 310.0f;
    const OnCard::Put drawn = cardPuts(pu, beam, false, terrain::kShell, false);
    const OnCard::Put flush = cardPuts(pu, planks, false, terrain::kShell, false);
    CHECK(std::fabs(drawn.x - flush.x) < 1e-3f && std::fabs(drawn.y - flush.y) < 1e-3f);
    const OnCard::Put ground = cardPuts(pu, beam, false, terrain::kGround, false);
    CHECK(std::fabs(ground.y - flush.y) > 1.0f);  // the ground's own plain height is for another thing
}

// 3.0.29-beta.64: a wall by the eye darkens to nothing where the picture cuts it off, whole from some way on
TEST(own_ground_card_a_rooms_wall_by_the_eye_goes_dark) {
    const hlsl::Shader s;
    CHECK(s.nearDark(10.0f) == 0.0f && s.nearDark(5.0f) == 0.0f && s.nearDark(16.0f) == 1.0f);
    float before = 0.0f;
    for (float d = 10.0f; d <= 24.0f; d += 0.5f) {
        CHECK(s.nearDark(d) >= before);
        before = s.nearDark(d);
    }
    CHECK(gpu::nearBit(true) != gpu::nearBit(false));
}

// 3.0.27-beta.53 (F107): a draw's bits for ground_vs - its layer in two of them (the ground's rim over the land as the
// soft pictures), past the squeeze, the map's axes turned, a room's shell: none in another's place
TEST(own_ground_card_a_draws_bits) {
    const map::Axes as{1, 1, 1}, turned{-1, 1, -1}, across{1, -1, 1};
    for (uint8_t layer = 0; layer < terrain::kLayers; ++layer) {
        const uint32_t bits = card::drawBits(layer, false, as), put = bits & 3u;
        CHECK_EQ(bits, layer == terrain::kShell ? put | card::kShellBit : put);
        CHECK_EQ(card::drawBits(layer, true, turned), bits | 4u | 8u | 32u);
        CHECK_EQ(card::drawBits(layer, false, across), bits | 16u);
        CHECK_EQ(put == 2u ? 0.05f : put == 1u ? 0.12f : 0.0f, card::kLift[layer]);  // the shader's lift by them
    }
    CHECK_EQ(card::drawBits(terrain::kRim, false, as), uint32_t(terrain::kSoft));
}
