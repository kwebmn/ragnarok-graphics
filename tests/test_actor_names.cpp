// 3.0.27-beta.11 (RO Classic+ idea 9; the owner 16.12 «идеи хорошие, можно сделать все»): [interface] names_monsters,
// names_npcs, names_players, names_pets - every actor's name on the screen, not only the one under the cursor; a
// monster's with its level and HP %. The names are the server's answers to the game's own name request (0x0094 ->
// 0x0095, 0x0195); a monster's class answered by 0x0095 alone is a pet. Each kind its own switch, off by default.
#include <string>
#include <vector>

#include "core/actor_names.hpp"
#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;
using actornames::Entry;
using actornames::Kind;

TEST(actor_names_kind_by_class_and_answer) {
    const Entry monster{"Poring", true, 85}, plain{"Mimi", false, -1};
    CHECK(actornames::kindOf(1002, nullptr) == Kind::None);  // asked first
    CHECK(actornames::kindOf(1002, &monster) == Kind::Monster);
    CHECK(actornames::kindOf(1002, &plain) == Kind::Pet);  // BL_PET answers 0x0095 alone, BL_MOB 0x0195
    CHECK(actornames::kindOf(100, &plain) == Kind::Npc);
    CHECK(actornames::kindOf(100, nullptr) == Kind::None);
    CHECK(actornames::kindOf(45, &plain) == Kind::None);  // a warp
    CHECK(actornames::kindOf(0, &plain) == Kind::Player);
    CHECK(actornames::kindOf(4011, &plain) == Kind::Player);
    CHECK(actornames::kindOf(4011, &monster) == Kind::Player);  // a player in a party answers 0x0195 too
    CHECK(actornames::kindOf(6001, &plain) == Kind::Pet);  // a homunculus
    CHECK(actornames::kindOf(6017, &plain) == Kind::Pet);  // a mercenary
    CHECK(actornames::kindOf(7000, &plain) == Kind::None);
}

TEST(actor_names_shown_as_the_game_shows) {
    CHECK_EQ(actornames::shown("Kafra Employee#prt"), std::string("Kafra Employee"));
    CHECK_EQ(actornames::shown("#guide_01"), std::string(""));
    CHECK_EQ(actornames::shown("  Tom  "), std::string("Tom"));
    CHECK_EQ(actornames::shown("Poring"), std::string("Poring"));
}

TEST(actor_names_monster_line_level_and_hp) {
    CHECK_EQ(actornames::monsterLine("Poring", 3, 85), std::string("Poring · Lv 3 · 85%"));
    CHECK_EQ(actornames::monsterLine("Poring", 0, 85), std::string("Poring · 85%"));
    CHECK_EQ(actornames::monsterLine("Poring", 3, -1), std::string("Poring · Lv 3"));
    CHECK_EQ(actornames::monsterLine("Poring", 0, -1), std::string("Poring"));
}

TEST(actor_names_book_asks_once_in_a_while) {
    actornames::Book b;
    CHECK(b.due({1, 2, 3}, 1000, 2) == std::vector<uint32_t>({1, 2}));  // the nearest first, at most 2
    CHECK(b.due({1, 2, 3}, 1100, 8) == std::vector<uint32_t>({3}));     // 1 and 2 asked just now
    b.heard(1, "Alice", false, -1);
    CHECK(b.find(1) && b.find(1)->name == "Alice");
    CHECK(b.find(2) == nullptr);
    // 1 answered; 2 and 3 not, asked longer than kAskAgainMs ago
    CHECK(b.due({1, 2, 3}, 1100 + actornames::kAskAgainMs + 1, 8) == std::vector<uint32_t>({2, 3}));
    b.heard(2, "Poring", true, 40);
    b.heard(2, "Poring", true, 35);  // the next hit's line
    CHECK(b.find(2)->info && b.find(2)->hp == 35);
    b.heard(2, "Poring", false, -1);  // a late 0x0095 leaves the monster's line as it was
    CHECK(b.find(2)->info && b.find(2)->hp == 35);
    b.clear();
    CHECK(b.find(1) == nullptr && b.size() == 0);
}

TEST(actor_names_switch_per_kind) {
    actornames::Switches s;
    CHECK(!s.any());
    s.monsters = true;
    CHECK(s.any() && s.on(Kind::Monster) && !s.on(Kind::Npc) && !s.on(Kind::Player) && !s.on(Kind::Pet));
    CHECK(!s.on(Kind::None));
}

TEST(actor_names_switches_off_by_default_at_once) {
    const Config d = parseConfig("");
    CHECK(!d.namesMonsters && !d.namesNpcs && !d.namesPlayers && !d.namesPets);
    const Config on = parseConfig(
        "[interface]\nnames_monsters = 1\nnames_npcs = 1\nnames_players = 1\nnames_pets = 1\n");
    CHECK(on.namesMonsters && on.namesNpcs && on.namesPlayers && on.namesPets);
    const LiveUpdate u = liveUpdate(d, on);
    CHECK_EQ(u.applied.size(), size_t(4));
    for (const char* key :
         {"interface.names_monsters", "interface.names_npcs", "interface.names_players", "interface.names_pets"}) {
        CHECK(appliesNow(key));
        const settings::IniSetting* row = settings::findSetting(key);
        CHECK(row && row->page == settings::Page::Interface && row->control == settings::Control::Check);
    }
    const Config classic = classicLook(on);
    CHECK(!classic.namesMonsters && !classic.namesNpcs && !classic.namesPlayers && !classic.namesPets);
}
