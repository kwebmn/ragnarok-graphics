#include "core/equip_window.hpp"

#include <algorithm>
#include <cmath>

#include "core/hash64.hpp"

namespace uagfx::equipwin {
namespace {

bool left(int slot) { return std::find(std::begin(kLeftColumn), std::end(kLeftColumn), slot) != std::end(kLeftColumn); }

int rowOf(int slot) {  // its place down its column (the original's)
    for (int r = 0; r < 5; ++r)
        if (kLeftColumn[r] == slot || kRightColumn[r] == slot) return r;
    return 0;
}

}  // namespace

const uint32_t kBits[kSlots] = {0x200, 0x001, 0x010, 0x004, 0x008, 0x100, 0x002, 0x020, 0x040, 0x080, 0x8000};

int padStep(int slot, int dx, int dy) {
    if (slot >= kSlots) {  // 3.0.18-beta.225: a set's row
        if (dy < 0) return slot == kSlots ? int(Ammo) : slot - 1;
        if (dy > 0) return slot + 1 < kSlots + kSetRows ? slot + 1 : slot;
        return slot;
    }
    if (slot == Ammo) return dy < 0 ? int(AccR) : dy > 0 ? kSlots : slot;
    const bool l = left(slot);
    const int row = rowOf(slot);
    if (dy > 0) return row < 4 ? (l ? kLeftColumn : kRightColumn)[row + 1] : Ammo;
    if (dy < 0) return row > 0 ? (l ? kLeftColumn : kRightColumn)[row - 1] : slot;
    if (dx > 0) return l ? kRightColumn[row] : slot;
    if (dx < 0) return l ? slot : kLeftColumn[row];
    return slot;
}

std::vector<int> slotsOf(uint32_t location) {
    static const int kOrder[kSlots] = {HeadTop, HeadMid, HeadLow, Weapon, Shield, Armor, Garment, Shoes, AccL, AccR,
                                       Ammo};
    std::vector<int> out;
    for (int s : kOrder)
        if (location & kBits[s]) out.push_back(s);
    return out;
}

bool fits(uint32_t location, int slot) { return slot >= 0 && slot < kSlots && (location & kBits[slot]) != 0; }

uint32_t placeIn(uint32_t location, int slot) { return fits(location, slot) ? kBits[slot] : location; }

// A cart first, as the game's window has it (its FUN_0046ed20; any of its five looks, FUN_0063b1c0)
Mount mountOf(uint32_t options) {
    if (options & (0x08 | 0x80 | 0x100 | 0x200 | 0x400)) return Mount::Cart;
    if (options & 0x10) return Mount::Falcon;
    if (options & 0x20) return Mount::Peco;
    return Mount::None;
}

uint64_t keyOf(const Data& d) {
    const auto& [slots, picks, figure, figureMade, turns, mount, sets, setsNote] = d;
    Key64 k;
    for (const Worn& w : slots) {
        const auto& [index, id, refine, cardSlots, count, location, cards, identified, spill, name, icon, element,
                     chance] = w;
        k.all(index, id, refine, cardSlots, count, location, cards, identified, spill, name, icon, element, chance);
    }
    for (const Pick& p : picks) {
        const auto& [index, id, refine, location, name, icon] = p;
        k.all(index, id, refine, location, name, icon);
    }
    for (const SetRow& r : sets) {
        const auto& [icons, things, kept, worn] = r;
        for (const panel::Picture* icon : icons) k.add(icon);
        k.all(icons.size(), things, kept, worn);
    }
    return k.all(picks.size(), figure, figureMade, turns, mount, setsNote).value();
}

uint64_t keyOf(const Show& sh) {
    const auto& [hover, focus, pad, sony, keys, picking, pickFocus, dropFits, asked, carried] = sh;
    return Key64()
        .all(hover.part, hover.index, focus, pad, sony, keys, picking, pickFocus, dropFits, asked, carried)
        .value();
}

Act actOf(const Data& d, const Show& sh, padglyph::Button b) {
    using B = padglyph::Button;
    if (sh.picking >= 0) return b == B::A ? Act::PutPick : b == B::B ? Act::Back : Act::None;
    if (b == B::B) return Act::Close;
    const int set = sh.focus - kSlots;
    if (set >= 0 && set < kSetRows) {  // A puts it on (an empty one keeps what is worn), X keeps, Y clears a kept one
        const SetRow& r = d.sets[set];
        if (b == B::X || (b == B::A && !r.kept)) return Act::SetKeep;
        if (b == B::A) return r.worn ? Act::None : Act::SetPut;
        return b == B::Y && r.kept ? Act::SetClear : Act::None;
    }
    const bool full = sh.focus >= 0 && sh.focus < kSlots && d.slots[sh.focus].index > 0;
    if (b == B::A) return full ? Act::TakeOff : Act::Fill;
    if (b == B::X) return full ? Act::Change : Act::Fill;
    return b == B::Y && full ? Act::Card : Act::None;
}

std::vector<PadHint> padHints(const Data& d, const Show& sh, const Texts& t) {
    using B = padglyph::Button;
    const auto wordsOf = [&t](Act a) -> const std::string& {
        switch (a) {
            case Act::TakeOff: return t.off;
            case Act::Change: return t.change;
            case Act::Card: return t.card;
            case Act::Back: return t.back;
            case Act::SetPut: return t.setPut;
            case Act::SetKeep: return t.setKeep;
            case Act::SetClear: return t.setClear;
            case Act::Close: return t.close;
            default: return t.put;  // an empty slot filled, the chosen of the list put on
        }
    };
    std::vector<PadHint> out;
    std::vector<Act> told;
    for (const B b : {B::A, B::X, B::Y, B::B}) {
        const Act a = actOf(d, sh, b);
        if (a == Act::None || std::find(told.begin(), told.end(), a) != told.end()) continue;
        told.push_back(a);
        out.push_back({b, &wordsOf(a)});
    }
    return out;
}

int listAfter(const Data& d, int open, const Hit& hit, bool second) {
    switch (hit.part) {
        case Part::Pick:
        case Part::List:
        case Part::Title: return open;
        case Part::Slot:
            if (d.slots[hit.index].index > 0) return -1;
            return second ? open : hit.index == open ? -1 : hit.index;
        default: return -1;
    }
}

int firstPick(int count, int focus) { return std::clamp(focus - kPicks / 2, 0, std::max(0, count - kPicks)); }

Hit hitTest(const Layout& L, float x, float y) {
    if (!L.glass.contains(x, y)) return Hit{};
    if (L.close.contains(x, y)) return Hit{Part::Close, -1};
    for (size_t i = 0; i < L.picks.size(); ++i)
        if (L.picks[i].contains(x, y)) return Hit{Part::Pick, L.firstPick + int(i)};
    if (L.pickList.contains(x, y)) return Hit{Part::List, -1};  // it lies over the middle: nothing under it is pressed
    for (const Layout::Button& b : L.buttons)
        if (b.box.contains(x, y)) return Hit{b.part, b.index};
    for (int i = 0; i < kSlots; ++i)
        if (L.slots[size_t(i)].contains(x, y)) return Hit{Part::Slot, i};
    return Hit{y < L.title.y + L.title.h ? Part::Title : Part::Body, -1};
}

int iconSide(float scale) { return int(std::lround(32 * scale)); }

}  // namespace uagfx::equipwin
