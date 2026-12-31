// 3.0.11-beta.286 (the owner's feature 15): where else a thing lies, across the player's characters
#include "core/stash_book.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(stash_book_finds_elsewhere_and_keeps) {
    using stashbook::Kind;
    using stashbook::Place;
    stashbook::Book b;
    CHECK(b.note(Place{Kind::Bag, "Анна Ліс"}, {{501, 3}, {909, 10}}));
    CHECK(!b.note(Place{Kind::Bag, "Анна Ліс"}, {{501, 3}, {909, 10}}));
    CHECK(b.note(Place{Kind::Storage, "2000001"}, {{501, 12}}));
    CHECK(b.note(Place{Kind::Cart, "Борис"}, {{501, 1}}));
    CHECK(!b.note(Place{Kind::Bag, ""}, {{501, 1}}));
    const auto red = [](int id) { return id == 501; };
    const auto found = b.find(red, {Place{Kind::Bag, "Борис"}});
    CHECK_EQ(found.size(), size_t(3));
    CHECK(found[0].first.kind == Kind::Storage && found[0].second == 12);
    const stashbook::Texts t{"Also: {1}", "Storage", "cart"};
    CHECK_EQ(stashbook::line(found, t),
             std::string("Also: Storage \xC3\x97" "12 \xC2\xB7 Анна Ліс \xC3\x97" "3 \xC2\xB7 "
                         "Борис, cart \xC3\x97" "1"));
    const stashbook::Book back = stashbook::Book::parse(b.text() + "junk\n");
    CHECK_EQ(back.find(red, {}).size(), size_t(3));
    CHECK_EQ(back.text(), b.text());
    CHECK(b.find(red, {Place{Kind::Bag, "Анна Ліс"}, Place{Kind::Storage, "2000001"}}).size() == 1);
    CHECK_EQ(stashbook::line({}, t), std::string(""));
}

// 3.0.29-beta.53 (seen live 31.12: «Ще: Склад ×1284 · Склад ×1284»): a guild's storage comes by the same packets as
// one's own - only its places tell it (uAthena's mmo.h: 1000 of an account's, 2338 of a guild's)
TEST(stash_book_tells_a_guilds_storage_by_its_places) {
    using stashbook::Kind;
    CHECK(!stashbook::storageOf(0));  // its places not told yet: neither
    CHECK(stashbook::storageOf(1000) == Kind::Storage);
    CHECK(stashbook::storageOf(600) == Kind::Storage);
    CHECK(stashbook::storageOf(2338) == Kind::Guild);
}

TEST(stash_book_names_a_guilds_storage_and_another_accounts) {
    using stashbook::Kind;
    using stashbook::Place;
    stashbook::Book b;
    CHECK(b.note(Place{Kind::Storage, "2000001", "Анна Ліс"}, {{501, 12}}));
    CHECK(!b.note(Place{Kind::Storage, "2000001", "Анна Ліс"}, {{501, 12}}));
    CHECK(b.note(Place{Kind::Storage, "2000001", "Ліс"}, {{501, 12}}));  // another of the account's opened it
    b.note(Place{Kind::Storage, "2000002", "Борис"}, {{501, 7}});
    b.note(Place{Kind::Guild, "77", "Борис"}, {{501, 100}});
    const auto red = [](int id) { return id == 501; };
    const stashbook::Texts t{"Also: {1}", "Storage", "cart", "Guild storage", "another account"};
    const std::vector<Place> own{Place{Kind::Storage, "2000001"}, Place{Kind::Guild, "77"}};
    const std::string want = "Also: Guild storage \xC3\x97" "100 \xC2\xB7 Storage \xC3\x97" "12 \xC2\xB7 "
                             "Storage (Борис) \xC3\x97" "7";
    CHECK_EQ(stashbook::line(b.find(red, {}), t, own), want);
    const stashbook::Book back = stashbook::Book::parse(b.text());
    CHECK_EQ(stashbook::line(back.find(red, {}), t, own), want);
    CHECK_EQ(back.text(), b.text());
    CHECK_EQ(stashbook::line(b.find(red, own), t, own), std::string("Also: Storage (Борис) \xC3\x97" "7"));
    // Another guild's by who opened it; one noted before that was asked: another account's
    CHECK_EQ(stashbook::line({{Place{Kind::Guild, "78", "Борис"}, 3}, {Place{Kind::Storage, "9"}, 2}}, t, own),
             std::string("Also: Guild storage (Борис) \xC3\x97" "3 \xC2\xB7 Storage (another account) \xC3\x97" "2"));
}

TEST(stash_book_keeps_who_opened_an_empty_storage) {
    using stashbook::Kind;
    using stashbook::Place;
    stashbook::Book b;
    b.note(Place{Kind::Storage, "1", "Анна Ліс"}, {});
    b.note(Place{Kind::Cart, "Борис"}, {});
    CHECK_EQ(b.text(), std::string("cart Борис \nstorage 1 - Анна%20Ліс\n"));
    stashbook::Book back = stashbook::Book::parse(b.text());
    CHECK_EQ(back.text(), b.text());
    CHECK(!back.note(Place{Kind::Storage, "1", "Анна Ліс"}, {}));
}

// Those noted as an account's own till now: gone once the guild's is noted as what it is
TEST(stash_book_forgets_a_guilds_storage_noted_as_an_accounts) {
    using stashbook::Kind;
    using stashbook::Place;
    std::map<int, int> guild, older, own;
    for (int i = 0; i < 100; ++i) guild[500 + i] = 10 + i;
    older = guild;
    older.erase(500), older[900] = 1, older[501] = 3;  // as it was some days ago
    for (int i = 0; i < 100; ++i) own[560 + i] = 1;      // some of the same things, not the same storage
    stashbook::Book b;
    b.note(Place{Kind::Storage, "1"}, older);
    b.note(Place{Kind::Storage, "2"}, own);
    b.note(Place{Kind::Storage, "3"}, {{500, 1}});  // one thing, the guild's has it too
    b.note(Place{Kind::Bag, "Анна"}, guild);
    b.note(Place{Kind::Guild, "77"}, guild);
    CHECK_EQ(b.find([](int) { return true; }, {}).size(), size_t(4));  // all but the older one
    CHECK_EQ(b.find([](int id) { return id == 501; }, {}).size(), size_t(2));  // the guild's and Анна's
}
