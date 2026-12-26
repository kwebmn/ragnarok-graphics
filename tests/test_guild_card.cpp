// 3.0.11-beta.165 (task 6 of the remaining windows: the guild, Alt+G): the game's guild window (its tabs are UI windows
// 0x3C-0x41) drawn by the driver. 3.0.22-beta.26 (docs/superpowers/plans/2026-11-19-guild-window.md, task 3): rebuilt
// as «Навички» - the tabs' views from the game's guild object, its members' list and the server's packets, the
// window's hit test over RmlUi's boxes
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "core/client_libs.hpp"
#include "core/guild_card.hpp"
#include "core/hotbar_panel.hpp"
#include "core/settings/strings.hpp"
#include "test.hpp"

using namespace uagfx;
namespace gc = uagfx::guildcard;
namespace gs = uagfx::guildskills;

namespace {

gc::Texts texts() {
    gc::Texts t;
    t.none = "немає";
    t.infoSub = "Рівень {1} · {2} з {3} учасників · {4} у грі";
    t.expLine = "Досвід {1} з {2} · {3} % до {4}-го рівня";
    t.master = "Майстер";
    t.average = "Середній рівень";
    t.castles = "Замки";
    t.yourTax = "Ваш податок";
    t.yourTaxValue = "{1} % досвіду · посада «{2}»";
    t.online = "У грі зараз · {1}";
    t.offline = "Не в грі — {1}";
    t.nearMaster = "коли майстер поруч";
    t.warOnly = "на війні гільдій, 1 хв";
    t.count = "{1} з {2}";
    t.colName = "Ім'я";
    t.colJob = "Клас";
    t.colLevel = "Рів.";
    t.colPosition = "Посада";
    t.colGiven = "Внесок";
    t.inGame = "у грі";
    t.away = "не в грі";
    t.givenValue = "{1} досвіду гільдії · {2}-й серед {3}";
    t.whisper = "Написати";
    t.party = "Запросити в групу";
    t.friendly = "У друзі";
    t.leave = "Вийти з гільдії…";
    t.expelAsk = "Вигнати {1}?";
    t.leaveAsk = "Вийти з гільдії «{1}»?";
    t.reasonHint = "Причина — не обов'язково";
    t.expelDo = "Вигнати";
    t.leaveDo = "Вийти";
    t.cancel = "Скасувати";
    t.positionNumber = "Посада {1}";
    t.breakAllyAsk = "Розірвати союз з «{1}»?";
    t.breakEnemyAsk = "Припинити ворожнечу з «{1}»?";
    t.breakAllyDo = "Розірвати";
    t.breakEnemyDo = "Припинити";
    t.relationHint = "Клацніть гільдію — розірвати союз чи ворожнечу";
    t.emblemWord = "Емблема…";
    t.emblemAsk = "Поставити емблему «{1}»?";
    t.emblemDo = "Поставити";
    t.emblemNone = "У теці emblem гри немає картинок BMP";
    t.emblemDir = "Відкрити теку emblem";
    t.emblemSize = "{1}×{2} — потрібно 24×24";
    t.emblemNotBmp = "не картинка BMP";
    t.emblemBig = "завеликий файл";
    t.emblemMore = "Ще {1} — прокрутіть коліщатком";
    t.expel = "Вигнати з гільдії…";
    t.invite = "Запрошення";
    t.expelRight = "Вигнання";
    t.noRights = "без прав";
    t.folded = settings::tr(settings::Lang::Uk, settings::Text::GuildWFolded);
    t.peopleOn = "На посаді {1}";
    const char* groups[4] = {"Замок", "Розвиток гільдії", "Аури майстра", "На війні гільдій"};
    for (int i = 0; i < 4; ++i) t.groups[i] = groups[i];
    t.kinds[0] = "Пасивна";
    t.kinds[1] = "Аура";
    t.kinds[2] = "Активна";
    t.sp = "{1} SP";
    for (int i = 0; i < 14; ++i) t.lines[i] = "line" + std::to_string(i), t.about[i] = "about" + std::to_string(i);
    t.youNear = "{1}, коли майстер поруч";
    t.whereAura = "aura where";
    t.whereWar = "war where";
    t.coolShared = "5 хв, спільна";
    t.ready = "Готово";
    t.wait = "ще {1}";
    t.coolRow = "перезарядка, ще {1}";
    t.levelOf = "рівень {1} з {2}";
    t.raiseTo = "Підняти до {1}";
    t.places = settings::tr(settings::Lang::Uk, settings::Text::GuildWPlaces);
    t.need = "Потрібно: {1}";
    t.points = "Вільних очок навичок: {1}";
    t.memberFoot = "Піднімає майстер гільдії";
    t.skillHints = "Клацніть|двічі";
    t.counter = "{1} з {2}";
    t.whoRaisesText = "Майстер гільдії — очками рівнів гільдії";
    t.padTabs = "Вкладки";
    t.padClose = "Закрити";
    return t;
}

std::vector<gs::Sent> sent() {
    return {{10000, 1, 0, 0, false}, {10004, 10, 0, 0, false}, {10006, 2, 0, 0, true}, {10010, 1, 4, 1, false},
            {10011, 1, 4, 1, true}};
}

gc::Member member(const char* name, int level, bool online, uint32_t character, const char* title = "") {
    gc::Member m;
    m.name = name;
    m.level = level;
    m.online = online;
    m.character = character;
    m.job = "Knight";
    m.title = title;
    return m;
}

guildtabs::Member listed(const char* name, uint32_t character, uint32_t exp, int position) {
    guildtabs::Member x;
    x.name = name;
    x.character = character;
    x.exp = exp;
    x.position = position;
    return x;
}

}  // namespace

// The guild's windows (FUN_004d42d0 0x3C-0x41): where the manager keeps each (+0x170 on, 4 apart)
TEST(guild_card_the_games_windows) {
    CHECK(gc::kWindows == 6 && gc::kFirstAt == 0x170 && gc::kCloseButton == 0x87);
    CHECK(gc::allowed(0, 0) && !gc::allowed(1, 0) && gc::allowed(1, 0x57) && !gc::allowed(5, 0x57));
    CHECK(gc::allowed(5, 0xD7) && gc::isMaster(0xD7) && !gc::isMaster(0x57));
}

TEST(guild_card_castles_in_the_servers_words) {
    CHECK_EQ(gc::castles("None Taken"), 0);
    CHECK_EQ(gc::castles("One Castle"), 1);
    CHECK_EQ(gc::castles("Two Castles"), 2);
    CHECK_EQ(gc::castles("Twenty Three Castles"), 23);
    CHECK_EQ(gc::castles("Total Domination"), 24);
    CHECK_EQ(gc::castles("Prontera"), -1);
}

TEST(guild_card_its_size_and_the_smallest_box_under_the_mouse) {
    gc::Layout L = gc::layout(1920, 1080, 1.0f);
    CHECK_EQ(L.w, 760);
    CHECK(L.h > 690 && L.y + L.h <= 1080 && L.x + L.w <= 1920);  // 3.0.27-beta.7: 697 (17 members' rows)
    L.hits = {{gc::Part::Skill, 10011, panel::Box{10, 100, 400, 38}},
              {gc::Part::Plus, 10011, panel::Box{380, 106, 24, 24}}};
    CHECK(gc::hitTest(L, 390, 110).part == gc::Part::Plus);
    const gc::Hit row = gc::hitTest(L, 50, 110);
    CHECK(row.part == gc::Part::Skill && row.index == 10011);
    CHECK(gc::hitTest(L, 700, 650).part == gc::Part::Body);
    CHECK(gc::hitTest(L, -3, 5).part == gc::Part::None);
    const gc::Layout big = gc::layout(1920, 1080, 1.5f);
    CHECK_EQ(big.w, 1140);
}

TEST(guild_card_skills_view_master_and_member) {
    const gc::Texts t = texts();
    gc::Show sh;
    sh.skill = 10011;
    const std::vector<gs::Row> rows = gs::rows(sent(), 2, true, 192000);
    gc::SkillsView v = gc::skillsView(rows, sh, t, true);
    CHECK_EQ(v.rows.size(), size_t(14));
    CHECK_EQ(v.rows[0].group, std::string("Замок"));
    CHECK(v.rows[1].group.empty());
    CHECK_EQ(v.rows[0].aegis, std::string("gd_approval"));
    const auto row = [&](int id) -> const gc::SkillRowV& {
        return *std::find_if(v.rows.begin(), v.rows.end(), [&](const gc::SkillRowV& r) { return r.id == id; });
    };
    CHECK(row(10008).locked);
    CHECK_EQ(row(10008).info, std::string("Потрібно: Glorious Wounds 1"));
    CHECK_EQ(row(10010).info, std::string("перезарядка, ще 3:12"));  // the four war skills wait together
    CHECK_EQ(row(10006).info, std::string("line6"));
    CHECK_EQ(row(10006).dots.size(), size_t(5));
    CHECK(row(10004).dots.empty() && row(10004).level == "10/10");
    CHECK(row(10011).focus && row(10011).plus);
    CHECK_EQ(v.side.name, std::string("Regeneration"));
    CHECK_EQ(v.side.kind, std::string("Активна · 1 SP · рівень 1 з 3"));
    CHECK_EQ(v.side.levels.size(), size_t(3));
    CHECK(v.side.levels[0].now);
    CHECK(v.side.use && v.side.useOff && !v.side.ready);
    CHECK_EQ(v.side.wait, std::string("ще 3:12"));
    CHECK_EQ(v.side.raiseWord, std::string("Підняти до 2"));
    CHECK_EQ(v.side.needs.size(), size_t(3));
    CHECK(v.side.who.empty() && v.side.you.empty());
    sh.skill = 10006;  // a member: what the aura gives them
    v = gc::skillsView(gs::rows(sent(), 2, false, 0), sh, t, false);
    CHECK_EQ(v.side.you, std::string("+2 STR, коли майстер поруч"));
    CHECK(!v.side.use && !v.side.raise && !v.side.who.empty());
    sh.skill = 12345;  // gone: the first one chosen
    v = gc::skillsView(gs::rows(sent(), 2, false, 0), sh, t, false);
    CHECK(v.rows[0].focus && v.side.id == 10000);
}

TEST(guild_card_info_view) {
    const gc::Texts t = texts();
    gc::Info g;
    g.name = "Bastion";
    g.master = "Kael";
    g.territory = "Two Castles";
    g.level = 23;
    g.most = 76;
    g.average = 81;
    g.exp = 302410000;
    g.nextExp = 464000000;
    const std::vector<gc::Member> ms = {member("Kael", 99, true, 1), member("Mirra", 97, true, 2),
                                        member("Odin", 99, false, 3)};
    guildtabs::Data d;
    d.members = {listed("Kael", 1, 100, 0), listed("Mirra", 2, 50, 3), listed("Odin", 3, 10, 3)};
    d.membersSeen = true;
    d.positions = {{0, "Майстер", true, true, 0}, {3, "Воїн", true, false, 10}};
    d.alliances = {{false, 7, "Nightfall"}, {true, 8, "Red Lotus"}};
    d.alliancesSeen = true;
    d.rightsSeen = true;  // 3.0.27-beta.2: «Ваш податок» once 0x0160 came
    d.subject = "Похід";
    gc::Show sh;
    sh.rights = 0x57;
    sh.me = "Mirra";
    const std::vector<gs::Row> skills = gs::rows(sent(), 0, false, 0);
    const gc::InfoView v = gc::infoView(g, ms, d, skills, sh, t);
    CHECK_EQ(v.sub, std::string("Рівень 23 · 3 з 76 учасників · 2 у грі"));
    CHECK_EQ(v.expLine, std::string("Досвід 302 410 000 з 464 000 000 · 65 % до 24-го рівня"));
    CHECK(std::abs(v.expShare - 0.6517f) < 0.001f);
    CHECK_EQ(v.facts.size(), size_t(4));
    CHECK(v.facts[0].value == "Kael" && v.facts[0].dot);
    CHECK_EQ(v.facts[2].value, std::string("2"));
    CHECK_EQ(v.facts[3].value, std::string("10 % досвіду · посада «Воїн»"));
    CHECK(v.allies.size() == 1 && v.enemies.size() == 1 && v.enemies[0].name == "Red Lotus" && v.enemies[0].id == 8);
    CHECK(!v.canBreak && v.relationHint.empty());  // a member: only seen
    CHECK_EQ(v.subject, std::string("Похід"));
    CHECK_EQ(v.gifts.size(), size_t(3));  // Great Leadership's aura + Battle Orders + Regeneration
    CHECK_EQ(v.gifts[0].what, std::string("+2 STR"));
    CHECK_EQ(v.online.size(), size_t(2));
    CHECK_EQ(v.offline, std::string("Не в грі — 1"));
    sh.rights = 0xD7;  // the master gets no aura
    CHECK_EQ(gc::infoView(g, ms, d, skills, sh, t).gifts.size(), size_t(2));
}

TEST(guild_card_members_in_the_game_first_then_by_position_and_level) {
    const gc::Texts t = texts();
    gc::Info g;
    g.most = 76;
    const std::vector<gc::Member> ms = {member("Zed", 50, false, 1), member("Ann", 90, true, 2),
                                        member("Bob", 95, true, 3), member("Kael", 99, true, 4)};
    guildtabs::Data d;
    d.members = {listed("Zed", 1, 0, 3), listed("Ann", 2, 300, 1), listed("Bob", 3, 100, 3), listed("Kael", 4, 600, 0)};
    d.membersSeen = true;
    d.positions = {{0, "Майстер", true, true, 0}, {1, "Капітан", true, true, 5}, {3, "Воїн", true, false, 10}};
    gc::Show sh;
    std::vector<size_t> o = gc::memberOrder(ms, d, sh);
    CHECK(o.size() == 4 && o[0] == 3 && o[1] == 1 && o[2] == 2 && o[3] == 0);
    sh.sort = gc::Sort::Given;
    o = gc::memberOrder(ms, d, sh);
    CHECK(o[0] == 3 && o[1] == 1 && o[2] == 2);
    sh.sort = gc::Sort::Online;
    sh.search = "a";  // Ann, Kael (the letters small)
    CHECK_EQ(gc::memberOrder(ms, d, sh).size(), size_t(2));
    sh.search = "B";
    CHECK_EQ(gc::memberOrder(ms, d, sh).size(), size_t(1));
    sh.search.clear();
    sh.member = 2;
    gc::MembersView v = gc::membersView(g, ms, d, sh, t, true);
    CHECK_EQ(v.count, std::string("4 з 76"));
    CHECK_EQ(v.rows.size(), size_t(4));
    CHECK_EQ(v.rows[0].given, std::string("60 %"));
    CHECK(v.rows[1].focus && v.card.name == "Ann");
    CHECK_EQ(v.card.given, std::string("30 % досвіду гільдії · 2-й серед 4"));
    CHECK_EQ(v.card.actions.size(), size_t(3));  // who looks unknown (no «me»): no expelling
    CHECK_EQ(gc::membersView(g, ms, d, sh, t, true, 0x5).card.actions.size(), size_t(2));  // what the window can do
    CHECK(v.heads[0].on && v.heads[0].name.find("\xE2\x86\x93") != std::string::npos);
    sh.me = "Ann";  // oneself, not the master: «Вийти з гільдії…» alone
    v = gc::membersView(g, ms, d, sh, t, false);
    CHECK(v.card.actions.size() == 1 && v.card.actions[0].first == int(gc::Act::Leave));
    sh.me.clear();
    CHECK_EQ(gc::membersView(g, ms, d, sh, t, false).card.actions.size(), size_t(3));
    guildtabs::Data none;  // 0x0154 not come yet: the given unknown
    CHECK_EQ(gc::membersView(g, ms, none, sh, t, false).rows[0].given, std::string("\xE2\x80\x94"));
}

TEST(guild_card_positions_fold_the_empty_ones) {
    const gc::Texts t = texts();
    guildtabs::Data d;
    for (int i = 0; i < 20; ++i) d.positions.push_back({i, "Position " + std::to_string(i + 1), i < 2, i == 0, i * 2});
    d.members = {listed("A", 1, 0, 0), listed("B", 2, 0, 1), listed("C", 3, 0, 1)};
    d.membersSeen = true;
    d.rightsSeen = true;
    gc::Show sh;
    sh.position = 1;
    sh.rights = 0xD7;
    const gc::PositionsView v = gc::positionsView(d, sh, t);
    CHECK_EQ(v.rows.size(), size_t(2));
    CHECK_EQ(v.folded, std::string("Ще 18 посад без людей"));
    CHECK(v.rows[1].focus && v.rows[1].people == "2");
    CHECK_EQ(v.sidePeople, std::string("На посаді 2"));
    CHECK(v.canEdit);
    sh.rights = 0x57;
    CHECK(!gc::positionsView(d, sh, t).canEdit);
}

TEST(guild_card_notice_view_and_the_foot) {
    const gc::Texts t = texts();
    guildtabs::Data d;
    d.subject = "Hi";
    gc::Show sh;
    sh.rights = 0xD7;
    gc::NoticeView n = gc::noticeView(d, sh, t, 2, 0);
    CHECK(!n.editing && n.canEdit && n.subject == "Hi" && n.subjectCount == "2 з 60" && n.bodyCount == "0 з 120");
    sh.editing = true;
    sh.subject = "New";
    n = gc::noticeView(d, sh, t, 3, 0);
    CHECK(n.editing && n.subject == "New");
    sh.tab = gc::Tab::Skills;
    gc::FootV f = gc::footOf(sh, t, 2, true);
    CHECK(f.left == "Вільних очок навичок: 2" && f.gold && f.hints.size() == 2 && f.pad.empty());
    sh.pad = true;
    f = gc::footOf(sh, t, 0, false);
    CHECK(f.left == "Піднімає майстер гільдії" && !f.gold && f.hints.empty() && f.pad.size() == 3);
}


namespace {
// A 24 x 24 24-bit BMP as the game's emblems are: magenta all round, a red square in the middle (8..15), bottom up
std::string emblemBmp(int w = 24, int h = 24) {
    const int row = (w * 3 + 3) / 4 * 4;
    std::string b(54 + row * h, '\0');
    auto put32 = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i) b[at + size_t(i)] = char((v >> (8 * i)) & 0xFF);
    };
    b[0] = 'B', b[1] = 'M';
    put32(2, uint32_t(b.size()));
    put32(10, 54);
    put32(14, 40);
    put32(18, uint32_t(w));
    put32(22, uint32_t(h));
    b[26] = 1;
    b[28] = 24;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const bool red = x >= 8 && x < 16 && y >= 8 && y < 16;
            const size_t at = 54 + size_t(y) * size_t(row) + size_t(x) * 3;  // B G R
            b[at] = char(red ? 0 : 255), b[at + 1] = 0, b[at + 2] = char(255);
        }
    return b;
}
}  // namespace

// 3.0.19-beta.1: the guild's emblem from the game's own file (<client>\_tmpEmblem\<server>_<guild>_<emblem>.ebm - the
// packet 0x0152's data as the server sent it: the BMP zlib-packed) - unpacked, its magenta see-through, made twice as
// big pixel for pixel; a plain BMP read as it is; anything else nothing
TEST(guild_card_emblem_from_the_games_file) {
    const std::string bmp = emblemBmp();
    std::vector<unsigned char> packed(bmp.size() + 64);
    unsigned long len = static_cast<unsigned long>(packed.size());
    CHECK_EQ(client_libs::zlibCompress(packed.data(), &len, reinterpret_cast<const unsigned char*>(bmp.data()),
                                      static_cast<unsigned long>(bmp.size())),
             0);
    const std::string ebm(reinterpret_cast<const char*>(packed.data()), len);
    for (const std::string* file : {&ebm, &bmp}) {
        const std::vector<uint32_t> px = guildcard::emblemPixels(*file, 48);
        CHECK_EQ(px.size(), size_t(48 * 48));
        if (px.size() != size_t(48 * 48)) continue;
        CHECK_EQ(px[0] >> 24, 0u);                          // magenta - see-through
        CHECK_EQ(px[size_t(24 * 48 + 24)], 0xFFFF0000u);    // the red middle, opaque
        CHECK_EQ(px[size_t(16 * 48 + 16)], 0xFFFF0000u);    // its corner: 8 * 2
        CHECK_EQ(px[size_t(15 * 48 + 15)] >> 24, 0u);       // just outside it
    }
    CHECK(guildcard::emblemPixels("not an emblem", 48).empty());
    CHECK(guildcard::emblemPixels(ebm, 0).empty());
}

// 3.0.23-beta.15 (a tester's doc: «ги окно огромне и даже конца низа нет не могу попробувати зменшити», «на скрол не
// реагує тіки колесико миши»): the guild window's scale kept within the screen's height (its corner reachable); the
// members' scroll thumb where the list stands, and a press on the bar puts the list there
TEST(guild_card_fits_the_screen_and_its_bar_follows) {
    namespace gc = guildcard;
    const float tall = gc::fitScale(1920, 1080, 2.0f);
    CHECK(tall < 2.0f);
    CHECK(gc::layout(1920, 1080, tall).h <= 1080);
    CHECK(std::fabs(gc::fitScale(3840, 2160, 1.0f) - 1.0f) < 1e-6f);  // fits: as asked
    CHECK(std::fabs(gc::thumbTop(0, 60, 20, 33.0f)) < 1e-4f);
    CHECK(std::fabs(gc::thumbTop(40, 60, 20, 33.0f) - 67.0f) < 1e-3f);  // the last rows: at the bottom
    CHECK_EQ(gc::firstAt(0.0f, 60, 20), 0);
    CHECK_EQ(gc::firstAt(1.0f, 60, 20), 40);
    CHECK_EQ(gc::firstAt(0.5f, 60, 20), 20);
    CHECK_EQ(gc::firstAt(0.5f, 10, 20), 0);  // no scroll
}

// 3.0.27-beta.2 (found 15.12 reading act(): 3.0.22-beta.27 put «У друзі»'s request under «Посада й вигнання…»): each
// action does its own - «У друзі» the friend request, the master's «Посада й вигнання…» the game's members' window and
// no request
TEST(guild_card_each_action_does_its_own) {
    CHECK(gc::doesFor(gc::Act::Whisper) == gc::Does::Whisper);
    CHECK(gc::doesFor(gc::Act::Party) == gc::Does::PartyInvite);
    CHECK(gc::doesFor(gc::Act::Friend) == gc::Does::FriendRequest);
    // 3.0.27-beta.4: asked at the window's foot first (the reason typed), our own packets then - no game window
    CHECK(gc::doesFor(gc::Act::Expel) == gc::Does::AskExpel);
    CHECK(gc::doesFor(gc::Act::Leave) == gc::Does::AskLeave);
}

// 3.0.27-beta.4 (the owner 15.12: «2. да 3. да 4. все у кого есть права» - positions and expelling in our card, «Leave
// the guild…», expelling for every position with the right; «делай на своих пакетах»): the master's position box on
// another's card (not the master's own) - every position but the master's, the member's own marked; «Вигнати з
// гільдії…» for one whose position may expel (the server's guild_expulsion checks the expeller's position, the
// master's too), never on the master's card or one's own; «Вийти з гільдії…» on one's own card, never the master's
// (uAthena's guild_leave would let the master go and leave the guild without one)
TEST(guild_card_member_card_on_own_packets) {
    const gc::Texts t = texts();
    gc::Info g;
    g.most = 76;
    g.master = "Kael";
    const std::vector<gc::Member> ms = {member("Kael", 99, true, 1), member("Mirra", 97, true, 2),
                                        member("Oren", 60, false, 3)};
    guildtabs::Data d;
    d.members = {listed("Kael", 1, 100, 0), listed("Mirra", 2, 50, 1), listed("Oren", 3, 10, 2)};
    d.membersSeen = true;
    d.rightsSeen = true;
    d.positions = {{0, "Майстер", true, true, 0}, {1, "Капітан", true, true, 5}, {2, "Новачок", false, false, 10},
                   {3, "", false, false, 0}};
    gc::Show sh;
    sh.me = "Kael";  // the master on Oren's card: the box, three positions, Oren's own marked; «Вигнати…»
    sh.member = 3;
    gc::MembersView v = gc::membersView(g, ms, d, sh, t, true);
    CHECK(v.card.canPick && !v.card.picking);
    CHECK_EQ(v.card.picks.size(), size_t(3));
    if (v.card.picks.size() == 3) {
        CHECK(v.card.picks[0].id == 1 && v.card.picks[0].name == "Капітан" && !v.card.picks[0].on);
        CHECK_EQ(v.card.picks[0].line, std::string("Запрошення · Вигнання · 5 %"));
        CHECK(v.card.picks[1].on && v.card.picks[1].line == "без прав · 10 %");
        CHECK(v.card.picks[2].id == 3 && v.card.picks[2].name == "Посада 4");
    }
    std::vector<int> acts;
    for (const auto& a : v.card.actions) acts.push_back(a.first);
    CHECK(acts == (std::vector<int>{int(gc::Act::Expel)}));  // 3.0.27-beta.6: Oren not in the game
    sh.picking = true;
    CHECK(gc::membersView(g, ms, d, sh, t, true).card.picking);
    sh.hover = gc::Hit{gc::Part::Pick, 2};
    v = gc::membersView(g, ms, d, sh, t, true);
    CHECK(v.card.picks.size() == 3 && v.card.picks[1].hot && !v.card.picks[0].hot);
    sh.hover = gc::Hit{gc::Part::PickBox, 0};
    CHECK(gc::membersView(g, ms, d, sh, t, true).card.pickHot);
    sh.hover = gc::Hit{};
    sh.picking = false;
    sh.member = 1;  // the master's own card: no box, no expelling, no leaving
    v = gc::membersView(g, ms, d, sh, t, true);
    CHECK(!v.card.canPick && v.card.actions.empty());
    sh.me = "Mirra";  // Капітан (invite, expel) on Oren's card: «Вигнати…», no box
    sh.member = 3;
    v = gc::membersView(g, ms, d, sh, t, false);
    CHECK(!v.card.canPick && !v.card.actions.empty() && v.card.actions.back().first == int(gc::Act::Expel));
    sh.member = 1;  // on the master's: no «Вигнати…»
    v = gc::membersView(g, ms, d, sh, t, false);
    CHECK(!v.card.actions.empty() && v.card.actions.back().first == int(gc::Act::Friend));
    sh.member = 2;  // her own: «Вийти з гільдії…» alone
    v = gc::membersView(g, ms, d, sh, t, false);
    CHECK(v.card.actions.size() == 1 && v.card.actions[0].first == int(gc::Act::Leave) &&
          v.card.actions[0].second == "Вийти з гільдії…");
    sh.me = "Oren";  // Новачок (no rights) on Mirra's card: no «Вигнати…»
    v = gc::membersView(g, ms, d, sh, t, false);
    CHECK(!v.card.actions.empty() && v.card.actions.back().first == int(gc::Act::Friend));
    sh.me = "Mirra";  // the rights not known yet (no 0x0160): no «Вигнати…» (3.0.27-beta.6: Oren away - nothing)
    sh.member = 3;
    d.rightsSeen = false;
    v = gc::membersView(g, ms, d, sh, t, false);
    CHECK(v.card.actions.empty());
}

// The asking line at the window's foot (the mock-up's fig. 3 on /docs/guild/): «Вигнати Oren?», the reason typed, the
// red «Вигнати» and «Скасувати»; «Вийти з гільдії «Grona»?» for one's leaving; one gone from the list meanwhile
// (expelled by another) - nothing asked
TEST(guild_card_asks_at_the_foot) {
    const gc::Texts t = texts();
    gc::Info g;
    g.name = "Grona";
    const std::vector<gc::Member> ms = {member("Kael", 99, true, 1), member("Oren", 60, false, 3)};
    gc::Show sh;
    CHECK(!gc::askOf(g, ms, guildtabs::Data{}, sh, t).shown);
    sh.ask = gc::Ask::Expel;
    sh.asked = 3;
    gc::AskV a = gc::askOf(g, ms, guildtabs::Data{}, sh, t);
    CHECK(a.shown && a.title == "Вигнати Oren?" && a.reason.empty() && a.placeholder == "Причина — не обов'язково");
    CHECK(a.yes == "Вигнати" && a.no == "Скасувати");
    sh.reason = "spam";
    sh.hover = gc::Hit{gc::Part::AskYes, 0};
    a = gc::askOf(g, ms, guildtabs::Data{}, sh, t);
    CHECK(a.reason == "spam" && a.yesHot && !a.noHot);
    sh.asked = 9;
    CHECK(!gc::askOf(g, ms, guildtabs::Data{}, sh, t).shown);
    sh.ask = gc::Ask::Leave;
    sh.asked = 1;
    a = gc::askOf(g, ms, guildtabs::Data{}, sh, t);
    CHECK(a.shown && a.title == "Вийти з гільдії «Grona»?" && a.yes == "Вийти");
}

// 3.0.27-beta.2 (seen on TestHD 15.12: «— без прав · 0 %» and «Ваш податок 0 %» until «Посади» was opened - the
// server's 0x0160 comes only then; the guild's real 5 %, invite and expel): a position's rights and tax unknown until
// 0x0160 - none shown instead of «без прав · 0 %»
TEST(guild_card_rights_and_tax_unknown_until_the_server_says) {
    const gc::Texts t = texts();
    gc::Info g;
    g.most = 76;
    g.master = "Kael";
    const std::vector<gc::Member> ms = {member("Kael", 99, true, 1), member("Mirra", 97, true, 2)};
    guildtabs::Data d;
    d.members = {listed("Kael", 1, 100, 0), listed("Mirra", 2, 50, 3)};
    d.membersSeen = true;
    d.positions = {{0, "Майстер", false, false, 0}, {3, "Воїн", false, false, 0}};  // 0x0166's names alone
    gc::Show sh;
    sh.rights = 0x57;
    sh.me = "Mirra";
    sh.member = 2;
    const std::vector<gs::Row> skills = gs::rows(sent(), 0, false, 0);
    sh.me = "Mirra";
    gc::InfoView v = gc::infoView(g, ms, d, skills, sh, t);
    CHECK_EQ(v.facts.size(), size_t(3));  // no «Ваш податок» yet
    sh.me.clear();
    gc::MembersView mv = gc::membersView(g, ms, d, sh, t, false);
    CHECK_EQ(mv.card.position, std::string("Воїн"));
    gc::PositionsView pv = gc::positionsView(d, sh, t);
    CHECK(pv.rows.size() == 2 && pv.rows[1].tax == "\xE2\x80\x94" && pv.rows[1].rights.empty());
    CHECK(pv.sideTax == "\xE2\x80\x94" && pv.sideRights == "\xE2\x80\x94" && pv.noRights == "\xE2\x80\x94");
    d.rightsSeen = true;  // 0x0160 came
    d.positions = {{0, "Майстер", true, true, 50}, {3, "Воїн", true, true, 5}};
    sh.me = "Mirra";
    v = gc::infoView(g, ms, d, skills, sh, t);
    CHECK(v.facts.size() == 4 && v.facts[3].value == "5 % досвіду · посада «Воїн»");
    sh.me.clear();
    mv = gc::membersView(g, ms, d, sh, t, false);
    CHECK_EQ(mv.card.position, std::string("Воїн — Запрошення · Вигнання · 5 %"));
    pv = gc::positionsView(d, sh, t);
    CHECK(pv.rows[1].tax == "5 %" && pv.rows[1].rights.size() == 2);
}

// 3.0.27-beta.2 (Plague.Corp 15.12: two positions with no name, 45 people on them - TestHD's: an empty «Посада»
// column, «посада «»»): a position with no name shows its number as the game counts them («Посада 20» for the 19th)
TEST(guild_card_a_position_without_a_name_shows_its_number) {
    gc::Texts t = texts();
    t.positionNumber = "Посада {1}";
    gc::Info g;
    g.most = 76;
    const std::vector<gc::Member> ms = {member("Kael", 99, true, 1), member("Mirra", 97, true, 2)};
    guildtabs::Data d;
    d.members = {listed("Kael", 1, 100, 0), listed("Mirra", 2, 50, 19)};
    d.membersSeen = true;
    d.rightsSeen = true;
    d.positions = {{0, "Майстер", true, true, 50}, {19, "  ", true, true, 5}};
    gc::Show sh;
    sh.rights = 0x57;
    sh.member = 2;
    gc::MembersView mv = gc::membersView(g, ms, d, sh, t, false);
    CHECK(mv.rows.size() == 2 && mv.rows[1].position == "Посада 20");
    CHECK_EQ(mv.card.position, std::string("Посада 20 — Запрошення · Вигнання · 5 %"));
    sh.me = "Mirra";
    const gc::InfoView v = gc::infoView(g, ms, d, gs::rows(sent(), 0, false, 0), sh, t);
    CHECK(v.facts.size() == 4 && v.facts[3].value == "5 % досвіду · посада «Посада 20»");
    sh.position = 19;
    const gc::PositionsView pv = gc::positionsView(d, sh, t);
    CHECK(pv.rows.size() == 2 && pv.rows[1].name == "Посада 20" && pv.sideName == "Посада 20");
}

// 3.0.27-beta.2 (the server writes «dummy» for every expelled one's account - uAthena int_guild.c): no «Рахунок:
// dummy»; no reason given - a dash
TEST(guild_card_expelled_without_the_servers_dummy_account) {
    const gc::Texts t = texts();
    guildtabs::Data d;
    d.expelled = {{"Zorg", "dummy", ""}, {"Mosh", "acc7", "spam"}};
    gc::Show sh;
    gc::ExpelledView v = gc::expelledView(d, sh, t);
    CHECK(v.sideName == "Zorg" && v.sideAccount.empty() && v.sideReason == "\xE2\x80\x94");
    CHECK_EQ(v.rows[0].reason, std::string("\xE2\x80\x94"));
    sh.expelled = 1;
    v = gc::expelledView(d, sh, t);
    CHECK(v.sideAccount == "acc7" && v.sideReason == "spam");
}


// 3.0.27-beta.2 (seen on TestHD 15.12 in English, the window at 0.87: «Active · 1 SP · +5 STR, INT and DEX to
// guildmates for 1 r» - Battle Orders' line cut by its row; «Active · 1 SP · guildmates' HP and SP faster for 1 min»,
// 54 letters, the longest seen whole): every skill's row line, its kind before it, 54 letters at most in each language
TEST(guild_card_skill_lines_short_enough_for_their_rows) {
    using settings::Text;
    std::vector<gs::Sent> all;  // every skill learned: no row locked, none cooling
    for (int id = 10000; id <= 10014; ++id) all.push_back({id, 10, id >= 10010 ? 4 : 0, id >= 10010 ? 1 : 0, false});
    for (settings::Lang l : {settings::Lang::En, settings::Lang::Uk, settings::Lang::Ru}) {
        gc::Texts t = texts();
        t.kinds[0] = settings::tr(l, Text::GuildWPassive);
        t.kinds[1] = settings::tr(l, Text::GuildWAura);
        t.kinds[2] = settings::tr(l, Text::GuildWActive);
        t.sp = settings::tr(l, Text::GuildWSp);
        for (int i = 0; i < 14; ++i) t.lines[i] = settings::tr(l, Text(int(Text::GuildWLine0) + i));
        const gc::SkillsView v = gc::skillsView(gs::rows(all, 0, true, 0), gc::Show{}, t, true);
        CHECK_EQ(v.rows.size(), size_t(14));
        for (const gc::SkillRowV& r : v.rows) {
            const std::string line = r.kind + " \xC2\xB7 " + r.info;
            size_t letters = 0;
            for (unsigned char c : line) letters += (c & 0xC0) != 0x80 ? 1 : 0;
            if (letters > 54) std::printf("  %s: «%s» %zu letters\n", settings::langToken(l), line.c_str(), letters);
            CHECK(!r.locked && letters <= 54);
        }
    }
}

// 3.0.27-beta.4 (the owner 15.12: «делай на своих пакетах, чтобы не зависить от старого интерфейса»): the master's
// position editor on «Посади» instead of the game's own window - the name typed (its letters counted against the
// server's 23), the two rights as pills (the master's own position keeps its rights: the server checks the master's
// expelling by it too), the tax 0-50 by - / + or typed; nobody else edits
TEST(guild_card_the_masters_position_editor) {
    const gc::Texts t = texts();
    guildtabs::Data d;
    d.positions = {{0, "Майстер", true, true, 0}, {3, "Воїн", true, false, 10}};
    d.rightsSeen = true;
    gc::Show sh;
    sh.rights = 0xD7;
    sh.position = 3;
    gc::PositionsView v = gc::positionsView(d, sh, t);
    CHECK(!v.editing && v.canEdit);
    sh.pos = gc::PositionEdit{3, "Warden", true, false, 12, 0};
    v = gc::positionsView(d, sh, t, 6);
    CHECK(v.editing && !v.rightsFixed && v.invite && !v.expel);
    CHECK(v.editName == "Warden" && v.editTax == "12 %" && v.field == 0);
    CHECK_EQ(v.nameCount, std::string("6 з 23"));
    sh.hover = gc::Hit{gc::Part::Toggle, 1};
    CHECK(gc::positionsView(d, sh, t).expelHot);
    sh.hover = gc::Hit{gc::Part::Step, 0};  // «–» (0), «+» (1)
    v = gc::positionsView(d, sh, t);
    CHECK(v.minusHot && !v.plusHot);
    sh.hover = gc::Hit{gc::Part::Save, 0};
    CHECK(gc::positionsView(d, sh, t).saveHot);
    sh.hover = gc::Hit{};
    sh.pos.id = 0;  // the master's own: its rights stay
    CHECK(gc::positionsView(d, sh, t).rightsFixed);
    sh.rights = 0x57;  // a member: no editor
    CHECK(!gc::positionsView(d, sh, t).editing);
    CHECK(gc::taxBy(49, 1) == 50 && gc::taxBy(50, 1) == 50 && gc::taxBy(0, -1) == 0 && gc::taxBy(12, -1) == 11);
    CHECK(gc::taxTyped(0, 5) == 5 && gc::taxTyped(5, 0) == 50 && gc::taxTyped(5, 1) == 5 && gc::taxTyped(1, 2) == 12);
    sh.rights = 0xD7;  // the chosen position: the one asked for if shown, the first shown otherwise
    CHECK_EQ(gc::chosenPosition(d, sh), 3);
    sh.position = 7;
    CHECK_EQ(gc::chosenPosition(d, sh), 0);
    d.rightsSeen = false;  // the rights not known yet: no «Змінити» (the master's would be sent without them)
    CHECK(!gc::positionsView(d, sh, t).canEdit);
}

// The positions without people folded («Ще 18 посад без людей») unfold by a press - the master reaches every one of
// the server's 20; all twenty fit the tab's area (rows 28 high at scale 1)
TEST(guild_card_positions_unfold_by_a_press) {
    const gc::Texts t = texts();
    guildtabs::Data d;
    for (int i = 0; i < 20; ++i) d.positions.push_back({i, "Position " + std::to_string(i + 1), i < 2, i == 0, i * 2});
    d.members = {listed("A", 1, 0, 0), listed("B", 2, 0, 1)};
    d.membersSeen = true;
    gc::Show sh;
    sh.hover = gc::Hit{gc::Part::Unfold, 0};
    gc::PositionsView v = gc::positionsView(d, sh, t);
    CHECK(v.rows.size() == 2 && v.foldHot);
    sh.unfolded = true;
    v = gc::positionsView(d, sh, t);
    CHECK(v.rows.size() == 20 && v.folded.empty());
}

// 3.0.27-beta.4 (the owner 15.12: «5. все делать» - the alliance's break by our own packet): the master's allies and
// enemies on «Інформація» pressable (a hint under them), asked at the foot - «Розірвати союз з «Nightfall»?» with no
// reason field (0x0183 takes none); a member only sees them
TEST(guild_card_the_master_ends_an_alliance) {
    const gc::Texts t = texts();
    gc::Info g;
    g.name = "Bastion";
    const std::vector<gc::Member> ms = {member("Kael", 99, true, 1)};
    guildtabs::Data d;
    d.alliances = {{false, 7, "Nightfall"}, {true, 8, "Red Lotus"}};
    d.alliancesSeen = true;
    gc::Show sh;
    sh.rights = 0xD7;
    sh.hover = gc::Hit{gc::Part::Enemy, 8};
    const gc::InfoView v = gc::infoView(g, ms, d, gs::rows(sent(), 0, true, 0), sh, t);
    CHECK(v.canBreak && v.relationHint == t.relationHint);
    CHECK(v.allies.size() == 1 && v.allies[0].id == 7 && !v.allies[0].hot);
    CHECK(v.enemies.size() == 1 && v.enemies[0].hot);
    sh.hover = gc::Hit{};
    sh.ask = gc::Ask::Ally;
    sh.asked = 7;
    gc::AskV a = gc::askOf(g, ms, d, sh, t);
    CHECK(a.shown && !a.field && a.title == "Розірвати союз з «Nightfall»?" && a.yes == "Розірвати");
    sh.ask = gc::Ask::Enemy;
    sh.asked = 8;
    a = gc::askOf(g, ms, d, sh, t);
    CHECK(a.shown && a.title == "Припинити ворожнечу з «Red Lotus»?" && a.yes == "Припинити");
    sh.asked = 7;  // 7 an ally, not an enemy: nothing asked
    CHECK(!gc::askOf(g, ms, d, sh, t).shown);
    sh.ask = gc::Ask::Expel;
    sh.asked = 1;
    CHECK(gc::askOf(g, ms, d, sh, t).field);  // the expelling's reason typed
}

// 3.0.27-beta.4 (the owner 15.12: «5. все делать»): the master's «Емблема…» on «Інформація» lists the pictures of the
// game's emblem folder - each with its size; only 24 x 24 ones within the server's 2000 packed bytes pressable (the
// game's own check and intif_guild_emblem's); a press asks at the foot; an empty folder said so; a member has none
TEST(guild_card_the_masters_emblem_from_the_folder) {
    const gc::Texts t = texts();
    gc::Info g;
    g.name = "Bastion";
    const std::vector<gc::Member> ms = {member("Kael", 99, true, 1)};
    guildtabs::Data d;
    const std::vector<gs::Row> skills = gs::rows(sent(), 0, true, 0);
    std::string noisy = emblemBmp();
    uint32_t x = 2463534242u;
    for (int i = 0; i < 2600; ++i) {
        x ^= x << 13, x ^= x >> 17, x ^= x << 5;
        noisy += char(x & 0xFF);
    }
    const std::vector<gc::EmblemFile> files = {gc::emblemFile("lion.bmp", emblemBmp()),
                                               gc::emblemFile("big.bmp", emblemBmp(32, 32)),
                                               gc::emblemFile("notes.bmp", "hello"),
                                               gc::emblemFile("noisy.bmp", noisy)};
    CHECK(files[0].fits() && !files[1].fits() && !files[2].fits() && !files[3].fits());
    CHECK(files[1].width == 32 && files[1].height == 32 && files[2].width == 0 && files[3].width == 24);
    gc::Show sh;
    sh.rights = 0xD7;
    gc::InfoView v = gc::infoView(g, ms, d, skills, sh, t, files);
    CHECK(v.canEmblem && v.emblemWord == t.emblemWord && !v.picking && v.emblems.empty());
    sh.emblems = true;
    sh.hover = gc::Hit{gc::Part::EmblemFile, 0};
    v = gc::infoView(g, ms, d, skills, sh, t, files);
    CHECK(v.picking && v.emblems.size() == 4 && v.emblemDir == t.emblemDir && v.emblemNone.empty());
    if (v.emblems.size() == 4) {
        CHECK(v.emblems[0].fits && v.emblems[0].hot && v.emblems[0].name == "lion.bmp");
        CHECK_EQ(v.emblems[0].line, std::string("24×24"));
        CHECK(!v.emblems[1].fits && !v.emblems[1].hot);
        CHECK_EQ(v.emblems[1].line, std::string("32×32 — потрібно 24×24"));
        CHECK_EQ(v.emblems[2].line, std::string("не картинка BMP"));
        CHECK_EQ(v.emblems[3].line, std::string("завеликий файл"));
    }
    gc::EmblemFile huge;  // past 64 KB, not read (win guildcard readEmblems): too big
    huge.name = "huge.bmp";
    huge.width = huge.height = -1;
    v = gc::infoView(g, ms, d, skills, sh, t, {huge});
    CHECK(v.emblems.size() == 1 && !v.emblems[0].fits && v.emblems[0].line == "завеликий файл");
    // a long folder: kEmblemRows at a time from the wheel's first; the rest below said, with the wheel
    std::vector<gc::EmblemFile> many(gc::kEmblemRows + 3, files[0]);
    v = gc::infoView(g, ms, d, skills, sh, t, many);
    CHECK(v.emblems.size() == size_t(gc::kEmblemRows) && v.emblems[0].id == 0);
    CHECK_EQ(v.emblemMore, std::string("Ще 3 — прокрутіть коліщатком"));
    sh.first[int(gc::Tab::Info)] = 99;  // past the end: the last rows
    v = gc::infoView(g, ms, d, skills, sh, t, many);
    CHECK(v.emblems.size() == size_t(gc::kEmblemRows) && v.emblems[0].id == 3 && v.emblemMore.empty());
    sh.first[int(gc::Tab::Info)] = 0;
    v = gc::infoView(g, ms, d, skills, sh, t, {});  // an empty folder: said so
    CHECK(v.picking && v.emblems.empty() && v.emblemNone == t.emblemNone);
    sh.ask = gc::Ask::Emblem;
    sh.asked = 0;
    gc::AskV a = gc::askOf(g, ms, d, sh, t, files);
    CHECK(a.shown && !a.field && a.title == "Поставити емблему «lion.bmp»?" && a.yes == "Поставити");
    sh.asked = 1;  // not 24 x 24: nothing asked
    CHECK(!gc::askOf(g, ms, d, sh, t, files).shown);
    sh.asked = 9;
    CHECK(!gc::askOf(g, ms, d, sh, t, files).shown);
    gc::Show member;
    member.rights = 0x57;
    member.emblems = true;
    v = gc::infoView(g, ms, d, skills, member, t, files);
    CHECK(!v.canEmblem && !v.picking && v.emblems.empty());
}

// 3.0.27-beta.6 (the laptop 15.12, the owner's «ок»: «Написати», «Запросити в групу» on the card of one not in the
// game): a member not in the game - no whisper, no party, no friend (the server answers each «not online»); the
// expelling and the position box stay (both work with the member away)
TEST(guild_card_member_away_has_no_whisper_party_friend) {
    const gc::Texts t = texts();
    gc::Info g;
    g.most = 76;
    g.master = "Kael";
    const std::vector<gc::Member> ms = {member("Kael", 99, true, 1), member("Mirra", 97, true, 2),
                                        member("Oren", 60, false, 3)};
    guildtabs::Data d;
    d.members = {listed("Kael", 1, 100, 0), listed("Mirra", 2, 50, 1), listed("Oren", 3, 10, 2)};
    d.membersSeen = true;
    d.rightsSeen = true;
    d.positions = {{0, "Майстер", true, true, 0}, {1, "Капітан", true, true, 5}, {2, "Новачок", false, false, 10}};
    gc::Show sh;
    sh.me = "Kael";
    const auto actsOf = [&](int member) {
        sh.member = member;
        std::vector<int> acts;
        for (const auto& a : gc::membersView(g, ms, d, sh, t, true).card.actions) acts.push_back(a.first);
        return acts;
    };
    CHECK(actsOf(3) == (std::vector<int>{int(gc::Act::Expel)}));  // Oren away: «Вигнати…» alone
    CHECK(actsOf(2) == (std::vector<int>{int(gc::Act::Whisper), int(gc::Act::Party), int(gc::Act::Friend),
                                         int(gc::Act::Expel)}));  // Mirra in the game: all four
    sh.member = 3;
    CHECK(gc::membersView(g, ms, d, sh, t, true).card.canPick);  // the box stays
    sh.me = "Oren";  // one's own card, away (seen from a list kept): «Вийти з гільдії…» still
    sh.member = 3;
    const gc::MembersView own = gc::membersView(g, ms, d, sh, t, false);
    CHECK(own.card.actions.size() == 1 && own.card.actions[0].first == int(gc::Act::Leave));
}

// 3.0.27-beta.6 (the laptop 15.12, 1920 x 1080 at 125 %: the window 975 px tall stood on the screen's bottom edge): a
// window too tall to stand 12 % from the top stands in the middle - as much room under it as over it; one that fits
// keeps its place
TEST(guild_card_tall_window_stands_in_the_middle) {
    const gc::Layout big = gc::layout(1920, 1080, 1.4f);  // 3.0.27-beta.7: lower now - at 125 % it fits 12 % down
    CHECK(big.h > 950);
    CHECK(big.y > 0);
    CHECK(std::abs((1080 - (big.y + big.h)) - big.y) <= 1);  // the room under it as over it
    const gc::Layout fits = gc::layout(1920, 1080, 1.0f);
    CHECK_EQ(fits.y, int(1080 * 0.12f));  // as before
    const gc::Layout most = gc::layout(1366, 768, gc::fitScale(1366, 768, 1.0f));
    CHECK(most.y >= 0 && most.y + most.h <= 768);
    CHECK(std::abs((768 - (most.y + most.h)) - most.y) <= 1);
}

// 3.0.27-beta.7 (the laptop 15.12: at 125 % the window, 52..1022 of 1080, covered the bar's F5-F9; the owner's «делай»
// 16.12 to 17 members' rows instead of 20): on a 1920x1080 screen the window ends over the bar's glass
TEST(guild_card_window_leaves_the_hotbar_free) {
    for (const float s : {1.0f, 1.25f}) {
        const gc::Layout L = gc::layout(1920, 1080, gc::fitScale(1920, 1080, s));
        const hotbar::Layout bar = hotbar::layout(hotbar::Mode::Normal, 960, 1080 - int(8 * s), s);
        const int glassTop = bar.y + int(bar.glass.y);
        std::printf("  scale %.2f: the window %d..%d, the bar's glass from %d\n", double(s), L.y, L.y + L.h, glassTop);
        CHECK(L.y + L.h <= glassTop);
    }
    CHECK_EQ(gc::kMemberRows, 17);
}
