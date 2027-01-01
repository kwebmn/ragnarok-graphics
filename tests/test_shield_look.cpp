// 3.0.29-beta.70 (R-2KR9SK): the shields uaRO.exe has no look for, in the hand as the one of its four they are like
#include "core/config.hpp"
#include "core/effect_groups.hpp"
#include "core/live_config.hpp"
#include "core/shield_look.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::shieldlook;

TEST(shield_look_the_reports_four) {
    CHECK_EQ(like(2128), int(Mirror));   // Sacred Mission [1]: the game shows the one without a slot so
    CHECK_EQ(like(2115), int(Shield));   // Valkyrja's Shield
    CHECK_EQ(like(2123), int(Buckler));  // Orleans's Plate, a round one
    CHECK_EQ(like(2130), int(Mirror));   // Cross Shield
}

// Held in the left hand and no shield to look at: the hand stays empty, as it was
TEST(shield_look_no_book_nor_arm_guard) {
    for (const int item : {2109, 2121, 2129, 2131, 2156, 2117, 2118, 2119, 2120, 2139, 2171, 2172, 2173, 2199})
        CHECK_EQ(like(item), int(None));
    for (const int item : {0, 1201, 2000, 2301, 99999, -1}) CHECK_EQ(like(item), int(None));
}

TEST(shield_look_by_what_the_class_has) {
    const auto crusader = [](int look) { return look >= 1 && look <= 4; };
    const auto priest = [](int look) { return look == Guard || look == Buckler; };
    const auto wizard = [](int look) { return look == Guard; };
    const auto mounted = [](int) { return false; };
    for (const int look : {int(Guard), int(Buckler), int(Shield), int(Mirror)}) {
        CHECK_EQ(fitting(look, crusader), look);
        CHECK_EQ(fitting(look, wizard), int(Guard));
        CHECK_EQ(fitting(look, mounted), look);  // not drawn, there again on foot
    }
    CHECK_EQ(fitting(Buckler, priest), int(Buckler));
    CHECK_EQ(fitting(Shield, priest), int(Guard));  // a long one rather as the Guard than as the round Buckler
    CHECK_EQ(fitting(Mirror, priest), int(Guard));
    CHECK_EQ(fitting(None, crusader), int(None));
}

// A fix of the game's: on in every set, off as the game is asked for plain
TEST(shield_look_switch) {
    CHECK(parseConfig("").effects.fixShields);
    CHECK(!parseConfig("[effects]\nfix_shields = 0\n").effects.fixShields);
    CHECK(!effectsOff().fixShields);
    const effect_groups::Member* m = effect_groups::memberOf("effects.fix_shields");
    CHECK(m && m->group == effect_groups::GameFixes);
    CHECK(appliesNow("effects.fix_shields"));
}
