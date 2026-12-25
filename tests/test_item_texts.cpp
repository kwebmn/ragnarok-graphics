#include <algorithm>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "core/item_texts.hpp"
#include "test.hpp"

namespace it = uagfx::itemtexts;

namespace {

// Sleipnir (2410) as the HD client has it
const char* const kSleipnir =
    "2410#\r\nNamed after Odin's trusty steed, these shoes also\r\nmimic Sleipnir's powers. Increase Movement Speed."
    "\r\nSP Recovery +15%\r\nMax HP/SP +10%\r\nMDEF +10\r\nWeapon Class: ^777777Shoes^000000\r\nDefense: ^7777775"
    "^000000\r\nWeight: ^777777350^000000\r\nRequired Level: ^77777794^000000\r\nJobs: ^777777All^000000\r\n#\r\n";

std::vector<std::string> linesOf(const it::Block& b) { return {b.lines.begin(), b.lines.end()}; }

using Lines = std::vector<std::string>;

}  // namespace

// The game's own split: 17 items of the HD client's table were swallowed or run together by our card's old reader,
// where the makers ended the last line by «text#» with no «#» line after it (2329, then 2330 lost)
TEST(item_texts_blocks_as_the_game_splits_them) {
    const std::string table =
        "//file start\r\n501#\r\nA potion.\r\nWeight: ^7777777^000000\r\n#\r\n"
        "2329#\r\nA simple set of armor\r\nMerchant Classes^000000#\r\n"
        "2330#\r\nSkintight clothing\r\n\r\n#\r\n"
        "19999#\r\n// ---- Ep 3.0 Comodo ----#\r\n#\r\n\r\n"
        "15000#\r\nDark Plated Armor\r\n#00\r\nRequired Level : 85\r\n#\r\n"
        "7038#\r\nA wound up ball\r\nof yarn.\n and more\r\n#";
    const std::vector<it::Block> b = it::blocksOf(table);
    CHECK_EQ(b.size(), size_t(7));
    if (b.size() != 7) return;
    CHECK_EQ(b[0].id, 501);
    CHECK(linesOf(b[0]) == (Lines{"A potion.", "Weight: ^7777777^000000"}));
    CHECK_EQ(b[1].id, 2329);
    CHECK(linesOf(b[1]) == (Lines{"A simple set of armor", "Merchant Classes^000000"}));
    CHECK_EQ(b[2].id, 2330);
    CHECK(linesOf(b[2]) == (Lines{"Skintight clothing"}));  // an empty line is none
    CHECK_EQ(b[3].id, 19999);
    CHECK(b[3].lines.empty());  // a note is no line, a '#' in it ends nothing
    CHECK_EQ(b[4].id, 15000);
    CHECK(linesOf(b[4]) == (Lines{"Dark Plated Armor"}));
    CHECK_EQ(b[5].id, 0);  // «#00»: digits alone, a number to the game
    CHECK(linesOf(b[5]) == (Lines{"Required Level : 85"}));
    CHECK_EQ(b[6].id, 7038);
    CHECK(linesOf(b[6]) == (Lines{"A wound up ball", "of yarn.", " and more"}));  // a line that ends without its CR too
    CHECK(it::blocksOf("").empty());
    CHECK(it::blocksOf("words before any number\r\n#\r\n").empty());
    const std::vector<it::Block> open = it::blocksOf("501#\r\nA potion with no end");  // the text's end ends it
    CHECK(open.size() == 1 && linesOf(open[0]) == (Lines{"A potion with no end"}));
}

// The lines are views of the text itself: their places are what the driver replaces
TEST(item_texts_lines_lie_in_the_text) {
    const std::string table = std::string("501#\r\nA potion.\r\n#\r\n") + kSleipnir;
    const std::vector<it::Block> b = it::blocksOf(table);
    CHECK_EQ(b.size(), size_t(2));
    if (b.size() != 2 || b[1].lines.empty()) return;
    const size_t from = size_t(b[1].lines.front().data() - table.data());
    CHECK_EQ(from, table.find("Named after"));
    const size_t to = size_t(b[1].lines.back().data() + b[1].lines.back().size() - table.data());
    CHECK_EQ(table.substr(to), std::string("\r\n#\r\n"));
}

// A mark is the words': spaces and the cuts into lines aside, a letter, a colour or a figure other - another mark
TEST(item_texts_a_mark_is_of_the_words) {
    const auto mark = [](const std::string& block) {
        const std::vector<it::Block> b = it::blocksOf(block);
        return b.size() == 1 ? it::markOf(b[0].lines) : 0u;
    };
    const uint32_t m = mark("1#\r\nMax HP +10%\r\nWeight: ^77777735^000000\r\n#");
    CHECK_EQ(mark("1#\r\nMax HP\r\n+10% Weight:\t^77777735^000000 \r\n\r\n#"), m);
    CHECK_EQ(mark("2#\r\nMaxHP+10%Weight:^77777735^000000#"), m);
    CHECK(mark("1#\r\nMax HP +20%\r\nWeight: ^77777735^000000\r\n#") != m);
    CHECK(mark("1#\r\nMax HP +10%\r\nWeight: ^88888835^000000\r\n#") != m);
    CHECK(mark("1#\r\nmax HP +10%\r\nWeight: ^77777735^000000\r\n#") != m);
    CHECK_EQ(it::markOf({}), 0x811C9DC5u);
    CHECK_EQ(it::markOf({"a"}), 0xE40C292Cu);  // FNV-1a's own
}

// Sleipnir's own words are known to be wrong (the tool's mark is the driver's), its right ones are the server's
TEST(item_texts_sleipnir_s_own_words_are_known_wrong) {
    const it::Lists& d = it::described();
    const std::vector<it::Block> own = it::blocksOf(kSleipnir);
    CHECK_EQ(own.size(), size_t(1));
    if (own.size() != 1) return;
    CHECK(d.wrong(2410, it::markOf(own[0].lines)));
    CHECK(!d.wrong(2411, it::markOf(own[0].lines)));  // another item's
    CHECK(!d.wrong(2410, it::markOf(own[0].lines) + 1));
    const char* const words = d.wordsOf(2410);
    CHECK(words != nullptr);
    if (!words) return;
    CHECK(std::strstr(words, "Max HP/SP +20%\n") && std::strstr(words, "Weight: ^77777735^000000\n"));
    CHECK(std::strstr(words, "Item Class: ^777777Shoes^000000\n"));
    CHECK(d.wordsOf(501) == nullptr);  // a Red Potion: the client's own is right
    CHECK(d.wordsOf(0) == nullptr && d.wordsOf(-1) == nullptr && d.wordsOf(70000) == nullptr);
}

// The lists: by the number, no number twice, each text one the game can show (no '#', no line of digits alone or of a
// note, letters of plain ASCII); every block known to be wrong has its right words
TEST(item_texts_the_lists_are_in_order) {
    for (const it::Lists* l : {&it::described(), &it::unidentified()}) {
        CHECK(l->textCount > 900 && l->wrongCount > 30);
        size_t bad = 0;
        for (size_t k = 0; k < l->textCount; ++k) {
            if (k && l->texts[k - 1].id >= l->texts[k].id) ++bad;
            const std::string words = l->texts[k].words;
            if (words.empty() || words.find('#') != std::string::npos || words.back() == '\n') ++bad;
            for (const unsigned char c : words)
                if (c != '\n' && (c < 32 || c > 126)) ++bad;
            const std::vector<it::Block> b = it::blocksOf("1#" + words + "#");
            if (b.size() != 1 || b[0].lines.size() != size_t(1 + std::count(words.begin(), words.end(), '\n'))) ++bad;
        }
        CHECK_EQ(bad, size_t(0));
        for (size_t k = 0; k < l->wrongCount; ++k) {
            const it::Wrong& w = l->wrongs[k];
            if (k && (l->wrongs[k - 1].id > w.id || (l->wrongs[k - 1].id == w.id && l->wrongs[k - 1].mark >= w.mark)))
                ++bad;
            const char* const right = l->wordsOf(w.id);
            if (!right || !l->wrong(w.id, w.mark)) ++bad;
            else if (it::markOf(it::blocksOf("1#" + std::string(right) + "#").at(0).lines) == w.mark) ++bad;
        }
        CHECK_EQ(bad, size_t(0));
    }
    size_t count = 0, bad = 0;
    const it::Slots* const s = it::slotCounts(count);
    CHECK(count > 500);
    for (size_t k = 0; k < count; ++k) {
        if (k && s[k - 1].id >= s[k].id) ++bad;
        if (s[k].was == s[k].slots || s[k].slots > 4 || s[k].was < -1 || (s[k].was < 0 && !s[k].slots)) ++bad;
        if (it::slotsOf(s[k].id) != s + k) ++bad;
    }
    CHECK_EQ(bad, size_t(0));
    const it::Slots* const scimitar = it::slotsOf(1115);  // no slots on the server, three in the client's
    CHECK(scimitar && scimitar->was == 3 && scimitar->slots == 0);
    CHECK(it::slotsOf(1101) == nullptr && it::slotsOf(-1) == nullptr && it::slotsOf(70000) == nullptr);
}
