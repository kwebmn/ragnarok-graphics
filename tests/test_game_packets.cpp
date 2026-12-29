#include <cstdint>
#include <cstring>
#include <string>
#include <variant>
#include <vector>

#include "core/game_packets.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.4-beta.3: the zone server's packets the driver reads as uaRO.exe takes them (win/packet_tap.cpp)
namespace {
std::vector<uint8_t> packet(uint16_t id, size_t size) {
    std::vector<uint8_t> p(size, 0);
    p[0] = uint8_t(id), p[1] = uint8_t(id >> 8);
    return p;
}
void put16(std::vector<uint8_t>& p, size_t at, uint16_t v) { p[at] = uint8_t(v), p[at + 1] = uint8_t(v >> 8); }
void put32(std::vector<uint8_t>& p, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i) p[at + size_t(i)] = uint8_t(v >> (8 * i));
}
void putText(std::vector<uint8_t>& p, size_t at, const std::string& s) { std::memcpy(&p[at], s.data(), s.size()); }
}  // namespace

TEST(game_packets_a_whisper) {
    const std::string text = "\xef\xf0\xe8\xe2\xb3\xf2, are you there?";  // cp1251 bytes kept as they came
    std::vector<uint8_t> p = packet(0x0097, 28 + text.size() + 1);
    put16(p, 2, uint16_t(p.size()));
    putText(p, 4, "Priest");
    putText(p, 28, text);
    const packets::Event e = packets::parse(p.data(), p.size());
    const auto* w = std::get_if<packets::Whisper>(&e);
    CHECK(w != nullptr);
    if (!w) return;
    CHECK_EQ(w->from, std::string("Priest"));
    CHECK_EQ(w->text, text);
}

TEST(game_packets_a_whisper_cut_short_is_nothing) {
    std::vector<uint8_t> p = packet(0x0097, 40);
    put16(p, 2, 400);  // says more than there is
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), p.size())));
    put16(p, 2, 20);  // less than its own head
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), p.size())));
}

TEST(game_packets_invitations_and_a_trade) {
    std::vector<uint8_t> party = packet(0x00fe, 30);
    put32(party, 2, 2000123);
    putText(party, 6, "Heroes");
    const packets::Event pe = packets::parse(party.data(), party.size());
    CHECK(std::holds_alternative<packets::PartyInvite>(pe));
    if (const auto* x = std::get_if<packets::PartyInvite>(&pe)) CHECK_EQ(x->party, std::string("Heroes"));
    std::vector<uint8_t> guild = packet(0x016a, 30);
    put32(guild, 2, 77);
    putText(guild, 6, "Kyiv Knights");
    const packets::Event ge = packets::parse(guild.data(), guild.size());
    if (const auto* x = std::get_if<packets::GuildInvite>(&ge)) CHECK_EQ(x->guild, std::string("Kyiv Knights"));
    else CHECK(false);
    std::vector<uint8_t> trade = packet(0x00e5, 26);
    putText(trade, 2, "Merchant");
    const packets::Event te = packets::parse(trade.data(), trade.size());
    if (const auto* x = std::get_if<packets::TradeRequest>(&te)) CHECK_EQ(x->from, std::string("Merchant"));
    else CHECK(false);
    std::vector<uint8_t> friendAsk = packet(0x0207, 34);
    put32(friendAsk, 2, 2000555);
    put32(friendAsk, 6, 150001);
    putText(friendAsk, 10, "Sage");
    const packets::Event fe = packets::parse(friendAsk.data(), friendAsk.size());
    if (const auto* x = std::get_if<packets::FriendRequest>(&fe)) CHECK_EQ(x->from, std::string("Sage"));
    else CHECK(false);
    // 3.0.27-beta.4: another guild's master asks for an alliance (0x0171: the asker's account, its guild's name)
    std::vector<uint8_t> ally = packet(0x0171, 30);
    put32(ally, 2, 2000777);
    putText(ally, 6, "Nightfall");
    const packets::Event ae = packets::parse(ally.data(), ally.size());
    if (const auto* x = std::get_if<packets::AllianceAsk>(&ae))
        CHECK(x->account == 2000777 && x->guild == "Nightfall");
    else CHECK(false);
}

TEST(game_packets_a_name_without_its_end_stops_at_24) {
    std::vector<uint8_t> trade = packet(0x00e5, 26);
    std::memset(&trade[2], 'A', 24);
    const packets::Event te = packets::parse(trade.data(), trade.size());
    if (const auto* x = std::get_if<packets::TradeRequest>(&te)) CHECK_EQ(x->from.size(), size_t(24));
    else CHECK(false);
}

TEST(game_packets_status_icons_deaths_and_buffs_cast) {
    std::vector<uint8_t> icon = packet(0x0196, 9);
    put16(icon, 2, 10);  // SI_BLESSING
    put32(icon, 4, 2000123);
    icon[8] = 1;
    const packets::Event ie = packets::parse(icon.data(), icon.size());
    const auto* i = std::get_if<packets::StatusIcon>(&ie);
    CHECK(i && i->icon == 10 && i->id == 2000123 && i->on);
    std::vector<uint8_t> gone = packet(0x0080, 7);
    put32(gone, 2, 2000123);
    gone[6] = 1;
    const packets::Event ve = packets::parse(gone.data(), gone.size());
    const auto* v = std::get_if<packets::Vanish>(&ve);
    CHECK(v && v->id == 2000123 && v->type == 1);
    std::vector<uint8_t> cast = packet(0x011a, 15);
    put16(cast, 2, 34);  // AL_BLESSING
    put16(cast, 4, 10);  // its level
    put32(cast, 6, 2000123);
    put32(cast, 10, 2000456);
    cast[14] = 1;
    const packets::Event ce = packets::parse(cast.data(), cast.size());
    const auto* c = std::get_if<packets::SkillCast>(&ce);
    CHECK(c && c->skill == 34 && c->level == 10 && c->target == 2000123 && c->source == 2000456);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(icon.data(), 8)));  // cut short
    std::vector<uint8_t> other = packet(0x0088, 10);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(other.data(), other.size())));
}

TEST(game_packets_hits_on_a_unit) {
    // 3.0.4-beta.4: a helper window's character hit - marked on the main window's panel
    std::vector<uint8_t> act = packet(0x008a, 29);
    put32(act, 2, 1100001);  // a monster
    put32(act, 6, 2000123);  // the character
    put16(act, 22, 57);
    act[26] = 0;  // damage
    const packets::Event ae = packets::parse(act.data(), act.size());
    const auto* a = std::get_if<packets::Hit>(&ae);
    CHECK(a && a->source == 1100001 && a->target == 2000123 && a->damage == 57);
    act[26] = 10;  // a critical one
    CHECK(std::holds_alternative<packets::Hit>(packets::parse(act.data(), act.size())));
    act[26] = 2;  // sitting down: no hit
    CHECK(std::holds_alternative<std::monostate>(packets::parse(act.data(), act.size())));
    act[26] = 0;
    put16(act, 22, 0);  // 3.0.7-beta.6: a miss - an attack all the same (the notification), no damage (no mark)
    const packets::Event me = packets::parse(act.data(), act.size());
    const auto* m = std::get_if<packets::Hit>(&me);
    CHECK(m && m->target == 2000123 && m->damage == 0);
    act[26] = 11;  // dodged by luck: an attack too
    CHECK(std::holds_alternative<packets::Hit>(packets::parse(act.data(), act.size())));
    std::vector<uint8_t> skill = packet(0x01de, 33);
    put16(skill, 2, 19);  // a bolt
    put32(skill, 4, 1100001);
    put32(skill, 8, 2000123);
    put32(skill, 24, 1234);
    const packets::Event se = packets::parse(skill.data(), skill.size());
    const auto* s = std::get_if<packets::Hit>(&se);
    CHECK(s && s->target == 2000123 && s->damage == 1234);
    std::vector<uint8_t> old = packet(0x0114, 31);
    put32(old, 8, 2000123);
    put16(old, 24, 88);
    const packets::Event oe = packets::parse(old.data(), old.size());
    const auto* o = std::get_if<packets::Hit>(&oe);
    CHECK(o && o->target == 2000123 && o->damage == 88);
}

TEST(game_packets_the_party_its_members_and_their_hp) {
    // 3.0.7-beta.6 (the user's notification 6): who is in the party (its list, one joining), one leaving, their HP
    std::vector<uint8_t> list = packet(0x00fb, 28 + 46 * 2);
    put16(list, 2, uint16_t(list.size()));
    putText(list, 4, "Heroes");
    put32(list, 28, 2000123);
    putText(list, 32, "Sora");
    putText(list, 28 + 28, "prontera.gat");  // 3.0.11-beta.39: its map, the leader (0), online (0)
    list[28 + 44] = 0;
    list[28 + 45] = 0;
    put32(list, 28 + 46, 2000456);
    putText(list, 28 + 46 + 4, "Priest");
    putText(list, 28 + 46 + 28, "gef_fild01.gat");
    list[28 + 46 + 44] = 1;
    list[28 + 46 + 45] = 1;  // offline
    const packets::Event le = packets::parse(list.data(), list.size());
    const auto* l = std::get_if<packets::PartyList>(&le);
    CHECK(l && l->seats.size() == 2);
    if (l && l->seats.size() == 2) {
        CHECK(l->seats[0].account == 2000123 && l->seats[0].name == "Sora" && l->seats[0].map == "prontera");
        CHECK(l->seats[0].leader && l->seats[0].online);
        CHECK(l->seats[1].account == 2000456 && l->seats[1].name == "Priest" && l->seats[1].map == "gef_fild01");
        CHECK(!l->seats[1].leader && !l->seats[1].online);
    }
    put16(list, 2, uint16_t(list.size() + 46));  // naming more than there is
    CHECK(std::holds_alternative<std::monostate>(packets::parse(list.data(), list.size())));
    std::vector<uint8_t> joined = packet(0x01e9, 81);
    put32(joined, 2, 2000789);
    put32(joined, 6, 1);  // not the leader
    joined[14] = 0;       // online
    putText(joined, 15, "Heroes");
    putText(joined, 39, "Sage");
    putText(joined, 63, "payon.gat");
    const packets::Event je = packets::parse(joined.data(), joined.size());
    const auto* j = std::get_if<packets::PartyMember>(&je);
    CHECK(j && j->account == 2000789 && j->name == "Sage" && j->map == "payon" && !j->leader && j->online);
    std::vector<uint8_t> left = packet(0x0105, 31);
    put32(left, 2, 2000789);
    putText(left, 6, "Sage");
    const packets::Event ge = packets::parse(left.data(), left.size());
    const auto* g = std::get_if<packets::PartyLeft>(&ge);
    CHECK(g && g->account == 2000789);
    std::vector<uint8_t> hp = packet(0x0106, 10);
    put32(hp, 2, 2000456);
    put16(hp, 6, 312);
    put16(hp, 8, 4120);
    const packets::Event he = packets::parse(hp.data(), hp.size());
    const auto* h = std::get_if<packets::PartyHp>(&he);
    CHECK(h && h->account == 2000456 && h->hp == 312 && h->most == 4120);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(hp.data(), 9)));  // cut short
}

TEST(game_packets_the_party_s_the_guild_s_and_the_near_chat) {
    // 3.0.7-beta.6 (the user's notifications 7, 8): "Name : words" as the server sends them
    const std::string said = "Priest : heal?";
    std::vector<uint8_t> party = packet(0x0109, 8 + said.size() + 1);
    put16(party, 2, uint16_t(party.size()));
    put32(party, 4, 2000456);
    putText(party, 8, said);
    const packets::Event pe = packets::parse(party.data(), party.size());
    const auto* p = std::get_if<packets::PartyChat>(&pe);
    CHECK(p && p->account == 2000456 && p->text == said);
    std::vector<uint8_t> guild = packet(0x017f, 4 + said.size() + 1);
    put16(guild, 2, uint16_t(guild.size()));
    putText(guild, 4, said);
    const packets::Event ge = packets::parse(guild.data(), guild.size());
    const auto* g = std::get_if<packets::GuildChat>(&ge);
    CHECK(g && g->text == said);
    std::vector<uint8_t> near = packet(0x008d, 8 + said.size() + 1);
    put16(near, 2, uint16_t(near.size()));
    put32(near, 4, 2000999);
    putText(near, 8, said);
    const packets::Event ne = packets::parse(near.data(), near.size());
    const auto* n = std::get_if<packets::Chat>(&ne);
    CHECK(n && n->unit == 2000999 && n->text == said);
    put16(near, 2, uint16_t(near.size() + 10));  // longer than it is
    CHECK(std::holds_alternative<std::monostate>(packets::parse(near.data(), near.size())));
}

TEST(game_packets_the_character_s_own_status) {
    // 3.0.7-beta.7 (the user: «когда хп и сп восстановились»): 0x00b0 <type>.W <value>.L - 5 HP, 6 its most, 7 SP, 8
    std::vector<uint8_t> hp = packet(0x00b0, 8);
    put16(hp, 2, 5);
    put32(hp, 4, 3412);
    const packets::Event e = packets::parse(hp.data(), hp.size());
    const auto* s = std::get_if<packets::Status>(&e);
    CHECK(s && s->type == 5 && s->value == 3412);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(hp.data(), 7)));  // cut short
}

// 3.0.11-beta.41 (the chat's «Бій»): a skill's hit names its skill; an item picked up (0x00a0); the experience
// (0x00b1 <type>.W <value>.L: 1 base, 2 job)
TEST(game_packets_the_battle_log) {
    std::vector<uint8_t> skill = packet(0x01de, 33);
    put16(skill, 2, 46);  // Double Strafe
    put32(skill, 4, 1100001);
    put32(skill, 8, 2000123);
    put32(skill, 24, 640);
    const packets::Event se = packets::parse(skill.data(), skill.size());
    const auto* s = std::get_if<packets::Hit>(&se);
    CHECK(s && s->skill == 46 && s->damage == 640);
    std::vector<uint8_t> act = packet(0x008a, 29);
    put32(act, 2, 1100001);
    put16(act, 22, 12);
    const packets::Event ae = packets::parse(act.data(), act.size());
    CHECK(std::get_if<packets::Hit>(&ae) && std::get_if<packets::Hit>(&ae)->skill == 0);
    std::vector<uint8_t> got = packet(0x00a0, 23);
    put16(got, 2, 7);    // its place in the bag
    put16(got, 4, 3);    // how many
    put16(got, 6, 909);  // Jellopy
    const packets::Event ge = packets::parse(got.data(), got.size());
    const auto* g = std::get_if<packets::Pickup>(&ge);
    CHECK(g && g->item == 909 && g->amount == 3 && g->ok);
    got[22] = 1;  // the bag full: none taken
    const packets::Event fe = packets::parse(got.data(), got.size());
    CHECK(std::get_if<packets::Pickup>(&fe) && !std::get_if<packets::Pickup>(&fe)->ok);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(got.data(), 22)));  // cut short
    std::vector<uint8_t> exp = packet(0x00b1, 8);
    put16(exp, 2, 1);
    put32(exp, 4, 123456);
    const packets::Event ee = packets::parse(exp.data(), exp.size());
    const auto* e = std::get_if<packets::StatusLong>(&ee);
    CHECK(e && e->type == 1 && e->value == 123456);
}

// 3.0.11-beta.107 (the owner: «я сделал стрелы и они в инвентаре не появились»): an item into the bag tells its
// place and the server's kind too (0x00a0's byte 21: 10 the ammo) - the log says where «Речі» shows it
TEST(game_packets_an_item_into_the_bag_tells_its_kind) {
    std::vector<uint8_t> got = packet(0x00a0, 23);
    put16(got, 2, 12);    // its place in the bag
    put16(got, 4, 500);   // how many
    put16(got, 6, 1750);  // Arrow
    got[21] = 10;         // the ammo
    const packets::Event ge = packets::parse(got.data(), got.size());
    const auto* g = std::get_if<packets::Pickup>(&ge);
    CHECK(g && g->index == 12 && g->type == 10 && g->amount == 500 && g->item == 1750 && g->ok);
}

// 3.0.25-beta.22 (RO Classic+ 3: the collection book): an item into the bag tells its four slots too (0x00a0's 11,
// 13, 15, 17) - a card in a thing taken counts as held
TEST(game_packets_an_item_into_the_bag_tells_its_cards) {
    std::vector<uint8_t> got = packet(0x00a0, 23);
    put16(got, 2, 3);
    put16(got, 4, 1);
    put16(got, 6, 1201);  // Knife
    put16(got, 11, 4001);
    put16(got, 13, 4004);
    const packets::Event ge = packets::parse(got.data(), got.size());
    const auto* g = std::get_if<packets::Pickup>(&ge);
    CHECK(g && g->item == 1201 && g->cards[0] == 4001 && g->cards[1] == 4004 && g->cards[2] == 0 && g->cards[3] == 0);
    put16(got, 11, 0xFF00);  // an egg's mark
    const packets::Event eg = packets::parse(got.data(), got.size());
    CHECK(std::get_if<packets::Pickup>(&eg) && std::get_if<packets::Pickup>(&eg)->cards[0] == 0xFF00);
}

// 3.0.11-beta.48: a cast begun (0x013e) - who, at whom, which skill, how long
TEST(packets_casting) {
    std::vector<uint8_t> c(24, 0);
    c[0] = 0x3e;
    c[1] = 0x01;
    const auto put32 = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i) c[at + size_t(i)] = uint8_t(v >> (8 * i));
    };
    put32(2, 2000123);
    put32(6, 110000456);
    c[14] = 19;  // MG_FIREBOLT
    put32(16, 3);
    put32(20, 1650);
    const packets::Event e = packets::parse(c.data(), c.size());
    const auto* k = std::get_if<packets::Casting>(&e);
    CHECK(k && k->source == 2000123 && k->target == 110000456 && k->skill == 19 && k->ms == 1650);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(c.data(), 23)));  // cut short
}

// 3.0.11-beta.80 (the owner: «иконки можно сделать как лица персонажей?»): a character in sight - 0x022a (standing),
// 0x022b (come in), 0x022c (walking) as uAthena's PACKETVER 7 sends them: its class, hair, hair colour, sex, level
TEST(game_packets_a_character_in_sight) {
    std::vector<uint8_t> idle(58, 0);
    idle[0] = 0x2a, idle[1] = 0x02;
    put32(idle, 2, 2000123);
    put16(idle, 16, 8);    // Priest
    put16(idle, 18, 12);   // hair style
    put16(idle, 30, 4);    // hair colour
    idle[49] = 1;          // a man
    put16(idle, 56, 85);
    const packets::Event e = packets::parse(idle.data(), idle.size());
    const auto* standing = std::get_if<packets::Appear>(&e);
    CHECK(standing && standing->id == 2000123 && standing->job == 8 && standing->hair == 12 &&
          standing->hairColour == 4 && standing->sex == 1 && standing->level == 85 && !standing->dead);
    idle[55] = 1;  // 3.0.11-beta.81: lying dead (its dead_sit)
    const packets::Event dead = packets::parse(idle.data(), idle.size());
    CHECK(std::get_if<packets::Appear>(&dead) && std::get_if<packets::Appear>(&dead)->dead);
    idle[55] = 2;  // sitting: alive
    const packets::Event sits = packets::parse(idle.data(), idle.size());
    CHECK(std::get_if<packets::Appear>(&sits) && !std::get_if<packets::Appear>(&sits)->dead);
    idle[55] = 0;
    std::vector<uint8_t> spawn(idle.begin(), idle.begin() + 57);  // the level moved to 55
    spawn[0] = 0x2b;
    put16(spawn, 55, 85);
    const packets::Event e2 = packets::parse(spawn.data(), spawn.size());
    const auto* come = std::get_if<packets::Appear>(&e2);
    CHECK(come && come->id == 2000123 && come->hair == 12 && come->level == 85);
    std::vector<uint8_t> walk(64, 0);
    walk[0] = 0x2c, walk[1] = 0x02;
    put32(walk, 2, 2000124);
    put16(walk, 16, 4008);
    put16(walk, 18, 3);
    put16(walk, 34, 7);
    walk[53] = 0;
    put16(walk, 62, 99);
    const packets::Event e3 = packets::parse(walk.data(), walk.size());
    const auto* walking = std::get_if<packets::Appear>(&e3);
    CHECK(walking && walking->id == 2000124 && walking->job == 4008 && walking->hair == 3 && walking->hairColour == 7 &&
          walking->sex == 0 && walking->level == 99);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(walk.data(), 40)));  // cut short: nothing
}

// 3.0.11-beta.82 (the party's arrows and the minimap's members): 0x0107 a member's cell <account>.L <x>.W <y>.W, sent
// to the party on its map (uAthena clif_party_xy)
TEST(game_packets_a_party_member_cell) {
    std::vector<uint8_t> p = packet(0x0107, 10);
    put32(p, 2, 2000125);
    put16(p, 6, 156);
    put16(p, 8, 190);
    const packets::Event e = packets::parse(p.data(), p.size());
    const auto* at = std::get_if<packets::PartyPos>(&e);
    CHECK(at && at->account == 2000125 && at->x == 156 && at->y == 190);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), 9)));
}

// 3.0.11-beta.95 (the owner: «Полоски HP мобов - всем показывай»): a monster's name line - uAthena's show_mob_info 6
// puts «Lv. 24 | HP: 57%» where a character's party name stands (0x0195 <unit>.L <name>.24B <party>.24B <guild>.24B
// <title>.24B), on every hit, heal and spawn to everyone near; a character's party name brings none
TEST(game_packets_a_monsters_name_line_brings_its_hp) {
    std::vector<uint8_t> p = packet(0x0195, 102);
    put32(p, 2, 110000042);
    putText(p, 6, "Eggyra");
    putText(p, 30, "Lv. 24 | HP: 57%");
    packets::Event e = packets::parse(p.data(), p.size());
    const auto* a = std::get_if<packets::ActorInfo>(&e);
    CHECK(a != nullptr && a->id == 110000042u && a->hp == 57);
    CHECK(a != nullptr && a->name == "Eggyra" && a->lv == 24);  // 3.0.27-beta.11 (idea 9): the names on the screen
    std::fill(p.begin() + 30, p.begin() + 54, uint8_t(0));
    putText(p, 30, "Knights of Prontera");
    e = packets::parse(p.data(), p.size());
    a = std::get_if<packets::ActorInfo>(&e);
    CHECK(a != nullptr && a->hp == -1 && a->lv == 0 && a->name == "Eggyra");
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), 101)));  // cut short
}

// 3.0.11-beta.98 («Разговор с NPC», the concept's NPC window): an NPC's words (0x00b4 <len>.W <npc>.L <text>) and its
// menu (0x00b7 <len>.W <npc>.L <options split by ':'>) as the server sends them
TEST(game_packets_an_npcs_words_and_menu) {
    const std::string text = "[Kafra Employee]";
    std::vector<uint8_t> p = packet(0x00b4, 8 + text.size() + 1);
    put16(p, 2, uint16_t(p.size()));
    put32(p, 4, 110000777);
    putText(p, 8, text);
    packets::Event e = packets::parse(p.data(), p.size());
    const auto* say = std::get_if<packets::NpcSay>(&e);
    CHECK(say != nullptr && say->npc == 110000777u && say->text == text);
    const std::string menu = "Save:Storage:^0000FFCancel^000000";
    p = packet(0x00b7, 8 + menu.size() + 1);
    put16(p, 2, uint16_t(p.size()));
    put32(p, 4, 110000777);
    putText(p, 8, menu);
    e = packets::parse(p.data(), p.size());
    const auto* m = std::get_if<packets::NpcMenu>(&e);
    CHECK(m != nullptr && m->npc == 110000777u && m->text == menu);
}

// 3.0.11-beta.115 (the windows plan's stage 6, «Склад»): the storage's places used of the most (0x00f2 <count>.W
// <most>.W), as the game's storage window shows them («57/600»)
TEST(game_packets_the_storages_places) {
    std::vector<uint8_t> p = packet(0x00f2, 6);
    put16(p, 2, 57);
    put16(p, 4, 600);
    const packets::Event e = packets::parse(p.data(), p.size());
    const auto* c = std::get_if<packets::StorageCount>(&e);
    CHECK(c != nullptr && c->count == 57 && c->most == 600);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), 5)));  // cut short
}

// 3.0.11-beta.156 (task 4 of the remaining windows, «Лавка»): a shop's sign over its merchant (0x0131 <account>.L
// <title>.80B) - the shop window's title when one opens; its sign gone (0x0132 <account>.L)
TEST(game_packets_a_shops_sign) {
    std::vector<uint8_t> p = packet(0x0131, 86);
    put32(p, 2, 2000123);
    putText(p, 6, "Cheap pots!");
    packets::Event e = packets::parse(p.data(), p.size());
    const auto* s = std::get_if<packets::ShopSign>(&e);
    CHECK(s != nullptr && s->account == 2000123u && s->title == "Cheap pots!");
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), 85)));  // cut short
    std::vector<uint8_t> q = packet(0x0132, 6);
    put32(q, 2, 2000123);
    e = packets::parse(q.data(), q.size());
    const auto* g = std::get_if<packets::ShopSign>(&e);
    CHECK(g != nullptr && g->account == 2000123u && g->title.empty());
}

// 3.0.16-beta.7: a chat room's sign (0x00d7 <len>.W <owner>.L <room>.L <limit>.W <users>.W <type>.B <title>), gone
// (0x00d8 <room>.L <owner>.L)
TEST(game_packets_a_chat_rooms_sign) {
    const char title[] = "Party for OD";
    std::vector<uint8_t> p = packet(0x00d7, 17 + sizeof title - 1);
    put16(p, 2, uint16_t(p.size()));
    put32(p, 4, 2000123);
    put32(p, 8, 77);
    put16(p, 12, 20);
    put16(p, 14, 3);
    p[16] = 0;
    putText(p, 17, title);
    packets::Event e = packets::parse(p.data(), p.size());
    const auto* r = std::get_if<packets::RoomSign>(&e);
    CHECK(r != nullptr && r->owner == 2000123u && r->room == 77u && r->limit == 20 && r->users == 3 && r->type == 0 &&
          r->title == title && !r->gone);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), p.size() - 1)));  // cut short
    std::vector<uint8_t> q = packet(0x00d8, 10);
    put32(q, 2, 77);
    put32(q, 6, 2000123);
    e = packets::parse(q.data(), q.size());
    const auto* g = std::get_if<packets::RoomSign>(&e);
    CHECK(g != nullptr && g->room == 77u && g->gone);
}

// 3.0.11-beta.201 (the tester: «ще не видно согільдійців на мінімапі», «була якась команда типу пошук мобів на
// мінімапі»): a mark on the minimap - 0x0144 <npc>.L <type>.L (1 put, 2 taken off) <x>.L <y>.L <id>.B <colour>.L
// (uAthena's clif_viewpoint: an NPC's «viewpoint», @showmobs' monsters for 5 s); a guild mate's cell on the same map -
// 0x01eb <account>.L <x>.W <y>.W (clif_guild_xy)
TEST(game_packets_viewpoint_and_guild_pos) {
    const uint8_t mark[23] = {0x44, 0x01, 1, 0, 0,    0,    1, 0, 0, 0,    0x96, 0,
                              0,    0,    0x2C, 0x01, 0, 0, 7, 0x00, 0x80, 0xFF, 0};
    const packets::Event e = packets::parse(mark, sizeof mark);
    const auto* v = std::get_if<packets::Viewpoint>(&e);
    CHECK(v && v->npc == 1 && v->type == 1 && v->x == 150 && v->y == 300 && v->id == 7 && v->colour == 0xFF8000);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(mark, 22)));  // cut short
    const uint8_t pos[10] = {0xEB, 0x01, 0x39, 0x30, 0, 0, 0x2A, 0, 0x45, 0};
    const packets::Event g = packets::parse(pos, sizeof pos);
    const auto* q = std::get_if<packets::GuildPos>(&g);
    CHECK(q && q->account == 0x3039 && q->x == 42 && q->y == 69);
}

// 3.0.18-beta.141 (the friends and party card's header): the party's experience share (0x0101: 0 each, 1 even)
TEST(packets_party_experience_share) {
    std::vector<uint8_t> p = packet(0x0101, 6);
    put32(p, 2, 1);
    const packets::Event e = packets::parse(p.data(), p.size());
    const auto* x = std::get_if<packets::PartyExp>(&e);
    CHECK(x && x->even);
    put32(p, 2, 0);
    const packets::Event e0 = packets::parse(p.data(), p.size());
    const auto* x0 = std::get_if<packets::PartyExp>(&e0);
    CHECK(x0 && !x0->even);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), 4)));
}

// 3.0.18-beta.143 («Моя лавка»'s sales): a thing sold from one's own shop (0x0137: its place, how many)
TEST(packets_own_shop_sold) {
    std::vector<uint8_t> p = packet(0x0137, 6);
    put16(p, 2, 3);
    put16(p, 4, 12);
    const packets::Event e = packets::parse(p.data(), p.size());
    const auto* x = std::get_if<packets::ShopSold>(&e);
    CHECK(x && x->index == 3 && x->amount == 12);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), 5)));
}

// 3.0.18-beta.153 (the windows' audit: the server select names only): the login server's list (0x0069: 47 bytes,
// then 32 a server - its address, port, name of 20, the players on it, maintenance, new)
TEST(packets_server_list_with_players) {
    std::vector<uint8_t> p = packet(0x0069, 47 + 2 * 32);
    put16(p, 2, uint16_t(p.size()));
    putText(p, 47 + 6, "uaRO");
    put16(p, 47 + 26, 512);
    putText(p, 47 + 32 + 6, "uaRO HD");
    put16(p, 47 + 32 + 26, 7);
    const packets::Event e = packets::parse(p.data(), p.size());
    const auto* l = std::get_if<packets::ServerList>(&e);
    CHECK(l && l->servers.size() == 2);
    CHECK(l && l->servers[0].name == "uaRO" && l->servers[0].players == 512);
    CHECK(l && l->servers[1].name == "uaRO HD" && l->servers[1].players == 7);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), 40)));
}

// 3.0.24-beta.51 (the audit 28.11, N4): the NPC's picture - 0x01b3 <image>.64B <type>.B (0 bottom left, 1 the bottom's
// middle, 2 bottom right, 3 and 4 the screen's middle, 255 closed)
TEST(game_packets_the_npcs_picture) {
    std::vector<uint8_t> p = packet(0x01b3, 67);
    putText(p, 2, "kafra_04");
    p[66] = 2;
    const packets::Event e = packets::parse(p.data(), p.size());
    const auto* c = std::get_if<packets::Cutin>(&e);
    CHECK(c != nullptr);
    if (!c) return;
    CHECK(c->image == "kafra_04" && c->type == 2);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), 40)));  // cut short
}

// 3.0.25-beta.23 (RO Classic+ 7): the making list (0x018d <len>.W, then 8 bytes a thing: its number .W, 0x12 .W, the
// maker's character .L - clif_skill_produce_mix_list), its things in the list's order for Pharmacy's chances
TEST(game_packets_the_making_list) {
    std::vector<uint8_t> p = packet(0x018d, 4 + 3 * 8);
    put16(p, 2, uint16_t(p.size()));
    const uint16_t things[] = {501, 545, 7135};
    for (size_t i = 0; i < 3; ++i) {
        put16(p, 4 + i * 8, things[i]);
        put16(p, 6 + i * 8, 0x12);
        put32(p, 8 + i * 8, 150001);
    }
    const packets::Event e = packets::parse(p.data(), p.size());
    const auto* l = std::get_if<packets::ProduceList>(&e);
    CHECK(l != nullptr);
    if (!l) return;
    CHECK(l->items == std::vector<int>({501, 545, 7135}));
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), 20)));  // cut short
    put16(p, 2, 4);  // none in it
    const packets::Event empty = packets::parse(p.data(), 4);
    const auto* none = std::get_if<packets::ProduceList>(&empty);
    CHECK(none != nullptr && none->items.empty());
}

// 3.0.26-beta.4 (the chat's way B, stage 3): the chat's other packets - the character's own and the server's words
// (0x008e), the announcements (0x009a, «blue» before the words of a blue one; 0x01c3 in a colour), a whisper's
// result (0x0098) and the list of those whose whispers are refused (0x00d4)
TEST(packets_parse_own_chat_announce_result_list) {
    {
        const std::string text = "Ann : hello";
        std::vector<uint8_t> p = packet(0x008e, 4 + text.size() + 1);
        put16(p, 2, uint16_t(p.size()));
        putText(p, 4, text);
        const packets::Event e = packets::parse(p.data(), p.size());
        const auto* o = std::get_if<packets::OwnChat>(&e);
        CHECK(o != nullptr);
        if (o) CHECK_EQ(o->text, text);
    }
    {
        const std::string text = "Server restarts in 5 minutes";
        std::vector<uint8_t> p = packet(0x009a, 4 + text.size() + 1);
        put16(p, 2, uint16_t(p.size()));
        putText(p, 4, text);
        const packets::Event e = packets::parse(p.data(), p.size());
        const auto* a = std::get_if<packets::Announce>(&e);
        CHECK(a != nullptr);
        if (a) CHECK_EQ(a->text, text);
        std::vector<uint8_t> blue = packet(0x009a, 8 + text.size() + 1);
        put16(blue, 2, uint16_t(blue.size()));
        putText(blue, 4, "blue");
        putText(blue, 8, text);
        const packets::Event b = packets::parse(blue.data(), blue.size());
        const auto* ab = std::get_if<packets::Announce>(&b);
        CHECK(ab != nullptr);
        if (ab) CHECK_EQ(ab->text, text);  // «blue» is the colour, not the words
    }
    {
        const std::string text = "Poring race at noon";
        std::vector<uint8_t> p = packet(0x01c3, 16 + text.size() + 1);
        put16(p, 2, uint16_t(p.size()));
        put32(p, 4, 0x00FFFF);
        putText(p, 16, text);
        const packets::Event e = packets::parse(p.data(), p.size());
        const auto* a = std::get_if<packets::Announce>(&e);
        CHECK(a != nullptr);
        if (a) CHECK_EQ(a->text, text);
    }
    {
        std::vector<uint8_t> p = packet(0x0098, 3);
        p[2] = 1;  // not online
        const packets::Event e = packets::parse(p.data(), p.size());
        const auto* r = std::get_if<packets::WhisperResult>(&e);
        CHECK(r != nullptr);
        if (r) CHECK_EQ(int(r->result), 1);
    }
    {
        std::vector<uint8_t> p = packet(0x00d4, 4 + 2 * 24);
        put16(p, 2, uint16_t(p.size()));
        putText(p, 4, "Spammer");
        putText(p, 28, "Bot42");
        const packets::Event e = packets::parse(p.data(), p.size());
        const auto* l = std::get_if<packets::WhisperList>(&e);
        CHECK(l != nullptr);
        if (l) {
            CHECK_EQ(l->names.size(), size_t(2));
            if (l->names.size() == 2) {
                CHECK_EQ(l->names[0], std::string("Spammer"));
                CHECK_EQ(l->names[1], std::string("Bot42"));
            }
        }
    }
}

// 3.0.27-beta.50 (R-B3ECCR): the map server's welcome, 0x0073 <start time>.L <cell>.3B <x>.B <y>.B - a character in the
// world from the characters' list; what is known of the one before it (its party, its buffs' times, its guild's mates
// on the minimap) is not this one's, and the server says nothing of what it has not
TEST(game_packets_a_character_let_in) {
    const std::vector<uint8_t> p = packet(0x0073, 11);
    CHECK(std::holds_alternative<packets::LetIn>(packets::parse(p.data(), p.size())));
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), 10)));  // cut short
}

// 3.0.29-beta.1 (R-DT7NNB): an item used - uAthena's clif_useitemack, sent to everyone around
TEST(game_packets_an_item_used) {
    std::vector<uint8_t> p = packet(0x01c8, 13);
    put16(p, 2, 7);
    put16(p, 4, 12247);
    put32(p, 6, 2000001);
    put16(p, 10, 8);
    p[12] = 1;
    const packets::Event got = packets::parse(p.data(), p.size());
    const auto* e = std::get_if<packets::ItemUsed>(&got);
    CHECK(e && e->item == 12247 && e->id == 2000001u && e->ok);
    CHECK(std::holds_alternative<std::monostate>(packets::parse(p.data(), 12)));
}
