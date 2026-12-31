// 3.0.27-beta.80 (F192): the game's windows of a class in its list, and all of them held out of sight behind a card
#include <cstdint>
#include <map>
#include <vector>

#include "core/window_list.hpp"
#include "test.hpp"

using uagfx::windowlist::Held;
using uagfx::windowlist::ofClass;

namespace {

constexpr uint32_t kList = 0x100, kHead = 0x200, kWait = 0x698370, kOther = 0x697BA0;

// The game's memory: 32 bits an address, 0 where there is nothing
struct Memory {
    std::map<uint32_t, uint32_t> at;
    int* wild = nullptr;  // reads by a pointer that is none
    uint32_t operator()(uint32_t a) const {
        if (wild && a < 0x100) ++*wild;
        const auto it = at.find(a);
        return it == at.end() ? 0 : it->second;
    }
};

// A ring of nodes with these windows, a window at 0x10000 * (its number + 1)
Memory listOf(const std::vector<uint32_t>& classes) {
    Memory m;
    m.at[kList] = kHead;
    uint32_t last = kHead;
    for (size_t i = 0; i < classes.size(); ++i) {
        const uint32_t node = kHead + 0x10 * uint32_t(i + 1), window = 0x10000 * uint32_t(i + 1);
        m.at[last] = node;
        m.at[node + 8] = window;
        m.at[window] = classes[i];
        last = node;
    }
    m.at[last] = kHead;
    return m;
}

struct Flags {
    std::map<uint32_t, bool> shows;
    int written = 0;
    auto shown() {
        return [this](uint32_t w) { return shows[w]; };
    }
    auto show() {
        return [this](uint32_t w, bool on) {
            shows[w] = on;
            ++written;
            return true;
        };
    }
};

}  // namespace

TEST(window_list_every_window_of_a_class) {
    const Memory m = listOf({kOther, kWait, kOther, kWait, kWait});
    CHECK((ofClass(kList, kWait, m) == std::vector<uint32_t>{0x20000, 0x40000, 0x50000}));
    CHECK((ofClass(kList, kOther, m) == std::vector<uint32_t>{0x10000, 0x30000}));
    CHECK(ofClass(kList, 0x111111, m).empty());
    CHECK(ofClass(kList, kWait, listOf({})).empty());  // the ring's head alone
    int wild = 0;
    Memory none;
    none.wild = &wild;
    CHECK(ofClass(kList, kWait, none).empty());  // no list yet: the game's start
    CHECK_EQ(wild, 0);
}

// A ring that never comes back to its head (its memory another's by now): the walk ends, and so does one cut short
TEST(window_list_a_broken_ring_ends) {
    Memory m = listOf({kWait, kOther});
    m.at[kHead + 0x20] = kHead + 0x10;  // the second node back to the first
    CHECK(ofClass(kList, kWait, m).size() == uagfx::windowlist::kMost / 2);
    m.at[kHead + 0x20] = 0;
    int wild = 0;
    m.wild = &wild;
    CHECK(ofClass(kList, kWait, m).size() == 1u);
    CHECK_EQ(wild, 0);
}

// Choosing a character opens one, the map server's address another behind it: both out of sight behind the card
TEST(window_list_both_waits_hidden) {
    Held held;
    Flags f;
    f.shows = {{0x20000, true}};
    CHECK(held.hide({0x20000}, f.shown(), f.show()) == 1);
    CHECK(!f.shows[0x20000]);
    f.shows[0x40000] = true;
    CHECK(held.hide({0x20000, 0x40000}, f.shown(), f.show()) == 1);  // the new one alone
    CHECK(!f.shows[0x20000] && !f.shows[0x40000]);
    const int before = f.written;
    CHECK(held.hide({0x20000, 0x40000}, f.shown(), f.show()) == 0);  // nothing left to do
    CHECK(f.written == before);
}

// The card switched off: both back; one the game closed meanwhile, or one never hidden here, is left alone
TEST(window_list_given_back_when_the_card_is_off) {
    Held held;
    Flags f;
    f.shows = {{0x20000, true}, {0x30000, true}, {0x40000, true}, {0x50000, false}};
    CHECK(held.hide({0x20000, 0x30000, 0x40000, 0x50000}, f.shown(), f.show()) == 3);
    f.written = 0;
    held.giveBack({0x20000, 0x40000, 0x50000}, f.show());  // 0x30000 closed by the game
    CHECK(f.shows[0x20000] && f.shows[0x40000]);
    CHECK(!f.shows[0x30000] && !f.shows[0x50000]);
    CHECK(f.written == 2);
    held.giveBack({0x20000, 0x40000, 0x50000}, f.show());  // once
    CHECK(f.written == 2);
}

// One closed while another opens at its place in the memory, which the game itself keeps hidden: not shown by us
TEST(window_list_a_closed_one_is_forgotten) {
    Held held;
    Flags f;
    f.shows = {{0x20000, true}};
    CHECK(held.hide({0x20000}, f.shown(), f.show()) == 1);
    CHECK(held.hide({}, f.shown(), f.show()) == 0);  // closed
    f.written = 0;
    held.giveBack({0x20000}, f.show());
    CHECK(f.written == 0 && !f.shows[0x20000]);
}

// A window that cannot be written is neither counted nor remembered
TEST(window_list_one_not_written) {
    Held held;
    Flags f;
    f.shows = {{0x20000, true}};
    CHECK(held.hide({0x20000}, f.shown(), [](uint32_t, bool) { return false; }) == 0);
    held.giveBack({0x20000}, f.show());
    CHECK(f.written == 0);
}

TEST(window_list_each_goes_on_until_told) {  // 3.0.29-beta.57: the walk every other of them was written by hand
    const Memory m = listOf({kOther, kWait, kOther, kWait});
    std::vector<uint32_t> seen;
    uagfx::windowlist::each(kList, m, [&](uint32_t w) {
        seen.push_back(w);
        return false;
    });
    CHECK((seen == std::vector<uint32_t>{0x10000, 0x20000, 0x30000, 0x40000}));
    seen.clear();
    uagfx::windowlist::each(kList, m, [&](uint32_t w) {
        seen.push_back(w);
        return m(w) == kWait;  // the first of a class: enough
    });
    CHECK((seen == std::vector<uint32_t>{0x10000, 0x20000}));
}

TEST(window_list_each_ends_in_a_broken_ring) {
    Memory m = listOf({kOther, kWait});
    m.at[kHead + 0x20] = kHead + 0x10;  // the last node points at the first, never at the head again
    m.at[kHead + 0x10 + 8] = 0;         // a node without a window: passed by
    size_t seen = 0;
    uagfx::windowlist::each(kList, m, [&](uint32_t w) {
        CHECK_EQ(w, uint32_t(0x20000));
        ++seen;
        return false;
    });
    CHECK_EQ(seen, uagfx::windowlist::kMost / 2);
    uagfx::windowlist::each(0x300, m, [&](uint32_t) {  // no list there
        ++seen;
        return true;
    });
    CHECK_EQ(seen, uagfx::windowlist::kMost / 2);
}
