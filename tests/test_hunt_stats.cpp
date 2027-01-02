// 3.0.11-beta.278 (the owner's features 6 and 10): the hunt's numbers - damage a second, the skills' shares, the
// experience an hour across a level, zeny an hour, kills
#include "core/hunt_stats.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(hunt_stats_numbers) {
    hunt::Stats h;
    h.reset(1000);
    h.status(50, 900, 1000, 10000, 1000);  // 90 %
    for (int i = 0; i < 30; ++i) h.hit(100, i % 3 == 0 ? 5 : 0, 1000 + uint64_t(i) * 1000);  // 30 s: 100 a second
    h.status(51, 200, 2000, 19000, 1800 * 1000 + 1000);  // half an hour: 10 % of 50 + 10 % of 51
    h.kill("Orc Warrior");
    h.kill("Orc Warrior");
    h.kill("Orc Archer");
    const hunt::View v = h.view(31000);
    CHECK(v.dps10 > 90 && v.dps10 < 110 && v.skills.size() == 2 && v.skills.front().first == 0);
    CHECK(v.skills.front().second == 67 || v.skills.front().second == 66);
    const hunt::View late = h.view(1800 * 1000 + 1000);
    CHECK(late.levelPerHour > 39 && late.levelPerHour < 41);  // 20 % in half an hour
    CHECK(late.zenyPerHour == 18000 && late.kills == 3 && late.killed.front().first == "Orc Warrior");
    CHECK_EQ(late.minutesToLevel, 135LL);  // 90 % at 40 % an hour
    CHECK(hunt::duration(3725) == "1:02:05" && hunt::duration(65) == "1:05" && hunt::grouped(45000) == "45 000");
    const hunt::Texts t{"Полювання · {1}", "DPS {1} · за хв {2}", "удар", "Досвід {1} %/год", "до рівня {1}",
                        "Зені {1}/год", "Убито {1}: {2}", "\xE2\x80\x94"};
    const std::vector<std::string> l = hunt::lines(late, t, {"", "Bash"});
    CHECK(l.size() == 6 && l[0] == "Полювання · 30:00" && l[4] == "Зені +18 000/год");
    CHECK(l[5] == "Убито 3: Orc Warrior 2 \xC2\xB7 Orc Archer 1");
}

// 3.0.29-beta.79: a slow hunt - «0 %/h» while the experience grew, a level in «2184:58:12». .80: the time in the words
// of the character block
TEST(hunt_a_slow_one) {
    CHECK(hunt::perHour(40.4, ',') == "40" && hunt::perHour(9.96, ',') == "10" && hunt::perHour(9.94, ',') == "9,9");
    CHECK(hunt::perHour(0.32, '.') == "0.3" && hunt::perHour(0.1, ',') == "0,1" && hunt::perHour(0.04, ',') == "< 0,1");
    CHECK(hunt::perHour(0, ',') == "0");
    hunt::Stats h;
    h.reset(1000);
    h.status(47, 4428, 69892, 0, 1000);
    h.status(47, 4431, 69892, 0, 361000);  // 3 in six minutes
    hunt::Texts t;
    t.exp = "Досвід {1} %/год", t.toLevel = "до рівня {1}", t.hour = "год", t.minute = "хв", t.decimal = ',';
    const auto line = [&] { return hunt::lines(h.view(361000), t, {})[3]; };
    CHECK_EQ(line(), std::string("Досвід < 0,1 %/год"));
    h.status(47, 4528, 69892, 0, 361000);  // 100 in six minutes: 65 hours and a half to the level
    CHECK_EQ(line(), std::string("Досвід 1,4 %/год \xC2\xB7 до рівня ~65 год"));
    CHECK(h.view(1000).minutesToLevel < 0);
    h.status(47, 64892, 69892, 0, 361000);  // the last 5000 at 604 640 an hour
    CHECK_EQ(line(), std::string("Досвід 865 %/год \xC2\xB7 до рівня ~1 хв"));
}

// 3.0.29-beta.80: a hunt by one's homunculus or mercenary - «DPS 0», «Killed 0» while the experience grew
TEST(hunt_by_a_companion) {
    hunt::Stats h;
    h.reset(1000);
    hunt::Texts t;
    t.attack = "удар", t.homun = "гомункул", t.merc = "найманець", t.none = "\xE2\x80\x94";
    for (int i = 0; i < 10; ++i) {
        h.hit(600, hunt::kHomun, 2000 + uint64_t(i) * 100);
        h.hit(300, 0, 2000 + uint64_t(i) * 100);
        h.hit(100, 46, 2000 + uint64_t(i) * 100);
    }
    hunt::View v = h.view(11000);
    CHECK(v.dps10 > 999 && v.dps10 < 1001);
    std::vector<std::string> names;
    for (const auto& [skill, share] : v.skills) names.push_back(skill == 46 ? "Double Strafe" : "");
    CHECK_EQ(hunt::lines(v, t, names)[2],
             std::string("гомункул 60 % \xC2\xB7 удар 30 % \xC2\xB7 Double Strafe 10 %"));
    h.reset(20000);
    h.hit(50, hunt::kMerc, 21000);
    v = h.view(22000);
    CHECK_EQ(hunt::lines(v, t, {""})[2], std::string("найманець 100 %"));
}

// 3.0.29-beta.80: three long names stood out over the panel's edge - whole parts are left out from the end till the
// line has room, one stays; one's own share of the party is never left out
TEST(hunt_lines_keep_to_the_panel) {
    hunt::View v;
    v.kills = 126;
    v.killed = {{"High Priest Magaleta", 66}, {"Assassin Cross Eremes", 44}, {"Thorn of Purification", 16}};
    v.skills = {{85, 60}, {89, 30}, {83, 10}};
    v.party = {{"Lina", 50}, {"Tor", 30}, {"Ada", 15}, {"", 5}};
    hunt::Texts t;
    t.kills = "Killed {1}: {2}", t.party = "Party: {1}", t.me = "you", t.none = "-";
    const std::vector<std::string> names = {"Lord of Vermilion", "Storm Gust", "Meteor Storm"};
    size_t most = 0;
    const auto at = [&](size_t letters, size_t line) {
        most = letters;
        std::string l = hunt::lines(v, t, names, [&](const std::string& x) { return x.size() <= most; })[line];
        for (size_t i; (i = l.find("\xC2\xB7")) != std::string::npos;) l.replace(i, 2, "|");
        return l;
    };
    CHECK(hunt::lines(v, t, names, [](const std::string&) { return true; }) == hunt::lines(v, t, names));
    CHECK_EQ(at(62, 2), std::string("Lord of Vermilion 60 % | Storm Gust 30 % | Meteor Storm 10 %"));
    CHECK_EQ(at(61, 2), std::string("Lord of Vermilion 60 % | Storm Gust 30 %"));
    CHECK_EQ(at(5, 2), std::string("Lord of Vermilion 60 %"));
    CHECK_EQ(at(63, 5), std::string("Killed 126: High Priest Magaleta 66 | Assassin Cross Eremes 44"));
    CHECK_EQ(at(62, 5), std::string("Killed 126: High Priest Magaleta 66"));
    CHECK_EQ(at(100, 6), std::string("Party: Lina 50 % | Tor 30 % | Ada 15 % | you 5 %"));
    CHECK_EQ(at(40, 6), std::string("Party: Lina 50 % | Tor 30 % | you 5 %"));
    CHECK_EQ(at(30, 6), std::string("Party: Lina 50 % | you 5 %"));
    CHECK_EQ(at(5, 6), std::string("Party: you 5 %"));
    v.party = {{"Lina", 50}, {"", 30}, {"Tor", 15}, {"Ada", 5}};
    CHECK_EQ(at(30, 6), std::string("Party: Lina 50 % | you 30 %"));
}

// 3.0.13-beta.14 (the owner's pick 46 of «50 идей»): each one's share of the party's damage, the most first, the
// character's own named «ви»; none without a mate's blow
TEST(hunt_party_damage_shares) {
    hunt::Stats s;
    s.reset(1);
    s.hit(300, 0, 10);
    hunt::Texts t;
    t.party = "Група: {1}";
    t.me = "ви";
    CHECK(s.view(20).party.empty());
    s.partyHit(77, "Lina", 600, 30);
    s.partyHit(88, "Tor", 100, 40);
    const hunt::View v = s.view(50);
    CHECK(v.party.size() == 3 && v.party[0].first == "Lina" && v.party[0].second == 60);
    CHECK(v.party[1].first.empty() && v.party[1].second == 30);
    const std::vector<std::string> l = hunt::lines(v, t, {});
    CHECK(l.back().find("Lina 60 %") != std::string::npos && l.back().find("ви 30 %") != std::string::npos);
    s.reset(60);
    CHECK(s.view(70).party.empty());
}

// 3.0.27-beta.50 (R-B3ECCR's kind): another character's hunt is its own - from an alchemist of 99 with ten million to a
// sniper of 98 the panel told minus millions of zeny an hour and the kills of the one before; the same one back (a lost
// connection) goes on, and a name not read yet changes nothing
TEST(hunt_another_character_starts_anew) {
    hunt::Stats h;
    h.reset(1000);
    h.whose("Alchemist", 1000);
    h.status(98, 100, 1000, 10000000, 1000);
    h.status(98, 600, 1000, 10050000, 60000);
    h.kill("Orc Warrior");
    h.whose("", 61000);
    h.whose("Alchemist", 62000);
    CHECK_EQ(h.view(62000).kills, 1);

    h.whose("Sniper", 100000);
    h.status(98, 900, 1000, 500, 100000);
    const hunt::View v = h.view(100000 + 3600 * 1000);
    CHECK_EQ(v.kills, 0);
    CHECK_EQ(v.zenyPerHour, 0);
    CHECK(v.levelPerHour == 0);
    CHECK_EQ(v.seconds, 3600);
}
