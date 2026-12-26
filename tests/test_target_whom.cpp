// 3.0.27-beta.12 (RO Classic+ idea 17; the owner 16.12 «идеи хорошие, можно сделать все»): [interface]
// target_of_target - the target's card says whom its monster hits (its last hit's target within 5 s, from the hits
// the server sends anyway); [interface] boss_frame - an MVP's card framed gold, a boss's violet, its distance in cells
// in the level line, and with no target a boss in sight shown in the card. Each its own switch, off by default.
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "core/target_card.hpp"
#include "core/settings/strings.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(target_whom_the_last_hit_within_five_seconds) {
    targetcard::Hits h;
    CHECK_EQ(h.whom(10, 0), 0u);
    h.heard(10, 2000001, 1000);  // the monster 10 hits a player
    CHECK_EQ(h.whom(10, 1000), 2000001u);
    CHECK_EQ(h.whom(10, 1000 + targetcard::kWhomMs), 2000001u);
    CHECK_EQ(h.whom(10, 1001 + targetcard::kWhomMs), 0u);  // too long ago
    h.heard(10, 2000002, 2000);
    CHECK_EQ(h.whom(10, 2500), 2000002u);  // its last one
    h.heard(11, 0, 2000);  // no one hit: not heard
    CHECK_EQ(h.whom(11, 2000), 0u);
    h.heard(12, 12, 2000);  // itself: not heard
    CHECK_EQ(h.whom(12, 2000), 0u);
    h.forget(10);  // out of sight
    CHECK_EQ(h.whom(10, 2500), 0u);
    h.heard(13, 7, 3000);
    h.clear();  // another map
    CHECK_EQ(h.whom(13, 3000), 0u);
    for (uint32_t i = 0; i < 2000; ++i) h.heard(100000 + i, 7, 10000 + i);  // never more than it needs
    CHECK(h.size() <= targetcard::kMostHeard);
    CHECK_EQ(h.whom(100000 + 1999, 12000), 7u);
}

TEST(target_cells_apart_as_the_server_counts) {
    CHECK_EQ(targetcard::cellsApart(100, 100, 107, 103), 7);
    CHECK_EQ(targetcard::cellsApart(100, 100, 98, 109), 9);
    CHECK_EQ(targetcard::cellsApart(5, 5, 5, 5), 0);
}

TEST(target_level_line_with_distance_and_whom) {
    targetcard::Data d;
    d.level = 81;
    targetcard::Texts t;
    t.cells = "за {1} кл.";
    t.whom = "б'є {1}";
    CHECK_EQ(targetcard::levelText(d, t), std::string("Lv 81"));
    d.cells = 7;
    CHECK_EQ(targetcard::levelText(d, t), std::string("Lv 81 \xC2\xB7 за 7 кл."));
    d.whom = "вас";
    CHECK_EQ(targetcard::levelText(d, t), std::string("Lv 81 \xC2\xB7 за 7 кл. \xC2\xB7 б'є вас"));
    d.cells = -1;
    CHECK_EQ(targetcard::levelText(d, t), std::string("Lv 81 \xC2\xB7 б'є вас"));
    t.cells = settings::tr(settings::Lang::En, settings::Text::TargetCells);  // 3.0.27-beta.83: «1 cells away»
    d.cells = 1, d.whom.clear();
    CHECK_EQ(targetcard::levelText(d, t), std::string("Lv 81 \xC2\xB7 1 cell away"));
    d.cells = 7;
    CHECK_EQ(targetcard::levelText(d, t), std::string("Lv 81 \xC2\xB7 7 cells away"));
    d.cells = -1, d.whom = "you";
    t.whom.clear();  // not said
    CHECK_EQ(targetcard::levelText(d, t), std::string("Lv 81"));
}

TEST(target_boss_to_show_mvp_first_then_the_nearer) {
    using targetcard::Seen;
    CHECK_EQ(targetcard::bossToShow({}), 0u);
    CHECK_EQ(targetcard::bossToShow({Seen{5, 0, 3}}), 0u);  // a plain monster: none
    CHECK_EQ(targetcard::bossToShow({Seen{5, 1, 9}, Seen{6, 1, 4}}), 6u);  // the nearer boss
    CHECK_EQ(targetcard::bossToShow({Seen{5, 1, 2}, Seen{7, 2, 12}}), 7u);  // an MVP before a boss
    CHECK_EQ(targetcard::bossToShow({Seen{8, 2, 12}, Seen{7, 2, 3}, Seen{5, 0, 1}}), 7u);
}

TEST(target_whom_and_boss_frame_switches_off_by_default_at_once) {
    const Config d = parseConfig("");
    CHECK(!d.targetOfTarget && !d.bossFrame);
    const Config on = parseConfig("[interface]\ntarget_of_target = 1\nboss_frame = 1\n");
    CHECK(on.targetOfTarget && on.bossFrame);
    const LiveUpdate u = liveUpdate(d, on);
    CHECK_EQ(u.applied.size(), size_t(2));
    for (const char* key : {"interface.target_of_target", "interface.boss_frame"}) {
        CHECK(appliesNow(key));
        const settings::IniSetting* row = settings::findSetting(key);
        CHECK(row && row->page == settings::Page::Interface && row->control == settings::Control::Check);
    }
    const Config classic = classicLook(on);
    CHECK(!classic.targetOfTarget && !classic.bossFrame);
}
