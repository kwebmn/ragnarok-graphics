// 3.0.25-beta.22 (RO Classic+ - the owner 10.12 «1, 3,4,5,6,7,8,9», its 4 and 3; «нужно сделать так чтобы эту функцию
// можно было включать и выключать»): each character's kills of each monster for all time, and the cards and pets an
// account ever held - its collection book
#include "core/collection_book.hpp"

#include <cstdlib>
#include <vector>

#include "core/reference_index.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(collection_kills_count_for_all_time_by_character) {
    collection::Kills k;
    k.kill("Анна Ліс", 1002);
    k.kill("Анна Ліс", 1002);
    k.kill("Анна Ліс", 1113);
    k.kill("Борис", 1002);
    k.kill("", 1002);  // no character known: not counted
    k.kill("Борис", 0);  // no monster known: not counted
    CHECK_EQ(k.count("Анна Ліс", 1002), 2);
    CHECK_EQ(k.count("Анна Ліс", 1113), 1);
    CHECK_EQ(k.count("Борис", 1002), 1);
    CHECK_EQ(k.count("Борис", 1113), 0);
    CHECK_EQ(k.count("", 1002), 0);
    CHECK_EQ(k.total("Анна Ліс"), 3LL);
    const auto of = k.of("Анна Ліс");  // the most first
    CHECK(of.size() == 2 && of[0].first == 1002 && of[0].second == 2 && of[1].first == 1113);
    CHECK(k.of("Нікого").empty());
    const collection::Kills back = collection::Kills::parse(k.text() + "junk\n\nВася 12:x,1002:\n");
    CHECK_EQ(back.text(), k.text());
    CHECK_EQ(back.count("Анна Ліс", 1002), 2);
    CHECK(k.text().find("Анна%20Ліс 1002:2,1113:1") != std::string::npos);
}

TEST(collection_book_keeps_what_an_account_ever_held) {
    collection::Book b;
    CHECK(b.note("2000001", {4001, 501, 9001}));
    CHECK(!b.note("2000001", {4001}));       // nothing new
    CHECK(b.note("2000001", {4001, 4002}));  // one new
    CHECK(!b.note("", {4001}));              // no account known
    CHECK(!b.note("2000002", {}));
    CHECK(b.has("2000001", 4001) && b.has("2000001", 9001) && b.has("2000001", 4002));
    CHECK(!b.has("2000002", 4001));
    const collection::Book back = collection::Book::parse(b.text() + "junk\n2000003 x,4005\n");
    CHECK_EQ(back.text().find("2000001 501,4001,4002,9001"), size_t(0));
    CHECK(back.has("2000003", 4005));
}

namespace {

refindex::Index sample() {
    refindex::Index ix;
    ix.mobs[1002].name = "Poring";
    ix.mobs[1002].lv = 1;
    ix.mobs[1113].name = "Drops";
    ix.mobs[1113].lv = 3;
    ix.mobs[1031].name = "Poporing";
    ix.mobs[1031].lv = 14;
    ix.items[4001].name = "Poring Card";
    ix.items[4001].type = 6;
    ix.items[4004].name = "Drops Card";
    ix.items[4004].type = 6;
    ix.items[4999].name = "Nobody's Card";  // a card no one can get on the server: not in the book
    ix.items[4999].type = 6;
    ix.items[501].name = "Red Potion";
    ix.items[9001].name = "Poring Egg";
    ix.items[9010].name = "Drops Egg";
    ix.droppedBy[4001] = {};
    ix.droppedBy[4004] = {};
    ix.droppedBy[501] = {};
    refindex::Pet poring, drops;
    poring.mob = 1002, poring.egg = 9001, poring.lure = 619;
    drops.mob = 1113, drops.egg = 9010, drops.lure = 620;
    ix.pets = {poring, drops};
    return ix;
}

}  // namespace

TEST(collection_pages_list_the_cards_the_pets_and_the_kills) {
    const refindex::Index ix = sample();
    collection::Book b;
    b.note("7", {4004, 9010, 501});
    const collection::Shown cards = collection::cards(ix, b, "7");
    CHECK_EQ(cards.of, 2);
    CHECK_EQ(cards.have, 1);
    CHECK(cards.lines.size() == 2 && cards.lines[0].name == "Drops Card" && cards.lines[0].have &&
          cards.lines[1].name == "Poring Card" && !cards.lines[1].have);  // by name, the held marked
    const collection::Shown pets = collection::pets(ix, b, "7");
    CHECK(pets.of == 2 && pets.have == 1);
    CHECK(pets.lines.size() == 2 && pets.lines[0].name == "Drops" && pets.lines[0].have && pets.lines[0].id == 9010 &&
          pets.lines[1].name == "Poring" && !pets.lines[1].have);
    CHECK_EQ(collection::cards(ix, b, "8").have, 0);  // another account's book is its own
    collection::Kills k;
    for (int i = 0; i < 5; ++i) k.kill("Анна", 1002);
    k.kill("Анна", 1113);
    k.kill("Анна", 777);  // a monster the reference has not: its number
    const collection::Shown kills = collection::kills(ix, k, "Анна");
    CHECK(kills.lines.size() == 3 && kills.lines[0].name == "Poring" && kills.lines[0].count == 5);
    CHECK(kills.lines[2].name == "#777" || kills.lines[1].name == "#777");
    CHECK_EQ(kills.have, 3);  // kinds of monsters
    CHECK_EQ(kills.of, 7);    // kills in all
}

// The cards in a thing's slots count as held: the reference's cards alone - a forged thing (0xFF), a named one
// (0xFE) and an egg (0xFF00) keep other numbers there
TEST(collection_cards_in_slots_only_real_cards) {
    const refindex::Index ix = sample();
    const int two[4] = {4001, 4004, 0, 0};
    CHECK(collection::slotCards(two, ix) == std::vector<int>({4001, 4004}));
    const int notCard[4] = {501, 0, 0, 0};
    CHECK(collection::slotCards(notCard, ix).empty());
    const int forged[4] = {0xFF, 0x0503, 4001, 0};
    CHECK(collection::slotCards(forged, ix).empty());
    const int named[4] = {0xFE, 0, 4004, 0};
    CHECK(collection::slotCards(named, ix).empty());
    const int egg[4] = {0xFF00, 4001, 4004, 0};
    CHECK(collection::slotCards(egg, ix).empty());
    const int odd[4] = {-1, 4001, 0, 0};
    CHECK(collection::slotCards(odd, ix).empty());
}

// «Колекція»'s card: its ✕, three tabs, kRows rows, ▲ ▼ for the pad; the wheel scrolls within the list
TEST(collection_window_layout_and_scroll) {
    const collection::Layout L = collection::layout(1920, 1080, 1.0f);
    CHECK(L.w == 360 && L.x == (1920 - 360) / 2 && L.y > 0 && L.y + L.h < 1080);
    const auto mid = [&](const panel::Box& b) { return collection::hitTest(L, b.x + b.w / 2, b.y + b.h / 2); };
    CHECK(mid(L.close).part == collection::Part::Close);
    for (int i = 0; i < 3; ++i) CHECK(mid(L.tabs[i]).part == collection::Part::Tab && mid(L.tabs[i]).index == i);
    CHECK(mid(L.up).part == collection::Part::Up && mid(L.down).part == collection::Part::Down);
    const collection::Hit first = collection::hitTest(L, 40, L.listTop + 2);
    const collection::Hit last = collection::hitTest(L, 40, L.listTop + L.rowH * collection::kRows - 2);
    CHECK(first.part == collection::Part::Row && first.index == 0);
    CHECK(last.part == collection::Part::Row && last.index == collection::kRows - 1);
    CHECK(collection::hitTest(L, -3, 5).part == collection::Part::None);
    CHECK(collection::hitTest(L, float(L.w) + 1, 5).part == collection::Part::None);
    const collection::Layout big = collection::layout(3840, 2160, 2.0f);
    CHECK(big.w == 720 && std::abs(big.h - 2 * L.h) <= 1);
    CHECK_EQ(collection::scrolled(0, 3, 100), 3);
    CHECK_EQ(collection::scrolled(95, 10, 100), 100 - collection::kRows);
    CHECK_EQ(collection::scrolled(5, -10, 100), 0);
    CHECK_EQ(collection::scrolled(0, 5, 10), 0);  // all of it seen: nothing to scroll
    CHECK_EQ(collection::scrolled(50, 0, 20), 20 - collection::kRows);  // a shorter list: the top kept in it
}
