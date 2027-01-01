// The leaves of the 3D view's trees as the card draws them again (src/win/gpu/shaders.cpp: leaf_vs)
#include <cmath>

#include "core/foliage.hpp"
#include "core/game_models_card.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;
using hlsl::float3;

namespace {

// a crown with its middle at 100, -30, 50 (up along -y)
struct Crown : hlsl::Shader {
    Crown() { r6 = 100.0f, r7 = -30.0f, r8 = 50.0f; }
};
bool near(float a, float b, float by = 1e-4f) { return std::fabs(a - b) < by; }

}  // namespace

// 3.0.20-beta.51 (the owner's «делай 1-9», 4 - denser crowns in the 3D view): a tree's crown is a few flat cards of
// leaves - from above they cover one another, from the eyes' level their edges and the gaps between them show. Its
// leaves drawn twice more, turned about the crown's middle (its upright line) a sixth and a third of a turn and a
// little smaller - on prt_fild08's commonest tree (나무01, 64 faces) the gaps close
// (/root/uagfx-tools/audit/sunshadow/crown_tree01.png)
TEST(leaves_a_crowns_again_turned_about_its_middle) {
    const Crown s;
    CHECK(foliage::kCrownCopies == 2);
    const float3 sixth = s.leafTurn(gamemodels::kCardLeafTurned), third = s.leafTurn(gamemodels::kCardLeafTurned + 1);
    CHECK(near(sixth.x, 0.5f) && near(sixth.y, std::sqrt(0.75f)) && sixth.z == 0.94f);
    CHECK(near(third.x, -0.5f) && near(third.y, std::sqrt(0.75f)) && third.z == 0.88f);
    // ten aside, ten over the middle: a sixth of a turn about the upright line, 0.94 of the way from the middle
    const float3 p = s.leafTurned({110.0f, -40.0f, 50.0f}, sixth);
    CHECK(near(p.x, 100.0f + 9.4f * 0.5f) && near(p.z, 50.0f + 9.4f * 0.8660254f) && near(p.y, -30.0f - 9.4f));
    const float3 middle{100.0f, -30.0f, 50.0f};
    CHECK(hlsl::all(s.leafTurned(middle, sixth) == middle));  // it stays
    // no size: as it is (the leaves' first drawing)
    CHECK(hlsl::all(s.leafTurned({7.0f, 8.0f, 9.0f}, {1.0f, 0.0f, 0.0f}) == float3(7.0f, 8.0f, 9.0f)));
}

// 3.0.20-beta.73 (the owner on the 3D view: «деревья очень примитивные, когда сверху не так, но когда в 3д там видно
// все недостатки - это не деревья, можно что-то сделать?»): a tree's leaves are flat plates in tiers, made for the
// view from above - from the eyes' level they are seen edge-on, the sky between them. Each leaf face is drawn again,
// stood up on the line from the trunk through its own middle, a little smaller: the tiers get a body (tried on the
// game's own trees: /root/uagfx-tools/audit/trees/crowns2.py). 3.0.20-beta.79 (the owner's verdict on the trial:
// «доработать»): beta.73's two copies, one up and one down, stood in ONE plane - the second the first's mirror over
// it, the fin twice as thick: a wall of leaves. Now one copy a face, up or down by the face's own number
TEST(leaves_a_face_stood_on_the_trunks_line) {
    const Crown s;
    const float3 turn = s.leafTurn(gamemodels::kCardLeafStood);
    const float size = -turn.z;
    CHECK(turn.x == 0.0f && turn.y == 0.0f && size == 0.85f);  // a size under 0: stood, not turned
    // the way by the face's own number
    CHECK(s.leafWay(0) == 1.0f && s.leafWay(1) == -1.0f && s.leafWay(7) == -1.0f && s.leafWay(10) == 1.0f);
    // a flat face of a tier, ten out from the trunk along +x
    const float3 flat[3] = {{108.0f, -30.0f, 50.0f}, {114.0f, -30.0f, 44.0f}, {114.0f, -30.0f, 56.0f}};
    const float3 mid = (flat[0] + flat[1] + flat[2]) / 3.0f;
    float3 a = flat[0], b = flat[1], c = flat[2];
    CHECK(s.leafStood(a, b, c, s.leafWay(4), size));
    // its middle stays; it stands: its corners keep their place along the trunk's line and leave the tier's plane
    const float3 after = (a + b + c) / 3.0f;
    CHECK(near(after.x, mid.x) && near(after.y, mid.y) && near(after.z, mid.z));
    CHECK(near(b.z, 50.0f) && near(c.z, 50.0f));                     // no longer aside: over and under
    CHECK(near(std::fabs(b.y - c.y), 12.0f * size, 1e-3f));          // its width now its height
    CHECK(near(a.y, -30.0f));                                        // the corner on the line stays in the tier
    CHECK(near(b.x - mid.x, (114.0f - mid.x) * size, 1e-3f));        // and a little smaller
    // the next face's copy: the other way up - in the same plane, mirrored (one a face, no fin twice as thick)
    float3 a2 = flat[0], b2 = flat[1], c2 = flat[2];
    CHECK(s.leafStood(a2, b2, c2, s.leafWay(5), size));
    CHECK(near(b2.y + 30.0f, -(b.y + 30.0f), 1e-3f) && near(b2.z, 50.0f));
    // no copy (false, the corners as they are): a face on the trunk's own line (no way out from it)...
    float3 t0(100.0f, -40.0f, 50.0f), t1(100.0f, -41.0f, 50.0f), t2(100.0f, -42.0f, 50.0f);
    CHECK(!s.leafStood(t0, t1, t2, 1.0f, size) && t1.y == -41.0f);
    // ... one that stands already - a bush's upright leaf, a hanging frond
    float3 s0(110.0f, -30.0f, 50.0f), s1(110.0f, -40.0f, 50.0f), s2(116.0f, -35.0f, 50.0f);
    CHECK(!s.leafStood(s0, s1, s2, 1.0f, size) && s1.y == -40.0f && s2.x == 116.0f);
    // a tier's plate that hangs a little is flat enough
    float3 d0(108.0f, -30.0f, 50.0f), d1(114.0f, -27.0f, 44.0f), d2(114.0f, -27.0f, 56.0f);
    CHECK(s.leafStood(d0, d1, d2, 1.0f, size));
}
