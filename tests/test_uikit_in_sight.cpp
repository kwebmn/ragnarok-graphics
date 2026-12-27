// 3.0.27-beta.86 (F209): what is chosen in a list by the pad or the keys is brought into the list's sight
// (uikit/in_sight)
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "client_markups.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/in_sight.hpp"
#include "uikit/ring.hpp"

using namespace uagfx;

namespace {

const char* kWindow = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/><style>
#win { position: absolute; left: 20dp; top: 10dp; width: 300dp; display: block; }
.tab { display: block; height: 20dp; }
.list { display: block; height: 120dp; overflow-y: auto; }
.row { display: block; height: 30dp; }
.under { display: block; height: 24dp; }
.none { display: block; }
.line { display: block; height: 60dp; }
</style></head><body id="b"><div id="win"><div class="tab ctl">Friends</div>
<div id="list" class="list"><div class="row ctl" data-for="r : rows">{{r}}</div></div>
<div class="under ctl">Close</div><div class="none ctl"></div><div id="other" class="list"><div class="line">a</div>
<div class="line">b</div><div class="line">c</div></div></div></body></rml>)RML";

struct Lists {
    std::vector<Rml::String> rows;
    Rml::ElementDocument* d = nullptr;
    uikit::Follower follower;

    explicit Lists(int n) {
        rmlhost::context(1280, 720);
        fill(n);
        std::string error;
        d = rmlhost::load(kWindow, [&](Rml::DataModelConstructor& m) {
            m.RegisterArray<std::vector<Rml::String>>();
            m.Bind("rows", &rows);
        }, 100, 50, &error);
        CHECK_EQ(error, std::string());
        CHECK(d != nullptr);
        rmlhost::update();
    }
    ~Lists() {
        if (d) rmlhost::close(d, true);
    }
    void fill(int n) {
        rows.clear();
        for (int i = 0; i < n; ++i) rows.push_back("row " + std::to_string(i));
    }
    Rml::Element* list() const { return d->GetElementById("list"); }
    void follow(int chosen, const char* name = "one") {
        for (int picture = 0; picture < 2; ++picture) follower.frame(*d, ".row", chosen, name), rmlhost::frame();
    }
};

}  // namespace

TEST(uikit_in_sight_the_shown_rows_and_their_list) {
    Lists l(10);
    if (!l.d) return;
    CHECK_EQ(int(uikit::shownOf(*l.d, ".row").size()), 10);  // the row data-for copies is hidden: not one of them
    CHECK_EQ(int(uikit::shownOf(*l.d, ".row, .tab, .under").size()), 12);
    CHECK_EQ(int(uikit::shownOf(*l.d, ".nothing").size()), 0);
    const std::vector<padnav::Target> t = uikit::targetsOf(*l.d, ".tab, .row, .under");
    CHECK_EQ(int(t.size()), 12);
    if (t.size() != 12) return;
    CHECK(t[0].list == 0 && t[0].seen && t[11].list == 0 && t[11].seen);
    for (int i = 0; i < 10; ++i) {
        CHECK(t[size_t(1 + i)].list != 0 && t[size_t(1 + i)].list == t[1].list);
        CHECK_EQ(t[size_t(1 + i)].seen, i < 4);  // 120 high: four rows of 30
    }
    // from the document's corner, wherever the window stands; each row under the one before it
    CHECK(std::fabs(t[2].box.y - t[1].box.y - 30) < 0.6f && std::fabs(t[1].box.h - 30) < 0.6f);
    CHECK(t[0].box.x >= 0 && t[0].box.x < 100);
    // scrolled by half a list: the rows in sight go with it, by where their middle is
    l.list()->SetScrollTop(74);
    rmlhost::frame();
    const std::vector<padnav::Target> s = uikit::targetsOf(*l.d, ".row");
    CHECK_EQ(int(s.size()), 10);
    if (s.size() != 10) return;
    for (int i = 0; i < 10; ++i) CHECK_EQ(s[size_t(i)].seen, i >= 2 && i <= 5);  // middles at 15 + 30 i - 74
    // a second list under it: one of its own
    const std::vector<padnav::Target> both = uikit::targetsOf(*l.d, ".row, .line");
    CHECK_EQ(int(both.size()), 13);
    if (both.size() != 13) return;
    CHECK(both[10].list != 0 && both[10].list != both[9].list && both[12].list == both[10].list);
    CHECK(both[10].seen && both[11].seen && !both[12].seen);
}

// 3.0.27-beta.87 (F213): it is a list still - the walk goes over its rows before it leaves it
TEST(uikit_in_sight_a_short_list_s_rows_are_all_in_sight) {
    Lists l(3);
    if (!l.d) return;
    const std::vector<padnav::Target> t = uikit::targetsOf(*l.d, ".row");
    CHECK_EQ(int(t.size()), 3);
    for (const padnav::Target& r : t) CHECK(r.list == 1 && r.seen);
}

TEST(uikit_in_sight_brought_by_the_least_way) {
    Lists l(10);
    if (!l.d) return;
    const std::vector<Rml::Element*> rows = uikit::shownOf(*l.d, ".row");
    CHECK_EQ(int(rows.size()), 10);
    if (rows.size() != 10) return;
    CHECK(!uikit::bringInSight(*rows[2]));  // in sight already
    CHECK_EQ(int(l.list()->GetScrollTop()), 0);
    CHECK(uikit::bringInSight(*rows[5]));
    CHECK(std::fabs(l.list()->GetScrollTop() - 60) < 0.6f);  // the sixth at the bottom
    CHECK(!uikit::bringInSight(*rows[2]));
    CHECK(uikit::bringInSight(*rows[1]));
    CHECK(std::fabs(l.list()->GetScrollTop() - 30) < 0.6f);  // the second at the top
    CHECK(!uikit::bringInSight(*uikit::shownOf(*l.d, ".under")[0]));  // in no list
}

TEST(uikit_in_sight_the_list_follows_what_is_chosen) {
    Lists l(10);
    if (!l.d) return;
    const auto top = [&] { return int(std::lround(l.list()->GetScrollTop())); };
    l.follow(0);
    CHECK_EQ(top(), 0);
    l.follow(3);
    CHECK_EQ(top(), 0);
    l.follow(4);
    CHECK_EQ(top(), 30);
    l.follow(9);
    CHECK_EQ(top(), 180);
    // the wheel is not fought: the choice stands where it was
    l.list()->SetScrollTop(20);
    l.follow(9);
    CHECK_EQ(top(), 20);
    l.follow(8);  // the choice moves: in sight again
    CHECK_EQ(top(), 150);
    l.follow(-1);  // nothing chosen: left as it is
    CHECK_EQ(top(), 150);
}

TEST(uikit_in_sight_a_row_s_place_and_a_key_s_scroll) {
    Lists l(10);
    if (!l.d) return;
    panel::Box at;
    CHECK(uikit::placeOf(*l.d, ".row", 1, at));
    CHECK(at.w > 250 && at.w < 300 && int(std::lround(at.h)) == 30);  // the list's bar takes a little
    const int second = int(std::lround(at.y));
    CHECK(uikit::placeOf(*l.d, ".row", 0, at));
    CHECK_EQ(second - int(std::lround(at.y)), 30);
    for (const int none : {-1, 8, 10}) CHECK(!uikit::placeOf(*l.d, ".row", none, at));  // the ninth is out of sight
    const auto top = [&] { return int(std::lround(l.list()->GetScrollTop())); };
    CHECK(uikit::scrollBy(*l.list(), 50));
    CHECK(uikit::scrollBy(*l.list(), 50));
    CHECK_EQ(top(), 100);
    CHECK(uikit::scrollBy(*l.list(), -30));
    CHECK_EQ(top(), 70);
    CHECK(uikit::scrollBy(*l.list(), 1000));  // to its end; there the key is still this list's
    CHECK(uikit::scrollBy(*l.list(), 10));
    CHECK_EQ(top(), 180);
    l.fill(4);
    rmlhost::update();
    CHECK(!uikit::scrollBy(*l.list(), 10));  // all in sight
}

TEST(uikit_in_sight_another_list_from_its_top) {
    Lists l(10);
    if (!l.d) return;
    const auto top = [&] { return int(std::lround(l.list()->GetScrollTop())); };
    l.follow(9);
    CHECK_EQ(top(), 180);
    l.follow(9, "two");  // the remembered answer of another menu, far down: from the top, then to it
    CHECK_EQ(top(), 180);
    l.follow(0, "three");
    CHECK_EQ(top(), 0);
    l.list()->SetScrollTop(100);
    l.follow(-1, "four");  // none chosen: its top
    CHECK_EQ(top(), 0);
    // the same words opened again: from the top too
    l.follow(6, "four");
    CHECK_EQ(top(), 90);
    l.list()->SetScrollTop(0);
    l.follow(6, "four");
    CHECK_EQ(top(), 0);
    l.follower.gone();
    l.list()->SetScrollTop(150);
    l.follow(1, "four");
    CHECK_EQ(top(), 0);
    // a number past the rows there are: nothing, and no crash - till its row comes
    l.follow(14, "four");
    CHECK_EQ(top(), 0);
    l.fill(20);
    rmlhost::update();
    l.follow(14, "four");
    CHECK_EQ(top(), 330);
    l.list()->SetScrollTop(0);  // found: the wheel is not fought any more
    l.follow(14, "four");
    CHECK_EQ(top(), 0);
}

// What a window tells its document in one picture is laid out at that picture's end: the chosen row is looked for once
// more in the next one, among the new rows
TEST(uikit_in_sight_the_chosen_one_among_the_new_rows) {
    rmlhost::context(1280, 720);
    std::vector<Rml::String> high(10, "30dp");
    std::string error;
    Rml::ElementDocument* d = rmlhost::load(R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/><style>
#list { display: block; width: 200dp; height: 120dp; overflow-y: auto; }
.line { display: block; }
</style></head><body><div id="list"><div class="line" data-for="h : high" data-style-height="h">a</div></div></body>
</rml>)RML", [&](Rml::DataModelConstructor& m) {
        m.RegisterArray<std::vector<Rml::String>>();
        m.Bind("high", &high);
    }, 0, 0, &error);
    CHECK_EQ(error, std::string());
    CHECK(d != nullptr);
    if (!d) return;
    rmlhost::update();
    Rml::Element* list = d->GetElementById("list");
    uikit::Follower follower;
    const auto picture = [&](int chosen) {
        follower.frame(*d, ".line", chosen, "one");
        rmlhost::update();
    };
    picture(0);
    picture(0);
    high.assign(10, "90dp");  // the same number of rows, each three times as high
    picture(4);
    picture(4);
    CHECK_EQ(int(std::lround(list->GetScrollTop())), 5 * 90 - 120);
    list->SetScrollTop(0);  // the wheel's: left alone
    picture(4);
    picture(4);
    CHECK_EQ(int(std::lround(list->GetScrollTop())), 0);
    rmlhost::close(d, true);
}

// A window hidden in part (a data-if round some of its buttons): those are no targets, though each of them would show
TEST(uikit_in_sight_what_stands_in_a_hidden_box_is_no_target) {
    Lists l(3);
    if (!l.d) return;
    CHECK_EQ(int(uikit::targetsOf(*l.d, ".ctl").size()), 5);
    l.list()->SetProperty("display", "none");
    rmlhost::update();
    CHECK_EQ(int(uikit::targetsOf(*l.d, ".ctl").size()), 2);
}

namespace {

constexpr const char* kWalked = ".tab, .row, .under";

// The walk's ring: the words it stands on
struct Walked : Lists {
    uikit::Walk walk;
    using Lists::Lists;
    std::string at() const {
        const panel::Box* b = walk.box();
        if (!b) return "";
        const Rml::Vector2f from = d->GetAbsoluteOffset(Rml::BoxArea::Border);
        for (Rml::Element* e : uikit::shownOf(*d, kWalked)) {
            const Rml::Vector2f o = e->GetAbsoluteOffset(Rml::BoxArea::Border) - from;
            if (std::fabs(o.y - b->y) < 0.6f && std::fabs(o.x - b->x) < 0.6f) return std::string(e->GetInnerRML());
        }
        return "?";
    }
    std::string step(padnav::Dir way) {
        walk.step(*d, kWalked, way);
        rmlhost::frame();
        return at();
    }
    int top() const { return int(std::lround(list()->GetScrollTop())); }
};

}  // namespace

TEST(uikit_walk_through_a_list_longer_than_its_box) {
    Walked l(10);
    if (!l.d) return;
    CHECK(l.walk.box() == nullptr);
    CHECK_EQ(l.step(padnav::Dir::Down), std::string("Friends"));  // the first press: the ring comes to the top left
    CHECK_EQ(l.step(padnav::Dir::Down), std::string("row 0"));
    for (int i = 1; i < 10; ++i) {
        CHECK_EQ(l.step(padnav::Dir::Down), "row " + std::to_string(i));
        const panel::Box* b = l.walk.box();  // the ring inside the list, wherever it has scrolled
        CHECK(b && b->y >= 30 - 0.6f && b->y <= 30 + 90 + 0.6f);
    }
    CHECK_EQ(l.top(), 180);
    CHECK_EQ(l.step(padnav::Dir::Down), std::string("Close"));
    CHECK_EQ(l.step(padnav::Dir::Up), std::string("row 9"));
    CHECK_EQ(l.top(), 180);
    for (int i = 8; i >= 0; --i) CHECK_EQ(l.step(padnav::Dir::Up), "row " + std::to_string(i));
    CHECK_EQ(l.top(), 0);
    CHECK_EQ(l.step(padnav::Dir::Up), std::string("Friends"));
}

// A window's cross stands over all the rest at the right: the walk begins under it
TEST(uikit_walk_does_not_begin_on_the_cross) {
    rmlhost::context(1280, 720);
    std::string error;
    Rml::ElementDocument* d = rmlhost::load(R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw" style="width: 300dp;"><div class="head"><span class="title">Pet</span></div>
<span class="x ctl"><span class="cxa"></span></span><div class="btns"><div id="feed" class="btn ctl">Feed</div>
<div class="btn ctl">Play</div></div></body></rml>)RML", nullptr, 0, 0, &error);
    CHECK_EQ(error, std::string());
    if (!d) return;
    uikit::Walk walk;
    walk.step(*d, ".btn, .x", padnav::Dir::Right);
    const panel::Box* b = walk.box();
    const Rml::Vector2f feed = d->GetElementById("feed")->GetAbsoluteOffset(Rml::BoxArea::Border);
    CHECK(b && std::fabs(b->x - feed.x) < 0.6f && std::fabs(b->y - feed.y) < 0.6f);
    walk.step(*d, ".btn, .x", padnav::Dir::Up);
    CHECK(walk.box() && walk.box()->y < feed.y - 4);  // the cross is there for the one who goes to it
    rmlhost::close(d, true);
}

TEST(uikit_walk_the_wheel_and_a_press) {
    Walked l(10);
    if (!l.d) return;
    CHECK(!l.walk.press(*l.d, kWalked));  // A before any arrow: the ring comes, nothing is pressed
    CHECK_EQ(l.at(), std::string("Friends"));
    CHECK(l.walk.press(*l.d, kWalked));
    for (int i = 0; i < 3; ++i) l.step(padnav::Dir::Down);
    CHECK_EQ(l.at(), std::string("row 2"));
    l.list()->SetScrollTop(150);  // the wheel: its row out of sight - no ring lies over what stands there now
    rmlhost::frame();
    l.walk.look(*l.d, kWalked);
    CHECK(l.walk.box() == nullptr);
    CHECK(l.walk.focus() >= 0);
    CHECK(l.walk.press(*l.d, kWalked));  // pressed: in sight first
    CHECK_EQ(l.at(), std::string("row 2"));
    CHECK_EQ(l.top(), 60);
    l.list()->SetScrollTop(150);
    CHECK_EQ(l.step(padnav::Dir::Down), std::string("row 3"));
    l.walk.gone();
    CHECK(l.walk.box() == nullptr);
    l.walk.look(*l.d, kWalked);
    CHECK(l.walk.box() == nullptr);
    CHECK_EQ(l.step(padnav::Dir::Down), std::string("Friends"));
}

TEST(uikit_walk_the_rows_change_under_it) {
    Walked l(10);
    if (!l.d) return;
    for (int i = 0; i < 3; ++i) l.step(padnav::Dir::Down);
    CHECK_EQ(l.at(), std::string("row 1"));
    l.fill(4);  // fewer of them, its own is there still
    rmlhost::update();
    l.walk.look(*l.d, kWalked);
    CHECK_EQ(l.at(), std::string("row 1"));
    CHECK_EQ(l.step(padnav::Dir::Down), std::string("row 2"));
    l.step(padnav::Dir::Down);
    l.fill(2);  // its own gone: the nearest one left
    rmlhost::update();
    l.walk.look(*l.d, kWalked);
    CHECK(l.at() == "row 1" || l.at() == "Close");
    l.list()->GetParentNode()->SetProperty("display", "none");  // nothing left at all
    rmlhost::update();
    l.walk.look(*l.d, kWalked);
    CHECK(l.walk.box() == nullptr);
    CHECK(l.step(padnav::Dir::Down).empty());
    CHECK(!l.walk.press(*l.d, kWalked));
}

// 3.0.27-beta.87 (F214, seen live): the pad's gold ring lies over the control it stands on - and took the press meant
// for it: the pad's A and a click on the chosen row did nothing, in every window with a ring
TEST(uikit_ring_lets_the_press_through) {
    int windows = 0;
    for (const clientmarkups::Markup& w : clientmarkups::all()) {
        if (w.rml.find("id=\"ring\"") == std::string::npos) continue;
        ++windows;
        rmlhost::context(1280, 720);
        Rml::ElementDocument* d = rmlhost::load(w.rml.c_str(), [](Rml::DataModelConstructor&) {}, 40, 40);
        CHECK(d != nullptr);
        if (!d) continue;
        rmlhost::update();
        Rml::Element* ring = d->GetElementById("ring");
        CHECK(ring != nullptr);
        const Rml::Vector2f at = d->GetAbsoluteOffset(Rml::BoxArea::Border);
        const Rml::Vector2f size = d->GetBox().GetSize(Rml::BoxArea::Border);
        const panel::Box whole{0, 0, size.x, size.y};
        uikit::Ring r;
        CHECK(r.place(ring, &whole, 0));
        rmlhost::update();
        CHECK(ring && ring->IsVisible() && ring->GetBox().GetSize().x > 50);
        // 3.0.27-beta.88 (F216): the same way out on every side - its border was added on the right and below alone
        const panel::Box middle{size.x / 4, size.y / 4, size.x / 2, size.y / 2};
        uikit::Ring round;
        CHECK(round.place(ring, &middle, 3));
        rmlhost::update();
        const Rml::Vector2f ringAt = ring->GetAbsoluteOffset(Rml::BoxArea::Border) - at;
        const Rml::Vector2f ringSize = ring->GetBox().GetSize(Rml::BoxArea::Border);
        CHECK(std::fabs(middle.x - ringAt.x - 3) < 0.6f && std::fabs(middle.y - ringAt.y - 3) < 0.6f);
        CHECK(std::fabs(ringAt.x + ringSize.x - middle.x - middle.w - 3) < 0.6f);
        CHECK(std::fabs(ringAt.y + ringSize.y - middle.y - middle.h - 3) < 0.6f);
        CHECK(r.place(ring, nullptr, 0) && uikit::Ring().place(ring, &whole, 0));
        rmlhost::update();
        rmlhost::context()->ProcessMouseMove(int(at.x + size.x / 2), int(at.y + size.y / 2), 0);
        const Rml::Element* hover = rmlhost::context()->GetHoverElement();
        if (!hover || hover == ring) std::printf("%s: the ring takes the press\n", w.name.c_str());
        CHECK(hover && hover != ring);
        rmlhost::context()->ProcessMouseMove(0, 0, 0);
        rmlhost::close(d, true);
    }
    CHECK(windows >= 15);
}
