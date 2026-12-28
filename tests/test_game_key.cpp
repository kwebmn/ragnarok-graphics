#include "core/settings/game_key.hpp"
#include "test.hpp"

using namespace uagfx;
using settings::KeyWay;

TEST(game_key_its_paths) {
    CHECK(settings::gameKeyTail("Software\\Gravity Soft\\Ragnarok") == std::string());
    CHECK(settings::gameKeyTail("SOFTWARE\\gravity soft\\RAGNAROK\\Skill") == std::string("\\Skill"));
    CHECK(!settings::gameKeyTail("Software\\Gravity Soft\\RagnarokHD"));
    CHECK(!settings::gameKeyTail("Software\\Gravity Soft\\RoClient"));
    CHECK(!settings::gameKeyTail("Software\\Gravity Soft"));
    CHECK(!settings::gameKeyTail(nullptr));
    CHECK_EQ(settings::personalGameKey(true, "\\Skill"),
             std::string("Software\\Classes\\VirtualStore\\MACHINE\\SOFTWARE\\WOW6432Node\\Gravity Soft\\Ragnarok"
                         "\\Skill"));
    CHECK_EQ(settings::personalGameKey(false, ""),
             std::string("Software\\Classes\\VirtualStore\\MACHINE\\SOFTWARE\\Gravity Soft\\Ragnarok"));
}

TEST(game_key_led_only_without_windows_help) {
    CHECK(settings::gameKeyWay(true, false, true) == KeyWay::Theirs);    // a player's usual rights
    CHECK(settings::gameKeyWay(false, true, true) == KeyWay::Theirs);    // an administrator who has the common key
    CHECK(settings::gameKeyWay(false, false, true) == KeyWay::Personal);  // the owner's server
    CHECK(settings::gameKeyWay(false, false, false) == KeyWay::Unknown);
}
