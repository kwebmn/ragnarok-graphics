// 3.0.27-beta.46 (TestHD 22.12, Hugel's north and cmd_fild08's slopes: the 3D view's land past a map's edges one flat
// colour, no grass nor sand in it): the states the own ground's pictures are drawn with (core/ground_states) - the game
// has its ground's picture stage clamped for the whole run (uaRO.exe 0x4041b8) and the land's pictures go on past 1
#include "core/ground_states.hpp"
#include "core/terrain.hpp"
#include "test.hpp"

using namespace uagfx;
using own_ground::Edges;

namespace {

// the game's ground as the driver learns it: the picture times the light, the lightmap's (colour and light) over it;
// the picture's stage clamped, the lightmap's to a black border
DrawSetup gamesGround() {
    DrawSetup s;
    s.zEnable = s.zWrite = true;
    s.cull = d3d7::CULL_CCW;
    s.fog = true;
    s.fogColor = 0x00203040u;
    StageSetup& a = s.stage[0];
    a.colorOp = d3d7::TOP_MODULATE, a.colorArg1 = d3d7::TA_TEXTURE, a.colorArg2 = d3d7::TA_DIFFUSE;
    a.alphaOp = d3d7::TOP_SELECTARG1, a.alphaArg1 = d3d7::TA_TEXTURE, a.alphaArg2 = d3d7::TA_CURRENT;
    a.addressU = a.addressV = d3d7::TADDRESS_CLAMP;
    a.magFilter = d3d7::TFG_LINEAR, a.minFilter = d3d7::TFN_LINEAR, a.mipFilter = d3d7::TFP_NONE;
    StageSetup& b = s.stage[1];
    b = a;
    b.colorOp = d3d7::TOP_MODULATEALPHA_ADDCOLOR, b.colorArg2 = d3d7::TA_CURRENT;
    b.texCoord = 1;
    b.addressU = b.addressV = d3d7::TADDRESS_BORDER;
    b.borderColor = 0xFF000000u;
    b.mipFilter = d3d7::TFP_LINEAR;
    return s;
}

}  // namespace

TEST(ground_states_the_maps_own_cells_as_the_game_has_them) {
    const DrawSetup like = gamesGround();
    const DrawSetup s = own_ground::stateOf(like, terrain::kGround, false, Edges::Game, 0);
    DrawSetup want = like;
    want.cull = d3d7::CULL_NONE;                 // the axes may turn the cells over
    want.stage[0].mipFilter = d3d7::TFP_LINEAR;  // the pictures' mipmaps
    want.stage[1].mipFilter = d3d7::TFP_NONE;    // the lightmaps' one level
    CHECK(s == want);
}

TEST(ground_states_the_lands_pictures_repeated_the_chunks_own_clamped) {
    for (const uint32_t games : {d3d7::TADDRESS_CLAMP, d3d7::TADDRESS_WRAP, d3d7::TADDRESS_MIRROR}) {
        DrawSetup like = gamesGround();
        like.stage[0].addressU = like.stage[0].addressV = uint8_t(games);
        for (const uint8_t layer : {terrain::kGround, terrain::kSoft}) {
            const DrawSetup land = own_ground::stateOf(like, layer, false, Edges::Repeat, 0);
            CHECK(land.stage[0].addressU == d3d7::TADDRESS_WRAP && land.stage[0].addressV == d3d7::TADDRESS_WRAP);
            const DrawSetup tile = own_ground::stateOf(like, layer, false, Edges::Clamp, 0);
            CHECK(tile.stage[0].addressU == d3d7::TADDRESS_CLAMP && tile.stage[0].addressV == d3d7::TADDRESS_CLAMP);
            // the lightmaps' stage never touched
            CHECK(land.stage[1].addressU == d3d7::TADDRESS_BORDER && tile.stage[1].addressV == d3d7::TADDRESS_BORDER);
        }
        const DrawSetup cells = own_ground::stateOf(like, terrain::kGround, false, Edges::Game, 0);
        CHECK(cells.stage[0].addressU == games && cells.stage[0].addressV == games);
    }
}

// 3.0.29-beta.63: a room's walls and ceilings as its ground, but for the side they are seen from behind
TEST(ground_states_a_rooms_shell_as_its_ground_but_not_from_behind) {
    const DrawSetup like = gamesGround();
    for (const Edges edges : {Edges::Game, Edges::Repeat})
        for (const bool keyed : {false, true})
            for (const uint32_t behind : {d3d7::CULL_CW, d3d7::CULL_CCW}) {
                const DrawSetup s = own_ground::stateOf(like, terrain::kShell, keyed, edges, 2, uint8_t(behind));
                DrawSetup want = own_ground::stateOf(like, terrain::kGround, keyed, edges, 2, uint8_t(behind));
                CHECK(want.cull == d3d7::CULL_NONE);  // the ground itself from both sides, whatever is told
                want.cull = uint8_t(behind);
                CHECK(s == want);
            }
    CHECK(own_ground::stateOf(like, terrain::kShell, false, Edges::Game, 0).cull == d3d7::CULL_NONE);
}

namespace {

// how a triangle of the map's file runs on the screen: above 0 clockwise (x to the right, y down)
float turnOnScreen(const own_ground::View& view, const map::Axes& axes, const float at[3][3]) {
    const camera::Projection p = camera::projectionFor(800, 600);
    own_ground::Tl2 on[3]{};
    for (int k = 0; k < 3; ++k) CHECK(own_ground::place(view, p, axes, at[k], on[k]));
    return (on[1].x - on[0].x) * (on[2].y - on[0].y) - (on[1].y - on[0].y) * (on[2].x - on[0].x);
}

}  // namespace

// A wall and a ceiling seen from before and from behind, the map's axes turned every way, the view itself mirrored or
// not: behindOf names the way round they run when seen from behind
TEST(ground_states_the_side_a_shell_is_seen_from_behind_by) {
    // both wound so that (b - a) x (c - a) points to the side they are seen from: the wall's +z, the ceiling's +y
    // (down)
    const float wall[3][3] = {{-10, -10, 0}, {10, -10, 0}, {-10, 10, 0}};
    const float ceiling[3][3] = {{-10, 0, -10}, {-10, 0, 10}, {10, 0, -10}};
    int seen = 0;
    for (const int mirrored : {0, 1})
        for (int turned = 0; turned < 8; ++turned) {
            const map::Axes axes{int8_t(turned & 1 ? -1 : 1), int8_t(turned & 2 ? -1 : 1), int8_t(turned & 4 ? -1 : 1)};
            for (const int from : {1, -1})        // its seen side, its back
                for (const bool above : {false, true}) {
                    // the eye 100 before the face along its own way in the world, looking back at it, a little aside
                    const float way[3] = {0.0f, above ? float(from * axes.y) : 0.0f,
                                          above ? 0.0f : float(from * axes.z)};
                    own_ground::View v{};
                    // forward = -way; right and down across it: r[0 3 6] the right, r[1 4 7] the down, r[2 5 8] on
                    const float on[3] = {-way[0], -way[1], -way[2]};
                    const float down[3] = {0.0f, above ? 0.0f : 1.0f, above ? 1.0f : 0.0f};
                    // right = down x on (x right, y down, z on: right-handed), mirrored: the other way
                    float right[3] = {down[1] * on[2] - down[2] * on[1], down[2] * on[0] - down[0] * on[2],
                                      down[0] * on[1] - down[1] * on[0]};
                    for (float& r : right) r *= mirrored ? -1.0f : 1.0f;
                    for (int k = 0; k < 3; ++k)
                        v.r[k * 3] = right[k], v.r[k * 3 + 1] = down[k], v.r[k * 3 + 2] = on[k],
                                    v.eye[k] = way[k] * 100.0f + right[k] * 3.0f + down[k] * 2.0f;
                    const float turn = turnOnScreen(v, axes, above ? ceiling : wall);
                    CHECK(turn != 0.0f);
                    const bool clockwise = turn > 0.0f;
                    const uint8_t behind = own_ground::behindOf(v, axes);
                    // left out exactly when seen from behind
                    CHECK_EQ(behind == d3d7::CULL_CW ? clockwise : !clockwise, from < 0);
                    ++seen;
                }
        }
    CHECK_EQ(seen, 64);
}

TEST(ground_states_a_keyed_picture_cut_whatever_its_edges) {
    const DrawSetup like = gamesGround();
    for (const Edges edges : {Edges::Game, Edges::Clamp, Edges::Repeat}) {
        const DrawSetup s = own_ground::stateOf(like, terrain::kGround, true, edges, 0);
        CHECK(s.colorKey && s.alphaTest && s.alphaFunc == d3d7::CMP_GREATEREQUAL && s.alphaRef == 0x80);
        CHECK(s.zWrite && !s.blend);
        const DrawSetup plain = own_ground::stateOf(like, terrain::kGround, false, edges, 0);
        CHECK(s.stage[0] == plain.stage[0] && s.stage[1] == plain.stage[1]);
    }
}

// the strips between the map's textures (their alpha the noise's, the shader's): blended over, no depth written
TEST(ground_states_the_strips_blended_over_the_cells) {
    const DrawSetup like = gamesGround();
    for (const uint8_t layer : {terrain::kOwnBand, terrain::kNeighbour})
        for (const int view : {0, 1, 2}) {
            const DrawSetup s = own_ground::stateOf(like, layer, false, Edges::Game, view);
            CHECK(s.blend && s.srcBlend == d3d7::BLEND_SRCALPHA && s.dstBlend == d3d7::BLEND_INVSRCALPHA);
            CHECK(!s.zWrite && s.zEnable && !s.alphaTest);
            CHECK(s.zFunc == (view == 2 ? d3d7::CMP_ALWAYS : d3d7::CMP_LESSEQUAL));
        }
}

// a picture laid softly over another on the land (terrain::kSoft): as much of it as its corners' alpha says - the
// picture's own alpha times theirs after both stages, the light on it the same as under it
TEST(ground_states_a_soft_picture_as_much_as_its_corners_say) {
    const DrawSetup like = gamesGround();
    const DrawSetup under = own_ground::stateOf(like, terrain::kGround, false, Edges::Repeat, 0);
    for (const int view : {0, 2}) {
        const DrawSetup s = own_ground::stateOf(like, terrain::kSoft, false, Edges::Repeat, view);
        CHECK(s.blend && s.srcBlend == d3d7::BLEND_SRCALPHA && s.dstBlend == d3d7::BLEND_INVSRCALPHA);
        CHECK(!s.zWrite && s.zEnable && s.zFunc == d3d7::CMP_LESSEQUAL && !s.alphaTest);
        CHECK(s.stage[0].alphaOp == d3d7::TOP_MODULATE);
        CHECK(s.stage[0].alphaArg1 == d3d7::TA_TEXTURE && s.stage[0].alphaArg2 == d3d7::TA_DIFFUSE);
        CHECK(s.stage[1].alphaOp == d3d7::TOP_DISABLE);  // the alpha so far passes through
        for (int k = 0; k < 2; ++k) {
            CHECK(s.stage[k].colorOp == under.stage[k].colorOp);
            CHECK(s.stage[k].colorArg1 == under.stage[k].colorArg1 && s.stage[k].colorArg2 == under.stage[k].colorArg2);
            CHECK(s.stage[k].addressU == under.stage[k].addressU && s.stage[k].mipFilter == under.stage[k].mipFilter);
        }
        CHECK(s.fog == under.fog && s.fogColor == under.fogColor && s.cull == under.cull);
    }
}

// 3.0.27-beta.53 (F107): the ground's own pictures going on over the land (terrain::kRim) as the soft ones, over them -
// but as the ground's cells have them at their edges (the game's way)
TEST(ground_states_the_grounds_rim_as_the_soft_pictures) {
    const DrawSetup like = gamesGround();
    static_assert(terrain::kRim > terrain::kSoft && terrain::kRim < terrain::kLayers);
    for (const Edges edges : {Edges::Game, Edges::Clamp, Edges::Repeat})
        for (const int view : {0, 2})
            CHECK(own_ground::stateOf(like, terrain::kRim, false, edges, view) ==
                  own_ground::stateOf(like, terrain::kSoft, false, edges, view));
    CHECK(terrain::soft(terrain::kSoft) && terrain::soft(terrain::kRim));
    CHECK(!terrain::soft(terrain::kGround) && !terrain::soft(terrain::kOwnBand) && !terrain::soft(terrain::kNeighbour));
}

// 3.0.27-beta.69 (TestHD 26.12, mjolnir_07 215,370 looking north: the next map's trees and bridge not there till the
// camera had turned to one of the map's own trees): the models' state before the game has drawn any of its own on the
// map - as it draws them on every map (441 lines of the players' logs, one and the same): alpha test 1 (func 7, ref
// 207), colour key 1, depth 1/1 (func 4), blend 0, stage 0 colour 4 alpha 4
TEST(ground_states_the_models_before_the_games_first) {
    DrawSetup like = gamesGround();  // whatever the ground's own is
    like.blend = true, like.srcBlend = d3d7::BLEND_SRCALPHA, like.dstBlend = d3d7::BLEND_INVSRCALPHA;
    like.zEnable = like.zWrite = false, like.zFunc = d3d7::CMP_ALWAYS;
    like.stage[0].colorOp = like.stage[0].alphaOp = d3d7::TOP_SELECTARG1;
    like.stage[0].colorArg1 = like.stage[0].alphaArg1 = d3d7::TA_CURRENT;
    like.stage[0].colorArg2 = like.stage[0].alphaArg2 = d3d7::TA_CURRENT;
    like.stage[0].texCoord = 1;
    const DrawSetup s = own_ground::modelStateOf(like);
    CHECK(s.zEnable && s.zWrite && s.zFunc == 4);
    CHECK(s.cull == d3d7::CULL_NONE);
    CHECK(!s.blend && s.srcBlend == d3d7::BLEND_ONE && s.dstBlend == d3d7::BLEND_ZERO);
    CHECK(s.alphaTest && s.alphaFunc == 7 && s.alphaRef == 207 && s.colorKey);
    const StageSetup& a = s.stage[0];
    CHECK(a.colorOp == 4 && a.colorArg1 == d3d7::TA_TEXTURE && a.colorArg2 == d3d7::TA_DIFFUSE);
    CHECK(a.alphaOp == 4 && a.alphaArg1 == d3d7::TA_TEXTURE && a.alphaArg2 == d3d7::TA_DIFFUSE);
    CHECK(s.stage[1] == StageSetup{});  // one picture: no lightmap over it
    // the map's fog, and what the game sets once for its whole run: the picture's filters, its edges
    CHECK(s.fog && s.fogColor == like.fogColor);
    CHECK(a.magFilter == like.stage[0].magFilter && a.minFilter == like.stage[0].minFilter);
    CHECK(a.addressU == like.stage[0].addressU && a.addressV == like.stage[0].addressV && a.texCoord == 0);
    like.fog = false, like.fogColor = 0;
    CHECK(!own_ground::modelStateOf(like).fog);
}
