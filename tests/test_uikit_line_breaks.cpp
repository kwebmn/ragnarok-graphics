#include <string>

#include "rml_host.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.27-beta.84 (F201, seen live 26.12: a guild member's card, «GuildMaster — Запрошення · Вигнання · 50» and «%»
// alone on the next line): a number keeps its «%», its «z» and its thousands on its own line

namespace {

// How far the last line of the words goes in a box of this width (the stand-in font: 11 px a letter at 20); `lines` and
// `wide` - how many lines, how far the longest one goes
float lastLine(const std::string& words, int width, int* lines = nullptr, float* wide = nullptr) {
    std::string error;
    Rml::ElementDocument* doc = rmlhost::load(
        "<rml><head><link type=\"text/rcss\" href=\"uaui:theme.rcss\"/><style>div { display: block; font-size: 20px; } "
        "</style></head><body><div id=\"d\" style=\"width: " + std::to_string(width) + "px;\">" + words +
            "<span id=\"e\">|</span></div></body></rml>",
        [](Rml::DataModelConstructor&) {}, 0, 0, &error);
    CHECK_EQ(error, std::string());
    if (!doc) return -1;
    const float x = doc->GetElementById("e")->GetAbsoluteLeft() - doc->GetElementById("d")->GetAbsoluteLeft();
    if (lines) *lines = int(doc->GetElementById("d")->GetBox().GetSize().y / 24 + 0.5f);
    if (wide) *wide = doc->GetElementById("d")->GetScrollWidth();
    rmlhost::close(doc);
    return x;
}

}  // namespace

TEST(uikit_lines_a_number_keeps_its_per_cent) {
    CHECK(std::abs(lastLine("AAAA 50 %", 200) - 9 * 11) < 1);  // room for all
    CHECK(std::abs(lastLine("AAAA 50 %", 92) - 4 * 11) < 1);   // «50 %» on the next line, not «%» alone
    CHECK(std::abs(lastLine("AAAA 1,5 %", 100) - 5 * 11) < 1);
    CHECK(std::abs(lastLine("AAAA BB %", 92) - 1 * 11) < 1);   // no number before it: as it was
}
TEST(uikit_lines_a_number_is_not_broken_at_its_thousands) {
    CHECK(std::abs(lastLine("AAAA 1 750 000 z", 160) - 11 * 11) < 1);  // «1 750 000 z»
    CHECK(std::abs(lastLine("AAAA 12 345", 92) - 6 * 11) < 1);
    CHECK(std::abs(lastLine("AAAA 1 750 000", 120) - 9 * 11) < 1);
    CHECK(std::abs(lastLine("AAAA 12 45", 92) - 2 * 11) < 1);     // two numbers
    CHECK(std::abs(lastLine("AAAA 12 3456", 92) - 4 * 11) < 1);   // two numbers
    CHECK(std::abs(lastLine("AA 1261 100", 80) - 3 * 11) < 1);    // two numbers: thousands come after 1-3 digits
    CHECK(std::abs(lastLine("AAAA 50 zeny", 92) - 4 * 11) < 1);   // «z» alone belongs to the number, a word does not
    CHECK(std::abs(lastLine("AAAA 50 pcs", 92) - 3 * 11) < 1);
}
// A list of numbers of three digits must still find a place to break: at most 999 999 999 999 is one number
TEST(uikit_lines_a_list_of_numbers_still_breaks) {
    int lines = 0;
    float wide = 0;
    lastLine("100 200 300 400 500 600 700 800", 200, &lines, &wide);
    CHECK_EQ(lines, 2);
    CHECK(wide <= 200);
    lastLine("999 999 999 999 111", 200, &lines, &wide);  // the longest number whole: 15 letters, then the next one
    CHECK_EQ(lines, 2);
}
