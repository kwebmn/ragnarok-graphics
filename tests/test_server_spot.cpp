// 3.0.27-beta.11 (RO Classic+ idea 20, «Где вас видит сервер»; the owner 16.12 «можно сделать все»): [interface]
// server_position - the cell the server has the character in (the pad's world from the server's own answers: 0x0087's
// walk, 0x0088's fixes) marked on the ground when the screen's character stands a cell or more away from it after the
// server's walk is over; a long split logged for the reports about jerks. Off by default.
#include <string>

#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/server_spot.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(server_spot_shown_when_both_stand_apart) {
    serverspot::Watch w;
    CHECK(!w.frame(10, 10, 10, 10, false, 150, 1000));  // together
    CHECK(!w.frame(10, 10, 11, 10, false, 150, 1100));  // apart, the screen's still for 100 ms only
    CHECK(w.frame(10, 10, 11, 10, false, 150, 1300));   // still for 300 ms: shown
    CHECK(w.frame(10, 10, 11, 11, false, 150, 1350));   // a diagonal cell is one too
    CHECK_EQ(serverspot::apart(10, 10, 13, 11), 3);
    CHECK(!w.frame(10, 10, 10, 10, false, 150, 1400));  // together again
}

TEST(server_spot_not_while_the_server_walks) {
    serverspot::Watch w;
    w.frame(10, 10, 14, 10, true, 150, 1000);
    CHECK(!w.frame(10, 10, 14, 10, true, 150, 2000));  // its own path not known here: not judged
    CHECK(w.frame(10, 10, 14, 10, false, 150, 2016));   // its walk over, the screen's still all along
}

TEST(server_spot_not_while_the_screen_walks) {
    serverspot::Watch w;
    uint64_t t = 1000;
    for (int x = 10; x < 20; ++x, t += 150) CHECK(!w.frame(x, 10, 20, 10, false, 150, t));  // a step each 150 ms
    serverspot::Watch slow;  // a slow walk: 400 ms a cell - still for two steps' time before judged
    slow.frame(10, 10, 12, 10, false, 400, 1000);
    CHECK(!slow.frame(10, 10, 12, 10, false, 400, 1500));
    CHECK(slow.frame(10, 10, 12, 10, false, 400, 1800));
}

TEST(server_spot_a_long_split_told_once) {
    serverspot::Watch w;
    int cells = 0;
    uint64_t ms = 0;
    w.frame(10, 10, 14, 10, false, 150, 1000);
    CHECK(w.frame(10, 10, 14, 10, false, 150, 1300));  // shown from here
    CHECK(!w.tell(cells, ms));                         // not long yet
    w.frame(10, 10, 15, 10, false, 150, 1800);
    w.frame(10, 10, 14, 10, false, 150, 2300);
    CHECK(w.tell(cells, ms));
    CHECK_EQ(cells, 5);  // the most of the split
    CHECK(ms >= serverspot::kLongMs);
    CHECK(!w.tell(cells, ms));  // once a split
    serverspot::Watch small;    // two cells for long: not told
    small.frame(10, 10, 12, 10, false, 150, 1000);
    CHECK(small.frame(10, 10, 12, 10, false, 150, 1300));
    CHECK(small.frame(10, 10, 12, 10, false, 150, 5000));  // shown 3.7 s
    CHECK(!small.tell(cells, ms));
}

TEST(server_spot_switch_off_by_default_at_once) {
    const Config d = parseConfig("");
    CHECK(!d.serverPosition);
    const Config on = parseConfig("[interface]\nserver_position = 1\n");
    CHECK(on.serverPosition);
    const LiveUpdate u = liveUpdate(d, on);
    CHECK_EQ(u.applied.size(), size_t(1));
    CHECK(appliesNow("interface.server_position"));
    const settings::IniSetting* row = settings::findSetting("interface.server_position");
    CHECK(row && row->page == settings::Page::Interface && row->control == settings::Control::Check);
    CHECK(!classicLook(on).serverPosition);
}
