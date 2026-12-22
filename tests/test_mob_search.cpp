// 3.0.11-beta.213 (the owner: «сделай так чтобы вывод команды @mobsearch показывался на миникарте, ну и чтобы это
// можно было потом убрать с миникарты»): uAthena's @mobsearch answers in the chat - «Mob Search... NAME MAP» and a line
// «%2d[%3d:%3d] NAME» a monster (atcommand.c atmobsearch_sub) - read into the cells the minimap marks
#include <string>

#include "core/mob_search.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(mob_search_header) {
    auto h = mobsearch::header("Mob Search... Poring prt_fild08");
    CHECK(h && h->first == "Poring" && h->second == "prt_fild08");
    h = mobsearch::header("Mob Search... Golden Thief Bug prt_sewb4");
    CHECK(h && h->first == "Golden Thief Bug" && h->second == "prt_sewb4");
    CHECK(!mobsearch::header("Mob Search..."));
    CHECK(!mobsearch::header("Poring: hello"));
}

TEST(mob_search_points) {
    auto p = mobsearch::point(" 1[123: 45] Poring");
    CHECK(p && p->x == 123 && p->y == 45 && p->name == "Poring");
    p = mobsearch::point("12[  7:200] Golden Thief Bug");
    CHECK(p && p->x == 7 && p->y == 200 && p->name == "Golden Thief Bug");
    CHECK(!mobsearch::point("Player : 1[2:3] hi"));
    CHECK(!mobsearch::point("[12:34] no number"));
    CHECK(!mobsearch::point(" 1[12 34] Poring"));
}

// The header starts a search (the one before gone), its lines follow it while they come close after each other; any
// other line ends it; clear() forgets it
TEST(mob_search_reader) {
    mobsearch::Reader r;
    CHECK(!r.active());
    CHECK(r.line("Mob Search... Poring prt_fild08", 1000));
    CHECK(r.active() && r.result().what == "Poring" && r.result().map == "prt_fild08" && r.result().points.empty());
    CHECK(r.line(" 1[123: 45] Poring", 1050));
    CHECK(r.line(" 2[ 10: 20] Poring", 1100));
    CHECK_EQ(int(r.result().points.size()), 2);
    CHECK(!r.line("Bob : hello", 1200));  // the search's lines are over
    CHECK(!r.line(" 3[ 11: 21] Poring", 1300));  // a like line after another one is not the search's
    CHECK_EQ(int(r.result().points.size()), 2);
    CHECK(r.line("Mob Search... Lunatic prt_fild08", 2000));
    CHECK(r.result().what == "Lunatic" && r.result().points.empty());
    CHECK(r.line(" 1[ 50: 60] Lunatic", 2100));
    CHECK(!r.line(" 2[ 51: 61] Lunatic", 9100));  // too long after: not the search's
    r.clear();
    CHECK(!r.active() && r.result().points.empty());
}

// 3.0.27-beta.53 (R-XMMV74, gld_dun03: «раніше відображався моб на карті точкою … зараз щось нема вже пара днів»): since
// 02.12 uAthena says its own chat lines in the player's language (db/lang_*.txt; for the game's clients the Ukrainian,
// the Russian, the Indonesian and the Malay ones) - the same answer under other words
TEST(mob_search_in_the_players_language) {
    for (const char* words : {"Mob Search... ", "Пошук монстра... ", "Поиск монстра... ", "Cari Monster... "}) {
        const auto h = mobsearch::header(std::string(words) + "Golden Thief Bug prt_sewb4");
        CHECK(h && h->first == "Golden Thief Bug" && h->second == "prt_sewb4");
        mobsearch::Reader r;
        CHECK(r.line(std::string(words) + "Maya gld_dun03", 1000) && r.fresh());
        CHECK(r.active() && r.result().what == "Maya" && r.result().map == "gld_dun03");
        CHECK(r.line(" 1[ 41:122] Maya", 1010) && !r.fresh());
        CHECK(r.result().points.size() == 1 && r.result().points[0].x == 41 && r.result().points[0].y == 122);
        CHECK(r.line(std::string(words) + "Poring gld_dun03", 5000) && r.fresh());  // nothing found: the marks before gone
        CHECK(r.active() && r.result().points.empty());
    }
}

// Words not known here (another dictionary, the ones here worded anew): the answer by its shape - a line that ends with
// a map's name and the first monster's line right after it
TEST(mob_search_under_words_not_known) {
    mobsearch::Reader r;
    CHECK(!r.line("Busca de monstro... Golden Thief Bug prt_sewb4", 1000) && !r.active());
    CHECK(r.line(" 1[123: 45] Golden Thief Bug", 1010) && r.fresh());
    CHECK(r.active() && r.result().what == "Golden Thief Bug" && r.result().map == "prt_sewb4");
    CHECK(r.line(" 2[  7:200] Golden Thief Bug", 1020) && !r.fresh());
    CHECK_EQ(int(r.result().points.size()), 2);
    // no search: a player's words before it, no map's name at the line's end, not the first of a list, long after
    const auto none = [](const char* before, const char* line, uint64_t after) {
        mobsearch::Reader n;
        n.line(before, 1000);
        return !n.line(line, 1000 + after) && !n.active();
    };
    CHECK(none("Bob : let us go to... prt_sewb4", " 1[123: 45] Poring", 10));
    CHECK(none("Busca de monstro... Poring Prontera", " 1[123: 45] Poring", 10));
    CHECK(none("Busca de monstro... Poring prt_sewb4", " 2[123: 45] Poring", 10));
    CHECK(none("Busca de monstro... Poring prt_sewb4", " 1[123: 45] Poring", 9000));
    // a player's line that looks like one leaves the marks shown as they are
    CHECK(!r.line("Bob : 1[123: 45] Poring", 1500) && r.active() && r.result().points.size() == 2);
}

// The map's name as the game keeps it (with its .rsw or .gat, any case) is the search's map
TEST(mob_search_same_map) {
    CHECK(mobsearch::sameMap("prt_fild08", "prt_fild08"));
    CHECK(mobsearch::sameMap("prt_fild08", "PRT_FILD08.rsw"));
    CHECK(mobsearch::sameMap("prt_fild08.gat", "prt_fild08"));
    CHECK(!mobsearch::sameMap("prt_fild08", "prt_fild09"));
    CHECK(!mobsearch::sameMap("", "prt_fild08"));
}
