// 3.0.28-beta.31 (the owner 29.12: «делай»): the items' descriptions in the interface's language
#include "core/info_card.hpp"
#include "core/item_desc.hpp"
#include "core/item_elements.hpp"
#include "core/item_words.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "core/zip.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {
std::string root() {
    const std::string f = __FILE__;
    return f.substr(0, f.rfind("tests"));
}
itemwords::Book bookOf(const char* entry) {
    zip::Index z;
    std::string error;
    std::vector<uint8_t> bytes;
    if (!z.open(root() + "dist/item-texts.zip", [&](const std::string& n) { return n == entry; }, error) ||
        !z.read(entry, bytes, error))
        return itemwords::Book();
    return itemwords::Book(std::string(bytes.begin(), bytes.end()));
}
}  // namespace

TEST(item_words_a_book_by_the_number) {
    const itemwords::Book b("\x1e" "505\nA\nB\n" "\x1e" "12\nC\n" "\x1e" "7\n");
    std::vector<std::string> l = {"kept"};
    CHECK(b.lines(505, l) && l == (std::vector<std::string>{"A", "B"}));
    CHECK(b.lines(12, l) && l == (std::vector<std::string>{"C"}));
    CHECK(!b.lines(13, l) && !b.lines(7, l) && l.size() == 1);
    CHECK(itemwords::Book().size() == 0);
}

// The shipped file: both languages, and each item's facts told apart by the reference
TEST(item_words_the_shipped_ones_are_read) {
    for (const char* entry : {"ru.txt", "uk.txt"}) {
        const itemwords::Book b = bookOf(entry);
        CHECK(b.size() > 7000);
        std::vector<std::string> l;
        CHECK(b.lines(1101, l));  // Sword
        const itemdesc::Read r = itemdesc::read(l);
        bool seen[12] = {};
        for (const itemdesc::Fact& f : r.facts) {
            const itemdesc::Key k = itemdesc::keyOf(f.key);
            CHECK(k != itemdesc::Key::Unknown);
            if (k != itemdesc::Key::Unknown) seen[int(k)] = true;
            if (k == itemdesc::Key::Attack) CHECK(f.value == "25");
            if (k == itemdesc::Key::Jobs) CHECK(f.value.find("Rogue, Alchemist") != std::string::npos);
        }
        for (const itemdesc::Key k : {itemdesc::Key::Weight, itemdesc::Key::Class, itemdesc::Key::Attack,
                                      itemdesc::Key::WeaponLevel, itemdesc::Key::RequiredLevel, itemdesc::Key::Jobs})
            CHECK(seen[int(k)]);
        CHECK(r.paragraphs.size() == 1);
        CHECK(b.lines(4005, l));  // Santa Poring Card: its effect alone
        CHECK(infocard::cardEffect(l, "Santa Poring Card").size() == 1);
        CHECK(b.lines(4046, l));  // the class after the effect's last words, on their line
        const std::vector<std::string> effect = infocard::cardEffect(l);
        CHECK(effect.size() == 1 && effect[0].find("777777") == std::string::npos && effect[0].back() == '.');
    }
}

// A wind weapon's element is told once, in the player's word
TEST(item_words_an_element_said_once) {
    for (const char* line : {"Свойство: ^777777Ветер^000000", "Властивість: ^777777Вітер^000000"}) {
        std::vector<std::string> l = {"x", line};
        infocard::withElement(l, 4, "P", [](int e) { return "e" + std::to_string(e); });
        CHECK(l == (std::vector<std::string>{"x", "P: ^777777e4^000000"}));
    }
    CHECK(itemelements::named("Нежить") == 9 && itemelements::named("Огонь") == 3 && itemelements::named("Нет") == -1);
}

TEST(config_item_words) {
    CHECK(parseConfig("").itemWords);
    CHECK(settings::findSetting("interface.item_words") != nullptr);
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[interface]\nitem_words = 0\n"));
    CHECK(u.applied.size() == 1 && u.applied[0] == "item_words 1 -> 0" && !u.next.itemWords);
}

// 3.0.29-beta.15 (the owner 30.12: «надо сделать»): the 321 left out, and the facts' figures the server's
TEST(item_words_the_figures_are_the_servers) {
    for (const char* entry : {"ru.txt", "uk.txt"}) {
        const itemwords::Book b = bookOf(entry);
        CHECK(b.size() == 7626);  // every item of the server
        const auto fact = [&](int item, itemdesc::Key key) {
            std::vector<std::string> l;
            std::string out;
            if (b.lines(item, l))
                for (const itemdesc::Fact& f : itemdesc::read(l).facts)
                    if (itemdesc::keyOf(f.key) == key) out += "[" + f.value + "]";
            return out;
        };
        CHECK_EQ(fact(656, itemdesc::Key::RequiredLevel), std::string("[40]"));  // the tables forgot it
        CHECK_EQ(fact(13254, itemdesc::Key::RequiredLevel), std::string("[80]"));
        CHECK_EQ(fact(1242, itemdesc::Key::Attack), std::string("[140]"));  // 75 in the English table
        CHECK_EQ(fact(15014, itemdesc::Key::Defense), std::string("[9]"));  // 93 of another server
        CHECK_EQ(fact(7349, itemdesc::Key::Weight), std::string("[0]"));    // told twice
    }
}
