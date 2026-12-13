#include "core/chat_keys.hpp"
#include "test.hpp"

using namespace uagfx::chatkeys;

namespace {

Facts play() {  // in a map, the chat shown, no caret, the line empty
    Facts f;
    f.world = true;
    f.shown = true;
    return f;
}

Facts writing() {
    Facts f = play();
    f.engaged = true;
    return f;
}

}  // namespace

TEST(chat_keys_table_with_the_caret) {
    Facts f = writing();
    CHECK(owner(f) == Owner::Chat);
    CHECK(route(Key::Letter, f) == Do::Type);
    CHECK(route(Key::Space, f) == Do::Type);
    CHECK(route(Key::Enter, f) == Do::LetGo);  // an empty line: the keys back to the game
    f.lineEmpty = false;
    CHECK(route(Key::Enter, f) == Do::Send);
    CHECK(route(Key::CtrlEnter, f) == Do::SendParty);
    CHECK(route(Key::Escape, f) == Do::LetGo);
    for (Key k : {Key::Back, Key::Delete, Key::Left, Key::Right, Key::Home, Key::End, Key::CtrlLeft, Key::CtrlRight,
                  Key::CtrlA, Key::CtrlC, Key::CtrlV, Key::CtrlX, Key::CtrlZ})
        CHECK(route(k, f) == Do::Edit);
    CHECK(route(Key::Up, f) == Do::History);
    CHECK(route(Key::Down, f) == Do::History);
    CHECK(route(Key::Tab, f) == Do::Channel);
    CHECK(route(Key::PageUp, f) == Do::Scroll);
    CHECK(route(Key::PageDown, f) == Do::Scroll);
    CHECK(route(Key::CtrlF, f) == Do::Search);
    CHECK(route(Key::F10, f) == Do::Height);
    CHECK(route(Key::AltF10, f) == Do::Fold);
    CHECK(route(Key::Other, f) == Do::Pass);
    f.lineEmpty = true;
    CHECK(route(Key::End, f) == Do::Scroll);  // nothing typed: End goes to the newest line
}

TEST(chat_keys_table_without_the_caret) {
    Facts f = play();
    CHECK(owner(f) == Owner::Game);
    CHECK(route(Key::Letter, f) == Do::Type);  // a letter takes the chat up, as the original's line
    CHECK(route(Key::Space, f) == Do::Type);
    CHECK(route(Key::Enter, f) == Do::Open);
    CHECK(route(Key::Escape, f) == Do::Pass);  // the windows' Esc
    CHECK(route(Key::Back, f) == Do::Pass);
    for (Key k : {Key::Left, Key::Right, Key::Up, Key::Down, Key::Home, Key::CtrlLeft, Key::CtrlRight, Key::CtrlA,
                  Key::CtrlC, Key::CtrlX, Key::CtrlZ, Key::CtrlF, Key::PageUp, Key::End})
        CHECK(route(k, f) == Do::Pass);
    CHECK(route(Key::CtrlV, f) == Do::Edit);  // a paste takes the chat up
    CHECK(route(Key::Tab, f) == Do::Channel);
    CHECK(route(Key::CtrlEnter, f) == Do::Pass);  // nothing to send
    f.arrowsWalk = true;
    for (Key k : {Key::Left, Key::Right, Key::Up, Key::Down}) CHECK(route(k, f) == Do::Walk);
    f.pointerOver = true;
    CHECK(route(Key::PageUp, f) == Do::Scroll);
    CHECK(route(Key::End, f) == Do::Scroll);
    f.lineEmpty = false;  // words left in the line, the caret gone: Enter sends them, Backspace takes it up
    CHECK(route(Key::Enter, f) == Do::Send);
    CHECK(route(Key::Back, f) == Do::Edit);
    CHECK(route(Key::CtrlEnter, f) == Do::SendParty);
    for (Key k : {Key::Left, Key::Right, Key::Up, Key::Down}) CHECK(route(k, f) == Do::Walk);  // the caret decides
    f.linesSelected = true;
    CHECK(route(Key::CtrlC, f) == Do::Copy);
}

TEST(chat_keys_window_owns_all) {
    Facts f = writing();
    f.otherField = true;
    CHECK(owner(f) == Owner::Window);
    for (int k = 0; k <= int(Key::Other); ++k) CHECK(route(Key(k), f) == Do::Pass);
    Facts off = writing();
    off.shown = false;
    for (int k = 0; k <= int(Key::Other); ++k) CHECK(route(Key(k), off) == Do::Pass);
    Facts login = writing();
    login.world = false;
    CHECK(route(Key::Letter, login) == Do::Pass);
}

TEST(chat_keys_battle_follows_game_typing) {
    Facts f = play();
    f.battle = true;
    f.engaged = true;  // our flag does not matter: the game's typing does
    CHECK(owner(f) == Owner::Game);
    CHECK(route(Key::Letter, f) == Do::Pass);  // its keys
    CHECK(route(Key::Space, f) == Do::Pass);
    CHECK(route(Key::Enter, f) == Do::Pass);   // its own typing switch
    CHECK(route(Key::Back, f) == Do::Pass);
    f.battleTyping = true;
    CHECK(owner(f) == Owner::Chat);
    CHECK(route(Key::Letter, f) == Do::Type);
    CHECK(route(Key::Enter, f) == Do::Pass);  // empty: the game's Enter closes its typing
    f.lineEmpty = false;
    CHECK(route(Key::Enter, f) == Do::Send);
}

TEST(chat_keys_walk_mode_letters_pass) {
    Facts f = play();
    f.walkMode = true;
    CHECK(owner(f) == Owner::Game);
    CHECK(route(Key::Letter, f) == Do::Pass);  // W A S D: the walk mode's
    CHECK(route(Key::Space, f) == Do::Pass);
    CHECK(route(Key::Enter, f) == Do::Open);
    CHECK(route(Key::CtrlV, f) == Do::Pass);
    f.walkTyping = true;
    CHECK(owner(f) == Owner::Chat);
    CHECK(route(Key::Letter, f) == Do::Type);
    f.lineEmpty = false;
    CHECK(route(Key::Enter, f) == Do::Send);
}

TEST(chat_keys_space_action_only_empty_not_engaged) {
    Facts f = play();
    f.spaceAction = true;
    CHECK(route(Key::Space, f) == Do::Act);
    f.lineEmpty = false;
    CHECK(route(Key::Space, f) == Do::Type);
    f.lineEmpty = true;
    f.engaged = true;
    CHECK(route(Key::Space, f) == Do::Type);
    Facts b = play();
    b.spaceAction = true;
    b.battle = true;
    CHECK(route(Key::Space, b) == Do::Pass);  // the battle mode's Space is the game's
}

TEST(chat_keys_search_takes_the_keys) {
    Facts f = play();
    f.searching = true;
    CHECK(owner(f) == Owner::Chat);
    CHECK(route(Key::Letter, f) == Do::Type);
    CHECK(route(Key::Back, f) == Do::Edit);
    CHECK(route(Key::Enter, f) == Do::Search);
    CHECK(route(Key::Escape, f) == Do::Search);
    CHECK(route(Key::CtrlF, f) == Do::Search);
    CHECK(route(Key::Up, f) == Do::Scroll);
}
