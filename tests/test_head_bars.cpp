// 3.0.27-beta.12 (RO Classic+ idea 8; the owner 16.12 «идеи хорошие, можно сделать все»): bars over the heads - yours
// (HP, SP under it) and the party's (HP), the numbers on them, a tick each 10 %, none at full HP - each its own
// switch, off by default. Yours from the game's own numbers (win/game_camera readOwnStatus), the party's from 0x0106.
#include <cmath>
#include <string>

#include "core/config.hpp"
#include "core/head_bars.hpp"
#include "core/live_config.hpp"
#include "core/settings/catalogue.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;
using headbars::Switches;
using headbars::Vitals;

namespace {
bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }
}  // namespace

TEST(head_bars_shown_when_known_and_not_full) {
    Switches on;
    on.self = on.party = true;
    const Vitals unknown{}, hurt{50, 100, 30, 60}, full{100, 100, 60, 60}, hpFull{100, 100, 20, 60}, dead{0, 100};
    CHECK(!headbars::shown(unknown, true, on));
    CHECK(!headbars::shown(Vitals{10, 0}, false, on));  // its most not known
    CHECK(headbars::shown(hurt, true, on) && headbars::shown(full, true, on) && headbars::shown(dead, false, on));
    on.hideFull = true;
    CHECK(!headbars::shown(full, true, on));
    CHECK(headbars::shown(hpFull, true, on));  // yours: SP spent - still shown
    CHECK(!headbars::shown(Vitals{100, 100}, false, on));
    CHECK(headbars::shown(hurt, false, on) && headbars::shown(dead, false, on));
    on.self = false;
    CHECK(!headbars::shown(hurt, true, on) && headbars::shown(hurt, false, on));
    on.party = false, on.self = true;
    CHECK(headbars::shown(hurt, true, on) && !headbars::shown(hurt, false, on));
}

TEST(head_bars_over_the_head_as_wide_as_the_games) {
    Switches on;
    on.self = on.party = true;
    // feet at (400, 500), the head 90 px over them; 1080 lines: the game's 60 px
    const headbars::Bars mine = headbars::place(Vitals{50, 100, 30, 60}, true, 400, 500, 90, 1080, 1, on);
    CHECK(near(mine.hp.w, 60.0f));
    CHECK(near(mine.hp.x + mine.hp.w / 2, 400.0f));
    CHECK(mine.frame.y + mine.frame.h <= 500 - 90);  // over the head
    CHECK(near(mine.hpFill.w, 30.0f));
    CHECK(mine.sp.w > 0 && mine.sp.y >= mine.hp.y + mine.hp.h);  // SP under HP
    CHECK(near(mine.spFill.w, 30.0f));
    CHECK(mine.frame.x < mine.hp.x && mine.frame.y < mine.hp.y && mine.frame.y + mine.frame.h > mine.sp.y + mine.sp.h);
    const headbars::Bars theirs = headbars::place(Vitals{25, 100}, false, 400, 500, 90, 1080, 1, on);
    CHECK(theirs.sp.w == 0 && theirs.spFill.w == 0);  // the party's: HP alone
    CHECK(near(theirs.hpFill.w, 15.0f));
    const headbars::Bars small = headbars::place(Vitals{50, 100}, false, 400, 500, 90, 540, 1, on);
    CHECK(small.hp.w < theirs.hp.w);  // fewer lines - smaller, as the game's pixels are
    const headbars::Bars far = headbars::place(Vitals{50, 100}, false, 400, 500, 90, 1080, 0.5f, on);
    CHECK(near(far.hp.w, 30.0f));  // [interface] far_bars
    CHECK(near(far.hp.x + far.hp.w / 2, 400.0f));
    const headbars::Bars over = headbars::place(Vitals{150, 100}, false, 400, 500, 90, 1080, 1, on);
    CHECK(near(over.hpFill.w, over.hp.w));  // never past its end
}

TEST(head_bars_ticks_each_tenth) {
    Switches on;
    on.party = true;
    const headbars::Bars plain = headbars::place(Vitals{50, 100}, false, 400, 500, 90, 1080, 1, on);
    CHECK(plain.ticks.empty());
    on.ticks = true;
    const headbars::Bars ticked = headbars::place(Vitals{50, 100}, false, 400, 500, 90, 1080, 1, on);
    CHECK_EQ(ticked.ticks.size(), size_t(9));
    for (size_t i = 0; i < ticked.ticks.size(); ++i)
        CHECK(near(ticked.ticks[i], ticked.hp.x + ticked.hp.w * float(i + 1) / 10));
}

TEST(head_bars_numbers_over_the_bar) {
    CHECK_EQ(headbars::numbers(3412, 5120), std::string("3412 / 5120"));
    CHECK_EQ(headbars::numbers(0, 880), std::string("0 / 880"));
    Switches on;
    on.self = true;
    const headbars::Bars bare = headbars::place(Vitals{3412, 5120, 10, 20}, true, 400, 500, 90, 1080, 1, on);
    CHECK(bare.words.empty());
    on.numbers = true;
    const headbars::Bars told = headbars::place(Vitals{3412, 5120, 10, 20}, true, 400, 500, 90, 1080, 1, on);
    CHECK_EQ(told.words, std::string("3412 / 5120"));
    CHECK(told.wordsBox.h > 0 && told.wordsBox.y + told.wordsBox.h <= told.frame.y);  // over the bar
    CHECK(near(told.wordsBox.x + told.wordsBox.w / 2, 400.0f));
}

TEST(head_bars_colours_as_the_games) {
    CHECK(headbars::hpColour(26, 100) == headbars::kGreen);
    CHECK(headbars::hpColour(25, 100) == headbars::kRed);  // the game's own bar turns red at a quarter
    CHECK(headbars::hpColour(0, 100) == headbars::kRed);
    CHECK(headbars::hpColour(100, 100) == headbars::kGreen);
    CHECK(headbars::kGreen != headbars::kRed && headbars::kBlue != headbars::kGreen);
}

TEST(head_bars_switches_off_by_default_at_once) {
    const Config d = parseConfig("");
    CHECK(!d.headBarSelf && !d.headBarsParty && !d.headBarNumbers && !d.headBarTicks && !d.headBarHideFull);
    const Config on = parseConfig("[interface]\nhead_bar_self = 1\nhead_bars_party = 1\nhead_bar_numbers = 1\n"
                                  "head_bar_ticks = 1\nhead_bar_hide_full = 1\n");
    CHECK(on.headBarSelf && on.headBarsParty && on.headBarNumbers && on.headBarTicks && on.headBarHideFull);
    const LiveUpdate u = liveUpdate(d, on);
    CHECK_EQ(u.applied.size(), size_t(5));
    for (const char* key : {"interface.head_bar_self", "interface.head_bars_party", "interface.head_bar_numbers",
                            "interface.head_bar_ticks", "interface.head_bar_hide_full"}) {
        CHECK(appliesNow(key));
        const settings::IniSetting* row = settings::findSetting(key);
        CHECK(row && row->page == settings::Page::Interface && row->control == settings::Control::Check);
    }
    const Config classic = classicLook(on);
    CHECK(!classic.headBarSelf && !classic.headBarsParty && !classic.headBarNumbers && !classic.headBarTicks &&
          !classic.headBarHideFull);
}

// 3.0.29-beta.62: their look, under the feet and over the heads
TEST(head_bars_their_look_is_a_choice) {
    const Config d = parseConfig("");
    CHECK(d.hpBars == HpBars::Clean);
    for (const HpBars v : {HpBars::Game, HpBars::Clean, HpBars::Gold, HpBars::Smooth}) {
        const Config c = parseConfig(std::string("[interface]\nhp_bars = ") + hpBarsToken(v) + "\n");
        CHECK(c.hpBars == v);
        CHECK(classicLook(c).hpBars == HpBars::Game);
        CHECK_EQ(liveUpdate(d, c).applied.size(), size_t(v == HpBars::Clean ? 0 : 1));
    }
    CHECK(parseConfig("[interface]\nhp_bars = big\n").hpBars == HpBars::Clean);
    // what belongs to them has nothing to stand on while the game draws them all itself
    using namespace settings;
    const auto why = [](const char* key, const char* ini) {
        const catalogue::Row* r = catalogue::find(key);
        return r ? catalogue::whyNot(*r, parseConfig(ini), catalogue::Now{}, Lang::En) : std::string("?");
    };
    const char* game = "[interface]\nhp_bars = game\n";
    CHECK(why("interface.head_bar_ticks", game).find("As in the game") != std::string::npos);
    CHECK(why("interface.head_bar_ticks", "").empty());
    CHECK(why("interface.head_bar_ticks", "[interface]\nhp_bars = game\nhead_bars_party = 1\n").empty());
    CHECK(why("interface.head_bar_self", game).find("under the feet") != std::string::npos);
}
