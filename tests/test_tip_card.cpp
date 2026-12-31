// 3.0.11-beta.204 (the tester's third list: «Tip of the Day» still in the game's old look): the game's tip window as a
// card in style A (core/tip_card) - the tip's words, its number of all, «Назад», «Далі», «Закрити» and the game's own
// «show at the start» box
#include <string>
#include <vector>

#include "core/tip_card.hpp"
#include "test.hpp"

using namespace uagfx;

// tipOfTheday.txt's lines between its '#' lines: the first one's «* » off, every line's spaces at its ends, empty ones
// out; a «- » note kept as the file has it
TEST(tip_card_paragraphs_from_the_game_lines) {
    CHECK((tipcard::paragraphs({"* /savechat : сохраняет чат.", ""}) ==
           std::vector<std::string>{"/savechat : сохраняет чат."}));
    CHECK((tipcard::paragraphs({"* Камера.", "   Двойной щелчок.\r", "- Второй игрок.", "  "}) ==
           std::vector<std::string>{"Камера.", "Двойной щелчок.", "- Второй игрок."}));
    CHECK(tipcard::paragraphs({}).empty());
    CHECK((tipcard::paragraphs({"*Без пробела"}) == std::vector<std::string>{"Без пробела"}));
}

// The game's window's own ids: Back 0xB4, Next 0x98, Close 0x87, the start box 0x93 (its SendMsg's message 6)
TEST(tip_card_game_buttons) {
    using P = tipcard::Part;
    CHECK_EQ(tipcard::gameButton(P::Back), 0xB4);
    CHECK_EQ(tipcard::gameButton(P::Next), 0x98);
    CHECK_EQ(tipcard::gameButton(P::Close), 0x87);
    CHECK_EQ(tipcard::gameButton(P::Startup), 0x93);
    CHECK_EQ(tipcard::gameButton(P::None), 0);
}

TEST(tip_card_counter) {
    CHECK(tipcard::counter(3, 42) == "3 / 42");
    CHECK(tipcard::counter(0, 0).empty());
    CHECK(tipcard::counter(5, 0).empty());
}
