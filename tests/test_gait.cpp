#include <cmath>
#include <string>
#include <vector>

#include "core/actor_shadows.hpp"
#include "core/breath.hpp"
#include "core/d3d7.hpp"
#include "core/effect_exe.hpp"
#include "core/frame.hpp"
#include "core/gait.hpp"
#include "core/sprite_exe.hpp"
#include "test.hpp"

using namespace uagfx;
using gait::Gait;

// 3.0.25-beta.42 (the owner 11.12 on the footprints page's 2: «так норм»): each leaves its own print by how it goes -
// legs their feet, hoppers a round dent where they land, crawlers one furrow, flyers and ghosts nothing

namespace {

// a monster's sprite as the game asks for it: data\sprite\몬스터\<name>.spr (cp949)
std::string monster(const std::string& name) { return "data\\sprite\\\xB8\xF3\xBD\xBA\xC5\xCD\\" + name + ".spr"; }

Gait of(const std::string& path) { return gait::ofSprite(path.c_str()); }

actor_shadows::Layer layer(float x0, float y0, float x1, float y1, float z, uint8_t owner, Gait g) {
    actor_shadows::Layer l{};
    const float c[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    for (int i = 0; i < 4; ++i) {
        l.corner[i][0] = c[i][0];
        l.corner[i][1] = c[i][1];
    }
    l.alpha = 1.0f;
    l.topZ = l.bottomZ = z;
    l.owner = owner;
    l.gait = uint8_t(g);
    return l;
}

struct TlVertex {
    float x, y, z, rhw;
    uint32_t diffuse, specular;
    float u, v;
};

void quad(FrameRecord& rec, uint32_t state, uint32_t texture, uint8_t effect, uint8_t seed, float x0, float y0,
          float x1, float y1, float u0, float u1, float rhw) {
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

TEST(gait_of_a_monsters_sprite_by_its_file) {
    CHECK(of(monster("poring")) == Gait::Hop);
    CHECK(of(monster("POPORING")) == Gait::Hop);  // the game's paths in any case
    CHECK(of(monster("mimic")) == Gait::Hop);
    CHECK(of(monster("roda_frog")) == Gait::Hop);
    CHECK(of(monster("lunatic")) == Gait::Hop);
    CHECK(of(monster("fabre")) == Gait::Crawl);
    CHECK(of(monster("snake")) == Gait::Crawl);
    CHECK(of(monster("ambernite")) == Gait::Crawl);
    CHECK(of(monster("creamy")) == Gait::None);
    CHECK(of(monster("chocho")) == Gait::None);  // the ChonChon's file
    CHECK(of(monster("whisper")) == Gait::None);
    CHECK(of(monster("orc_warrior")) == Gait::Feet);  // legs: in none of the lists
    CHECK(of(monster("isilla")) == Gait::Feet);
    // the game's other copies of one: an event's, a guardian's, a new one's, Christmas's, a costume's (a Korean word
    // after it)
    CHECK(of(monster("e_angry_mimic")) == Gait::Hop);
    CHECK(of(monster("g_spring_rabbit")) == Gait::Hop);
    CHECK(of(monster("n_mimic")) == Gait::Hop);
    CHECK(of(monster("xm_marionette")) == Gait::None);
    CHECK(of(monster("xmas_lunatic")) == Gait::Hop);
    CHECK(of(monster("whisper_\xBF\xB5\xC8\xA5\xB0\xED\xB8\xAE_")) == Gait::None);  // whisper_영혼고리_
    // an underscore at the end is another monster's: the Deleter flying, the one on the ground walks
    CHECK(of(monster("deleter_")) == Gait::None);
    CHECK(of(monster("deleter")) == Gait::Feet);
    // the homunculi too: the bird flies, the jelly hops, the beast walks
    CHECK(of("data\\sprite\\homun\\filir.spr") == Gait::None);
    CHECK(of("data\\sprite\\homun\\vanilmirth_h2.spr") == Gait::Hop);
    CHECK(of("data\\sprite\\homun\\amistr.spr") == Gait::Feet);
    // the players and the NPCs walk; the rest are nobody's
    CHECK(of("data\\sprite\\\xC0\xCE\xB0\xA3\xC1\xB7\\body\\novice.spr") == Gait::Feet);
    CHECK(of("data\\sprite\\npc\\4_f_kafra1.spr") == Gait::Feet);
    CHECK(of("data\\sprite\\\xBE\xC6\xC0\xCC\xC5\xDB\\poring.spr") == Gait::Unknown);  // an item named so
    CHECK(gait::ofSprite(nullptr) == Gait::Unknown);
}

TEST(gait_of_a_round_shadow_by_the_layers_on_it) {
    // three round shadows (game pixels, 300 away): a poring's body and its hat on the first, a player on the second,
    // nobody on the third
    const std::vector<actor_shadows::Blob> blobs{
        {100, 200, 10, 4, 300, 9}, {300, 200, 10, 4, 300, 5}, {500, 200, 10, 4, 300, 7}};
    const std::vector<actor_shadows::Layer> layers{layer(90, 170, 110, 200, 299, 9, Gait::Hop),
                                                   layer(92, 160, 108, 175, 299, 9, Gait::Feet),
                                                   layer(290, 140, 310, 200, 299, 5, Gait::Feet)};
    const std::vector<Gait> g = gait::ofShadows(blobs, layers);
    CHECK_EQ(g.size(), size_t(3));
    if (g.size() == 3) {
        CHECK(g[0] == Gait::Hop);  // its own body's way, not its hat's
        CHECK(g[1] == Gait::Feet);
        CHECK(g[2] == Gait::Unknown);
    }
}

TEST(gait_of_the_frames_round_shadows_by_their_draws) {
    // a sprite cache (texture 7, 64x64): a poring's frame in its left half, a player's in its right; two round
    // shadows, the poring over the first, the player over the second
    FrameRecord rec;
    DrawSetup world;
    const uint32_t ws = rec.addState(world);
    std::vector<uint32_t> pixels(64 * 64, 0xFFFFFFFFu);
    std::vector<SpriteCell> cells(2);
    cells[0].rect = Rect{0, 0, 32, 64};
    cells[0].source = uint8_t(sprite_exe::Source::Monster);
    cells[0].gait = uint8_t(Gait::Hop);
    cells[1].rect = Rect{32, 0, 64, 64};
    cells[1].source = uint8_t(sprite_exe::Source::Player);
    cells[1].gait = uint8_t(Gait::Feet);
    quad(rec, ws, 3, uint8_t(effect_exe::Kind::None), 0, 0, 0, 10, 10, 0, 1, 0.5f);  // the ground, before them
    quad(rec, ws, 5, uint8_t(effect_exe::Kind::Shadow), 9, 90, 196, 110, 204, 0, 1, 1.0f / 300.0f);   // draw 1
    rec.upload(7, 0, Rect{0, 0, 64, 64}, pixels.data(), cells);  // the frames written between the draws
    quad(rec, ws, 7, uint8_t(effect_exe::Kind::None), 9, 90, 170, 110, 200, 0.0f, 0.5f, 1.0f / 299.0f);
    quad(rec, ws, 5, uint8_t(effect_exe::Kind::Shadow), 4, 290, 196, 310, 204, 0, 1, 1.0f / 300.0f);  // draw 3
    quad(rec, ws, 7, uint8_t(effect_exe::Kind::None), 4, 290, 140, 310, 200, 0.5f, 1.0f, 1.0f / 299.0f);
    const auto texture = [](uint32_t id, breath::TextureCells& t) {
        if (id != 7) return false;
        static const std::vector<SpriteCell> none;
        t.cells = &none;  // its cells as the record's uploads write them
        t.width = t.height = 64;
        return true;
    };
    const std::vector<gait::ShadowGait> shadows = gait::shadowsOf(rec, 1, texture);
    CHECK_EQ(shadows.size(), size_t(2));
    CHECK(gait::at(shadows, 1) == Gait::Hop);
    CHECK(gait::at(shadows, 3) == Gait::Feet);
    CHECK(gait::at(shadows, 2) == Gait::Unknown);  // not a shadow's draw
    CHECK(gait::at({}, 1) == Gait::Unknown);
}
