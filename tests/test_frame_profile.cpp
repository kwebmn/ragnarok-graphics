#include <string>
#include <vector>

#include "core/frame_profile.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

bool has(const std::string& line, const std::string& part) { return line.find(part) != std::string::npos; }

}  // namespace

// 3.0.5-beta.2 (the user: «давай сделаем анализ, где именно идет больше всего расчетов, что вызывают "тормоза"»):
// the spans of the frames summed by their names, a frame's average each, the dearest first
TEST(frame_profile_sums_the_spans_by_name_a_frame_each_the_dearest_first) {
    frame_profile::Window w;
    for (int k = 0; k < 4; ++k) {
        w.span("the game's world", 3.0, 2.0);
        w.span("the world made larger", 8.0, 0.1);
        w.span("the game's world", 0.5, 1.0);  // the world again after a pass: the same name, summed
        w.span("the interface", 1.0, 0.5);
        w.frame(25.0);
    }
    CHECK_EQ(w.frames(), 4);
    const std::vector<std::string> lines = w.lines("Direct3D 11", 10.0);
    CHECK(lines.size() >= 3);
    CHECK(has(lines[0], "Direct3D 11") && has(lines[0], "4 frames") && has(lines[0], "25.0 ms"));
    // the card: 12.5 ms a frame - the world made larger first (8.00), then the game's world (3.50), the interface
    CHECK(has(lines[1], "12.50 ms") && has(lines[1], "the world made larger 8.00, the game's world 3.50, "
                                                      "the interface 1.00"));
    // the processor: 3.6 ms a frame - the game's world first (3.00)
    CHECK(has(lines[2], "3.60 ms") && has(lines[2], "the game's world 3.00, the interface 0.50, "
                                                     "the world made larger 0.10"));
}

TEST(frame_profile_leaves_a_span_the_card_did_not_time_out_of_its_line) {
    frame_profile::Window w;
    w.span("the game's world", 2.0, 1.0);
    w.span("the frame limit's wait", -1.0, 6.0);  // the processor's alone
    w.frame(16.7);
    const std::vector<std::string> lines = w.lines("Direct3D 12", 10.0);
    CHECK(has(lines[1], "2.00 ms") && !has(lines[1], "the frame limit's wait"));
    CHECK(has(lines[2], "7.00 ms") && has(lines[2], "the frame limit's wait 6.00"));
}

TEST(frame_profile_tells_the_processors_parts_counted_apart) {
    frame_profile::Window w;
    w.span("the game's world", 3.0, 4.0);
    w.cpu("Direct3D 11's calls", 2.5);
    w.cpu("the draws' own work", 1.5);
    w.frame(20.0);
    w.span("the game's world", 3.0, 4.0);
    w.cpu("Direct3D 11's calls", 3.5);
    w.frame(20.0);
    const std::vector<std::string> lines = w.lines("Direct3D 11", 10.0);
    CHECK_EQ(lines.size(), size_t(4));
    CHECK(has(lines[3], "Direct3D 11's calls 3.00, the draws' own work 0.75"));
}

TEST(frame_profile_tells_the_slowest_tenth_of_the_frames) {
    frame_profile::Window w;
    for (int k = 0; k < 18; ++k) w.frame(16.0);
    w.frame(40.0);
    w.frame(44.0);
    const std::vector<std::string> lines = w.lines("Direct3D 12", 10.0);
    CHECK(has(lines[0], "20 frames in 10.0 s (2.0 a second)"));
    CHECK(has(lines[0], "the slowest tenth 42.0 ms"));
}

TEST(frame_profile_starts_again_when_cleared) {
    frame_profile::Window w;
    w.span("the game's world", 3.0, 2.0);
    w.frame(16.0);
    w.clear();
    CHECK_EQ(w.frames(), 0);
    CHECK(w.lines("Direct3D 11", 10.0).empty());
}

// 3.0.5-beta.6: the graphics test's windows - each line tagged with its set, so that they are read back from the log
TEST(frame_profile_tags_every_line_of_a_window) {
    frame_profile::Window w;
    w.span("grass", 2.0, 0.5);
    w.cpu("the frame limit's wait", 3.0);
    w.frame(16.0);
    const std::vector<std::string> lines = w.lines("Direct3D 12", 12.0, "test 2/5 low");
    CHECK_EQ(int(lines.size()), 4);
    for (const std::string& line : lines) CHECK(line.rfind("profile [test 2/5 low]: ", 0) == 0);
    CHECK(has(lines[1], "]: the card 2.00 ms a frame - grass 2.00 (ms)"));
    CHECK(w.lines("Direct3D 12", 12.0)[0].rfind("profile: Direct3D 12 - ", 0) == 0);  // untagged as before
}

// every 10 s as before; a cut asked ends the window at once - logged under its tag, or dropped ("") - and while the
// cuts go on, no window of 10 s
TEST(frame_profile_flush_ends_windows_by_time_or_by_the_tests_cuts) {
    frame_profile::Flush f;
    bool log = false;
    std::string tag = "x";
    CHECK(!f.due(9999.0, log, tag));
    CHECK(f.due(10000.0, log, tag) && log && tag.empty());
    f.cut("", true);  // the test's set measured from now: the window so far dropped
    CHECK(f.due(5.0, log, tag) && !log);
    CHECK(!f.due(20000.0, log, tag));  // by cuts alone now
    f.cut("test 1/5 off", true);
    CHECK(f.due(12000.0, log, tag) && log && tag == "test 1/5 off");
    f.cut("", false);  // the test over: every 10 s again
    CHECK(f.due(1.0, log, tag) && !log);
    CHECK(f.due(10000.0, log, tag) && log && tag.empty());
    f.cut("test 2/5 low", true);
    f.reset();  // the profile turned off: nothing asked any more
    CHECK(!f.due(1.0, log, tag));
}

// 3.0.5-beta.8 (R-VMPQKX, R-XCHNKD: «Ваші налаштування» without its parts): the last set's cut and the test's end come
// in one frame - the window asked into the log is not dropped by the end's "" after it, and the windows of 10 s
// come back
TEST(frame_profile_flush_keeps_a_window_asked_into_the_log_when_a_drop_follows_in_the_same_frame) {
    frame_profile::Flush f;
    bool log = false;
    std::string tag;
    f.cut("", true);
    CHECK(f.due(1.0, log, tag) && !log);
    f.cut("test 5/5 own", true);
    f.cut("", false);  // testFinish's, the same frame
    CHECK(f.due(12000.0, log, tag) && log && tag == "test 5/5 own");
    CHECK(f.due(10000.0, log, tag) && log && tag.empty());  // every 10 s again
}

// 3.0.27-beta.71 (a laptop at 24-31 frames a second, 32-46 ms of its card each, and no log told on what): one line of
// the card's spans for every log - the dearest by name, the others summed, a frame's average each
TEST(frame_profile_tells_the_cards_parts_in_one_line) {
    frame_profile::Window w;
    CHECK_EQ(w.card(3), std::string());  // no frame looked at
    for (int k = 0; k < 2; ++k) {
        w.span("the game's ground", 2.0, 1.0);
        w.span("the game's models", 4.0, 1.0);
        w.span("clears", 0.25, 1.0);
        w.span("the game's interface", 1.5, 1.0);
        w.span("uploads", 0.5, 1.0);
        w.span("the game's ground", 1.0, 1.0);  // the ground again: the same name, summed
        w.span("the processor's alone", -1.0, 9.0);
        w.frame(0.0);
    }
    CHECK_EQ(w.card(3), std::string("the game's models 4.00, the game's ground 3.00, the game's interface 1.50, the "
                                    "other 2 0.75"));
    CHECK_EQ(w.card(5), std::string("the game's models 4.00, the game's ground 3.00, the game's interface 1.50, "
                                    "uploads 0.50, clears 0.25"));
    CHECK_EQ(w.card(4), w.card(5));  // one left alone is told by its name, not as «the other 1»
    w.clear();
    CHECK_EQ(w.card(3), std::string());
}

TEST(frame_profile_looks_at_a_frame_now_and_then) {
    frame_profile::Looks looks;
    std::vector<int> at;
    for (int k = 1; k <= 100; ++k)
        if (looks.next(false)) at.push_back(k);
    CHECK(at == (std::vector<int>{31, 62, 93}));  // a prime number: a pass of every other picture is met half the time
    for (int k = 0; k < 40; ++k) CHECK(!looks.next(true));  // [debug] profile on: every frame is cut already
    int first = 0;
    while (first < 100 && !looks.next(false)) ++first;
    CHECK_EQ(first, 30);  // counted anew after it
}
