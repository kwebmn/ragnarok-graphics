#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "core/actor_shadows.hpp"
#include "core/frame.hpp"
#include "core/game_camera.hpp"
#include "core/sprite_exe.hpp"

namespace uagfx::breath {

// 3.0.25-beta.13 (the owner 9.12 «Зимние мелочи (по умолчанию выключены): ... пар изо рта на морозе. по идее надо»;
// [effects] season_breath): the characters' breath in the frost - a puff of vapour at each one's mouth every few
// seconds, its own rhythm, rising, swelling and fading where it was breathed out (the character walks on from it).
// The world: y down (up is -y), as the footprints'.

// The frame's characters from its record, from the draw `from` on (the first one over the ground, as the characters'
// shadows walk it - win/gpu actor_shadows): the game's round shadows (blobs) and the flat quads of the sprites whose
// source `wanted` has (bit), not the interface's. texture: a texture's sprite cells as they are before the walk and
// its size, false for one not the game's sprite cache; the uploads on the way write its cells anew
struct TextureCells {
    const std::vector<SpriteCell>* cells = nullptr;
    int width = 0, height = 0;
};
using TextureOf = std::function<bool(uint32_t, TextureCells&)>;
constexpr unsigned bit(sprite_exe::Source s) { return 1u << unsigned(s); }
void charactersOf(const FrameRecord& rec, size_t from, const TextureOf& texture, unsigned wanted,
                  std::vector<actor_shadows::Blob>& blobs, std::vector<actor_shadows::Layer>& layers);

// A character on the screen this frame (game pixels): its feet - the round shadow's middle - and their view depth, the
// top of its sprite's layers that stand on them (actor_shadows::standsOn: a player's, an NPC's) and their middle
struct Figure {
    float feetX = 0.0f, feetY = 0.0f, viewZ = 0.0f;
    float top = 0.0f, middle = 0.0f;
    float nearest = 0.0f;  // the view depth its layers are drawn at, the nearest (the game draws a sprite nearer)
    // its face's side on the screen by its top layer: +1 right (the game draws a right-facing frame as the left-facing
    // one mirrored - its quad's u the other way round), -1 left (or to the front, back: none told); 0 not known
    int facing = 0;
};
// Each blob with a layer standing on it - its figure (a blob with none: none, kMostFigures at most)
constexpr size_t kMostFigures = 48;
std::vector<Figure> figuresOf(const std::vector<actor_shadows::Blob>& blobs,
                              const std::vector<actor_shadows::Layer>& layers);
// The mouth on the screen: kMouth of the way up from the feet to the top, at the middle (a character's head is the
// top third of it, the mouth a quarter up the head)
constexpr float kMouth = 0.78f;
void mouthOf(const Figure& f, float& x, float& y);

// A mouth in the world this frame and the character's height (world units: the puffs' size goes with it); pull: how
// much nearer the eye its sprite is drawn than it stands (world units) - its puffs drawn as near, before its face
struct Mouth {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float height = 12.0f;
    float pull = 0.0f;
    float sideX = 0.0f, sideZ = 0.0f;  // its face's way along the ground (the view's right or left; 0 none)
};
// The figure's mouth in the world: its feet taken back at their depth; the height over them (along the world's up,
// -y) its sprite's top stands at on the screen - the character's height - and the mouth kMouth of that, kMouthMost
// at most (a tall hat is no taller face: 2.7.44's breath at 15 was at the face); its head's middle along the view's
// side. False: behind the eye, the top not over the feet
constexpr float kMouthMost = 16.0f;
constexpr float kMouthSide = 0.05f;  // of the height: the mouth off the head's middle to its face's side
bool mouthInWorld(const Figure& f, const float* viewToWorld, const camera::Projection& proj, Mouth& out);

// A breath's puff: where it was breathed out, when (seconds), its drift along the ground (units a second: the wind's
// and its own), the character's height, a number of its own (0-1) for its look
struct Puff {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float born = 0.0f;
    float driftX = 0.0f, driftZ = 0.0f;
    float size = 12.0f;
    float seed = 0.0f;
    float pull = 0.0f;                 // its character's (Mouth)
    float sideX = 0.0f, sideZ = 0.0f;  // its face's way (Mouth): breathed out that way
};
constexpr float kLife = 1.6f;      // seconds a puff lasts
constexpr float kPush = 0.22f;     // of the height: how far a breath goes out its face's way, slowing to a stop
constexpr float kEvery = 3.2f;     // seconds between a character's breaths, 0.8-1.2 of it by the character
constexpr float kSame = 4.0f;      // world units: a mouth this near last frame's is the same character's
constexpr float kForgotten = 1.0f;  // seconds unseen: the character gone
constexpr size_t kMostPuffs = 96;

// The characters followed from frame to frame by their mouths; each breathes out every kEvery seconds or so - two
// puffs a breath, the second a moment after the first and a little off it; the oldest puffs go first past kMostPuffs
class Tracker {
public:
    void update(const std::vector<Mouth>& mouths, float time, float windX, float windZ);
    const std::vector<Puff>& puffs() const { return puffs_; }
    void clear();

private:
    struct Breather {
        Mouth at;
        float next = 0.0f, seen = 0.0f;
        uint32_t seed = 0;
    };
    std::vector<Breather> breathers_;
    std::vector<Puff> puffs_;
    uint32_t seeds_ = 0;
};

// The frame's mouths: the players' figures in its record (charactersOf from `from`, figuresOf) each taken into the
// world (mouthInWorld)
std::vector<Mouth> mouthsOf(const FrameRecord& rec, size_t from, const TextureOf& texture, const float* viewToWorld,
                            const camera::Projection& proj);

// A puff at `time`: its middle - pushed out its face's way (kPush of the height, the most of it in its first half
// second), risen a fifth of the character's height over its life, drifted its way - its radius
// (from 0.06 to 0.24 of the height) and how thick (0-1: up within a tenth of its life, then fading); false: not yet
// breathed out or gone
struct PuffNow {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float radius = 0.0f, thick = 0.0f;
};
bool puffAt(const Puff& p, float time, PuffNow& out);

}  // namespace uagfx::breath
