// 3.0.27-beta.10 (#292, RO Classic+'s party pings; the owner 16.12 «можно», «приступай»): [interface] party_marks -
// the middle mouse button sends the party a mark as an ordinary party chat line («» Сюди: prontera 150, 180»; players
// without our client read the text), ours draw it on the ground and the minimap; one a sender, a rate limit, a
// member's marks hidden from the party card's menu. Off by default.
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/party_marks.hpp"
#include "core/settings/schema.hpp"
#include "core/settings/strings.hpp"
#include "core/social_card.hpp"
#include "test.hpp"

using namespace uagfx;
using partymarks::Kind;
using partymarks::Mark;

namespace {
Mark here(const std::string& map, int x, int y) {
    Mark m;
    m.kind = Kind::Here;
    m.map = map;
    m.x = x;
    m.y = y;
    return m;
}
}  // namespace

TEST(party_marks_line_in_each_language_and_back) {
    const Mark m = here("prontera", 150, 180);
    CHECK_EQ(partymarks::line(m, settings::Lang::En), std::string("» Here: prontera 150, 180"));
    CHECK_EQ(partymarks::line(m, settings::Lang::Uk), std::string("» Сюди: prontera 150, 180"));
    CHECK_EQ(partymarks::line(m, settings::Lang::Ru), std::string("» Сюда: prontera 150, 180"));
    Mark t = here("prt_fild08", 21, 307);
    t.kind = Kind::Target;
    t.target = "Poring";
    CHECK_EQ(partymarks::line(t, settings::Lang::Uk), std::string("» Ціль: Poring · prt_fild08 21, 307"));
    // read back from the party's chat («Name : words»), whichever language the sender's client spoke
    for (const settings::Lang l : {settings::Lang::En, settings::Lang::Uk, settings::Lang::Ru}) {
        const auto back = partymarks::parse("Тарас : " + partymarks::line(t, l));
        CHECK(back.has_value());
        if (!back) continue;
        CHECK(back->kind == Kind::Target);
        CHECK_EQ(back->map, std::string("prt_fild08"));
        CHECK_EQ(back->x, 21);
        CHECK_EQ(back->y, 307);
        CHECK_EQ(back->target, std::string("Poring"));
        CHECK_EQ(back->from, std::string("Тарас"));
    }
    const auto h = partymarks::parse("Some Name : » Сюда: 1@tower 50, 9");
    CHECK(h && h->kind == Kind::Here && h->map == "1@tower" && h->x == 50 && h->y == 9 && h->from == "Some Name");
}

TEST(party_marks_other_lines_are_no_marks) {
    CHECK(!partymarks::parse("Тарас : привіт"));
    CHECK(!partymarks::parse("Тарас : » Сюди: prontera"));          // no cell
    CHECK(!partymarks::parse("Тарас : » Сюди: prontera 150 180"));  // no comma
    CHECK(!partymarks::parse("Тарас : » Куди: prontera 150, 180"));  // not a mark's word
    CHECK(!partymarks::parse("Тарас : » Сюди: prontera 150, 180 і ще"));
    CHECK(!partymarks::parse("Тарас : » Сюди: Prontera! 150, 180"));  // not a map's name
    CHECK(!partymarks::parse("Тарас : » Сюди: prontera 15000, 180"));  // past any map
    CHECK(!partymarks::parse("» Сюди: prontera 150, 180"));            // no sender
    CHECK(!partymarks::parse("Тарас : » Ціль:  · prontera 150, 180"));  // a target with no name
}

TEST(party_marks_rate_limit) {
    partymarks::Limiter lim;
    CHECK(lim.allow(1000));
    CHECK(!lim.allow(1000 + partymarks::kGapMs - 1));  // too soon after the last
    CHECK(lim.allow(1000 + partymarks::kGapMs));
    CHECK(lim.allow(1000 + 2 * partymarks::kGapMs));
    CHECK(lim.allow(1000 + 3 * partymarks::kGapMs));   // the 4th within kBurstMs
    CHECK(!lim.allow(1000 + 4 * partymarks::kGapMs));  // a 5th: not before the 1st is kBurstMs old
    CHECK(lim.allow(1000 + partymarks::kBurstMs));
}

TEST(party_marks_board_one_a_sender_and_hidden_ones) {
    partymarks::Board b;
    Mark a = here("prontera", 150, 180);
    a.from = "Тарас";
    Mark a2 = here("prontera", 100, 100);
    a2.from = "Тарас";
    Mark c = here("geffen", 120, 60);
    c.from = "Олена";
    b.add(a, 1000);
    b.add(c, 1500);
    CHECK_EQ(b.live("prontera", 2000).size(), size_t(1));
    b.add(a2, 3000);  // a new one of the same sender replaces its last
    auto shown = b.live("prontera", 3000);
    CHECK(shown.size() == 1 && shown[0].mark.x == 100 && shown[0].mark.y == 100);
    CHECK(shown[0].age >= 0.0f && shown[0].age < 0.01f);
    CHECK_EQ(b.live("geffen", 3000).size(), size_t(1));
    CHECK(b.live("prontera", 3000 + partymarks::kShowMs).empty());  // kShowMs old: gone
    b.add(a, 20000);
    b.hide("Тарас", true);  // the party card's «Не показувати мітки цього гравця»: its marks gone, new ones too
    CHECK(b.hidden("Тарас"));
    CHECK(b.live("prontera", 20000).empty());
    b.add(a, 21000);
    CHECK(b.live("prontera", 21000).empty());
    b.hide("Тарас", false);
    b.add(a, 22000);
    CHECK_EQ(b.live("prontera", 22000).size(), size_t(1));
}

TEST(party_marks_packet_is_the_party_chat) {
    const partymarks::Bytes p = partymarks::packet("Taras : \xBB Here: prontera 150, 180");
    CHECK(p.size() == 4 + 33 + 1);
    CHECK(p[0] == 0x08 && p[1] == 0x01);                     // 0x0108 CZ_REQUEST_CHAT_PARTY
    CHECK(size_t(p[2] | (p[3] << 8)) == p.size());           // its length
    CHECK(p[4] == 'T' && p[12] == 0xBB && p.back() == 0);     // the text, NUL-ended
}

TEST(party_marks_member_menu_items) {
    socialcard::Entry other;
    other.name = "Олена";
    other.online = true;
    using socialcard::Item;
    const auto has = [](const std::vector<Item>& m, Item i) {
        for (Item x : m)
            if (x == i) return true;
        return false;
    };
    // the switch off: no item; on: «Не показувати мітки цього гравця», hidden: «Показувати мітки…»
    CHECK(!has(socialcard::menu(socialcard::Tab::Party, other, false, false), Item::HideMarks));
    CHECK(has(socialcard::menu(socialcard::Tab::Party, other, false, false, false, 1), Item::HideMarks));
    CHECK(has(socialcard::menu(socialcard::Tab::Party, other, false, false, false, 2), Item::ShowMarks));
    socialcard::Entry me = other;
    me.self = true;
    CHECK(!has(socialcard::menu(socialcard::Tab::Party, me, false, false, false, 1), Item::HideMarks));
    CHECK(!has(socialcard::menu(socialcard::Tab::Friends, other, false, false, false, 1), Item::HideMarks));
}

TEST(party_marks_switch_off_by_default_at_once) {
    const Config d = parseConfig("");
    CHECK(!d.partyMarks);
    const Config on = parseConfig("[interface]\nparty_marks = 1\n");
    CHECK(on.partyMarks);
    const LiveUpdate u = liveUpdate(d, on);
    CHECK_EQ(u.applied.size(), size_t(1));
    CHECK(u.next.partyMarks);
    CHECK(appliesNow("interface.party_marks"));
    const settings::IniSetting* row = settings::findSetting("interface.party_marks");
    CHECK(row && row->page == settings::Page::Interface && row->control == settings::Control::Check);
    CHECK(!classicLook(on).partyMarks);
}
