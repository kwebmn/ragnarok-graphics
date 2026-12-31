#include <string>
#include <vector>

#include "core/window_place.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

panel::Standing sized(int w, int h) {
    panel::Standing s;
    s.w = w, s.h = h;
    return s;
}

}  // namespace

// 3.0.29-beta.52 (the audit 31.12, task 16): the place a window keeps - a share of the room it leaves free, so that it
// is whole on a screen of any size; eight windows had each their own reading, writing and counting of it
TEST(window_place_stands_by_its_share_of_the_free_room) {
    winplace::Place at{0.25f, 1.0f};
    panel::Standing s = sized(500, 400);
    at.stand(s, 1920, 1080);
    CHECK_EQ(s.x, 355);  // a quarter of 1420
    CHECK_EQ(s.y, 680);
    at.stand(s, 640, 480);  // a small screen: whole there too
    CHECK_EQ(s.x, 35);
    CHECK_EQ(s.y, 80);
    s = sized(900, 700);
    at.stand(s, 800, 600);  // larger than the screen: from its corner
    CHECK_EQ(s.x, 0);
    CHECK_EQ(s.y, 0);
}

TEST(window_place_taken_from_where_it_was_put) {
    const panel::Standing s = sized(500, 400);
    winplace::Place at;
    at.from(355, 680, s, 1920, 1080);
    CHECK(at.x > 0.249f && at.x < 0.251f);
    CHECK_EQ(at.y, 1.0f);
    at.from(-50, 2000, s, 1920, 1080);  // dragged past the edges: at them
    CHECK_EQ(at.x, 0.0f);
    CHECK_EQ(at.y, 1.0f);
    at.from(10, 10, sized(900, 700), 800, 600);  // no room at all: a share still
    CHECK(at.x >= 0 && at.x <= 1 && at.y >= 0 && at.y <= 1);
}

// 3.0.29-beta.54 (seen live 31.12: «Характеристики» pulled smaller by its corner went from 330, 310 to 385, 425 - its
// share of a larger free room): a window sized by the player keeps its top left corner
TEST(window_place_of_a_window_sized_by_the_player) {
    const panel::Standing was = sized(1006, 770), small = sized(855, 655), large = sized(1300, 900);
    winplace::Place at;
    at.from(330, 200, was, 1920, 1080);
    panel::Standing s = small;
    at.sized(was, small, 1920, 1080).stand(s, 1920, 1080);
    CHECK_EQ(s.x, 330);
    CHECK_EQ(s.y, 200);
    s = large;  // no room under it any more: whole on the screen all the same
    at.sized(was, large, 1920, 1080).stand(s, 1920, 1080);
    CHECK_EQ(s.x, 330);
    CHECK_EQ(s.y, 180);
    s = was;
    at.sized(was, was, 1920, 1080).stand(s, 1920, 1080);
    CHECK_EQ(s.x, 330);
    CHECK_EQ(s.y, 200);
}

// 3.0.29-beta.56: a tab of another height opened - the window is not to jump under the pointer
TEST(window_place_its_corner_stays_while_its_height_changes) {
    winplace::Anchor anchor;
    winplace::Place place{0.5f, 0.5f};
    panel::Standing s;
    const auto at = [&](int w, int h, int screenH = 1080) {
        s.w = w, s.h = h;
        anchor.stand(place, s, 1920, screenH);
        return std::pair<int, int>{s.x, s.y};
    };
    using At = std::pair<int, int>;
    CHECK(at(600, 700) == (At{660, 190}));
    CHECK(at(600, 746) == (At{660, 190}));   // by its shares alone it would stand 23 higher
    CHECK(at(600, 700) == (At{660, 190}));
    CHECK(at(600, 1000) == (At{660, 80}));   // does not fit there: as low as it can
    CHECK(at(600, 746) == (At{660, 190}));   // ... and back again
    CHECK(at(900, 746) == (At{510, 167}));   // another width, another look of it: by its shares
    CHECK(at(900, 700) == (At{510, 167}));
    CHECK(at(900, 700, 900) == (At{510, 100}));  // another screen
    place = {0.0f, 1.0f};  // dragged by its title
    anchor.forget();
    CHECK(at(900, 700, 900) == (At{0, 200}));
    CHECK(at(900, 600, 900) == (At{0, 200}));
}

TEST(window_place_kept_as_a_line) {
    winplace::Place at{0.1234f, 0.9f};
    CHECK_EQ(at.line(), std::string("at 0.1234 0.9000\n"));  // as the files of the versions before
    winplace::Place read;
    CHECK(read.read("at 0.1234 0.9000"));
    CHECK_EQ(read.line(), at.line());
    CHECK(!read.read("tab 3"));
    CHECK(!read.read("at 0.5"));
    CHECK(!read.read("at 1.5 0.2"));  // no share: a file not ours
    CHECK(!read.read("at -0.1 0.2"));
    CHECK_EQ(read.line(), at.line());  // what stood, kept
}

// a window's file: its lines one by one
TEST(window_place_lines_of_a_file) {
    std::vector<std::string> got;
    winplace::eachLine("at 0.1 0.2\ntab 3\r\n\nview tree", [&](const std::string& line) { got.push_back(line); });
    CHECK(got == (std::vector<std::string>{"at 0.1 0.2", "tab 3", "view tree"}));
}

// ... one of a number: the tab open, the way a list is shown
TEST(window_place_a_kept_number) {
    int n = 7;
    CHECK(winplace::number("tab 3", "tab", n));
    CHECK_EQ(n, 3);
    CHECK(!winplace::number("tabs6 2", "tab", n));  // another line: «Речі»'s six tabs, not the three of old
    CHECK(winplace::number("tabs6 2", "tabs6", n));
    CHECK_EQ(n, 2);
    CHECK(!winplace::number("tab", "tab", n));
    CHECK(!winplace::number("tab ", "tab", n));
    CHECK(!winplace::number("tab x", "tab", n));
    CHECK(!winplace::number("tab 4x", "tab", n));
    CHECK_EQ(n, 2);  // what stood, kept
}
