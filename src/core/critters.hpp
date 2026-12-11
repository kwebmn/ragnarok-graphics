#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "core/game_camera.hpp"
#include "core/living.hpp"
#include "core/torch.hpp"

namespace uagfx::critters {

// 1.7, the living world's creatures and particles (win/gpu/critters.cpp draws them with critters_ps): butterflies
// by day, leaves falling from the crowns, embers rising from the fires, drops where a step goes into the
// water, drips in the caves, bubbles under the sea. They live in the game's world (up along -y; a character's mouth
// about 15 units over its feet - 2.7.44, not the 7 units tall once written here) about the player; the renderer turns
// them to the screen each frame.
enum Kind : uint8_t {
    Butterfly = 1,
    Dragonfly = 2,
    // 3, 4: a bird pecking on the ground, one flying off - the flock gone in 3.0.25-beta.41 (the owner 11.12: «утки на
    // снегу не очень смотрятся. давай вообще утки убери»)
    Leaf = 5,
    Ember = 6,
    // 7: a puff of breath - gone in 2.7.45
    Droplet = 8,
    Bubble = 9,
    Drip = 10,
    Ring = 11,    // on the ground, flat
    Shadow = 12,  // on the ground, flat
    // 13: the light from above under the sea - the renderer's own, over the whole picture
    Firefly = 14,  // 2.6.11: a light over the grass at night, blinking (p1 how lit, 0-1)
};

struct Point {
    float x = 0, y = 0, z = 0;
};

// One to draw: where (the world), how large (world units), its kind's numbers (critters_ps): a phase, a colour or a
// heading - `heading` a direction in the world along the ground, turned to the screen by the renderer.
struct Sprite {
    Point at;
    Kind kind = Butterfly;
    float size = 1.0f;
    float p1 = 0.0f, p2 = 0.0f;
    float alpha = 1.0f;
    float headingX = 0.0f, headingZ = 0.0f;  // 0, 0: none
};

struct Switches {
    bool butterflies = false;
    bool dragonflies = false;  // 2.4: over the water, with the butterflies (a box of their own under them)
    bool leaves = false;
    bool embers = false;
    bool splashes = false;
    bool drips = false;
    bool underwater = false;
    bool nightFireflies = false;  // 2.6.11: over the grass from dusk to dawn
    bool any() const {
        return butterflies || leaves || embers || splashes || drips || underwater || nightFireflies;
    }
};

constexpr float kFlyingWide = 0.4f;  // 3.0.20-beta.48: a butterfly's wings 1 unit across, a character 16 tall

struct Crown {  // a tree's leaves drawn this frame
    Point centre;
    float radius = 3.0f;
};

struct Frame {
    double now = 0.0;   // seconds
    float dt = 0.0f;    // since the last frame, at most 0.1
    Point centre;       // the player (the point the camera looks at); nothing lives without it
    bool centreKnown = false;
    std::vector<Point> feet;    // the characters' feet this frame
    std::vector<Point> steps;   // the steps that began this frame
    std::vector<Point> fires;   // the flames' tips (fireOf)
    std::vector<Crown> crowns;  // the trees in sight
    float waterLevel = 0.0f;    // the water's height, when known
    bool waterKnown = false;
    float day = 1.0f;     // 0-1: daylight (living::daytime)
    float night = 0.0f;   // 0-1
    // 3.0.20-beta.48: the flying creatures' size's share (butterflies, dragonflies, fireflies, the butterflies'
    // shadows) - sized for the top view; the renderers give kFlyingWide of it in the 3D view. (Not "small": rpcndr.h
    // makes it char)
    float flyingSize = 1.0f;
};

// 2.6.12: where a flame the game drew burns in the world - its tip, four fifths of the way up from its base, back
// from the screen by the game's projection and the camera backwards (view -> world, 4 x 3 rows): the embers rise
// from it. false for a flame with no depth.
bool fireOf(const torch::Flame& f, const camera::Projection& p, const float viewToWorld[12], Point& out);

// 2.7.35: a step into the water - one wades there, the step on the bed: its height (up is -y) from 0.2 over the water
// to 20 under it (deeper: a special map's floor, no place to wade). Drops fly up from it (World::update)
bool wades(float stepY, float waterLevel);
// 3.0.25-beta.43 (the desktop check 11.12: splashes on prt_fild00's dry road, its ground at 3, its water at 12):
// whether the map's own ground at a step lies over the map's water by more than a unit - no splash there, whatever
// height was noted for the step; false when either is not known
bool dryGround(bool groundKnown, float ground, bool waterKnown, float waterLevel);

class World {
public:
    void setPlace(const living::Place& p);  // a new map: everything goes
    void update(const Switches& on, const Frame& f);
    const std::vector<Sprite>& sprites() const { return out_; }

private:
    struct Fly {
        Point at;
        float altitude = 3.0f, heading = 0.0f, phase = 0.0f, colour = 0.0f;
        bool dragonfly = false;
        float hover = 0.0f;  // a dragonfly's wait before its next dart
        Point target;
    };
    struct Mote {  // what falls, rises or flies off: leaves, embers, puffs, drops, bubbles
        Kind kind = Leaf;
        Point at, v;
        float age = 0.0f, life = 1.0f, size = 0.3f, spin = 0.0f, colour = 0.0f, ground = 0.0f;
        bool landed = false;
    };
    struct DripSpot {
        Point at;
        float period = 3.0f, offset = 0.0f;
    };
    struct Vent {
        Point at;
        float next = 0.0f;
    };
    struct Glow {  // 2.6.11: a firefly in the grass at night
        Point at;
        float heading = 0.0f, phase = 0.0f, period = 3.0f, altitude = 1.0f;
    };

    float random();  // 0-1
    Point around(const Point& c, float near, float far);
    void flies(const Switches& on, const Frame& f);
    void motes(const Switches& on, const Frame& f);
    void drips(const Switches& on, const Frame& f);
    void fireflies(const Switches& on, const Frame& f);  // 2.6.11

    living::Place place_;
    uint32_t seed_ = 0x9e3779b9u;
    std::vector<Fly> flies_;
    std::vector<Mote> motes_;
    std::vector<DripSpot> drips_;
    std::vector<Vent> vents_;
    std::vector<Glow> glows_;
    float fireCarry_ = 0.0f, leafCarry_ = 0.0f;
    std::vector<Sprite> out_;
};

constexpr size_t kMaxSprites = 192;

}  // namespace uagfx::critters
