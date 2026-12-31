// 3.0.11-beta.157 (task 7 of the remaining windows: identify and the card's compound): the game's «choose a thing»
// windows (the magnifier's list - UI window 0x49, a card's list of things it goes into - 0x4A) as one card
// (core/pick_card): a row a thing, the chosen one outlined, OK and cancel the game's own (0x76 / 0x77)
#include <map>
#include <string>
#include <vector>

#include "core/pick_card.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(pick_card_buttons_are_the_games) {
    CHECK(pickcard::kOkButton == 0x76 && pickcard::kCancelButton == 0x77);
}

// 3.0.11-beta.171 (the login concept: «Выбор сервера: пропускаем»): the server select with one row is chosen and
// confirmed at once - the game shows it even for one (uaRO HD's sclientinfo has one connection), after the login
// the char servers' list too; two rows and more wait for the player
TEST(pick_card_single_entry_goes_on_by_itself) {
    CHECK(pickcard::autoChoice(1, -1) == 0);
    CHECK(pickcard::autoChoice(1, 0) == 0);
    CHECK(pickcard::autoChoice(2, 0) == -1);
    CHECK(pickcard::autoChoice(0, -1) == -1);
}


// 3.0.19-beta.1 (the testers' doc 14.11: «тут код карти прописує, а встарому назви і це удобніше»): a Warp Portal /
// Teleport row naming a map - the client's name of it (data\mapnametable.txt, whole, a space after its commas), its
// code under it; a row not a map's (Random) as it is
TEST(pick_card_a_warp_row_names_its_map) {
    const std::map<std::string, std::string> names = {{"comodo", "Beach town,Comodo"},
                                                      {"kh_dun02", "Robot Factory level 2"},
                                                      {"jupe_ele_r", "Juperos Elevator"},
                                                      {"ra_san04", "Holy Ground"}};
    pickcard::Place p = pickcard::placeOf(names, "kh_dun02");
    CHECK_EQ(p.name, std::string("Robot Factory level 2"));
    CHECK_EQ(p.code, std::string("kh_dun02"));
    p = pickcard::placeOf(names, "comodo.gat");
    CHECK_EQ(p.name, std::string("Beach town, Comodo"));
    CHECK_EQ(p.code, std::string("comodo"));
    p = pickcard::placeOf(names, "Comodo");
    CHECK_EQ(p.name, std::string("Beach town, Comodo"));
    p = pickcard::placeOf(names, "Random");
    CHECK_EQ(p.name, std::string("Random"));
    CHECK_EQ(p.code, std::string());
    p = pickcard::placeOf({}, "jupe_ele_r");  // no table read: the code as it is
    CHECK_EQ(p.name, std::string("jupe_ele_r"));
    CHECK_EQ(p.code, std::string());
}

// 3.0.24-beta.24 (docs/superpowers/specs/2026-11-27-item-windows-redesign-design.md, «Вибір речі»: «значки и поиск
// по названию»; the plan's task 11): the rows a search keeps - by the name, any case (Cyrillic too), each with its
// place in the game's list
TEST(pick_card_search_by_name) {
    std::vector<pickcard::Entry> e(3);
    e[0].name = "Blade";
    e[1].name = "\xD0\xA9\xD0\xB8\xD1\x82 Buckler";  // «Щит Buckler»
    e[2].name = "Knife [3]";
    CHECK(pickcard::shownOf(e, "") == (std::vector<int>{0, 1, 2}));
    CHECK(pickcard::shownOf(e, "KN") == (std::vector<int>{2}));
    CHECK(pickcard::shownOf(e, "\xD1\x89\xD0\xB8\xD1\x82") == (std::vector<int>{1}));  // «щит»
    CHECK(pickcard::shownOf(e, "zzz").empty());
    CHECK(!pickcard::searchable(6) && pickcard::searchable(7));  // a short list needs no search
}

// 3.0.24-beta.30 (the deferred minors of part 2): the pad's ↑ ↓ walk the rows a typed search keeps, not the hidden
TEST(pick_card_pad_walks_the_shown_rows) {
    const std::vector<int> shown = {1, 4, 6};
    CHECK_EQ(pickcard::stepShown(shown, 4, 1), 6);
    CHECK_EQ(pickcard::stepShown(shown, 4, -1), 1);
    CHECK_EQ(pickcard::stepShown(shown, 6, 1), 6);   // the last stays
    CHECK_EQ(pickcard::stepShown(shown, 1, -1), 1);  // the first stays
    CHECK_EQ(pickcard::stepShown(shown, 2, 1), 4);   // a hidden one chosen: the next shown
    CHECK_EQ(pickcard::stepShown(shown, -1, 1), 1);  // none chosen: the first
    CHECK_EQ(pickcard::stepShown({}, 3, 1), -1);
}

// 3.0.29-beta.52 (seen live in .51, the arrows' choice): Enter with a row chosen opened the chat's line under the list
// instead of the list's OK. The list's while a row is chosen; the search's while it types; the chat's own Enter first
TEST(pick_card_enter_is_its_ok) {
    CHECK(pickcard::enterPicks(0, false, false));
    CHECK(pickcard::enterPicks(5, false, false));
    CHECK(!pickcard::enterPicks(-1, false, false));  // nothing chosen: as before
    CHECK(!pickcard::enterPicks(0, true, false));    // the search types: Enter ends it
    CHECK(!pickcard::enterPicks(0, false, true));    // the chat's line has the caret or words in it: sent
}
