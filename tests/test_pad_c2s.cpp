#include "pad/core/proto/c2s.hpp"
#include "pad/core/proto/packet_tables.hpp"
#include "test.hpp"

using namespace uapad;

TEST(c2s_walk_layout) {
    Bytes b = buildWalk(Cell{150, 287});
    CHECK_EQ(b.size(), 8u);
    CHECK_EQ(rd16(b.data(), 0), 0x00a7);
    CHECK_EQ(b[5], 37);
    CHECK_EQ(b[6], 0x91);
    CHECK_EQ(b[7], 0xf0);
    auto c = parseWalkRequest(b);
    CHECK(c.has_value());
    CHECK(c && *c == (Cell{150, 287}));
}

TEST(c2s_action_layout) {
    Bytes b = buildAction(110000123, kActionAttack);
    CHECK_EQ(b.size(), 19u);
    CHECK_EQ(rd16(b.data(), 0), 0x0190);
    CHECK_EQ(rd32(b.data(), 5), 110000123u);
    CHECK_EQ(b[18], 7);
    Bytes sit = buildAction(0, kActionSit);
    CHECK_EQ(sit[18], 2);
}

TEST(c2s_skill_to_id_layout) {
    Bytes b = buildSkillToId(5, 10, 110000123);  // Bash lv 10
    CHECK_EQ(b.size(), 25u);
    CHECK_EQ(rd16(b.data(), 0), 0x0072);
    CHECK_EQ(rd16(b.data(), 6), 10);
    CHECK_EQ(rd16(b.data(), 10), 5);
    CHECK_EQ(rd32(b.data(), 21), 110000123u);
}

TEST(c2s_skill_to_pos_layout) {
    Bytes b = buildSkillToPos(12, 1, Cell{100, 200});  // Safety Wall
    CHECK_EQ(b.size(), 22u);
    CHECK_EQ(rd16(b.data(), 0), 0x0113);
    CHECK_EQ(rd16(b.data(), 5), 1);
    CHECK_EQ(rd16(b.data(), 9), 12);
    CHECK_EQ(rd16(b.data(), 12), 100);
    CHECK_EQ(rd16(b.data(), 20), 200);
}

TEST(c2s_take_and_use_item_layout) {
    Bytes t = buildTakeItem(4242);
    CHECK_EQ(t.size(), 8u);
    CHECK_EQ(rd16(t.data(), 0), 0x00f5);
    CHECK_EQ(rd32(t.data(), 4), 4242u);
    Bytes u = buildUseItem(7, 2000001);
    CHECK_EQ(u.size(), 14u);
    CHECK_EQ(rd16(u.data(), 0), 0x009f);
    CHECK_EQ(rd16(u.data(), 4), 7);
    CHECK_EQ(rd32(u.data(), 10), 2000001u);
}

TEST(c2s_parse_want_to_connection) {
    Bytes b(26, 0);
    wr16(b, 0, 0x009b);
    wr32(b, 4, 2000001);
    auto id = parseWantToConnection(b);
    CHECK(id && *id == 2000001u);
    Bytes charServer(17, 0);
    wr16(charServer, 0, 0x0065);
    CHECK(!parseWantToConnection(charServer).has_value());
    CHECK(!parseWantToConnection(Bytes{0x9b, 0x00}).has_value());
}

TEST(c2s_parse_hotkey_change) {
    Bytes b(11, 0);
    wr16(b, 0, 0x02ba);
    wr16(b, 2, 9);
    b[4] = 1;
    wr32(b, 5, 28);  // Heal
    wr16(b, 9, 10);
    auto c = parseHotkeyChange(b);
    CHECK(c.has_value());
    CHECK(c && c->index == 9);
    CHECK(c && c->key == (Hotkey{1, 28, 10}));
}

TEST(c2s_name_request_and_stop_attack) {
    Bytes n = buildNameRequest(110000123);
    CHECK_EQ(int(n.size()), c2sLength(0x008c));
    CHECK_EQ(rd16(n.data(), 0), 0x008c);
    CHECK_EQ(rd32(n.data(), 7), 110000123u);
    Bytes s = buildStopAttack();
    CHECK_EQ(int(s.size()), c2sLength(0x0118));
    CHECK_EQ(rd16(s.data(), 0), 0x0118);
}

TEST(c2s_want_to_connection_char_id) {
    Bytes b(26, 0);
    wr16(b, 0, 0x009b);
    wr32(b, 4, 2000014);
    wr32(b, 9, 150001);
    CHECK(parseWantToConnectionCharId(b) && *parseWantToConnectionCharId(b) == 150001u);
    CHECK(!parseWantToConnectionCharId(Bytes{0x9b, 0x00}));
}

// 3.0.11-beta.142 (the concept «маг, прист и хант на геймпаде»): a ground skill's request (0x0113, 22 bytes: lv +5,
// skill +9, x +12, y +20) read back - the pad's own and the game's (the mouse) - for its cells' flash on the ground
TEST(c2s_parse_ground_skill) {
    const Bytes p = buildSkillToPos(18, 10, Cell{102, 97});
    const auto g = parseGroundSkill(p);
    CHECK(g.has_value());
    if (g) CHECK(g->skill == 18 && g->lv == 10 && g->at == (Cell{102, 97}));
    CHECK(!parseGroundSkill(buildSkillToId(19, 10, 110000001)).has_value());
    CHECK(!parseGroundSkill(Bytes(p.begin(), p.begin() + 21)).has_value());
}

// 3.0.29-beta.70 (core/npc_turns): a talk's answers, each with its NPC's number where the server reads it (clif.c:
// RFIFOL(fd, 2), the line's RFIFOL(fd, 4) after its length), and the «Close» we say ourselves
TEST(c2s_npc_answers) {
    constexpr uint32_t kNpc = 1100010971;
    const Bytes close = buildNpcClose(kNpc);
    CHECK_EQ(int(close.size()), c2sLength(0x0146));
    CHECK_EQ(rd16(close.data(), 0), 0x0146);
    CHECK_EQ(rd32(close.data(), 2), kNpc);
    for (const uint16_t id : {0x00b8, 0x00b9, 0x0143, 0x0146}) {
        Bytes p(size_t(c2sLength(id)), 0);
        wr16(p, 0, id);
        wr32(p, 2, kNpc);
        CHECK(parseNpcAnswer(p) == kNpc);
        p.resize(5);
        CHECK(!parseNpcAnswer(p));
    }
    CHECK_EQ(c2sLength(0x01d5), -1);
    Bytes line(12, 0);
    wr16(line, 0, 0x01d5);
    wr16(line, 2, 12);
    wr32(line, 4, kNpc);
    CHECK(parseNpcAnswer(line) == kNpc);
    line.resize(7);
    CHECK(!parseNpcAnswer(line));
    CHECK(!parseNpcAnswer(buildNpcClick(kNpc)) && !parseNpcAnswer(Bytes{}));
}
