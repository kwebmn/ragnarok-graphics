// 3.0.11-beta.220 (the owner «1-3 делай»: the guild's tabs 2-5 in the new look): the positions (0x0166 names, 0x0160
// rights and tax), the guild's skills (0x0162: the points, each skill's level and whether it can rise), the expelled
// (0x0163: name, account, reason) and the notice (0x016f: subject, body) read from the server's packets
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "core/client_libs.hpp"
#include "core/guild_tabs.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

void w16(std::vector<uint8_t>& p, size_t at, int v) {
    p[at] = uint8_t(v);
    p[at + 1] = uint8_t(v >> 8);
}
void w32(std::vector<uint8_t>& p, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i) p[at + size_t(i)] = uint8_t(v >> (8 * i));
}
void text(std::vector<uint8_t>& p, size_t at, const char* t) { std::memcpy(p.data() + at, t, std::strlen(t)); }

}  // namespace

TEST(guild_tabs_positions_from_both_packets) {
    std::vector<uint8_t> names(4 + 2 * 28, 0);
    w16(names, 0, 0x166);
    w16(names, 2, int(names.size()));
    w32(names, 4, 0);
    text(names, 8, "Master");
    w32(names, 32, 1);
    text(names, 36, "Officer");
    std::vector<uint8_t> infos(4 + 2 * 16, 0);
    w16(infos, 0, 0x160);
    w16(infos, 2, int(infos.size()));
    w32(infos, 4, 0);
    w32(infos, 8, 0x11);  // invite + expel
    w32(infos, 16, 10);   // tax
    w32(infos, 20, 1);
    w32(infos, 24, 0x01);
    w32(infos, 32, 0);
    guildtabs::Data d;
    CHECK(guildtabs::read(d, names.data(), names.size()));
    CHECK(guildtabs::read(d, infos.data(), infos.size()));
    CHECK_EQ(d.positions.size(), size_t(2));
    if (d.positions.size() == 2) {
        CHECK(d.positions[0].name == "Master" && d.positions[0].invite && d.positions[0].expel &&
              d.positions[0].tax == 10);
        CHECK(d.positions[1].name == "Officer" && d.positions[1].invite && !d.positions[1].expel &&
              d.positions[1].tax == 0);
    }
}

TEST(guild_tabs_skills_expelled_notice) {
    std::vector<uint8_t> sk(6 + 2 * 37, 0);
    w16(sk, 0, 0x162);
    w16(sk, 2, int(sk.size()));
    w16(sk, 4, 3);  // points
    w16(sk, 6, 10000);
    w16(sk, 6 + 6, 1);
    sk[6 + 36] = 0;
    w16(sk, 43, 10004);
    w16(sk, 43 + 6, 2);
    sk[43 + 36] = 1;
    guildtabs::Data d;
    CHECK(guildtabs::read(d, sk.data(), sk.size()));
    CHECK_EQ(d.points, 3);
    CHECK_EQ(d.skills.size(), size_t(2));
    if (d.skills.size() == 2) {
        CHECK(d.skills[0].id == 10000 && d.skills[0].lv == 1 && !d.skills[0].up);
        CHECK(d.skills[1].id == 10004 && d.skills[1].lv == 2 && d.skills[1].up);
    }
    CHECK_EQ(guildtabs::skillName(10004), std::string("Guild Extension"));
    CHECK_EQ(guildtabs::skillName(10014), std::string("Permanent Development"));
    CHECK(guildtabs::skillName(9999).empty());
    std::vector<uint8_t> ex(4 + 88, 0);
    w16(ex, 0, 0x163);
    w16(ex, 2, int(ex.size()));
    text(ex, 4, "Bob");
    text(ex, 28, "bob01");
    text(ex, 52, "spam");
    CHECK(guildtabs::read(d, ex.data(), ex.size()));
    CHECK(d.expelled.size() == 1 && d.expelled[0].name == "Bob" && d.expelled[0].account == "bob01" &&
          d.expelled[0].reason == "spam");
    std::vector<uint8_t> no(182, 0);
    w16(no, 0, 0x16f);
    text(no, 2, "Siege tonight");
    text(no, 62, "Meet at Prontera 20:00");
    CHECK(guildtabs::read(d, no.data(), no.size()));
    CHECK(d.subject == "Siege tonight" && d.body == "Meet at Prontera 20:00");
    std::vector<uint8_t> other(10, 0);
    w16(other, 0, 0x99);
    CHECK(!guildtabs::read(d, other.data(), other.size()));
}

// 3.0.22-beta.26 (docs/superpowers/plans/2026-11-19-guild-window.md, task 2): a skill's kind, SP and range (0x0162),
// the alliances (0x014c: opposition 0 an ally, 1 an enemy) and the members as the server lists them (0x0154, 104 bytes
// each: the class, level, the experience given, online, the position)
TEST(guild_tabs_skill_kind_alliances_and_members) {
    std::vector<uint8_t> sk(6 + 37, 0);
    w16(sk, 0, 0x162);
    w16(sk, 2, int(sk.size()));
    w16(sk, 4, 2);
    w16(sk, 6, 10011);
    w16(sk, 8, 4);   // inf: self
    w16(sk, 12, 1);  // level
    w16(sk, 14, 1);  // sp
    w16(sk, 16, 15);
    text(sk, 18, "Regeneration");
    sk[42] = 1;
    guildtabs::Data d;
    CHECK(guildtabs::read(d, sk.data(), sk.size()));
    CHECK_EQ(d.skills.size(), size_t(1));
    if (!d.skills.empty()) {
        CHECK_EQ(d.skills[0].inf, 4);
        CHECK_EQ(d.skills[0].sp, 1);
        CHECK_EQ(d.skills[0].range, 15);
        CHECK(d.skills[0].up);
    }
    std::vector<uint8_t> al(4 + 3 * 32, 0);
    w16(al, 0, 0x14c);
    w16(al, 2, int(al.size()));
    w32(al, 4, 0);
    w32(al, 8, 77);
    text(al, 12, "Nightfall");
    w32(al, 36, 1);
    w32(al, 40, 78);
    text(al, 44, "Red Lotus");
    w32(al, 68, 0);
    w32(al, 72, 79);
    text(al, 76, "Iron Wolves");
    CHECK(guildtabs::read(d, al.data(), al.size()));
    CHECK_EQ(d.alliances.size(), size_t(3));
    CHECK(d.alliancesSeen);
    if (d.alliances.size() == 3) {
        CHECK(!d.alliances[0].enemy && d.alliances[0].guild == 77 && d.alliances[0].name == "Nightfall");
        CHECK(d.alliances[1].enemy && d.alliances[1].name == "Red Lotus");
    }
    std::vector<uint8_t> none(4, 0);  // a guild without alliances: an empty list, still seen
    w16(none, 0, 0x14c);
    w16(none, 2, 4);
    CHECK(guildtabs::read(d, none.data(), none.size()));
    CHECK(d.alliances.empty() && d.alliancesSeen);
    std::vector<uint8_t> ms(4 + 2 * 104, 0);
    w16(ms, 0, 0x154);
    w16(ms, 2, int(ms.size()));
    w32(ms, 4, 2000001);  // account
    w32(ms, 8, 150001);   // character
    w16(ms, 18, 4008);    // Lord Knight
    w16(ms, 20, 99);
    w32(ms, 22, 4294967295u);  // the server's counter at its end
    w32(ms, 26, 1);            // online
    w32(ms, 30, 0);            // position 0: the master's
    text(ms, 84, "Kael");
    w32(ms, 108, 2000002);
    w32(ms, 112, 150002);
    w16(ms, 122, 18);
    w16(ms, 124, 71);
    w32(ms, 126, 1200);
    w32(ms, 130, 0);
    w32(ms, 134, 3);
    text(ms, 188, "Zlata");
    CHECK(guildtabs::read(d, ms.data(), ms.size()));
    CHECK(d.membersSeen);
    CHECK_EQ(d.members.size(), size_t(2));
    if (d.members.size() == 2) {
        CHECK(d.members[0].account == 2000001 && d.members[0].character == 150001);
        CHECK(d.members[0].job == 4008 && d.members[0].level == 99 && d.members[0].online);
        CHECK_EQ(d.members[0].exp, 4294967295u);
        CHECK_EQ(d.members[0].position, 0);
        CHECK_EQ(d.members[0].name, std::string("Kael"));
        CHECK(!d.members[1].online && d.members[1].position == 3 && d.members[1].exp == 1200u);
    }
}

// 3.0.27-beta.2: the positions' rights and tax known once 0x0160 came (0x0166 names them alone); the card asks for
// them itself - the packet 0x014f, its kind 2 (what the game's «Посади» asks: uAthena clif_parse_GuildRequestInfo)
TEST(guild_tabs_rights_known_once_0x0160_came) {
    guildtabs::Data d;
    std::vector<uint8_t> names(4 + 28, 0);
    names[0] = 0x66, names[1] = 0x01, names[2] = uint8_t(names.size());
    names[4 + 0] = 19;
    names[4 + 4] = 'X';
    CHECK(guildtabs::read(d, names.data(), names.size()));
    CHECK(!d.rightsSeen);
    std::vector<uint8_t> info(4 + 16, 0);
    info[0] = 0x60, info[1] = 0x01, info[2] = uint8_t(info.size());
    info[4] = 19, info[8] = 0x11, info[16] = 5;
    CHECK(guildtabs::read(d, info.data(), info.size()));
    CHECK(d.rightsSeen);
    CHECK(d.positions.size() == 1 && d.positions[0].invite && d.positions[0].expel && d.positions[0].tax == 5);
    const std::vector<uint8_t> ask = guildtabs::rightsAsk();
    CHECK(ask == std::vector<uint8_t>({0x4F, 0x01, 0x02, 0x00, 0x00, 0x00}));
}

// 3.0.27-beta.4 (the owner 15.12: «делай на своих пакетах, чтобы не зависить от старого интерфейса»): the guild
// window's own packets, laid out as the server reads them (uAthena clif.c: clif_parse_GuildChangeMemberPosition
// 4 + 12 each, clif_parse_GuildExpulsion / clif_parse_GuildLeave guild@2 account@6 character@10 reason@14, 54 bytes)
TEST(guild_tabs_our_packets_as_the_server_reads_them) {
    const std::vector<uint8_t> pos = guildtabs::positionSet(0x01020304u, 0x0A0B0C0Du, 7);
    const std::vector<uint8_t> wantPos = {0x55, 0x01, 16,   0,    0x04, 0x03, 0x02, 0x01,
                                          0x0D, 0x0C, 0x0B, 0x0A, 7,    0,    0,    0};
    CHECK(pos == wantPos);
    const std::vector<uint8_t> ex = guildtabs::expel(0x11u, 0x22u, 0x33u, "spam");
    CHECK_EQ(ex.size(), size_t(54));
    if (ex.size() == 54) {
        CHECK_EQ(int(ex[0] | ex[1] << 8), 0x015B);
        CHECK_EQ(int(ex[2]), 0x11);
        CHECK_EQ(int(ex[6]), 0x22);
        CHECK_EQ(int(ex[10]), 0x33);
        CHECK_EQ(std::string(reinterpret_cast<const char*>(ex.data() + 14)), std::string("spam"));
        CHECK_EQ(int(ex[53]), 0);
    }
    const std::vector<uint8_t> lv = guildtabs::leave(0x11u, 0x22u, 0x33u, std::string(60, 'x'));
    CHECK_EQ(lv.size(), size_t(54));
    if (lv.size() == 54) {
        CHECK_EQ(int(lv[0] | lv[1] << 8), 0x0159);
        // the server keeps 40 raw bytes and ends them at the 40th (int_guild.c): 39 letters and the NUL
        CHECK_EQ(std::string(reinterpret_cast<const char*>(lv.data() + 14)).size(), size_t(39));
        CHECK_EQ(int(lv[53]), 0);
    }
}

// The server's answers keep the card's list as it is: a position changed (0x0156), one left (0x015a) or expelled
// (0x015c), a position's name, rights or tax changed (0x0174), an alliance gone (0x0184); the fixed ones' lengths
// from the server's packet_db (0x015a 66, 0x015c 90, 0x0184 10) - not the bytes at +2
TEST(guild_tabs_the_servers_answers_follow) {
    guildtabs::Data d;
    for (int i = 0; i < 3; ++i) {
        guildtabs::Member m;
        m.account = 100u + uint32_t(i);
        m.character = 200u + uint32_t(i);
        m.position = 5;
        m.name = i == 0 ? "Halvar" : i == 1 ? "Ivetta" : "Kassia";
        d.members.push_back(m);
    }
    d.alliances.push_back(guildtabs::Alliance{false, 41, "Allies"});
    d.alliances.push_back(guildtabs::Alliance{true, 42, "Foes"});
    std::vector<uint8_t> moved(16, 0);
    w16(moved, 0, 0x156);
    w16(moved, 2, 16);
    w32(moved, 4, 101);
    w32(moved, 8, 201);
    w32(moved, 12, 3);
    CHECK(guildtabs::read(d, moved.data(), moved.size()));
    CHECK_EQ(d.members[1].position, 3);
    std::vector<uint8_t> left(66, 0);
    w16(left, 0, 0x15a);
    text(left, 2, "Halvar");
    text(left, 26, "bye");
    CHECK_EQ(guildtabs::lengthOf(left.data()), size_t(66));
    CHECK(guildtabs::read(d, left.data(), left.size()));
    std::vector<uint8_t> out(90, 0);
    w16(out, 0, 0x15c);
    text(out, 2, "Kassia");
    text(out, 66, "dummy");
    CHECK_EQ(guildtabs::lengthOf(out.data()), size_t(90));
    CHECK(guildtabs::read(d, out.data(), out.size()));
    CHECK_EQ(d.members.size(), size_t(1));
    if (!d.members.empty()) CHECK_EQ(d.members[0].name, std::string("Ivetta"));
    std::vector<uint8_t> info(44, 0);
    w16(info, 0, 0x174);
    w16(info, 2, 44);
    w32(info, 4, 3);
    w32(info, 8, 0x10);
    w32(info, 12, 3);
    w32(info, 16, 12);
    text(info, 20, "Warden");
    CHECK_EQ(guildtabs::lengthOf(info.data()), size_t(44));
    CHECK(guildtabs::read(d, info.data(), info.size()));
    bool found = false;
    for (const guildtabs::Position& p : d.positions)
        if (p.id == 3) {
            found = true;
            CHECK_EQ(p.name, std::string("Warden"));
            CHECK(!p.invite);
            CHECK(p.expel);
            CHECK_EQ(p.tax, 12);
        }
    CHECK(found);
    std::vector<uint8_t> gone(10, 0);
    w16(gone, 0, 0x184);
    w32(gone, 2, 42);
    w32(gone, 6, 1);
    CHECK_EQ(guildtabs::lengthOf(gone.data()), size_t(10));
    CHECK(guildtabs::read(d, gone.data(), gone.size()));
    CHECK_EQ(d.alliances.size(), size_t(1));
    if (!d.alliances.empty()) CHECK_EQ(d.alliances[0].guild, 41);
    CHECK(guildtabs::watched(0x015A) && guildtabs::watched(0x0154) && !guildtabs::watched(0x0080));
}

// 3.0.27-beta.4 (the owner 15.12: our own windows on our own packets): a position's name, rights and tax as the
// server's clif_parse_GuildChangePositionInfo reads them - 4 + 40: the position @0, its rights @4 (0x01 invite, 0x10
// expel), the ranking @8 (the position again, as the game sends it), the tax @12, the name's 24 bytes @16 (23 and the
// end); none for a position past the server's 20 (guild_position_changed takes the number unchecked)
TEST(guild_tabs_a_positions_info_as_the_server_reads_it) {
    const std::vector<uint8_t> p = guildtabs::positionInfo(3, true, true, 12, "Warden");
    CHECK_EQ(p.size(), size_t(44));
    if (p.size() == 44) {
        CHECK_EQ(int(p[0] | p[1] << 8), 0x0161);
        CHECK_EQ(int(p[2] | p[3] << 8), 44);
        CHECK(p[4] == 3 && p[8] == 0x11 && p[12] == 3 && p[16] == 12);
        CHECK_EQ(std::string(reinterpret_cast<const char*>(p.data() + 20)), std::string("Warden"));
    }
    const std::vector<uint8_t> q = guildtabs::positionInfo(19, false, true, 0, std::string(30, 'N'));
    CHECK(q.size() == 44 && q[8] == 0x10 && q[43] == 0);
    if (q.size() == 44) CHECK_EQ(std::string(reinterpret_cast<const char*>(q.data() + 20)).size(), size_t(23));
    CHECK(guildtabs::positionInfo(20, true, true, 5, "X").empty());
    CHECK(guildtabs::positionInfo(-1, true, true, 5, "X").empty());
}

// 3.0.27-beta.4: an alliance asked for answered (0x0172: the asker's account, 1 yes / 0 no -
// clif_parse_GuildReplyAlliance) and an alliance or an enmity ended by the master (0x0183: the other guild, 0 ally /
// 1 enemy - clif_parse_GuildDelAlliance)
TEST(guild_tabs_alliance_answered_and_ended) {
    const std::vector<uint8_t> yes = {0x72, 0x01, 0x09, 0x87, 0x1E, 0x00, 1, 0, 0, 0};
    CHECK(guildtabs::allianceAnswer(2000649, true) == yes);
    const std::vector<uint8_t> no = guildtabs::allianceAnswer(2000649, false);
    CHECK(no.size() == 10 && no[6] == 0);
    const std::vector<uint8_t> end = {0x83, 0x01, 42, 0, 0, 0, 1, 0, 0, 0};
    CHECK(guildtabs::relationEnd(42, true) == end);
    CHECK(guildtabs::relationEnd(42, false)[6] == 0);
}

// 3.0.27-beta.4: the master's emblem (0x0153: <len>.W <the whole .bmp zlib-packed> - clif_parse_GuildChangeEmblem, as
// the game's own window packs it); past the server's 2000 packed bytes (intif_guild_emblem drops it unsaid) nothing
TEST(guild_tabs_an_emblem_as_the_server_reads_it) {
    std::string bmp = "BM";
    for (int i = 0; i < 1780; ++i) bmp += char(i % 7 == 0 ? 0xFF : i % 3);
    const std::vector<uint8_t> p = guildtabs::emblemSet(bmp);
    CHECK(p.size() > 4 && p.size() < bmp.size() && p[0] == 0x53 && p[1] == 0x01);
    CHECK_EQ(size_t(p[2] | p[3] << 8), p.size());
    std::vector<unsigned char> out(4096);
    unsigned long len = static_cast<unsigned long>(out.size());
    CHECK_EQ(client_libs::zlibUncompress(out.data(), &len, p.data() + 4, static_cast<unsigned long>(p.size() - 4)), 0);
    CHECK(std::string(reinterpret_cast<const char*>(out.data()), len) == bmp);
    std::string noise = "BM";
    uint32_t x = 2463534242u;
    for (int i = 0; i < 2400; ++i) {
        x ^= x << 13, x ^= x >> 17, x ^= x << 5;
        noise += char(x & 0xFF);
    }
    CHECK(guildtabs::emblemSet(noise).empty());
    CHECK(guildtabs::emblemSet("").empty());
}
