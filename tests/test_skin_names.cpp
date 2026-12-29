#include "core/skin_names.hpp"

#include <string>

#include "test.hpp"

using namespace uagfx;
using skinnames::Known;

TEST(skin_names_keep_what_a_skin_has_and_has_not_till_another_is_chosen) {
    skinnames::Names n;
    const std::string* path = nullptr;
    CHECK(n.find("skin\\blue\\", "btn_ok.bmp", path) == Known::No);
    n.keep("btn_ok.bmp", "skin\\blue\\btn_ok.bmp");
    n.keep("sysbox.bmp", "");
    CHECK(n.find("skin\\blue\\", "btn_ok.bmp", path) == Known::Found);
    CHECK(path && *path == "skin\\blue\\btn_ok.bmp");
    CHECK(n.find("skin\\blue\\", "sysbox.bmp", path) == Known::Absent);
    CHECK(!path);
    CHECK(n.find("skin\\red\\", "sysbox.bmp", path) == Known::No);  // another skin: asked anew
    CHECK_EQ(n.size(), size_t(0));
    CHECK(n.find("skin\\blue\\", "btn_ok.bmp", path) == Known::No);  // and back: anew too (its files may have changed)
}

TEST(skin_names_keep_no_more_than_their_most_and_no_name_past_the_games_room) {
    skinnames::Names n;
    const std::string* path = nullptr;
    n.keep(std::string(200, 'a'), "");
    n.keep("b", std::string(200, 'a'));
    CHECK_EQ(n.size(), size_t(0));
    for (size_t i = 0; i < skinnames::Names::kMost + 5; ++i) n.keep(std::to_string(i), "");
    CHECK_EQ(n.size(), skinnames::Names::kMost);
    CHECK(n.find("", "7", path) == Known::Absent);
}
