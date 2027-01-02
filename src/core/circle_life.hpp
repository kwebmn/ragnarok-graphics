#pragma once
#include <cstdint>

namespace uagfx::herocircle {

// 3.0.29-beta.90: what the character's circle lives by (core/circle_draw shows it): its shares glide, the part of the
// HP just lost stays a moment as a light stripe and flows away, the liquid splashes at a blow, the character flinches,
// turns its side in a fight and looks about it while nothing happens

// The character's pictures, one after another: standing (looking here and there), on its guard, struck, casting; the
// last one more: fallen, in grey
struct Counts {
    int stand = 0, ready = 0, hurt = 0, cast = 0;
    int all() const { return stand > 0 ? stand + ready + hurt + cast + 1 : 0; }
};

// What the game says this frame
struct Now {
    int hp = 1, hpMost = 1, sp = 1, spMost = 1;
    bool low = false;
    int pose = 0;  // its action's kind (the .act's: 0 stands, 4 on its guard, 5 10 11 strikes, 6 struck, 12 casts)
    Counts pictures;
};

struct Shown {
    float hp = 1, sp = 1;
    float lost = 1, lostShown = 0;  // the stripe's upper end, how bright it is
    bool low = false;
    float alarm = 0;  // the red glow round it
    float flash = 0, heal = 0, cast = 0, gold = 0;  // the light in it: red, green, blue, a new level's
    float turn = 0;   // the level's rays (radians)
    float slosh = 0;  // the liquid's waves over their own
    float bump = 1;   // the level's plate
    int picture = 0;
    bool moving = false;  // the liquid's waves and bubbles go
    double ms = 0;        // ... by this clock

    bool operator==(const Shown& o) const {
        return hp == o.hp && sp == o.sp && lost == o.lost && lostShown == o.lostShown && low == o.low &&
               alarm == o.alarm && flash == o.flash && heal == o.heal && cast == o.cast && gold == o.gold &&
               turn == o.turn && slosh == o.slosh && bump == o.bump && picture == o.picture && moving == o.moving &&
               ms == o.ms;
    }
};

class Life {
public:
    void struck(uint64_t now) { struckAt_ = now; }  // a blow came: the HP it takes is a blow's
    void skill(uint64_t now) {  // one after another - a light now and then, not one that never goes out
        fightAt_ = now;
        if (since(now, castAt_) >= 600) castAt_ = now;
    }
    void fought(uint64_t now) { fightAt_ = now; }
    void level(uint64_t now) { levelAt_ = now; }
    // Another character: nothing of the one before glides or flows
    void begin() { *this = Life(); }
    const Shown& step(const Now& n, uint64_t now, bool motion);

private:
    int pictureOf(const Now& n, uint64_t now, bool motion) const;
    static float since(uint64_t now, uint64_t at) { return at && now >= at ? float(now - at) : 1e9f; }

    Shown shown_;
    bool begun_ = false;
    bool stripe_ = false;  // the light stripe is a loss'
    uint64_t stepAt_ = 0, struckAt_ = 0, hitAt_ = 0, lossAt_ = 0, healAt_ = 0, castAt_ = 0, fightAt_ = 0, levelAt_ = 0;
    int hp_ = 0, hpMost_ = 0, pose_ = 0;  // as last heard
    float due_ = 0;                       // a loss whose blow is not heard of yet
    float hit_ = 0, slosh_ = 0, heal_ = 0;  // how much of a flash, a splash
};

}  // namespace uagfx::herocircle
