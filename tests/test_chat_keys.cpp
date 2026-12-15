#include "core/chat_keys.hpp"

#include <string>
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

// 3.0.26-beta.7 (players through the owner 13.12: «чат активується при вінгі або телепорті від нпц»; R-B3F24Y's log:
// the battle mode on, 11 Enters 167 ms apart held through a warper's talk, its window shut, on the new map the
// skills' letters typed into the chat): an empty line's Enter while an NPC talks or just after, just after a map's
// start or a teleport, and a held Enter's repeats - kept from the chat and from the game (the battle mode's typing
// switch): neither is turned on by them
TEST(chat_keys_enter_after_an_npc_or_a_new_map_is_kept) {
    Facts f = play();
    f.npcTalk = true;
    CHECK(route(Key::Enter, f) == Do::Hold);
    CHECK(route(Key::Letter, f) == Do::Type);  // words are still typed
    f.npcTalk = false;
    f.justArrived = true;
    CHECK(route(Key::Enter, f) == Do::Hold);
    CHECK(route(Key::Letter, f) == Do::Type);
    f.justArrived = false;
    f.held = true;  // a held Enter's repeat
    CHECK(route(Key::Enter, f) == Do::Hold);
    f.held = false;
    CHECK(route(Key::Enter, f) == Do::Open);  // a press of its own: the line opened, as ever
    f.lineEmpty = false;  // words in the line: Enter sends them, as ever
    f.npcTalk = f.justArrived = f.held = true;
    CHECK(route(Key::Enter, f) == Do::Send);
    f = writing();  // the caret in the line already: its Enter lets it go
    f.npcTalk = f.justArrived = f.held = true;
    CHECK(route(Key::Enter, f) == Do::LetGo);
    f = play();  // the battle mode, its typing off: the game's switch not turned on by them
    f.battle = true;
    CHECK(route(Key::Enter, f) == Do::Pass);
    f.npcTalk = true;
    CHECK(route(Key::Enter, f) == Do::Hold);
    f.npcTalk = false;
    f.held = true;
    CHECK(route(Key::Enter, f) == Do::Hold);
    f.battleTyping = true;  // its typing on: Enter turns it off - the game's
    CHECK(route(Key::Enter, f) == Do::Pass);
    f = play();  // another field has the keys (a count's, the NPC's number): its Enter
    f.otherField = f.npcTalk = f.held = true;
    CHECK(route(Key::Enter, f) == Do::Pass);
    CHECK(std::string(name(Do::Hold)) == "hold");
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
    // 3.0.26-beta.8 (the owner 13.12: «коли батлмод включений пробіл чат активує»): Space kept - the game's Space
    // turns its typing on while the chat's field has the game's focus (FUN_004d96e0, case 0x20); Enter opens it
    CHECK(route(Key::Space, f) == Do::Hold);
    CHECK(route(Key::Enter, f) == Do::Pass);   // its own typing switch
    CHECK(route(Key::Back, f) == Do::Pass);
    f.spaceAction = true;  // Space's action ([interface] space_action) is win/key_walk's before the chat: still kept
    CHECK(route(Key::Space, f) == Do::Hold);
    f.spaceAction = false;
    f.otherField = true;  // another field has the keys: its Space
    CHECK(route(Key::Space, f) == Do::Pass);
    f.nameField = true;  // the chat's whisper name field (+0x6C): the game's Space turns its typing on there too
    CHECK(route(Key::Space, f) == Do::Hold);
    f.nameField = false;
    f.otherField = false;
    f.searching = true;  // the chat's search types its words
    CHECK(route(Key::Space, f) == Do::Type);
    f.searching = false;
    f.battleTyping = true;
    CHECK(owner(f) == Owner::Chat);
    CHECK(route(Key::Space, f) == Do::Type);  // typing: a space in the line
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

// 3.0.26-beta.8 (players 13.12: «перестало працювати альт + ентер, автоматично текст відправлявся в ГІ чат»): Alt+Enter
// sends the line to the guild as the original's (its send, FUN_00567900, reads Alt held - GetAsyncKeyState(0x12))
TEST(chat_keys_alt_enter_sends_to_the_guild) {
    Facts f = writing();
    f.lineEmpty = false;
    CHECK(route(Key::AltEnter, f) == Do::SendGuild);
    f.lineEmpty = true;
    CHECK(route(Key::AltEnter, f) == Do::Pass);  // nothing to send
    Facts g = play();  // the caret gone, words left in the line
    g.lineEmpty = false;
    CHECK(route(Key::AltEnter, g) == Do::SendGuild);
    g.battle = true;  // the battle mode's typing off: the keys the game's
    CHECK(route(Key::AltEnter, g) == Do::Pass);
    g.battleTyping = true;
    CHECK(route(Key::AltEnter, g) == Do::SendGuild);
    Facts s = play();
    s.searching = true;  // the search's words go nowhere
    s.lineEmpty = false;
    CHECK(route(Key::AltEnter, s) == Do::Pass);
    CHECK(std::string(name(Do::SendGuild)) == "send to the guild");
}

// 3.0.26-beta.8: the walk mode ends its typing at an Enter (Ctrl+ and Alt+ too) before the chat's turn
// (win/walk_mode runs first) - the words left in the line go as that Enter says (Ctrl+Enter's went nowhere before)
TEST(chat_keys_walk_mode_enters_send_the_words) {
    Facts w = play();
    w.walkMode = true;  // its typing just ended by this very key
    w.lineEmpty = false;
    CHECK(route(Key::Enter, w) == Do::Send);
    CHECK(route(Key::CtrlEnter, w) == Do::SendParty);
    CHECK(route(Key::AltEnter, w) == Do::SendGuild);
    w.lineEmpty = true;
    CHECK(route(Key::CtrlEnter, w) == Do::Pass);
    CHECK(route(Key::AltEnter, w) == Do::Pass);
    w.battle = true;  // the battle mode's typing off: the game's keys
    w.lineEmpty = false;
    CHECK(route(Key::CtrlEnter, w) == Do::Pass);
    CHECK(route(Key::AltEnter, w) == Do::Pass);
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
    CHECK(route(Key::Space, b) == Do::Hold);  // 3.0.26-beta.8: no more the game's (it turned the typing on)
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

// 3.0.26-beta.29 (the MCP check 15.12 on beta.28: Tab out of the whisper's name field went to the game's own Tab - the
// caret moved to the words with the walk mode's typing shut, and the words typed next walked): Tab in the chat's name
// field is the chat's (its channel step: the words next, the typing opened with a name typed); another field's - its own
TEST(chat_keys_tab_in_the_name_field_is_the_chats) {
    Facts f = play();
    f.otherField = true;
    f.nameField = true;
    for (const bool walk : {false, true})
        for (const bool battle : {false, true}) {
            f.walkMode = walk;
            f.battle = battle;
            CHECK(route(Key::Tab, f) == Do::Channel);
            CHECK(route(Key::Letter, f) == Do::Pass);  // the letters the field's own (the game types them)
            CHECK(route(Key::Enter, f) == Do::Pass);
        }
    f.searching = true;  // the search open: its own keys
    CHECK(route(Key::Tab, f) == Do::Pass);
    f.searching = false;
    f.nameField = false;  // a count's, a login's field: the window's Tab
    CHECK(route(Key::Tab, f) == Do::Pass);
}

// 3.0.26-beta.31 (the owner 15.12: «ок, делай» - Enter in the whisper's name field as Tab): a name typed and no words -
// Enter is the chat's channel step (the words next, the walk mode's typing opened); words typed - the game's Enter
// sends them to the name; no name - Enter leaves the line as before
TEST(chat_keys_enter_after_a_name_goes_to_the_words) {
    Facts f = play();
    f.otherField = true;
    f.nameField = true;
    f.nameTyped = true;
    for (const bool walk : {false, true})
        for (const bool battle : {false, true}) {
            f.walkMode = walk;
            f.battle = battle;
            f.lineEmpty = true;
            CHECK(route(Key::Enter, f) == Do::Channel);
            f.lineEmpty = false;
            CHECK(route(Key::Enter, f) == Do::Pass);
        }
    f.lineEmpty = true;
    f.nameTyped = false;
    CHECK(route(Key::Enter, f) == Do::Pass);
    f.nameTyped = true;
    f.searching = true;
    CHECK(route(Key::Enter, f) == Do::Pass);
    f.searching = false;
    f.nameField = false;  // a count's, a login's field: its own Enter
    CHECK(route(Key::Enter, f) == Do::Pass);
}

// 3.0.26-beta.34 (the owner 15.12, «да»: the first Esc only lets the chat's line go, the game's menu with the second):
// Esc is the line's while its caret is in it - the windows, the NPC's picture and the game's menu wait for the next one
TEST(chat_keys_esc_is_the_lines_while_its_caret_is_in_it) {
    Facts f = writing();
    CHECK(escForLine(f));
    f.lineEmpty = false;  // words or none: the caret decides
    CHECK(escForLine(f));
    f.engaged = false;  // the caret gone, the words kept: Esc the windows' and the game's again
    CHECK(!escForLine(f));
    CHECK(!escForLine(play()));
    Facts walk = play();  // the walk mode: its typing opened by Enter
    walk.walkMode = true;
    CHECK(!escForLine(walk));
    walk.walkTyping = true;
    CHECK(escForLine(walk));
    Facts away = writing();  // out of a map, the new chat off
    away.world = false;
    CHECK(!escForLine(away));
    away = writing();
    away.shown = false;
    CHECK(!escForLine(away));
}

TEST(chat_keys_esc_not_the_lines_in_battle_typing_a_field_or_the_search) {
    Facts f = play();  // the battle mode's typing: the game's own switch, its Esc as before
    f.battle = true;
    f.battleTyping = true;
    CHECK(owner(f) == Owner::Chat);
    CHECK(!escForLine(f));
    f = writing();  // another field has the keys (a count's, a window's)
    f.otherField = true;
    CHECK(!escForLine(f));
    f = writing();  // the chat's search closes by its own Esc
    f.searching = true;
    CHECK(!escForLine(f));
}
