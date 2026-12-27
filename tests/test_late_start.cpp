// 3.0.20-beta.76: DLSS's start in the renderer's background keeps out of a map's first seconds (core/late_start.hpp).
#include "core/config.hpp"
#include "core/late_start.hpp"
#include "core/live_config.hpp"
#include "core/settings/catalogue.hpp"
#include "core/settings/navigation.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;

// The owner's logs: in 58 games the map stood 4-6 s after the game's start and DLSS came up 2.5-8 s after the map's
// name - fine every time. In the one game where the map's name came 0.4 s before DLSS's start ended (16.11 22:40:54,
// beta.68) the 64-bit renderer went silent at the map's first frame and was gone five seconds later (exit code
// 0xC0000409).
TEST(late_start_keeps_out_of_a_maps_first_seconds) {
    using namespace latestart;
    CHECK(quiet(1000, 0, 1000));                       // no map so far: at once
    CHECK(!quiet(54600, 54190, 54600));                // that game: the map 0.4 s ago
    CHECK(!quiet(54190 + kMapQuietMs - 1, 54190, 54600));
    CHECK(quiet(54190 + kMapQuietMs, 54190, 54600));   // its pictures up, its world made: now
    CHECK(quiet(9800, 4300, 9800));                    // the usual game: the map 5.5 s ago
    // maps one after another (a walk through warps): held back not for ever
    CHECK(!quiet(60000, 59000, 31000));                // 29 s so far
    CHECK(quiet(61000, 60500, 31000));                 // half a minute: it goes
    CHECK(!quiet(54190 + 1400, 54190, 54600));         // the map's models' pictures still going up
    CHECK(kMapQuietMs >= 2500 && kMapQuietMs <= 6000 && kMostHeldMs == 30000);
}

// 3.0.25-beta.20 (option 1 of 10.12, the owner's «делай по рекомендациям»): all four of the renderer's deaths came in
// games whose first map began while DLSS's start ran in the background (83 of 589 games) - a map's name that comes
// while the start runs holds the renderer's thread for its end, kHoldMostMs at most (the game's own hang watch tells
// at 15 s without a beat), one map at most; the login screens' "" holds nothing
TEST(late_start_a_map_during_the_start_waits_for_it) {
    using namespace latestart;
    CHECK(holdsMap(true, true, true, false));    // the start runs, the first map begins: wait
    CHECK(!holdsMap(true, false, true, false));  // done, or never ran
    CHECK(!holdsMap(true, true, false, false));  // the login screens
    CHECK(!holdsMap(true, true, true, true));  // one map waits at most: not a second
    CHECK(holdLeft(1000, 1000) == kHoldMostMs);
    CHECK(holdLeft(1000 + kHoldMostMs - 1, 1000) == 1);
    CHECK(holdLeft(1000 + kHoldMostMs, 1000) == 0);
    CHECK(holdLeft(1000 + kHoldMostMs + 500, 1000) == 0);
    CHECK(kHoldMostMs == 10000);
}

// 3.0.27-beta.95 (F174, the owner 27.12: «делай»): nothing waits unless asked for; its switch, at the next start
TEST(late_start_a_map_comes_at_once) {
    CHECK(!latestart::holdsMap(false, true, true, false));
    const Config c = parseConfig(""), on = parseConfig("[quality]\ndlss_wait = 1\n");
    CHECK(!c.dlssWait && on.dlssWait);
    CHECK_EQ(liveUpdate(c, on).waiting.size(), size_t(1));
    CHECK(!appliesNow("quality.dlss_wait"));
    const settings::IniSetting* s = settings::findSetting("quality.dlss_wait");
    CHECK(s && settings::tokenOf(*s, on) == "1" && settings::tokenOf(*s, c) == "0");
    const settings::catalogue::Row* row = settings::catalogue::find("quality.dlss_wait");
    CHECK(row && row->needs.size() == 1);
    settings::Machine amd;
    amd.vendor = 0x1002;
    CHECK(!settings::fitsMachine("quality.dlss_wait", amd));
}
