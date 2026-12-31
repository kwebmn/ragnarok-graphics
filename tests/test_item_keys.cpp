#include <vector>

#include "core/item_window.hpp"
#include "test.hpp"

using namespace uagfx;
using itemwin::keyOf;

// 3.0.29-beta.52 (the audit 31.12, task 16): the grids' windows are drawn again when the number of what they show
// changes - each thing they draw must change it. The strings before left out what lies elsewhere («Ще: Склад»), the
// picked ones and their button, the tips' words, a name, a price: they stood as they were till something else changed
TEST(item_keys_tell_all_that_is_shown) {
    using S = itemwin::Show;
    const uint64_t still = keyOf(S{});
    CHECK_EQ(keyOf(S{}), still);
    const std::vector<void (*)(S&)> changes = {
        [](S& s) { s.tab = itemwin::Tab::Gear; }, [](S& s) { s.scroll = 1; },
        [](S& s) { s.hover = 0; },                [](S& s) { s.tip = false; },
        [](S& s) { s.hoverTab = 2; },             [](S& s) { s.hoverClose = true; },
        [](S& s) { s.typing = true; },            [](S& s) { s.dropping = true; },
        [](S& s) { s.search = "a"; },             [](S& s) { s.also = "a"; },
        [](S& s) { s.weight = 1; },               [](S& s) { s.weightMost = 1; },
        [](S& s) { s.overweight = 0; },           [](S& s) { s.zeny = -1; },
        [](S& s) { s.picked = {3}; },             [](S& s) { s.picked = {4}; },
        [](S& s) { s.pickedText = "a"; },         [](S& s) { s.flashes.resize(1); },
        [](S& s) { s.flashes.resize(1), s.flashes[0].t = 0.5f; },
        [](S& s) { s.flashes.resize(1), s.flashes[0].label = "-1"; },
        [](S& s) { s.flashes.resize(1), s.flashes[0].cell.x = 7; },
    };
    std::vector<uint64_t> seen{still};
    for (const auto& change : changes) {
        S s;
        change(s);
        const uint64_t k = keyOf(s);
        for (const uint64_t other : seen) CHECK(k != other);
        seen.push_back(k);
    }
    S blink;
    blink.caretOn = false;
    CHECK_EQ(keyOf(blink), still);  // no caret in a field without the keys
    blink.typing = true;
    S lit = blink;
    lit.caretOn = true;
    CHECK(keyOf(blink) != keyOf(lit));
}

TEST(item_keys_tell_all_of_a_thing) {
    using I = itemwin::Item;
    static const panel::Picture icon;
    const auto keyOfOne = [](void (*change)(I&)) {
        std::vector<I> items(2);
        if (change) change(items[1]);
        return keyOf(items);
    };
    std::vector<uint64_t> seen{keyOfOne(nullptr), keyOf(std::vector<I>{}), keyOf(std::vector<I>(1))};
    CHECK_EQ(keyOfOne(nullptr), seen[0]);
    const std::vector<void (*)(I&)> changes = {
        [](I& i) { i.index = 5; },         [](I& i) { i.id = 501; },      [](I& i) { i.type = 4; },
        [](I& i) { i.count = 3; },         [](I& i) { i.location = 2; },  [](I& i) { i.refine = 7; },
        [](I& i) { i.identified = false; }, [](I& i) { i.name = "a"; },    [](I& i) { i.icon = &icon; },
        [](I& i) { i.fresh = true; },      [](I& i) { i.starred = true; }, [](I& i) { i.worn = true; },
        [](I& i) { i.compare = "a"; },     [](I& i) { i.gains = "a"; },   [](I& i) { i.losses = "a"; },
        [](I& i) { i.market = "a"; },      [](I& i) { i.chance = "a"; },  [](I& i) { i.elementRgb = 1; },
    };
    for (const auto& change : changes) {
        const uint64_t k = keyOfOne(change);
        for (const uint64_t other : seen) CHECK(k != other);
        seen.push_back(k);
    }
}

TEST(item_keys_tell_all_the_words) {
    using T = itemwin::Texts;
    std::vector<std::string T::*> words = {&T::title, &T::hotkey, &T::search, &T::weight, &T::use,  &T::wear,
                                           &T::card,  &T::info,   &T::fresh,  &T::all,    &T::worn, &T::keys};
    std::vector<uint64_t> seen{keyOf(T{})};
    const auto told = [&seen](const T& t) {
        const uint64_t k = keyOf(t);
        for (const uint64_t other : seen) CHECK(k != other);
        seen.push_back(k);
    };
    for (const auto word : words) {
        T t;
        t.*word = "a";
        told(t);
    }
    for (int i = 0; i < itemwin::kTabs; ++i) {
        T t;
        t.tabs[i] = "a";
        told(t);
    }
}
