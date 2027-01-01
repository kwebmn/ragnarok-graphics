// 3.0.11-beta.140 (the owner «давай» to the first of the game's windows not redrawn yet): the game's menu and its death
// screen (core/menu_window) - which buttons each of its three windows has and the game's own ids for them, the safe
// button first in focus, «Клавіші»'s list cut into keys and what they do
#include <algorithm>
#include <string>
#include <vector>

#include "core/menu_window.hpp"
#include "core/settings/strings.hpp"
#include "test.hpp"

using namespace uagfx;
using A = menuwin::Action;
using menuwin::Kind;

// Alive (Esc: UI window 0x30) - character select 0x9A, exit 0x9B, back 0x77; dead (0x13) - the save point 0x9A first,
// character select 0xBA, exit 0xB9, back 0x77; dead with a Token of Siegfried in the bag (0x88) - revive here 0x11F
// first
TEST(menu_window_buttons_of_each_window) {
    // 3.0.24-beta.46 (the audit 28.11, the owner's «да» to its order): the everyday ones first, then the ways out
    // (character select, account, exit), then «Повернутися до гри» - each group apart (menuwin::groupStart)
    CHECK((menuwin::actions(Kind::Alive) == std::vector<A>{A::Settings, A::Keys, A::Layout, A::Test, A::Report,
                                                           A::CharSelect, A::Account, A::Exit, A::Back}));
    CHECK(menuwin::groupStart(Kind::Alive, A::CharSelect) && menuwin::groupStart(Kind::Alive, A::Back));
    CHECK(!menuwin::groupStart(Kind::Alive, A::Account) && !menuwin::groupStart(Kind::Alive, A::Keys));
    CHECK(!menuwin::groupStart(Kind::Dead, A::CharSelect));  // the death's own as it was
    // .226: «Змінити акаунт» is the game's character select button, left by its «Назад» then
    CHECK(menuwin::buttonId(Kind::Alive, A::Account) == 0x9A && !menuwin::ours(A::Account) &&
          !menuwin::local(A::Account));
    CHECK(menuwin::ours(A::Settings) && menuwin::ours(A::Report) && !menuwin::ours(A::Exit));
    CHECK(menuwin::buttonId(Kind::Alive, A::Settings) == 0);
    CHECK((menuwin::actions(Kind::Dead) == std::vector<A>{A::SavePoint, A::CharSelect, A::Exit, A::Back}));
    CHECK((menuwin::actions(Kind::DeadToken) ==
           std::vector<A>{A::Revive, A::SavePoint, A::CharSelect, A::Exit, A::Back}));
    CHECK(menuwin::buttonId(Kind::Alive, A::CharSelect) == 0x9A);
    CHECK(menuwin::buttonId(Kind::Alive, A::Exit) == 0x9B);
    CHECK(menuwin::buttonId(Kind::Alive, A::Back) == 0x77);
    CHECK(menuwin::buttonId(Kind::Dead, A::SavePoint) == 0x9A);
    CHECK(menuwin::buttonId(Kind::Dead, A::CharSelect) == 0xBA);
    CHECK(menuwin::buttonId(Kind::Dead, A::Exit) == 0xB9);
    CHECK(menuwin::buttonId(Kind::DeadToken, A::Revive) == 0x11F);
    CHECK(menuwin::buttonId(Kind::Alive, A::SavePoint) == 0);  // not in that window
    CHECK(menuwin::firstFocus(Kind::Dead) == 3 && menuwin::firstFocus(Kind::Alive) == 8);
}

// Each button has words of its own
TEST(menu_window_a_text_for_each_button) {
    for (const Kind kind : {Kind::Alive, Kind::Dead, Kind::DeadToken}) {
        std::vector<settings::Text> seen;
        for (const A a : menuwin::actions(kind)) {
            CHECK(std::find(seen.begin(), seen.end(), menuwin::textOf(a)) == seen.end());
            seen.push_back(menuwin::textOf(a));
        }
    }
    CHECK(menuwin::textOf(A::Back) == settings::Text::MenuBack);
}

// 3.0.18-beta.225 (the keyboard concept's cheat sheet; the owner: «продолжай»): «Клавіші» in the menu - shown in the
// card itself (the game's menu stays): the settings app's keys list, a line a key
TEST(menu_keys_list) {
    CHECK(menuwin::local(A::Keys) && !menuwin::ours(A::Keys));
    CHECK_EQ(menuwin::buttonId(Kind::Alive, A::Keys), 0);
    const std::vector<menuwin::KeyLine> lines =
        menuwin::keyLines("Ctrl+~ — консоль ефектів\nCtrl+Home - камера як на початку\n\nбез тире\n");
    CHECK_EQ(lines.size(), size_t(3));
    CHECK(lines.size() == 3 && lines[0].keys == "Ctrl+~" && lines[0].what == "консоль ефектів");
    CHECK(lines.size() == 3 && lines[1].keys == "Ctrl+Home" && lines[1].what == "камера як на початку");
    CHECK(lines.size() == 3 && lines[2].keys.empty() && lines[2].what == "без тире");  // a line as it is
}
