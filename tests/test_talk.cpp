// 3.0.27-beta.85 (F204): the talk of a whisper's window and of a chat room, from the rows the game's list box keeps
// (cut by the width of the game's own window) to the lines our cards show (core/talk)
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "core/talk.hpp"
#include "test.hpp"

using namespace uagfx;
using talk::Line;

namespace {

constexpr size_t kLimit = 35;  // the whisper window's: 280 wide, 8 a letter
const std::vector<std::string> kNames = {"mntrade", "TestHD"};

std::vector<std::string> texts(const std::vector<Line>& lines) {
    std::vector<std::string> out;
    for (const Line& l : lines) out.push_back(l.text);
    return out;
}

std::vector<Line> rows(std::initializer_list<const char*> of, uint32_t rgb = 0x222222) {
    std::vector<Line> out;
    for (const char* t : of) out.push_back(Line{t, rgb});
    return out;
}

using Texts = std::vector<std::string>;

}  // namespace

// A message the game cut at its spaces (they stay at the rows' ends) is one line of the card
TEST(talk_a_message_in_rows_is_one_line) {
    const auto said = talk::joined(rows({"TestHD : a whisper long enough to ", "be cut by the game's own window ",
                                         "twice", "TestHD : ok"}),
                                   kLimit, kNames);
    CHECK(texts(said) == (Texts{"TestHD : a whisper long enough to be cut by the game's own window twice",
                                "TestHD : ok"}));
    CHECK_EQ(said[0].rgb, 0x222222u);
}

// One without a space is cut at the limit's letter - letters, not bytes: a row of Ukrainian words is twice as many
TEST(talk_a_word_cut_at_the_limit_is_whole_again) {
    const std::string hard(kLimit, 'w');
    std::string cyr;
    for (size_t i = 0; i < kLimit; ++i) cyr += "ж";
    CHECK(texts(talk::joined({{hard, 1}, {"ww", 1}}, kLimit, kNames)) == Texts{hard + "ww"});
    CHECK(texts(talk::joined({{cyr, 1}, {"жж", 1}}, kLimit, kNames)) == Texts{cyr + "жж"});
    const std::string twenty = cyr.substr(0, 40);  // 20 letters in 40 bytes: a whole message
    CHECK(texts(talk::joined({{twenty, 1}, {"ok", 1}}, kLimit, kNames)) == (Texts{twenty, "ok"}));
}

// Who speaks begins a line, whatever the row before ended with; so does another colour (one's own words after the
// other's, who came and who left)
TEST(talk_a_speaker_or_another_colour_begins_a_line) {
    CHECK_EQ(talk::joined(rows({"TestHD : hello ", "TestHD : are you there "}), kLimit, kNames).size(), size_t(2));
    CHECK_EQ(talk::joined({{"TestHD : hello ", 0x222222}, {"there", 0x007800}}, kLimit, kNames).size(), size_t(2));
    // not a speaker: words of the message that look like one («price : 100»)
    CHECK(texts(talk::joined(rows({"TestHD : I sell it for this ", "price : 100 z"}), kLimit, kNames)) ==
          Texts{"TestHD : I sell it for this price : 100 z"});
}

// Whose the talk is not known (no names read): any short word and « : » begins a line
TEST(talk_with_no_names_known) {
    CHECK_EQ(talk::joined(rows({"Someone : hello ", "Another One : hi"}), kLimit, {}).size(), size_t(2));
    CHECK_EQ(talk::joined(rows({"Someone : hello ", "how are you"}), kLimit, {}).size(), size_t(1));
    CHECK_EQ(talk::joined(rows({"Someone : hello ", " : )"}), kLimit, {}).size(), size_t(1));  // no name before it
    CHECK_EQ(talk::joined(rows({"Someone : hello ", "I said it before : no"}), kLimit, {"", ""}).size(), size_t(2));
    // no longer than a name of the game may be
    const auto after = [](size_t letters) {
        return talk::joined({{"Someone : hello ", 0}, {std::string(letters, 'n') + " : hi", 0}}, kLimit, {}).size();
    };
    CHECK_EQ(after(24), size_t(2));
    CHECK_EQ(after(25), size_t(1));
}

TEST(talk_joined_nothing_and_no_limit) {
    CHECK(talk::joined({}, kLimit, kNames).empty());
    CHECK_EQ(talk::joined(rows({"a", "b"}), 0, kNames).size(), size_t(2));  // the window's width not read
    CHECK_EQ(talk::joined(rows({"", ""}), kLimit, kNames).size(), size_t(2));
}

// What came since: the lines at the end the talk did not have - the game's list lets the oldest rows go when it is
// full (240), so the first line may be gone, or the first of its rows only
TEST(talk_added_since) {
    const auto was = rows({"a : one", "b : two", "a : three and more of it"});
    CHECK_EQ(talk::added(was, was), size_t(0));
    CHECK_EQ(talk::added(was, rows({"a : one", "b : two", "a : three and more of it", "b : four"})), size_t(1));
    CHECK_EQ(talk::added(was, rows({"a : one", "b : else", "a : four", "b : five"})), size_t(4));  // another talk
    CHECK_EQ(talk::added(rows({"a"}), rows({"", "b"})), size_t(2));
    CHECK_EQ(talk::added(was, rows({"b : two", "a : three and more of it", "b : four", "b : five"})), size_t(2));
    CHECK_EQ(talk::added(was, rows({"two", "a : three and more of it", "b : four"})), size_t(1));  // its head gone
    CHECK_EQ(talk::added(was, rows({"and more of it", "b : four"})), size_t(1));
    CHECK_EQ(talk::added(was, rows({"c : another talk", "c : of two"})), size_t(2));
    CHECK_EQ(talk::added({}, was), size_t(3));
    CHECK_EQ(talk::added(was, {}), size_t(0));
    // the same words said again are a new line
    CHECK_EQ(talk::added(rows({"a : hi"}), rows({"a : hi", "a : hi"})), size_t(1));
    // another colour - another line
    CHECK_EQ(talk::added(rows({"a : hi"}, 1), rows({"a : hi"}, 2)), size_t(1));
}

// The game's list box as it lies in its memory: a string is four words - the second where its letters are, the third
// how many -, a colour is one, 0x00BBGGRR
namespace {

struct Game {
    std::map<uint32_t, std::string> letters;
    std::vector<uint32_t> strings, colours;
    std::vector<std::string> names = kNames;
    int turned = 0;  // out of the game's code page: how many texts
    uint32_t next = 0x1000;
    size_t limit = kLimit;
    unsigned codePage = 1251;
    talk::Reader reader;
    uint32_t* asked = nullptr;  // the most letters asked for at once

    void add(const std::string& text, uint32_t bgr) {
        letters[next] = text;
        strings.insert(strings.end(), {0xCD, next, uint32_t(text.size()), 0x1F});
        colours.push_back(bgr);
        next += 0x40;
    }
    const std::vector<Line>& read() {
        return reader.lines(strings, colours, limit, names, codePage, talk::Reader::Game{
            [this](uint32_t at, uint32_t size) {
                if (asked) *asked = std::max(*asked, size);
                return letters.count(at) ? letters[at].substr(0, size) : "";
            },
            [this](const std::string& text) { return ++turned, text; }});
    }
};

}  // namespace

TEST(talk_read_from_the_games_box) {
    Game g;
    CHECK(g.read().empty());
    g.add("TestHD : a whisper long enough to ", 0x222222);
    g.add("be cut", 0x222222);
    g.add("mntrade : left the room", 0x000080);  // the game's red comes last
    const auto& lines = g.read();
    CHECK(texts(lines) == (Texts{"TestHD : a whisper long enough to be cut", "mntrade : left the room"}));
    CHECK(lines.size() == 2 && lines[0].rgb == 0x222222 && lines[1].rgb == 0x800000);
}

// Whatever of it changed is seen: a string in the middle, a colour, the last string in its old place, the width the
// game cuts by, a name not known before
TEST(talk_read_again_when_anything_changed) {
    const auto three = [] {
        Game g;
        for (const char* t : {"TestHD : aa", "TestHD : aa", "TestHD : bb"}) g.add(t, 0x222222);
        g.read();
        return g;
    };
    Game middle = three();
    middle.letters[0x2000] = "TestHD : cc";
    middle.strings[5] = 0x2000;
    CHECK(texts(middle.read()) == (Texts{"TestHD : aa", "TestHD : cc", "TestHD : bb"}));
    Game colour = three();
    colour.colours[1] = 0x007800;
    CHECK(colour.read().size() == 3 && colour.read()[1].rgb == 0x007800);
    Game last = three();
    last.letters[0x1080] = "TestHD : dd";
    CHECK(texts(last.read()) == (Texts{"TestHD : aa", "TestHD : aa", "TestHD : dd"}));
    Game width;
    width.add("TestHD : ok", 0), width.add("yes", 0);
    CHECK_EQ(width.read().size(), size_t(2));
    width.limit = 11;
    CHECK(texts(width.read()) == Texts{"TestHD : okyes"});
    Game name;
    name.names = {"", ""};
    name.add("TestHD : it is ", 0), name.add("mine : take it", 0);
    CHECK_EQ(name.read().size(), size_t(2));
    name.names = {"", "TestHD"};
    CHECK(texts(name.read()) == Texts{"TestHD : it is mine : take it"});
}

// Read every picture, made anew only when it changed
TEST(talk_read_once_while_nothing_is_said) {
    Game g;
    g.add("TestHD : one", 0x222222);
    g.read();
    const int once = g.turned;
    CHECK(once > 0);
    for (int i = 0; i < 5; ++i) CHECK_EQ(g.read().size(), size_t(1));
    CHECK_EQ(g.turned, once);
    g.add("TestHD : two", 0x222222);
    CHECK_EQ(g.read().size(), size_t(2));
    CHECK(g.turned > once);
    // another width of the game's window, another code page: the same rows, told anew
    const int told = g.turned;
    g.codePage = 1252;
    g.read();
    CHECK(g.turned > told);
    g.strings.clear(), g.colours.clear();
    CHECK(g.read().empty());
}

// The box full: every string takes the letters of the next one, in its own place - the strings themselves the same when
// the texts are of one length
TEST(talk_read_when_the_box_is_full) {
    Game g;
    for (const char* t : {"TestHD : aa", "TestHD : bb", "TestHD : cc"}) g.add(t, 0x222222);
    g.read();
    const auto moved = [&](const char* last) {
        for (uint32_t i = 0; i < 2; ++i) g.letters[0x1000 + i * 0x40] = g.letters[0x1040 + i * 0x40];
        g.letters[0x1080] = last;
    };
    moved("TestHD : dd");
    CHECK(texts(g.read()) == (Texts{"TestHD : bb", "TestHD : cc", "TestHD : dd"}));
    moved("TestHD : dd");  // the same words again: the last string is as it was, the first is not
    CHECK(texts(g.read()) == (Texts{"TestHD : cc", "TestHD : dd", "TestHD : dd"}));
}

// More than the box may hold is no more than its last rows; fewer colours than words - the words without one plain
TEST(talk_read_no_more_than_the_box_holds) {
    Game g;
    for (size_t i = 0; i < talk::kMostRows + 10; ++i) g.add("TestHD : " + std::to_string(i), uint32_t(i));
    g.colours.resize(talk::kMostRows);
    const auto& lines = g.read();
    CHECK_EQ(lines.size(), talk::kMostRows);
    if (lines.empty()) return;
    CHECK_EQ(lines.front().text, std::string("TestHD : 10"));
    CHECK_EQ(lines.front().rgb, 0x0A0000u);
    CHECK_EQ(lines.back().rgb, 0u);
}

// Who has left the room has spoken in it: his words begin a line still
TEST(talk_read_remembers_who_has_been_there) {
    Game g;
    g.add("TestHD : bye, I have to go now and ", 0x222222);
    g.add("mntrade : bye", 0x222222);
    CHECK_EQ(g.read().size(), size_t(2));
    g.names = {"TestHD"};
    g.add("TestHD : he is gone", 0x222222);
    CHECK_EQ(g.read().size(), size_t(3));
}

// A string cut by the game at the limit it has: read whole, however long, but never without an end
TEST(talk_read_a_long_string) {
    Game g;
    const std::string row(90, 'a');
    g.add(row, 0);
    CHECK(texts(g.read()) == Texts{row});
    g.strings[2] = 0x7FFFFFFF;  // a string being changed: no such length
    uint32_t most = 0;
    g.asked = &most;
    g.add("TestHD : ok", 0);
    CHECK(texts(g.read()) == (Texts{row, "TestHD : ok"}));
    CHECK_EQ(most, 255u);
    g.add(std::string("TestHD : a\0b", 12), 0);
    CHECK(texts(g.read()) == (Texts{row, "TestHD : ok", "TestHD : a"}));
}
