#include "win/gear.hpp"

#include <windows.h>

#include <algorithm>
#include <iterator>

namespace uagfx::win::gear {
namespace {

namespace ew = uagfx::equipwin;
namespace st = uagfx::statwin;

Gear g_gear;
uint32_t g_times = 0;
ULONGLONG g_readAt = 0;  // 0: to be read again

st::Held heldIn(int slot) {
    const gameitem::Thing t = gameitem::held(ew::kBits[slot]);
    return {t.id, t.worn};
}

}  // namespace

const Gear& now(uint32_t mostMs) {
    const ULONGLONG at = GetTickCount64();
    if (g_readAt && at - g_readAt < mostMs) return g_gear;
    g_readAt = at;
    ++g_times;
    Gear& g = g_gear;
    g.bag = gameitem::bag();
    g.worn = gameitem::worn();
    std::copy_if(g.bag.begin(), g.bag.end(), std::back_inserter(g.worn),
                 [](const gameitem::Thing& t) { return t.worn != 0; });
    for (ew::Worn& w : g.slots) w = {};
    ew::eachSlot(g.worn, [&g](int slot, const gameitem::Thing& t, bool first) {
        ew::Worn& w = g.slots[slot];
        w.index = t.index, w.id = t.id, w.refine = t.refine, w.count = t.count, w.location = t.worn;
        std::copy(std::begin(t.cards), std::end(t.cards), w.cards);
        w.identified = t.identified;
        w.spill = !first;
    });
    return g;
}

uint32_t times() { return g_times; }

void changed() { g_readAt = 0; }

const gameitem::Thing* inBag(int index) {
    const std::vector<gameitem::Thing>& bag = g_gear.bag;
    const auto is = [index](const gameitem::Thing& t) { return t.index == index; };
    const auto at = std::find_if(bag.begin(), bag.end(), is);
    return at == bag.end() ? nullptr : &*at;
}

uagfx::statwin::Hands hands() { return st::handsOf(heldIn(ew::Weapon), heldIn(ew::Shield)); }

}  // namespace uagfx::win::gear
