#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

#include "core/breath.hpp"
#include "core/d3d7.hpp"
#include "core/effect_exe.hpp"
#include "core/frame.hpp"
#include "core/game_camera.hpp"
#include "core/sprite_exe.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.25-beta.13 (the owner 9.12 «Зимние мелочи: ... пар изо рта на морозе. по идее надо»; [effects] season_breath):
// the characters' breath in the frost - a puff at each one's mouth every few seconds, rising, swelling and fading

namespace {

actor_shadows::Layer layer(float x0, float y0, float x1, float y1, float z) {
    actor_shadows::Layer l{};
    const float c[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    for (int i = 0; i < 4; ++i) {
        l.corner[i][0] = c[i][0];
        l.corner[i][1] = c[i][1];
    }
    l.alpha = 1.0f;
    l.topZ = l.bottomZ = z;
    return l;
}

}  // namespace

TEST(breath_figures_stand_on_their_round_shadows) {
    // a character's body and head standing on its round shadow; another shadow with nothing on it; a sprite far off
    std::vector<actor_shadows::Blob> blobs = {{100.0f, 200.0f, 10.0f, 4.0f, 300.0f, 0}, {400.0f, 200.0f, 10.0f, 4.0f,
                                                                                         300.0f, 0}};
    std::vector<actor_shadows::Layer> layers = {layer(90, 150, 110, 200, 300.0f), layer(92, 120, 108, 152, 300.0f),
                                                layer(700, 100, 720, 160, 300.0f)};
    const std::vector<breath::Figure> f = breath::figuresOf(blobs, layers);
    CHECK_EQ(f.size(), size_t(1));
    CHECK(std::fabs(f[0].feetX - 100.0f) < 1e-3f && std::fabs(f[0].feetY - 200.0f) < 1e-3f);
    CHECK(std::fabs(f[0].top - 120.0f) < 1e-3f && std::fabs(f[0].middle - 100.0f) < 1e-3f);
    CHECK(std::fabs(f[0].viewZ - 300.0f) < 1e-3f);
    float x = 0.0f, y = 0.0f;
    breath::mouthOf(f[0], x, y);
    CHECK(std::fabs(x - 100.0f) < 1e-3f);
    CHECK(std::fabs(y - (200.0f - breath::kMouth * 80.0f)) < 1e-3f);
}

TEST(breath_each_breathes_out_in_its_own_rhythm) {
    breath::Tracker t;
    const std::vector<breath::Mouth> two = {{0.0f, -10.0f, 0.0f, 12.0f}, {40.0f, -10.0f, 0.0f, 12.0f}};
    std::set<int> bornA, bornB;  // the breaths' moments, in tenths of a second
    for (int i = 0; i <= 200; ++i) {  // ten seconds
        const float now = float(i) * 0.05f;
        t.update(two, now, 0.0f, 0.0f);
        for (const breath::Puff& p : t.puffs()) (p.x < 20.0f ? bornA : bornB).insert(int(std::lround(p.born * 10.0f)));
    }
    // every kEvery seconds or so: two to four breaths each in ten seconds, and not at the same moments
    CHECK(bornA.size() >= 2 && bornA.size() <= 8);
    CHECK(bornB.size() >= 2 && bornB.size() <= 8);
    CHECK(bornA != bornB);
    // a puff lasts kLife: none older
    for (const breath::Puff& p : t.puffs()) CHECK(10.0f - p.born <= breath::kLife + 0.06f);
    // gone from sight for a while: no more breaths from it
    const std::vector<breath::Mouth> none;
    for (int i = 1; i <= 80; ++i) t.update(none, 10.0f + float(i) * 0.05f, 0.0f, 0.0f);
    CHECK(t.puffs().empty());
}

TEST(breath_a_bounded_number) {
    breath::Tracker t;
    std::vector<breath::Mouth> crowd;
    for (int k = 0; k < 300; ++k) crowd.push_back(breath::Mouth{float(k) * 10.0f, -10.0f, 0.0f, 12.0f});
    for (int i = 0; i <= 100; ++i) {
        t.update(crowd, float(i) * 0.05f, 0.0f, 0.0f);
        CHECK(t.puffs().size() <= breath::kMostPuffs);
    }
    CHECK(!t.puffs().empty());
}

TEST(breath_a_puff_rises_swells_and_fades) {
    breath::Puff p;
    p.x = 0.0f, p.y = -10.0f, p.z = 0.0f, p.born = 5.0f, p.size = 12.0f, p.driftX = 1.0f, p.driftZ = 0.0f;
    breath::PuffNow a, b, c;
    CHECK(breath::puffAt(p, 5.05f, a));
    CHECK(breath::puffAt(p, 5.0f + breath::kLife * 0.3f, b));
    CHECK(breath::puffAt(p, 5.0f + breath::kLife * 0.9f, c));
    CHECK(!breath::puffAt(p, 5.0f + breath::kLife + 0.01f, c) && !breath::puffAt(p, 4.9f, c));
    breath::puffAt(p, 5.0f + breath::kLife * 0.9f, c);
    CHECK(a.radius < b.radius && b.radius < c.radius);  // swelling
    CHECK(c.y < b.y && b.y < a.y);                      // rising (up is -y)
    CHECK(c.x > a.x);                                   // drifting its way
    CHECK(b.thick > a.thick && b.thick > c.thick);       // up fast, then fading
    CHECK(a.thick >= 0.0f && b.thick <= 1.0f);
    CHECK(c.radius < p.size * 0.3f);  // a breath's, a head's size at most
}

TEST(breath_a_mouth_over_the_feet_in_the_world) {
    // the camera at the world's middle looking along +z, its x the world's, its y the world's (down): a character
    // standing 100 away, its feet 20 below the eye's line, its sprite's top 15 units over them
    const float view[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    camera::Projection proj;
    proj.f0 = proj.f1 = 500.0f;
    proj.cx = 400.0f;
    proj.cy = 300.0f;
    proj.nearZ = 1.0f;
    proj.farZ = 4000.0f;
    breath::Figure f;
    f.feetX = 400.0f + 3.0f / 100.0f * 500.0f;
    f.feetY = 300.0f + 20.0f / 100.0f * 500.0f;
    f.viewZ = 100.0f;
    f.top = 300.0f + 5.0f / 100.0f * 500.0f;  // 15 up: y 5
    f.middle = f.feetX + 1.0f / 100.0f * 500.0f;  // the head a unit to the right
    f.nearest = 96.0f;
    breath::Mouth m;
    CHECK(breath::mouthInWorld(f, view, proj, m));
    CHECK(std::fabs(m.height - 15.0f) < 0.01f);
    CHECK(std::fabs(m.y - (20.0f - breath::kMouth * 15.0f)) < 0.01f);
    CHECK(std::fabs(m.x - 4.0f) < 0.01f && std::fabs(m.z - 100.0f) < 0.01f);
    CHECK(std::fabs(m.pull - (100.0f - 96.0f + 1.0f)) < 0.01f);  // before the sprite as the game draws it
    // a tall hat on it: the mouth no higher than kMouthMost
    f.top = 300.0f + (20.0f - 40.0f) / 100.0f * 500.0f;  // 40 up
    CHECK(breath::mouthInWorld(f, view, proj, m));
    CHECK(std::fabs(m.y - (20.0f - breath::kMouthMost)) < 0.01f);
    CHECK(m.height <= breath::kMouthMost / breath::kMouth + 0.01f);
    // the top under the feet, or behind the eye: none
    f.top = f.feetY + 10.0f;
    CHECK(!breath::mouthInWorld(f, view, proj, m));
    f.top = 300.0f;
    f.viewZ = -5.0f;
    CHECK(!breath::mouthInWorld(f, view, proj, m));
}

namespace {

struct TlVertex {
    float x, y, z, rhw;
    uint32_t diffuse, specular;
    float u, v;
};

void quad(FrameRecord& rec, uint32_t state, uint32_t texture, uint8_t effect, uint8_t seed, float x0, float y0, float x1,
          float y1, float u0, float u1, float rhw) {
    const TlVertex q[4] = {{x0, y0, 0.5f, rhw, 0xFFFFFFFFu, 0, u0, 0.0f},
                           {x1, y0, 0.5f, rhw, 0xFFFFFFFFu, 0, u1, 0.0f},
                           {x0, y1, 0.5f, rhw, 0xFFFFFFFFu, 0, u0, 1.0f},
                           {x1, y1, 0.5f, rhw, 0xFFFFFFFFu, 0, u1, 1.0f}};
    DrawCmd d;
    d.state = state;
    d.texture[0] = texture;
    d.effect = effect;
    d.effectSeed = seed;
    d.primitive = d3d7::PT_TRIANGLESTRIP;
    d.fvf = d3d7::FVF_TL1;
    rec.draw(d, q, 4, nullptr, 0);
}

}  // namespace

TEST(breath_characters_from_the_frames_record) {
    // a sprite cache (texture 7, 64x64): a player's frame in its left half, a monster's in its right; a round shadow,
    // the player's frame over it, the monster's over it too, the player's in an interface draw
    FrameRecord rec;
    DrawSetup world, ui;
    ui.ui = true;
    const uint32_t ws = rec.addState(world), us = rec.addState(ui);
    std::vector<uint32_t> pixels(64 * 64, 0xFFFFFFFFu);
    std::vector<SpriteCell> cells(2);
    cells[0].rect = Rect{0, 0, 32, 64};
    cells[0].source = uint8_t(sprite_exe::Source::Player);
    cells[1].rect = Rect{32, 0, 64, 64};
    cells[1].source = uint8_t(sprite_exe::Source::Monster);
    quad(rec, ws, 3, uint8_t(effect_exe::Kind::None), 0, 0, 0, 10, 10, 0, 1, 0.5f);  // the ground, before them
    quad(rec, ws, 5, uint8_t(effect_exe::Kind::Shadow), 9, 90, 196, 110, 204, 0, 1, 1.0f / 300.0f);
    rec.upload(7, 0, Rect{0, 0, 64, 64}, pixels.data(), cells);  // the frames written between the draws
    quad(rec, ws, 7, uint8_t(effect_exe::Kind::None), 9, 90, 120, 110, 200, 0.0f, 0.5f, 1.0f / 296.0f);
    quad(rec, ws, 7, uint8_t(effect_exe::Kind::None), 9, 88, 140, 112, 200, 0.5f, 1.0f, 1.0f / 296.0f);
    quad(rec, us, 7, uint8_t(effect_exe::Kind::None), 9, 90, 100, 110, 200, 0.0f, 0.5f, 1.0f / 296.0f);
    const auto texture = [](uint32_t id, breath::TextureCells& t) {
        if (id != 7) return false;
        static const std::vector<SpriteCell> none;
        t.cells = &none;  // its cells as the record's uploads write them
        t.width = t.height = 64;
        return true;
    };
    std::vector<actor_shadows::Blob> blobs;
    std::vector<actor_shadows::Layer> layers;
    breath::charactersOf(rec, 1, texture, breath::bit(sprite_exe::Source::Player), blobs, layers);
    CHECK_EQ(blobs.size(), size_t(1));
    CHECK_EQ(layers.size(), size_t(1));  // the player's alone: not the monster's, not the interface's
    if (blobs.size() == 1 && layers.size() == 1) {
        CHECK(std::fabs(blobs[0].x - 100.0f) < 1e-3f && std::fabs(blobs[0].y - 200.0f) < 1e-3f);
        CHECK(std::fabs(blobs[0].viewZ - 300.0f) < 0.01f && blobs[0].owner == 9);
        CHECK(std::fabs(layers[0].topZ - 296.0f) < 0.01f && layers[0].owner == 9);
        const std::vector<breath::Figure> f = breath::figuresOf(blobs, layers);
        CHECK(f.size() == 1 && std::fabs(f[0].top - 120.0f) < 1e-3f && std::fabs(f[0].nearest - 296.0f) < 0.01f);
    }
    // the monsters' too when wanted
    breath::charactersOf(rec, 1, texture,
                         breath::bit(sprite_exe::Source::Player) | breath::bit(sprite_exe::Source::Monster), blobs,
                         layers);
    CHECK_EQ(layers.size(), size_t(2));
}

TEST(breath_out_the_way_the_character_faces) {
    // the game draws a sprite facing right as its left-facing frame mirrored (its quad's u the other way round): the
    // breath goes out to that side of the face - right when mirrored, else left
    std::vector<actor_shadows::Blob> blobs = {{100.0f, 200.0f, 10.0f, 4.0f, 300.0f, 0}};
    actor_shadows::Layer l = layer(90, 120, 110, 200, 300.0f);
    for (int i = 0; i < 4; ++i) l.uv[i][0] = l.corner[i][0] < 100.0f ? 0.0f : 1.0f;
    CHECK_EQ(breath::figuresOf(blobs, {l})[0].facing, -1);
    for (int i = 0; i < 4; ++i) l.uv[i][0] = l.corner[i][0] < 100.0f ? 1.0f : 0.0f;  // mirrored
    CHECK_EQ(breath::figuresOf(blobs, {l})[0].facing, 1);
    // in the world: the view's right along the ground, its way; the mouth a little to that side of the head's middle
    const float view[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    camera::Projection proj;
    proj.f0 = proj.f1 = 500.0f;
    proj.cx = 400.0f;
    proj.cy = 300.0f;
    proj.nearZ = 1.0f;
    proj.farZ = 4000.0f;
    breath::Figure f;
    f.feetX = 400.0f, f.feetY = 400.0f, f.viewZ = 100.0f, f.top = 300.0f + 5.0f, f.middle = 400.0f, f.nearest = 99.0f;
    f.facing = -1;
    breath::Mouth m;
    CHECK(breath::mouthInWorld(f, view, proj, m));
    CHECK(std::fabs(m.sideX + 1.0f) < 1e-4f && std::fabs(m.sideZ) < 1e-4f);
    CHECK(m.x < -0.5f);  // left of the head's middle
    // a puff pushed out that way at first, then rising with the wind's drift alone
    breath::Puff p;
    p.size = 20.0f, p.sideX = 1.0f, p.sideZ = 0.0f;
    breath::PuffNow a, b;
    CHECK(breath::puffAt(p, 0.2f, a) && breath::puffAt(p, 1.2f, b));
    CHECK(a.x > 1.0f && b.x > a.x && b.x < breath::kPush * p.size + 0.01f);
}
