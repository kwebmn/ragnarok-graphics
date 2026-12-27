// 3.0.11-beta.98 (the owner: «доделаем окна интерфейсов и сделаем поддержку в них геймпада»; the concept's «Разговор
// с NPC»): the NPC talk in the new look (core/npc_talk) - the server's words with their ^RRGGBB colours wrapped to the
// window, its name from a «[Name]» first line, the menu's options numbered in two columns, the button the window waits
// for, the keys and the controller's buttons under it
#include <algorithm>
#include <string>
#include <vector>

#include "core/chat_panel.hpp"
#include "core/npc_talk.hpp"
#include "core/pad_glyphs.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

float measure(const std::string& t, float px, bool bold) { return float(t.size()) * px * (bold ? 0.6f : 0.55f); }

npctalk::Texts texts() {
    npctalk::Texts t;
    t.next = "Далі";
    t.close = "Закрити";
    t.keys = "1–8 вибір · Enter далі · Esc закрити";
    t.server = "Текст — як у сервера";
    t.choose = "вибір";
    t.ok = "OK";
    return t;
}

}  // namespace

TEST(npc_talk_colours_and_their_dark_ones_lit) {
    const std::vector<npctalk::Run> runs = npctalk::colours("Hello ^FF0000red^000000 and ^0000FFblue", 0xEEF2F8);
    CHECK(runs.size() == 4);
    CHECK(runs[0].text == "Hello " && runs[0].rgb == 0xEEF2F8u);
    CHECK(runs[1].text == "red" && runs[1].rgb == 0xFF0000u);
    CHECK(runs[2].text == " and " && runs[2].rgb == 0xEEF2F8u);  // black on the dark glass: the text's own colour
    CHECK(runs[3].text == "blue" && chatpanel::contrastOn(runs[3].rgb, 0x10141C) >= 5.4);  // a dark blue made lighter
    CHECK(npctalk::colours("^nothing", 0xEEF2F8).size() == 1);  // not a colour: as it is
}

// 3.0.27-beta.85: the scripts' colours were made for the game's white window - the blue most of them name a thing or a
// place with (^3355FF: 5721 times in the server's, ^3131FF 899, ^4D4DFF 740) was all but lost on our dark one, contrast
// 3.4, 2.6 and 3.4; read as the other words are now, and blue still
TEST(npc_talk_the_scripts_blues_are_read) {
    for (const char* blue : {"3355FF", "3131FF", "4D4DFF", "5555FF", "0065DF", "0000FF"}) {
        const std::vector<npctalk::Run> runs =
            npctalk::colours(std::string("Bring me ^") + blue + "10 Jellopies^000000.", 0xEEF2F8);
        CHECK(runs.size() == 3);
        CHECK(chatpanel::contrastOn(runs[1].rgb, 0x10141C) >= 4.5);
        CHECK((runs[1].rgb & 0xFF) > (runs[1].rgb >> 16 & 0xFF) + 0x60);
        CHECK_EQ(runs[2].rgb, 0xEEF2F8u);
    }
}

TEST(npc_talk_its_name_from_the_first_line) {
    npctalk::Talk t;
    t.lines = {"[Kafra Employee]", "Welcome to Kafra Corp."};
    const npctalk::Talk shown = npctalk::named(t);
    CHECK(shown.name == "Kafra Employee" && shown.lines.size() == 1 && shown.lines[0] == "Welcome to Kafra Corp.");
    npctalk::Talk plain;
    plain.lines = {"Hello there"};
    CHECK(npctalk::named(plain).name.empty() && npctalk::named(plain).lines.size() == 1);
}

// 3.0.11-beta.117 (R-2YRWU2: «неправильне відображення імені НПЦ, інтерфейс не розуміє кодів кольору»): a name line
// with the server's ^RRGGBB colours - around the brackets or inside them - names the NPC without them
TEST(npc_talk_its_name_without_the_colours) {
    npctalk::Talk t;
    t.lines = {"^0000FF[Guide]^000000", "Hello"};
    npctalk::Talk shown = npctalk::named(t);
    CHECK(shown.name == "Guide" && shown.lines.size() == 1 && shown.lines[0] == "Hello");
    t.lines = {"[^FF0000Prontera Guard^000000]", "Halt!"};
    shown = npctalk::named(t);
    CHECK(shown.name == "Prontera Guard" && shown.lines.size() == 1);
    t.lines = {"^0000FFJust words^000000"};
    CHECK(npctalk::named(t).name.empty() && npctalk::named(t).lines.size() == 1);  // no brackets: a line of words
}

// 3.0.27-beta.86 (F209): the answers are one column since 3.0.24-beta.27, and the D-pad's «down» still went by the two
// columns of 3.0.11-beta.255 - past every second answer; left and right were the way to the other one, now none
TEST(npc_talk_pad_goes_from_answer_to_answer) {
    using npctalk::Move;
    using npctalk::moved;
    for (int i = 0; i < 4; ++i) CHECK_EQ(moved(i, 5, Move::Down), i + 1);
    CHECK_EQ(moved(4, 5, Move::Down), 4);
    for (int i = 4; i > 0; --i) CHECK_EQ(moved(i, 5, Move::Up), i - 1);
    CHECK_EQ(moved(0, 5, Move::Up), 0);
    CHECK_EQ(moved(3, 30, Move::PageDown), 11);
    CHECK_EQ(moved(27, 30, Move::PageDown), 29);
    CHECK_EQ(moved(12, 30, Move::PageUp), 4);
    CHECK_EQ(moved(5, 30, Move::PageUp), 0);
    CHECK_EQ(moved(-1, 5, Move::Down), 1);  // none told as chosen: the first is
    CHECK_EQ(moved(0, 0, Move::Down), -1);
}

// 3.0.11-beta.255 (the concept «Разговор с NPC с геймпада», stage 1): the menu's two columns by the D-pad, LB / RB by
// eight, A's wait after a new page, the option chosen last time kept by its menu
TEST(npc_talk_pad_wait_and_memory) {
    CHECK(npctalk::waiting(1000, 1000) == 1 && npctalk::waiting(1000, 1200) > 0.4f &&
          npctalk::waiting(1000, 1000 + npctalk::kGuardMs) == 0 && npctalk::waiting(0, 5) == 0);
    npctalk::Talk t;
    t.name = "Kafra Employee";
    t.place = "prontera";
    t.options = {"Save", "Teleport", "Storage"};
    npctalk::Talk u = t;
    u.options.push_back("Cancel");
    CHECK(npctalk::menuKey(t) != npctalk::menuKey(u));
    std::map<std::string, int> c{{npctalk::menuKey(t), 1}, {npctalk::menuKey(u), 3}};
    const std::map<std::string, int> back = npctalk::readChoices(npctalk::writeChoices(c));
    CHECK(back == c);
    CHECK(npctalk::readChoices("x\tbroken\n\tno index\n5").empty());
}

// 3.0.12-beta.2 (a player's wish: «зробити трохи менші ... вікна чатів з НПЦ»): as wide as its words - a few short
// lines a narrow window, a long line up to the old width, the options' columns room for their words
TEST(npc_talk_window_as_wide_as_its_words) {
    npctalk::Talk t;
    t.name = "Employee";
    t.lines = {"Welcome", "How can I help you?"};
    t.button = npctalk::Button::Next;
    npctalk::Show sh;
    npctalk::Layout L = npctalk::layout(960, 900, 1.0f, t, sh, texts(), measure);
    CHECK(L.w >= 460 && L.w <= 462);
    CHECK(std::abs(L.x + L.w / 2 - 960) <= 1);
    t.lines = {std::string(200, 'w')};
    L = npctalk::layout(960, 900, 1.0f, t, sh, texts(), measure);
    CHECK(L.w == 860);
    t.lines = {"Hi"};
    t.options = {std::string(40, 'o'), "Cancel"};
    t.button = npctalk::Button::None;
    L = npctalk::layout(960, 900, 1.0f, t, sh, texts(), measure);
    CHECK(L.w > 460 && L.w < 860 && L.options[0].w >= measure(t.options[0], 14, false));
}

// 3.0.12-beta.3 (a player's screenshot: «  Слава Україні» indented): a line's leading spaces dropped
TEST(npc_talk_drops_a_lines_leading_spaces) {
    npctalk::Talk t;
    t.lines = {"   Glory", "^FF0000  Red^000000 words"};
    t.button = npctalk::Button::Next;
    npctalk::Show sh;
    const npctalk::Layout L = npctalk::layout(960, 900, 1.0f, t, sh, texts(), measure);
    CHECK(!L.lines.empty() && L.lines[0].text == "Glory");
    bool red = false;
    for (const npctalk::Placed& p : L.lines)
        if (p.text == "Red") red = p.box.x == L.lines[0].box.x;  // its colour made readable, its place the edge
    CHECK(red);
}

// 3.0.18-beta.179 (R-P7RFV2, the tester: «резетер з опечатками» - «^FF3355Reset Skills», «Reset Both^000000»): the
// menu's options by their ^RRGGBB colours as the game's list draws them (FUN_0044ae50: one colour for all its rows,
// black at the first) - a colour begun in one option goes on in the next ones until another; the options' width
// without the codes
TEST(npc_talk_options_coloured_as_the_games_list) {
    const std::vector<std::string> menu = {"^FF3355Reset Skills", "Reset Stats", "Reset Both^000000", "Quit"};
    const std::vector<std::vector<npctalk::Run>> runs = npctalk::optionRuns(menu, 0xEEF2F8);
    CHECK(runs.size() == 4);
    CHECK(runs[0].size() == 1 && runs[0][0].text == "Reset Skills" && runs[0][0].rgb == 0xFF3355u);
    CHECK(runs[1].size() == 1 && runs[1][0].text == "Reset Stats" && runs[1][0].rgb == 0xFF3355u);
    CHECK(runs[2].size() == 1 && runs[2][0].text == "Reset Both" && runs[2][0].rgb == 0xFF3355u);
    CHECK(runs[3].size() == 1 && runs[3][0].text == "Quit" && runs[3][0].rgb == 0xEEF2F8u);
    CHECK(npctalk::optionRuns({"Plain"}, 0xEEF2F8)[0][0].rgb == 0xEEF2F8u);
    CHECK(npctalk::optionRuns({"^00FF00"}, 0xEEF2F8)[0].size() == 1);  // a colour alone: one empty run
    npctalk::Talk t;
    t.lines = {"Hi"};
    t.options = {"^FF3355" + std::string(40, 'o') + "^000000", "Cancel"};
    npctalk::Show sh;
    const float coded = npctalk::layout(960, 900, 1.0f, t, sh, texts(), measure).w;
    t.options = {std::string(40, 'o'), "Cancel"};
    CHECK(coded == npctalk::layout(960, 900, 1.0f, t, sh, texts(), measure).w);
}

// 3.0.24-beta.51 (the audit 28.11, N2: «-Save», «-Use Storage»): the menu's options without the server's leading dash
// or bullet - words alone, their colours kept; an option of dashes only as it came
TEST(npc_talk_options_without_the_servers_dash) {
    const std::vector<std::vector<npctalk::Run>> o =
        npctalk::optionRuns({"-Save", "- Use Storage", "^0000FF-Teleport", "Cancel", "--", "\xE2\x80\xA2 Rent a Cart"},
                            0xEEF2F8);
    CHECK_EQ(o.size(), size_t(6));
    const auto words = [&](size_t i) {
        std::string w;
        for (const npctalk::Run& r : o[i]) w += r.text;
        return w;
    };
    CHECK(words(0) == "Save" && words(1) == "Use Storage" && words(2) == "Teleport" && words(3) == "Cancel");
    CHECK(words(4) == "--" && words(5) == "Rent a Cart");
    CHECK(o[2][0].rgb != 0xEEF2F8);  // its own colour kept
}

// 3.0.24-beta.51 (the audit 28.11, N3: the talk window's top moved between the steps): a talk's top kept - a taller
// step lifts it, a shorter one leaves it where it was; a new talk anew
TEST(npc_talk_keeps_its_top_between_steps) {
    npctalk::Steady st;
    CHECK_EQ(npctalk::topOf(st, 600, 120), 480);
    CHECK_EQ(npctalk::topOf(st, 600, 80), 480);
    CHECK_EQ(npctalk::topOf(st, 600, 150), 450);
    CHECK_EQ(npctalk::topOf(st, 600, 90), 450);
    st = npctalk::Steady{};
    CHECK_EQ(npctalk::topOf(st, 600, 90), 510);
}

// 3.0.27-beta.40 (R-6KZVVN: «текст 3333 допомоги:) Пасхалочка у гіда Пронтери»): a script hides words in white on the
// game's white window (the guide's «^FFFFFF33333^000000») - our dark window showed them; nothing of them shown now, in
// the menu's options too (a colour begun goes on in the next ones, as the game's list keeps it)
TEST(npc_talk_drops_the_words_a_script_hides_in_white) {
    const auto shown = [](const std::vector<npctalk::Run>& runs) {
        std::string all;
        for (const npctalk::Run& r : runs) all += r.text;
        return all;
    };
    const std::vector<npctalk::Run> runs = npctalk::colours("Ask the ^FFFFFF33333^000000guide", 0xEEF2F8);
    CHECK_EQ(shown(runs), std::string("Ask the guide"));
    CHECK(runs.size() == 2 && runs[1].rgb == 0xEEF2F8u);
    const std::vector<npctalk::Run> hidden = npctalk::colours("^ffffffco", 0xEEF2F8);  // all of it hidden
    CHECK(hidden.size() == 1 && hidden[0].text.empty());
    CHECK_EQ(shown(npctalk::colours("^FFFFFEnear white^FFFFFF", 0xEEF2F8)), std::string("near white"));
    const auto options = npctalk::optionRuns({"^FFFFFFsecret", "still hidden", "^FF0000Red", "Go"}, 0xEEF2F8);
    CHECK(options.size() == 4);
    CHECK(shown(options[0]).empty() && shown(options[1]).empty());
    CHECK_EQ(shown(options[2]), std::string("Red"));
    CHECK(options[3].size() == 1 && options[3][0].text == "Go" && options[3][0].rgb == 0xFF0000u);
}
