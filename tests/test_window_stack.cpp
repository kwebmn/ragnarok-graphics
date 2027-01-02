// 3.0.11-beta.108 (the concept «Концепция окон и инвентаря», stage 1; the owner 31.10: «окна одно поверх другого не
// появляются», answers 4-8 «ок»): the driver's windows in one stack - drawn bottom up, the mouse, the keys and the
// controller the top's; a window opened or clicked in comes on top; the top one of two or more gets the gold edge
#include <map>
#include <vector>

#include "core/window_stack.hpp"
#include "test.hpp"

using namespace uagfx;
using winstack::Win;

namespace {

bool same(const winstack::Box& a, const winstack::Box& b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

}  // namespace

TEST(window_stack_the_last_opened_or_clicked_on_top) {
    winstack::Stack s;
    CHECK(!s.top());
    s.see(Win::Items, true);
    s.see(Win::Skills, true);  // opened after: on top
    CHECK(s.top() && *s.top() == Win::Skills);
    CHECK(s.bottomUp() == std::vector<Win>({Win::Items, Win::Skills}));
    s.see(Win::Items, true);  // open all along: its place kept
    CHECK(*s.top() == Win::Skills);
    s.raise(Win::Items);  // a click in it
    CHECK(*s.top() == Win::Items && s.bottomUp().front() == Win::Skills);
    s.raise(Win::Shop);  // not open: nothing
    CHECK(s.bottomUp().size() == 2);
    s.see(Win::Items, false);  // closed
    CHECK(*s.top() == Win::Skills);
    CHECK(!s.marked(Win::Skills));  // alone: no gold edge
    s.see(Win::Equip, true);
    CHECK(s.marked(Win::Equip) && !s.marked(Win::Skills));
    CHECK(s.topDown() == std::vector<Win>({Win::Equip, Win::Skills}));
}

// 3.0.29-beta.83: a mercenary's window the game dropped at a change of map came back over the bag opened after it, and
// Esc closed the mercenary's. 3.0.29-beta.84: one the driver opens again itself has its place in the order again - .83
// put it under all of them, the one that had been on top too
TEST(window_stack_one_back_by_itself_has_its_place_again) {
    using Order = std::vector<Win>;
    winstack::Stack s;
    const auto portal = [&s](std::vector<Win> its) {  // the game drops them, the driver opens them again
        for (const Win w : its) s.see(w, false);
        for (const Win w : its) s.see(w, true, true);
    };
    for (const Win w : {Win::Merc, Win::Items}) s.see(w, true);
    portal({Win::Merc});
    CHECK(s.bottomUp() == Order({Win::Merc, Win::Items}));
    s.raise(Win::Merc);  // a click in it: on top, through the next portal too
    portal({Win::Merc});
    CHECK(s.bottomUp() == Order({Win::Items, Win::Merc}));
    s.see(Win::Homun, true);  // the two companions', one between them
    s.see(Win::Skills, true);
    s.raise(Win::Merc);
    portal({Win::Homun, Win::Merc});
    CHECK(s.bottomUp() == Order({Win::Items, Win::Homun, Win::Skills, Win::Merc}));
    s.see(Win::Merc, true, true);  // there all along: where it is
    CHECK(s.bottomUp().size() == 4 && *s.top() == Win::Merc);
}

// ... over nothing the player did meanwhile: a window opened or clicked before it is back stays over it
TEST(window_stack_one_back_by_itself_under_what_the_player_did_meanwhile) {
    using Order = std::vector<Win>;
    winstack::Stack s;
    for (const Win w : {Win::Items, Win::Merc}) s.see(w, true);
    s.see(Win::Merc, false);
    s.see(Win::Options, true);  // Alt+D as the map appears
    s.see(Win::Merc, true, true);
    CHECK(s.bottomUp() == Order({Win::Items, Win::Merc, Win::Options}));
    s.see(Win::Merc, false);
    s.raise(Win::Items);
    s.see(Win::Merc, true, true);
    CHECK(s.bottomUp() == Order({Win::Merc, Win::Options, Win::Items}));
    s.see(Win::Merc, false);
    s.raise(Win::Merc);  // not open: nothing
    CHECK(s.bottomUp() == Order({Win::Options, Win::Items}));
    s.see(Win::Merc, true);  // the player's own: on top as ever
    CHECK(s.bottomUp() == Order({Win::Options, Win::Items, Win::Merc}));
    s.see(Win::Merc, false, true);  // closed: out
    CHECK(s.bottomUp() == Order({Win::Options, Win::Items}));
    s.see(Win::Pet, true, true);  // never open before: the lowest
    CHECK(s.bottomUp() == Order({Win::Pet, Win::Options, Win::Items}));
}

// 3.0.29-beta.85 (found live): at a change of map the game drops its windows and makes those that were open anew; ours
// went and came with them, each as just opened - in winstack::Win's order, those lying over one another moved apart.
// One gone while the map's start runs and there right after it is the one the player had
TEST(window_stack_a_window_the_map_took_is_back_not_opened) {
    winstack::MapChange c;
    auto frame = [&c, t = uint64_t(50000)](bool starting, bool bag, bool gear, int ms = 16) mutable {
        c.frame(starting, t += uint64_t(ms));
        const bool bagBack = c.back(Win::Items, bag), gearBack = c.back(Win::Equip, gear);
        return (bagBack ? 1 : 0) + (gearBack ? 2 : 0);
    };
    CHECK(frame(false, true, false) == 0);  // opened: not back
    CHECK(!c.waits(Win::Items));
    CHECK(frame(true, false, false) == 0);  // the loading picture
    CHECK(c.waits(Win::Items) && !c.waits(Win::Equip));
    CHECK(frame(true, false, false, 2500) == 0 && c.waits(Win::Items));  // however long it takes
    CHECK(frame(false, true, true) == 1);  // the gear was not open: that one is opened
    CHECK(!c.waits(Win::Items));
    CHECK(frame(false, true, true) == 0);  // there all along
    CHECK(frame(false, false, true) == 0 && !c.waits(Win::Items));  // closed by the player
    CHECK(frame(false, true, true) == 0);                           // and opened
    CHECK(frame(true, false, false) == 0 && c.waits(Win::Items) && c.waits(Win::Equip));
    CHECK(frame(false, false, true) == 2);
    CHECK(frame(true, false, false) == 0);  // another map before the bag is back
    CHECK(frame(false, true, true) == 3);
}

// ... "right after": within ten frames or a second, whichever is the longer - a map's first pictures come slowly on a
// weak card, quickly on a strong one. Later it is the player's
TEST(window_stack_a_window_the_map_took_is_waited_for_a_while) {
    const auto after = [](int frames, int ms) {  // not back in so many frames of `ms` each, there in the next one
        winstack::MapChange c;
        uint64_t t = 7000;
        c.frame(false, t), c.back(Win::Items, true);
        c.frame(true, t += 300), c.back(Win::Items, false);
        for (int i = 0; i < frames; ++i) c.frame(false, t += uint64_t(ms)), c.back(Win::Items, false);
        c.frame(false, t += uint64_t(ms));
        return c.back(Win::Items, true);
    };
    CHECK(after(0, 16) && after(9, 16) && after(40, 16));  // a second not gone by
    CHECK(after(0, 1500) && after(3, 1500) && after(9, 1500));  // ten frames not gone by
    CHECK(!after(10, 1500) && !after(70, 16) && !after(600, 16));
}

// The windows as they were in the live check, frame by frame: two of ours that stay through the loading, four of the
// game's back in its first frame, the mercenary's opened by the driver a little later
TEST(window_stack_a_portal_leaves_the_windows_as_they_were) {
    using Order = std::vector<Win>;
    const Order before = {Win::Skills, Win::Stats, Win::Items, Win::Quests, Win::Merc, Win::Social, Win::Reference};
    winstack::Stack s;
    winstack::MapChange c;
    std::map<Win, bool> shown;
    uint64_t t = 90000;
    const auto frame = [&](bool starting, bool mercBack = false) {
        c.frame(starting, t += 40);
        for (int i = 0; i < winstack::kWins; ++i) {
            const Win w = Win(i);
            const bool back = c.back(w, shown[w]);
            s.see(w, shown[w], back || (mercBack && w == Win::Merc));
        }
    };
    for (const Win w : before) shown[w] = true, frame(false);
    CHECK(s.bottomUp() == before);
    const Order games = {Win::Skills, Win::Stats, Win::Items, Win::Social};
    for (int portal = 0; portal < 2; ++portal) {
        for (const Win w : games) shown[w] = false;
        shown[Win::Merc] = false;
        for (int i = 0; i < 5; ++i) frame(true);
        CHECK(s.bottomUp() == Order({Win::Quests, Win::Reference}));
        for (const Win w : games) shown[w] = true;
        frame(false);
        CHECK(s.bottomUp() == Order({Win::Skills, Win::Stats, Win::Items, Win::Quests, Win::Social, Win::Reference}));
        frame(false);
        shown[Win::Merc] = true;
        frame(false, true);
        CHECK(s.bottomUp() == before);
    }
}

// The bag and the equipment beside it: one still to come after the map's change, the two are not taken apart. A storage
// and a trade end with the map: not waited for
TEST(window_docking_waits_for_the_two_the_map_took) {
    winstack::MapChange c;
    auto frame = [&c, t = uint64_t(1000)](bool starting, bool bag, bool gear, bool storage) mutable {
        c.frame(starting, t += 20);
        c.back(Win::Items, bag), c.back(Win::Equip, gear), c.back(Win::Storage, storage);
    };
    frame(false, true, true, true);
    CHECK(!c.pairWaits(Win::Equip) && !c.pairWaits(Win::Storage));
    frame(true, false, false, false);
    CHECK(c.pairWaits(Win::Equip) && c.pairWaits(Win::Storage));
    frame(false, true, false, false);
    CHECK(c.pairWaits(Win::Equip) && !c.pairWaits(Win::Storage));
    frame(false, true, true, false);
    CHECK(!c.pairWaits(Win::Equip));
}

// 3.0.11-beta.109 (question 4 «ок»): a window opening where another one already stands goes beside it - right of it,
// else left, while the screen holds it - else 24 pixels down and right of it; a free place, or a sliver shared, stays
TEST(window_stack_a_new_window_beside_the_one_in_its_place) {
    using winstack::Box;
    const std::vector<Box> open = {Box{100, 100, 400, 300}};
    CHECK(same(winstack::place(Box{600, 100, 300, 200}, open, 1920, 1080, 8, 24), Box{600, 100, 300, 200}));  // free
    CHECK(same(winstack::place(Box{480, 120, 300, 200}, open, 1920, 1080, 8, 24), Box{480, 120, 300, 200}));  // sliver
    CHECK(same(winstack::place(Box{150, 150, 300, 200}, open, 1920, 1080, 8, 24), Box{508, 100, 300, 200}));  // right
    CHECK(same(winstack::place(Box{150, 150, 300, 200}, open, 700, 1080, 8, 24), Box{124, 124, 300, 200}));
    const Box left = winstack::place(Box{1300, 150, 300, 200}, {Box{1200, 100, 700, 300}}, 1920, 1080, 8, 24);
    CHECK(same(left, Box{892, 100, 300, 200}));  // no room right: left
    const Box cascade = winstack::place(Box{150, 150, 600, 200}, {Box{100, 100, 1500, 300}}, 1920, 1080, 8, 24);
    CHECK(same(cascade, Box{124, 124, 600, 200}));  // no room either side: down and right
    // 3.0.29-beta.53 (seen live: «Речі» opened over «Візок», 21 pixels short of room on its left): as far as the edge
    // lets it, when only a sliver is shared then
    const Box bag = winstack::place(Box{520, 238, 949, 796}, {Box{942, 229, 563, 473}}, 1920, 1080, 14, 42);
    CHECK(same(bag, Box{0, 229, 949, 796}));
    const Box edge = winstack::place(Box{150, 150, 400, 200}, {Box{0, 100, 520, 300}}, 900, 1080, 8, 24);
    CHECK(same(edge, Box{500, 100, 400, 200}));
    const Box held = winstack::place(Box{1700, 1000, 300, 200}, {}, 1920, 1080, 8, 24);
    CHECK(same(held, Box{1620, 880, 300, 200}));  // inside the screen
}

// 3.0.11-beta.111 (question 1: «два окна вплотную друг к другу как одно окно»): «Спорядження» and «Речі» open together
// stand side by side, tops in line - the gear left of the bag where there is room, else right of it; the one led keeps
// to the leader's side
TEST(window_stack_docks_the_equipment_beside_the_bag) {
    using winstack::Box;
    using winstack::Side;
    const Box bag{800, 200, 600, 700}, gear{300, 150, 450, 600};
    CHECK(winstack::dockSide(bag, gear, 1920) == Side::Left);
    const winstack::Pair left = winstack::docked(bag, gear, Side::Left, 1920, 1080);
    CHECK(same(left.follower, Box{350, 200, 450, 600}) && same(left.leader, bag));
    const Box narrow{100, 200, 600, 700};
    CHECK(winstack::dockSide(narrow, gear, 1920) == Side::Right);  // no room on its left
    CHECK(winstack::docked(narrow, gear, Side::Right, 1920, 1080).follower.x == 700);
    // the gear dragged: the bag follows on its right
    CHECK(winstack::docked(gear, bag, Side::Right, 1920, 1080).follower.x == 750);
    CHECK(winstack::opposite(Side::Left) == Side::Right);
}

// 3.0.29-beta.52 (found by the live check of .51: «Склад» 804 wide opened beside «Речі» 949 wide at 520 of 1920 - no
// room on either side of it, and it covered a third of the bag, though the two fit the screen): the leader gives way,
// by the least it takes
TEST(window_stack_docked_pair_whole_on_the_screen) {
    using winstack::Box;
    using winstack::Side;
    const Box bag{520, 238, 949, 796}, storage{0, 238, 804, 728};
    CHECK(winstack::dockSide(bag, storage, 1920) == Side::Left);  // 284 to the right, not 353 to the left
    winstack::Pair p = winstack::docked(bag, storage, Side::Left, 1920, 1080);
    CHECK(same(p.follower, Box{0, 238, 804, 728}) && same(p.leader, Box{804, 238, 949, 796}));
    const Box nearer{300, 100, 949, 796};
    CHECK(winstack::dockSide(nearer, storage, 1920) == Side::Right);
    p = winstack::docked(nearer, storage, Side::Right, 1920, 1080);
    CHECK(same(p.leader, Box{167, 100, 949, 796}) && same(p.follower, Box{1116, 100, 804, 728}));
    // together wider than the screen: the leader where it stands, the other as near as the edge lets it
    const Box wide{200, 50, 900, 600};
    CHECK(winstack::dockSide(wide, Box{0, 0, 700, 600}, 1280) == Side::Left);
    p = winstack::docked(wide, Box{0, 0, 700, 600}, Side::Left, 1280, 720);
    CHECK(same(p.leader, wide) && same(p.follower, Box{0, 50, 700, 600}));
    // the follower's foot on the screen too
    p = winstack::docked(Box{800, 500, 600, 300}, Box{300, 150, 450, 700}, Side::Left, 1920, 1080);
    CHECK(p.leader.y == 500 && p.follower.y == 380);
    // dragged past the edge: the pair stops there as one window
    p = winstack::docked(Box{-40, 100, 600, 300}, Box{0, 0, 450, 300}, Side::Left, 1920, 1080);
    CHECK(p.leader.x == 450 && p.follower.x == 0);
    p = winstack::docked(Box{1700, 100, 600, 300}, Box{0, 0, 450, 300}, Side::Left, 1920, 1080);
    CHECK(p.leader.x == 1320 && p.follower.x == 870);
}

namespace {

// The two as they stand on the screen, moved as the docking says; `kept`: where each stands when opened the next time
struct Pair {
    winstack::Docking docking;
    std::optional<winstack::Box> bag, beside;
    std::map<winstack::Win, std::pair<int, int>> kept;

    size_t frame(winstack::Docking::Now now) {
        now.bag = bag, now.beside = beside;
        const auto moves = docking.frame(now, 1920, 1080);
        for (const auto& m : moves) {
            winstack::Box& b = m.win == winstack::Win::Items ? *bag : *beside;
            b.x = m.x, b.y = m.y;
            if (m.keep) kept[m.win] = {m.x, m.y};
        }
        return moves.size();
    }
};

}  // namespace

// 3.0.29-beta.53 (seen live 31.12: «Речі» opened by the storage itself stood at 818 ever after, not at the player's
// 520): whichever of the two opens first they stand the same, and a place taken for the other's sake is never kept
TEST(window_docking_gives_the_bag_its_own_place_back) {
    using winstack::Box;
    using winstack::Win;
    const Box own{520, 238, 949, 796}, storage{0, 238, 804, 728};
    for (const bool bagFirst : {true, false}) {
        Pair p;
        winstack::Docking::Now now;
        now.partner = Win::Storage;
        (bagFirst ? p.bag : p.beside) = bagFirst ? own : storage;
        CHECK_EQ(p.frame(now), size_t(0));
        (bagFirst ? p.beside : p.bag) = bagFirst ? storage : own;
        now.opened = true;
        p.frame(now);
        CHECK(same(*p.bag, Box{804, 238, 949, 796}) && same(*p.beside, storage));
        CHECK(p.docking.side() == winstack::Side::Left);
        now.opened = false;
        CHECK_EQ(p.frame(now), size_t(0));  // and there they stay
        p.beside.reset();
        now.partner = Win::Equip;  // the storage closed: the next one's turn
        p.frame(now);
        CHECK(same(*p.bag, own) && !p.docking.side());
        CHECK(p.kept.empty());
    }
}

TEST(window_docking_keeps_where_the_player_drags_the_two) {
    using winstack::Box;
    using winstack::Win;
    Pair p;
    p.bag = Box{800, 200, 600, 700}, p.beside = Box{300, 150, 450, 600};
    winstack::Docking::Now now;
    now.opened = true;
    CHECK_EQ(p.frame(now), size_t(1));  // the equipment to its left; the bag has room
    CHECK(same(*p.beside, Box{350, 200, 450, 600}) && p.kept.empty());
    now.opened = false, now.besideDragged = true;
    p.beside->x = 100, p.beside->y = 300;  // led by its title: the bag follows
    p.frame(now);
    CHECK(same(*p.bag, Box{550, 300, 600, 700}) && p.kept.empty());
    now.besideDragged = false;  // let go
    p.frame(now);
    CHECK(p.kept[Win::Items] == std::make_pair(550, 300) && p.kept[Win::Equip] == std::make_pair(100, 300));
    CHECK_EQ(p.frame(now), size_t(0));
    now.bagDragged = now.apart = true;  // Shift: each by itself
    p.bag->x = 900;
    CHECK_EQ(p.frame(now), size_t(0));
    CHECK(!p.docking.side());
    now.bagDragged = now.apart = false;
    CHECK_EQ(p.frame(now), size_t(0));
    CHECK_EQ(p.beside->x, 100);
}

// 3.0.29-beta.54: the one sized by its corner keeps its top left, the other gives it room - for now only
TEST(window_docking_the_one_sized_stands_still) {
    using winstack::Box;
    using winstack::Win;
    Pair p;
    p.bag = Box{900, 200, 600, 700}, p.beside = Box{450, 200, 450, 600};
    winstack::Docking::Now now;
    now.opened = true;
    CHECK_EQ(p.frame(now), size_t(0));  // side by side already
    now.opened = false, now.besideSized = true;
    p.beside->w = 550;  // the left one pulled wider: the bag goes right
    p.frame(now);
    CHECK(same(*p.beside, Box{450, 200, 550, 600}) && same(*p.bag, Box{1000, 200, 600, 700}));
    p.beside->w = 500;
    p.frame(now);
    CHECK(same(*p.beside, Box{450, 200, 500, 600}) && same(*p.bag, Box{950, 200, 600, 700}));
    now.besideSized = false;  // let go
    CHECK_EQ(p.frame(now), size_t(0));
    p.beside.reset();  // closed: the bag back where it was
    p.frame(now);
    CHECK(same(*p.bag, Box{900, 200, 600, 700}) && p.kept.empty());
}

// The storage opened with the equipment docked: the bag goes to it from its own place, and back there after it
TEST(window_docking_another_beside_the_bag) {
    using winstack::Box;
    using winstack::Win;
    const Box own{520, 238, 949, 796};
    Pair p;
    winstack::Docking::Now now;
    now.opened = true;
    p.bag = own, p.beside = Box{0, 200, 672, 587};
    p.frame(now);
    CHECK_EQ(p.bag->x, 672);
    const Box gear = *p.beside;
    now.partner = Win::Storage, p.beside = Box{0, 238, 804, 728};
    p.frame(now);
    CHECK_EQ(p.bag->x, 804);
    now.partner = Win::Equip, now.opened = false, p.beside = gear;  // the storage closed, the equipment still open
    p.frame(now);
    CHECK(same(*p.bag, own) && same(*p.beside, gear));
    CHECK(p.kept.empty());
}

// 3.0.22-beta.40 (the owner's interface over the MCP: the character block's size grip over «Навички»): a point under a
// window of the stack - the panels under it show no grip there
TEST(window_stack_covers_a_point) {
    const std::vector<winstack::Box> open = {{329, 191, 1385, 708}, {10, 10, 100, 50}};
    CHECK(winstack::covers(open, 492, 268));
    CHECK(winstack::covers(open, 20, 20));
    CHECK(!winstack::covers(open, 300, 100));  // the character block alone
    CHECK(!winstack::covers(open, 1714, 899));  // just past the corner
    CHECK(!winstack::covers({}, 492, 268));
}

// 3.0.27-beta.67 (the MCP check of .66: «Drag choose the words» over «Довідник» lying on the chat): the windows over
// one, the top first - it is not pointed at where they lie; none over the top one and over one not open
TEST(window_stack_those_over_a_window) {
    winstack::Stack s;
    s.see(Win::Items, true);
    s.see(Win::Skills, true);
    s.see(Win::ItemCard, true);
    CHECK(s.above(Win::Items) == std::vector<Win>({Win::ItemCard, Win::Skills}));
    CHECK(s.above(Win::Skills) == std::vector<Win>({Win::ItemCard}));
    CHECK(s.above(Win::ItemCard).empty());
    CHECK(s.above(Win::Shop).empty());
    s.raise(Win::Items);
    CHECK(s.above(Win::Items).empty());
    CHECK(s.above(Win::Skills) == std::vector<Win>({Win::Items, Win::ItemCard}));
}

// 3.0.24-beta.56 (the owner's «давай», item 6: the keyboard concept's window switch - Ctrl+Tab the chat's channels):
// Alt+` the open windows' round - the bottom one raised each press (the keys' frame goes to the top), all of them in
// turn; one window or none: nothing to switch
TEST(window_stack_alt_grave_rounds_the_open_windows) {
    using winstack::Win;
    CHECK(winstack::roundNext({Win::Items, Win::Stats, Win::Skills}) == Win::Skills);
    CHECK(!winstack::roundNext({Win::Items}).has_value());
    CHECK(!winstack::roundNext({}).has_value());
    winstack::Stack st;
    st.see(Win::Skills, true);
    st.see(Win::Stats, true);
    st.see(Win::Items, true);  // opened last: the top
    std::vector<Win> seen;
    for (int i = 0; i < 3; ++i) {
        std::vector<Win> open;
        for (const Win w : st.topDown())
            if (w == Win::Items || w == Win::Stats || w == Win::Skills) open.push_back(w);
        const std::optional<Win> next = winstack::roundNext(open);
        CHECK(next.has_value());
        if (!next) return;
        st.raise(*next);
        seen.push_back(*next);
    }
    CHECK(seen == (std::vector<Win>{Win::Skills, Win::Stats, Win::Items}));  // each in turn, back to the first
}
