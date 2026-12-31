#include "win/ammo_watch.hpp"

#include <vector>

#include "core/char_block.hpp"
#include "win/game_camera.hpp"
#include "win/game_item.hpp"
#include "win/log.hpp"

namespace uagfx::win::ammowatch {
namespace {

constexpr ULONGLONG kReadMs = 500, kGoneMs = 30000;
constexpr int kBullets = 16, kThrown = 17;  // the client's kinds of ammo that are no arrows (10)

struct State {
    Ammo ammo;
    bool lowTold = false;
    ULONGLONG readAt = 0, goneAt = 0;
};

State& state() {
    static State s;
    return s;
}

void forget(State& s) {
    s.ammo = Ammo{};
    s.goneAt = 0;
    s.lowTold = false;
}

void update(State& s, ULONGLONG now) {
    const std::vector<gameitem::Thing> bag = gameitem::bag();
    if (bag.empty()) return;  // a map loading
    bool stillThere = false;
    for (const gameitem::Thing& t : bag) {
        if (t.id == s.ammo.id) stillThere = true;
        if (!t.worn) continue;
        if (t.id != s.ammo.id) {
            LOG_INFO("ammo: worn - #%d x%d (type %d)", t.id, t.count, t.type);
            s.lowTold = false;
        }
        if (t.count < charblock::kAmmoLow && !s.lowTold) {
            s.lowTold = true;
            LOG_INFO("ammo: running low - %d left: the hotbar's pill and the character block show it", t.count);
        }
        s.ammo.count = t.count;
        s.ammo.id = t.id;
        s.ammo.arrows = t.type != kBullets && t.type != kThrown;
        s.goneAt = 0;
        return;
    }
    if (s.ammo.id && !stillThere) {
        if (!s.goneAt) {
            s.goneAt = now;
            LOG_INFO("ammo: #%d ran out (gone from the bag) - 0 shown for %d s", s.ammo.id, int(kGoneMs / 1000));
        }
        if (now - s.goneAt < kGoneMs) {
            s.ammo.count = 0;
            return;
        }
    }
    forget(s);
}

}  // namespace

const Ammo& read(ULONGLONG now) {
    State& s = state();
    if (!inGameWorld()) {
        forget(s);
        return s.ammo;
    }
    if (now - s.readAt >= kReadMs) {
        s.readAt = now;
        update(s, now);
    }
    return s.ammo;
}

}  // namespace uagfx::win::ammowatch
