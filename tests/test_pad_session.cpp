#include <cmath>
#include <cstring>

#include "pad/core/proto/c2s.hpp"
#include "pad/core/proto/packet_tables.hpp"
#include "pad/core/config/bindings.hpp"
#include "pad/core/session.hpp"
#include "pad/core/logic/skill_watch.hpp"
#include "test.hpp"

using namespace uapad;

namespace {

constexpr Session::SocketId kLogin = 5;
constexpr Session::SocketId kMap = 7;
constexpr uint32_t kSelf = 2000001;
const ViewInfo kView{true, 800, 600};

constexpr uint32_t kChar = 150001;

Bytes wantToConnect() {
    Bytes b(26, 0);
    wr16(b, 0, 0x009b);
    wr32(b, 4, kSelf);
    wr32(b, 9, kChar);
    return b;
}

// What the map server sends on a fresh connection: the raw account id, auth ok at (100, 100),
// and one Poring standing at (102, 100).
Bytes mapLoginStream() {
    Bytes s = {0x81, 0x84, 0x1e, 0x00};  // 2000001, little endian, no packet header
    Bytes auth(11, 0);
    wr16(auth, 0, 0x0073);
    encodePos3(auth, 6, Cell{100, 100}, 0);
    Bytes mob(54, 0);
    wr16(mob, 0, 0x0078);
    wr32(mob, 2, 110000001);
    wr16(mob, 14, 1002);
    encodePos3(mob, 46, Cell{102, 100}, 0);
    s.insert(s.end(), auth.begin(), auth.end());
    s.insert(s.end(), mob.begin(), mob.end());
    return s;
}

void connect(Session& s) {
    Bytes w = wantToConnect();
    s.onClientSent(kMap, w.data(), w.size(), 0);
    Bytes down = mapLoginStream();
    s.onServerData(kMap, down.data(), 2, 0);  // the raw account id arrives in two pieces
    s.onServerData(kMap, down.data() + 2, down.size() - 2, 0);
}

PadState pressA() {
    PadState p;
    p.connected = true;
    p.buttons = kPadA;
    return p;
}

// The map server's answer to a name request for `id` (0x0095).
Bytes nameReply(uint32_t id) {
    Bytes b(size_t(s2cLength(0x0095)), 0);
    wr16(b, 0, 0x0095);
    wr32(b, 2, id);
    return b;
}

}  // namespace

TEST(session_ignores_login_traffic_and_finds_map_socket) {
    Session s{Config{}};
    Bytes login(55, 0);
    wr16(login, 0, 0x0064);
    s.onClientSent(kLogin, login.data(), login.size(), 0);
    Bytes reply = {0x69, 0x00, 0x99, 0x99};
    s.onServerData(kLogin, reply.data(), reply.size(), 0);
    CHECK_EQ(s.mapSocket(), Session::SocketId(0));
    connect(s);
    CHECK_EQ(s.mapSocket(), kMap);
    CHECK_EQ(s.world().selfId(), kSelf);
    CHECK(s.world().inGame());
    CHECK_EQ(s.world().actors().size(), 1u);
    CHECK(s.canInject());
}

TEST(session_tick_queues_requests_for_injection) {
    Session s{Config{}};
    connect(s);
    TickOutput o = s.tick(pressA(), kView, 100);
    CHECK_EQ(o.packets.size(), 1u);
    std::vector<Bytes> ready = s.takeInjectable(100);
    CHECK_EQ(ready.size(), 2u);  // the attack and the name request behind the new target's "!"
    CHECK(!ready.empty() && rd16(ready[0].data(), 0) == 0x0190);
    CHECK(s.takeInjectable(110).empty());
}

TEST(session_injection_waits_for_client_packet_boundary) {
    Session s{Config{}};
    connect(s);
    Bytes half = {0x90, 0x01, 0, 0, 0};  // the client is in the middle of sending a 19-byte 0x0190
    s.onClientSent(kMap, half.data(), half.size(), 50);
    CHECK(!s.canInject());
    s.tick(pressA(), kView, 100);
    CHECK(s.takeInjectable(100).empty());
    Bytes rest(14, 0);
    s.onClientSent(kMap, rest.data(), rest.size(), 120);
    CHECK(s.canInject());
    CHECK_EQ(s.takeInjectable(130).size(), 2u);  // the attack and the name request
}

TEST(session_drops_requests_that_waited_too_long) {
    Session s{Config{}};
    connect(s);
    Bytes half = {0x90, 0x01};
    s.onClientSent(kMap, half.data(), half.size(), 50);
    s.tick(pressA(), kView, 100);
    Bytes rest(17, 0);
    s.onClientSent(kMap, rest.data(), rest.size(), 700);
    CHECK(s.takeInjectable(700).empty());  // queued at 100: 600 ms is too old
    CHECK(!s.takeLog().empty());
}

TEST(session_hotkey_changes_from_the_client_update_the_bar) {
    Session s{Config{}};
    connect(s);
    Bytes change(11, 0);
    wr16(change, 0, 0x02ba);
    wr16(change, 2, 3);
    change[4] = 1;
    wr32(change, 5, 28);
    wr16(change, 9, 5);
    s.onClientSent(kMap, change.data(), change.size(), 10);
    CHECK(s.world().hotkey(3) == (Hotkey{1, 28, 5}));
}

TEST(session_reused_socket_handle_after_close) {
    Session s{Config{}};
    Bytes login(55, 0);
    wr16(login, 0, 0x0064);
    s.onClientSent(kLogin, login.data(), login.size(), 0);
    s.onClosed(kLogin);
    Bytes w = wantToConnect();
    s.onClientSent(kLogin, w.data(), w.size(), 10);  // Windows reused the handle for the map server
    CHECK_EQ(s.mapSocket(), kLogin);
}

// 3.0.29-beta.65 (a mercenary hired: «Немає з'єднання з сервером карти» at a bow taken off in «Спорядження», the
// controller dead till the next login): what we send stands on the client's own stream - the server's one lost stops
// none of it, and it is found again by what comes next
TEST(session_server_stream_lost_stops_no_request) {
    Session s{Config{}};
    connect(s);
    s.takeLog();
    Bytes junk = {0x01, 0x00, 0xaa, 0xbb};  // 0x0001 is not a server packet
    s.onServerData(kMap, junk.data(), junk.size(), 10);
    bool told = false;
    for (const std::string& line : s.takeLog()) told = told || line.find("out of sync at 0x0001") != std::string::npos;
    CHECK(told);
    CHECK(s.canInject());
    CHECK(s.request(Bytes{0xAB, 0x00, 0x04, 0x00}, 15));  // a window of ours: the bow taken off
    CHECK_EQ(s.takeInjectable(15).size(), 1u);
    s.tick(pressA(), kView, 40);
    const std::vector<Bytes> ready = s.takeInjectable(40);
    CHECK(!ready.empty() && rd16(ready[0].data(), 0) == 0x0190);  // the controller's attack too
}

TEST(session_server_stream_found_again) {
    Session s{Config{}};
    connect(s);
    Bytes merc(90, 0xEE);  // a packet our table does not have yet
    wr16(merc, 0, 0x0302);
    s.onServerData(kMap, merc.data(), merc.size(), 10);
    CHECK_EQ(s.world().actors().size(), 1u);
    Bytes mob(54, 0);
    wr16(mob, 0, 0x0078);
    wr32(mob, 2, 110000002);
    wr16(mob, 14, 1002);
    encodePos3(mob, 46, Cell{103, 100}, 0);
    s.takeLog();
    s.onServerData(kMap, mob.data(), mob.size(), 20);
    CHECK_EQ(s.world().actors().size(), 2u);
    bool told = false;
    for (const std::string& line : s.takeLog())
        told = told || (line.find("found again") != std::string::npos && line.find("90 bytes") != std::string::npos);
    CHECK(told);
    Bytes both = merc;  // and in one read with what came after it
    both.insert(both.end(), mob.begin(), mob.end());
    wr32(mob, 2, 110000003);
    both.insert(both.end(), mob.begin(), mob.end());
    s.onServerData(kMap, both.data(), both.size(), 30);
    CHECK_EQ(s.world().actors().size(), 3u);
}

TEST(session_map_close_resets_connection) {
    Session s{Config{}};
    connect(s);
    s.onClosed(kMap);
    CHECK_EQ(s.mapSocket(), Session::SocketId(0));
    CHECK(!s.canInject());
}

TEST(session_logs_hotkey_bar_arrival) {
    Session s{Config{}};
    connect(s);
    s.takeLog();
    Bytes hk(191, 0);
    wr16(hk, 0, 0x02b9);
    hk[2] = 1;  // slot 0: Bash lv 10
    wr32(hk, 3, 5);
    wr16(hk, 7, 10);
    s.onServerData(kMap, hk.data(), hk.size(), 10);
    bool found = false;
    for (const std::string& line : s.takeLog())
        if (line.find("hotkey bar") != std::string::npos && line.find("1 filled") != std::string::npos) found = true;
    CHECK(found);
}

TEST(session_unobserved_client_send_stops_injection) {
    Session s{Config{}};
    connect(s);
    CHECK(s.canInject());
    s.onUnobserved(kLogin, Direction::ClientToServer);  // some other socket: no effect
    CHECK(s.canInject());
    s.onUnobserved(kMap, Direction::ClientToServer);  // bytes left that we never saw: no boundary is known
    CHECK(!s.canInject());
    CHECK(!s.takeLog().empty());
}

TEST(session_unobserved_server_data_is_looked_past) {
    Session s{Config{}};
    connect(s);
    s.onUnobserved(kMap, Direction::ServerToClient);
    CHECK(s.canInject());  // ours stand on the client's own stream
    Bytes mob(54, 0);
    wr16(mob, 0, 0x0078);
    wr32(mob, 2, 110000002);
    wr16(mob, 14, 1002);
    encodePos3(mob, 46, Cell{103, 100}, 0);
    s.onServerData(kMap, mob.data(), mob.size(), 20);
    CHECK_EQ(s.world().actors().size(), 2u);  // 3.0.29-beta.65: found again with the next read
}

TEST(session_mark_rides_along_with_the_server_reply) {
    Config cfg;
    cfg.mark = MarkStyle::Gasp;  // the "!"
    Session s{cfg};
    connect(s);
    TickOutput o = s.tick(pressA(), kView, 100);  // the Poring becomes the target
    CHECK_EQ(o.mark, 110000001u);
    std::vector<Bytes> ready = s.takeInjectable(100);
    CHECK_EQ(ready.size(), 2u);  // the attack, then a name request: the server answers right away
    CHECK(ready.size() == 2 && rd16(ready[1].data(), 0) == 0x008c && rd32(ready[1].data(), 7) == 110000001u);
    uint8_t buf[64] = {0};
    const Bytes reply = nameReply(110000001);
    std::copy(reply.begin(), reply.end(), buf);
    s.onServerData(kMap, buf, reply.size(), 120);
    CHECK_EQ(s.appendForClient(kMap, buf, reply.size(), sizeof buf, 120), 7u);
    CHECK_EQ(rd16(buf, reply.size()), 0x00c0);  // "!" over the Poring, after the whole reply
    CHECK_EQ(rd32(buf, reply.size() + 2), 110000001u);
    CHECK_EQ(buf[reply.size() + 6], 0);
    CHECK_EQ(s.appendForClient(kMap, buf, reply.size() + 7, sizeof buf, 130), 0u);  // shown once
}

TEST(session_mark_waits_for_a_packet_boundary_and_room) {
    Config cfg;
    cfg.mark = MarkStyle::Gasp;  // the "!"
    Session s{cfg};
    connect(s);
    s.tick(pressA(), kView, 100);
    const Bytes reply = nameReply(110000001);
    uint8_t buf[64] = {0};
    s.onServerData(kMap, reply.data(), 10, 110);  // the client gets the first 10 bytes of the reply
    CHECK_EQ(s.appendForClient(kMap, buf, 10, sizeof buf, 110), 0u);  // never inside a packet
    s.onServerData(kMap, reply.data() + 10, reply.size() - 10, 120);
    const size_t n = reply.size() - 10;
    CHECK_EQ(s.appendForClient(kMap, buf, n, n + 6, 120), 0u);  // a boundary, but no room for 7 bytes
    CHECK_EQ(s.appendForClient(kMap, buf, n, n + 7, 120), 7u);  // exactly enough room
}

TEST(session_mark_only_on_the_map_socket_and_only_while_fresh) {
    Config cfg;
    cfg.mark = MarkStyle::Gasp;  // the "!"
    Session s{cfg};
    connect(s);
    s.tick(pressA(), kView, 100);
    uint8_t buf[64] = {0};
    CHECK_EQ(s.appendForClient(kLogin, buf, 0, sizeof buf, 150), 0u);  // another socket
    CHECK_EQ(s.appendForClient(kMap, buf, 0, sizeof buf, 1200), 0u);   // over a second old: dropped
    CHECK_EQ(s.appendForClient(kMap, buf, 0, sizeof buf, 1210), 0u);
}

TEST(session_mark_off_in_config) {
    Config cfg;
    cfg.mark = MarkStyle::Off;
    Session s{cfg};
    connect(s);
    TickOutput o = s.tick(pressA(), kView, 100);
    CHECK_EQ(o.mark, 110000001u);  // the controller still reports the new target...
    CHECK_EQ(s.takeInjectable(100).size(), 1u);  // ...but no name request goes out
    uint8_t buf[64] = {0};
    CHECK_EQ(s.appendForClient(kMap, buf, 0, sizeof buf, 110), 0u);  // and no "!"
}

TEST(session_mark_switched_off_from_the_menu) {
    Session s{Config{}};
    s.setMark(MarkStyle::Off);
    connect(s);
    TickOutput o = s.tick(pressA(), kView, 100);
    CHECK_EQ(o.mark, 110000001u);
    CHECK_EQ(s.takeInjectable(100).size(), 1u);  // the attack only: no name request
    uint8_t buf[64] = {0};
    CHECK_EQ(s.appendForClient(kMap, buf, 0, sizeof buf, 110), 0u);
}

namespace {

// The client-only packets the pad adds at the next packet boundary, one by one.
std::vector<Bytes> toClient(Session& s, uint32_t now) {
    uint8_t buf[512] = {0};
    const size_t n = s.appendForClient(kMap, buf, 0, sizeof buf, now);
    std::vector<Bytes> out;
    for (size_t o = 0; o + 2 <= n;) {
        const int len = s2cLength(rd16(buf, o));
        if (len <= 0 || o + size_t(len) > n) break;
        out.emplace_back(buf + o, buf + o + len);
        o += size_t(len);
    }
    return out;
}

bool unitState(const Bytes& p, uint32_t id, uint16_t opt2, uint32_t option) {
    return p.size() == 15 && rd16(p.data(), 0) == 0x0229 && rd32(p.data(), 2) == id && rd16(p.data(), 8) == opt2 &&
           rd32(p.data(), 10) == option;
}

// A second monster in view: a Poring at (98, 100), west of us, with some state of its own.
void westPoring(Session& s, uint32_t now, uint32_t option = 0x4) {
    Bytes mob(54, 0);
    wr16(mob, 0, 0x0078);
    wr32(mob, 2, 110000002);
    wr16(mob, 12, uint16_t(option));
    wr16(mob, 14, 1002);
    encodePos3(mob, 46, Cell{98, 100}, 0);
    s.onServerData(kMap, mob.data(), mob.size(), now);
}

PadState rightStick(float rx) {
    PadState p;
    p.connected = true;
    p.rx = rx;
    return p;
}

PadState press(uint16_t buttons) {
    PadState p;
    p.connected = true;
    p.buttons = buttons;
    return p;
}

}  // namespace

TEST(session_sight_mark_stays_on_the_target) {
    Config cfg;
    cfg.mark = MarkStyle::Sight;
    Session s{cfg};
    connect(s);
    s.tick(pressA(), kView, 100);  // the Poring at (102, 100) becomes the target
    const std::vector<Bytes> p = toClient(s, 110);
    CHECK_EQ(p.size(), 1u);  // its state with Sight's fireball, and no "!"
    CHECK(p.size() == 1 && unitState(p[0], 110000001, 0, 0x0001));
    s.tick(press(0), kView, 200);
    CHECK(toClient(s, 210).empty());  // sent once: the client keeps drawing it
}

TEST(session_mark_moves_with_the_target_and_gives_the_old_one_its_state_back) {
    Config cfg;
    cfg.mark = MarkStyle::Ruwach;
    Session s{cfg};
    connect(s);
    westPoring(s, 50);
    s.tick(rightStick(1.0f), kView, 100);  // picks the Poring to the east
    CHECK(toClient(s, 110).size() == 1);
    s.tick(press(0), kView, 200);
    s.tick(rightStick(-1.0f), kView, 300);  // now the one to the west
    std::vector<Bytes> p = toClient(s, 310);
    CHECK_EQ(p.size(), 2u);
    CHECK(p.size() == 2 && unitState(p[0], 110000001, 0, 0));          // as the server showed it
    CHECK(p.size() == 2 && unitState(p[1], 110000002, 0, 0x4 | 0x2000));  // its own state plus the light
    s.tick(press(0), kView, 400);
    s.tick(press(kPadL3), kView, 500);  // the target is cleared
    p = toClient(s, 510);
    CHECK(p.size() == 1 && unitState(p[0], 110000002, 0, 0x4));
}

TEST(session_mark_comes_back_after_the_server_redraws_the_target) {
    Config cfg;
    cfg.mark = MarkStyle::Sight;
    Session s{cfg};
    connect(s);
    s.tick(pressA(), kView, 100);
    toClient(s, 110);
    Bytes poisoned(15, 0);  // the server's own state change for our target
    wr16(poisoned, 0, 0x0229);
    wr32(poisoned, 2, 110000001);
    wr16(poisoned, 8, 0x1);
    s.onServerData(kMap, poisoned.data(), poisoned.size(), 150);
    s.tick(press(0), kView, 200);
    const std::vector<Bytes> p = toClient(s, 210);
    CHECK(p.size() == 1 && unitState(p[0], 110000001, 0x1, 0x0001));
}

TEST(session_poison_mark_tints_the_target) {
    Config cfg;
    cfg.mark = MarkStyle::Poison;
    Session s{cfg};
    connect(s);
    s.tick(pressA(), kView, 100);
    const std::vector<Bytes> p = toClient(s, 110);
    CHECK(p.size() == 1 && unitState(p[0], 110000001, 0x1, 0));
}

TEST(session_mark_styles_borrow_these_states) {
    struct Case {
        MarkStyle style;
        uint16_t opt1;
        uint16_t opt2;
        uint32_t option;
    };
    const Case cases[] = {{MarkStyle::DeadlyPoison, 0, 0x80, 0}, {MarkStyle::Curse, 0, 0x02, 0},
                          {MarkStyle::Silence, 0, 0x04, 0},      {MarkStyle::Stun, 3, 0, 0},
                          {MarkStyle::Sleep, 4, 0, 0},           {MarkStyle::Ruwach, 0, 0, 0x2000}};
    for (const Case& c : cases) {
        Config cfg;
        cfg.mark = c.style;
        Session s{cfg};
        connect(s);
        s.tick(pressA(), kView, 100);
        const std::vector<Bytes> p = toClient(s, 110);
        CHECK(p.size() == 1 && rd16(p[0].data(), 6) == c.opt1 && unitState(p[0], 110000001, c.opt2, c.option));
    }
}

TEST(session_mark_style_changed_from_the_menu) {
    Config cfg;
    cfg.mark = MarkStyle::Sight;
    Session s{cfg};
    connect(s);
    s.tick(pressA(), kView, 100);
    toClient(s, 110);
    s.setMark(MarkStyle::Ruwach);
    s.tick(press(0), kView, 200);
    std::vector<Bytes> p = toClient(s, 210);
    CHECK(p.size() == 1 && unitState(p[0], 110000001, 0, 0x2000));
    s.setMark(MarkStyle::Off);
    s.tick(press(0), kView, 300);
    p = toClient(s, 310);
    CHECK(p.size() == 1 && unitState(p[0], 110000001, 0, 0));
}

TEST(session_mark_leaves_a_monster_that_is_gone_alone) {
    Config cfg;
    cfg.mark = MarkStyle::Sight;
    Session s{cfg};
    connect(s);
    s.tick(pressA(), kView, 100);
    toClient(s, 110);
    Bytes gone(7, 0);
    wr16(gone, 0, 0x0080);
    wr32(gone, 2, 110000001);
    gone[6] = 1;  // died
    s.onServerData(kMap, gone.data(), gone.size(), 150);
    s.tick(press(0), kView, 200);
    CHECK(toClient(s, 210).empty());  // nothing to give back: the client dropped it
}

TEST(session_mark_dropped_with_the_connection_or_a_desync) {
    Session s{Config{}};
    connect(s);
    s.tick(pressA(), kView, 100);
    Bytes junk = {0x01, 0x00, 0xaa, 0xbb};  // 0x0001 is not a server packet
    s.onServerData(kMap, junk.data(), junk.size(), 110);
    uint8_t buf[64] = {0};
    CHECK_EQ(s.appendForClient(kMap, buf, junk.size(), sizeof buf, 110), 0u);  // the stream is lost
    Session s2{Config{}};
    connect(s2);
    s2.tick(pressA(), kView, 100);
    s2.onClosed(kMap);
    connect(s2);  // a new map server connection
    CHECK_EQ(s2.appendForClient(kMap, buf, 0, sizeof buf, 150), 0u);
}

TEST(session_client_walk_requests_teach_the_camera) {
    Session s{Config{}};
    connect(s);
    PadState walk;
    walk.connected = true;
    walk.lx = 1.0f;
    s.tick(walk, kView, 100);  // the pad holds the walking point right of the centre
    const Bytes req = buildWalk(Cell{100, 107});
    s.onClientSent(kMap, req.data(), req.size(), 110);  // and the client walks north
    CHECK_EQ(s.controller().camera().samples(), 1u);
    CHECK(std::fabs(s.controller().camera().radians() - 3.14159265358979323846 / 2) < 1e-6);
}

TEST(session_client_skill_resumes_the_pad_attack) {
    Session s{Config{}};
    connect(s);
    s.tick(pressA(), kView, 100);
    s.takeInjectable(100);
    PadState none;
    none.connected = true;
    s.tick(none, kView, 150);
    const Bytes skill = buildSkillToId(46, 10, 110000001);  // Double Strafe from the keyboard
    s.onClientSent(kMap, skill.data(), skill.size(), 200);
    s.tick(none, kView, 500);
    const std::vector<Bytes> ready = s.takeInjectable(500);
    CHECK_EQ(ready.size(), 1u);
    CHECK(!ready.empty() && rd16(ready[0].data(), 0) == 0x0190);
}

TEST(session_new_map_forgets_the_camera_turn) {
    Session s{Config{}};
    connect(s);
    PadState walk;
    walk.connected = true;
    walk.lx = 1.0f;
    s.tick(walk, kView, 100);
    const Bytes req = buildWalk(Cell{100, 107});
    s.onClientSent(kMap, req.data(), req.size(), 110);
    CHECK_EQ(s.controller().camera().samples(), 1u);
    Bytes change(size_t(s2cLength(0x0091)), 0);  // the client may set its camera back on a new map
    wr16(change, 0, 0x0091);
    std::memcpy(change.data() + 2, "prontera.gat", 12);
    wr16(change, 18, 150);
    wr16(change, 20, 150);
    s.onServerData(kMap, change.data(), change.size(), 200);
    CHECK_EQ(s.world().selfPos(200), (Cell{150, 150}));
    CHECK_EQ(s.controller().camera().samples(), 0u);
}

// 3.0.29-beta.67: while a map loads the server passes over whatever it is asked (clif_parse: nobody stands there yet);
// once the client says the map is there (0x007d) a walk held is asked for anew at once - by the one it never saw it was
// not for a second more
TEST(session_walk_held_over_a_map_load_goes_on_with_it) {
    Session s{Config{}};
    connect(s);
    s.control().setLook(0, 1);
    PadState walk;
    walk.connected = walk.keyWalk = true;
    walk.ly = 1.0f;
    CHECK_EQ(s.tick(walk, kView, 100).packets.size(), size_t(1));
    Bytes change(size_t(s2cLength(0x0091)), 0);
    wr16(change, 0, 0x0091);
    std::memcpy(change.data() + 2, "alberta.gat", 11);
    wr16(change, 18, 170);
    wr16(change, 20, 168);
    s.onServerData(kMap, change.data(), change.size(), 200);
    CHECK_EQ(s.tick(walk, kView, 210).packets.size(), size_t(1));  // the map not there yet: nobody reads these
    CHECK_EQ(s.tick(walk, kView, 900).packets.size(), size_t(1));
    CHECK(s.tick(walk, kView, 990).packets.empty());
    Bytes there(2, 0);
    wr16(there, 0, 0x007d);
    s.onClientSent(kMap, there.data(), there.size(), 1000);
    const TickOutput o = s.tick(walk, kView, 1010);
    CHECK(o.packets.size() == 1 && decodePos3(o.packets[0].data(), 5) == (Cell{170, 169}));
}

TEST(session_logs_what_follows_a_stick_release) {
    Session s{Config{}};
    connect(s);
    PadState walk;
    walk.connected = true;
    walk.lx = 1.0f;
    s.tick(walk, kView, 100);
    s.takeLog();
    const Bytes during = buildWalk(Cell{108, 100});
    s.onClientSent(kMap, during.data(), during.size(), 150);  // while the stick walks: not logged
    CHECK(s.takeLog().empty());
    PadState none;
    none.connected = true;
    s.tick(none, kView, 200);  // released
    s.takeLog();
    const Bytes after = buildWalk(Cell{95, 100});
    s.onClientSent(kMap, after.data(), after.size(), 230);
    Bytes ok(size_t(s2cLength(0x0087)), 0);  // the server's answer: walking us west
    wr16(ok, 0, 0x0087);
    encodePos6(ok, 6, Cell{100, 100}, Cell{95, 100});
    s.onServerData(kMap, ok.data(), ok.size(), 260);
    bool client = false, server = false;
    for (const std::string& line : s.takeLog()) {
        client = client || line == "after the stick: the client asks to walk to (95,100); we are at (100,100)";
        server = server || line == "after the stick: the server walks us (100,100) -> (95,100)";
    }
    CHECK(client);
    CHECK(server);
    s.onClientSent(kMap, after.data(), after.size(), 1800);  // 1.6 s after the release: quiet again
    CHECK(s.takeLog().empty());
}

TEST(session_logs_hotkey_changes) {
    Session s{Config{}};
    connect(s);
    s.takeLog();
    Bytes change(11, 0);
    wr16(change, 0, 0x02ba);
    wr16(change, 2, 0);  // F1, first row
    change[4] = 1;
    wr32(change, 5, 46);
    wr16(change, 9, 10);
    s.onClientSent(kMap, change.data(), change.size(), 10);
    wr16(change, 2, 9);  // F1 of the second row
    s.onClientSent(kMap, change.data(), change.size(), 20);
    const std::vector<std::string> lines = s.takeLog();
    CHECK_EQ(lines.size(), 2u);
    CHECK(lines.size() == 2 && lines[0] == "hotkey bar: F1 = skill 46 lv 10");
    CHECK(lines.size() == 2 && lines[1] == "hotkey bar: row 2 F1 = skill 46 lv 10");
}

TEST(session_logs_the_client_bar_when_it_changes) {
    Session s{Config{}};
    connect(s);
    s.takeLog();
    std::array<ClientBarSlot, kClientBarSlots> bar{};
    s.setClientBar(bar);
    std::vector<std::string> lines = s.takeLog();
    CHECK(lines.size() == 1 && lines[0] == "hotkey bar from the client: empty");
    bar[0].kind = ClientBarSlot::Kind::Skill;
    bar[0].name = "AC_DOUBLE";
    bar[0].level = 10;
    bar[5].kind = ClientBarSlot::Kind::Item;
    bar[5].name = "Red Potion";
    bar[5].itemIndex = 7;
    s.setClientBar(bar);
    lines = s.takeLog();
    CHECK(lines.size() == 1 &&
          lines[0] == "hotkey bar from the client: F1 skill AC_DOUBLE lv 10, F6 item Red Potion (index 7)");
    s.setClientBar(bar);  // read again, unchanged: quiet
    CHECK(s.takeLog().empty());
    bar[5].itemIndex = 0;  // used up
    s.setClientBar(bar);
    lines = s.takeLog();
    CHECK(lines.size() == 1 &&
          lines[0] == "hotkey bar from the client: F1 skill AC_DOUBLE lv 10, F6 item Red Potion (none left)");
    CHECK(s.world().hotkeysKnown());
}

namespace {

size_t bindRow(uint16_t button) {
    for (size_t i = 0; i < kBindableButtons.size(); ++i)
        if (kBindableButtons[i] == button) return i;
    return 0;
}

}  // namespace

TEST(session_picks_the_characters_layout) {
    Profiles p;
    p.characters[kChar].bindings = defaultBindings();
    p.characters[kChar].bindings[bindRow(kPadX)] = Action{Action::Kind::Attack, 0};
    Session s{Config{}};
    s.setProfiles(p);
    CHECK(s.controller().bindings() == p.fallback);  // nobody logged in yet
    connect(s);
    CHECK_EQ(s.charId(), kChar);
    CHECK(s.controller().bindings()[bindRow(kPadX)] == (Action{Action::Kind::Attack, 0}));
}

TEST(session_unknown_character_gets_the_default) {
    Profiles p;
    p.fallback[bindRow(kPadA)] = Action{};
    p.characters[999].bindings = defaultBindings();
    Session s{Config{}};
    s.setProfiles(p);
    connect(s);
    CHECK(s.controller().bindings() == p.fallback);
}

TEST(session_asks_for_its_own_name) {
    Session s{Config{}};
    connect(s);
    s.askOwnName(100);  // the menu opened
    const std::vector<Bytes> ready = s.takeInjectable(100);
    CHECK_EQ(ready.size(), 1u);
    CHECK(ready.size() == 1 && rd16(ready[0].data(), 0) == 0x008c && rd32(ready[0].data(), 7) == kSelf);
    s.askOwnName(200);
    CHECK(s.takeInjectable(200).empty());  // once per connection
    Bytes reply(30, 0);
    wr16(reply, 0, 0x0095);
    wr32(reply, 2, kSelf);
    std::memcpy(reply.data() + 6, "Hunter", 6);
    s.onServerData(kMap, reply.data(), reply.size(), 250);
    CHECK(s.charName() == "Hunter");
}

TEST(session_saves_the_layout_for_the_character) {
    Session s{Config{}};
    Bindings b = defaultBindings();
    b[bindRow(kPadL3)] = Action{Action::Kind::Slot, 20};
    s.saveBindings(b);  // before logging in: the default layout
    CHECK(s.profiles().fallback == b);
    connect(s);
    Bytes reply(30, 0);
    wr16(reply, 0, 0x0095);
    wr32(reply, 2, kSelf);
    std::memcpy(reply.data() + 6, "Hunter", 6);
    s.onServerData(kMap, reply.data(), reply.size(), 50);
    b[bindRow(kPadA)] = Action{};
    s.saveBindings(b);
    CHECK(s.profiles().characters.count(kChar) == 1);
    CHECK(s.profiles().characters.count(kChar) && s.profiles().characters.at(kChar).name == "Hunter");
    CHECK(s.profiles().characters.count(kChar) && s.profiles().characters.at(kChar).bindings == b);
    CHECK(s.controller().bindings() == b);
}

// 3.0.11-beta.95 (the owner on the ring: «устраивает»): with the ring drawn the pad's fake mark is off; the name
// request on a new target stays - its reply brings the target's HP % for the bar
TEST(session_ring_drawn_no_mark_but_the_name_request) {
    Config cfg;
    cfg.mark = MarkStyle::Sight;
    Session s{cfg};
    s.setRing(true);
    connect(s);
    const TickOutput o = s.tick(pressA(), kView, 100);
    CHECK_EQ(o.mark, 110000001u);
    const std::vector<Bytes> ready = s.takeInjectable(100);
    CHECK(ready.size() == 2 && rd16(ready[1].data(), 0) == 0x008c && rd32(ready[1].data(), 7) == 110000001u);
    CHECK(toClient(s, 110).empty());  // no state, no "!"
}

TEST(session_ring_switched_on_gives_the_marked_target_its_state_back) {
    Config cfg;
    cfg.mark = MarkStyle::Sight;
    Session s{cfg};
    connect(s);
    s.tick(pressA(), kView, 100);
    CHECK_EQ(toClient(s, 110).size(), 1u);  // marked
    s.setRing(true);
    s.tick(press(0), kView, 200);
    const std::vector<Bytes> p = toClient(s, 210);
    CHECK(p.size() == 1 && unitState(p[0], 110000001, 0, 0));  // as the server showed it
}

// 3.0.11-beta.130 (the network plan's step 5, the own walk at once): the client's own walk request (0x00a7) handed to
// the driver once - the cell it asked for - whatever the pad does with it
TEST(session_hands_the_clients_walk_request_once) {
    Session s{Config{}};
    connect(s);
    CHECK(!s.takeWalkAsked().has_value());
    const Bytes req = buildWalk(Cell{104, 98});
    s.onClientSent(kMap, req.data(), req.size(), 110);
    const std::optional<Cell> w = s.takeWalkAsked();
    CHECK(w.has_value());
    if (w) CHECK(w->x == 104 && w->y == 98);
    CHECK(!s.takeWalkAsked().has_value());  // once
}

// 3.0.29-beta.70 (core/npc_turns): whom the client answered in a talk, once
TEST(session_hands_the_npcs_the_client_answered) {
    Session s{Config{}};
    connect(s);
    CHECK(s.takeNpcAnswers().empty());
    Bytes two(6, 0);
    wr16(two, 0, 0x00b9);
    wr32(two, 2, 11);
    const Bytes close = buildNpcClose(22);
    two.insert(two.end(), close.begin(), close.end());
    s.onClientSent(kMap, two.data(), 8, 10);  // cut in the second
    CHECK(s.takeNpcAnswers() == std::vector<uint32_t>{11});
    s.onClientSent(kMap, two.data() + 8, two.size() - 8, 20);
    CHECK(s.takeNpcAnswers() == std::vector<uint32_t>{22});
    CHECK(s.takeNpcAnswers().empty());
    for (int i = 0; i < 100; ++i) s.onClientSent(kMap, close.data(), close.size(), 30);  // and nobody takes them
    CHECK_EQ(s.takeNpcAnswers().size(), size_t(8));
}

// 3.0.19-beta.19 (the testers: «с далека то він просто підходить і касту нема»): a skill the client asks for on a
// target goes to the log with how far apart by the server's walks, then the server's answer or its silence
TEST(session_logs_a_skill_asked_on_a_target_and_the_answer) {
    Session s{Config{}};
    connect(s);
    s.takeLog();
    const Bytes ask = buildSkillToId(271, 5, 110000001);  // Asura on the Poring two cells off
    s.onClientSent(kMap, ask.data(), ask.size(), 100);
    const auto logged = [&s](const char* part) {
        bool found = false;
        for (const std::string& line : s.takeLog()) found = found || line.find(part) != std::string::npos;
        return found;
    };
    CHECK(logged("skill 271 lv 5 on 110000001 - 2 cells apart"));
    s.tick(PadState{}, kView, 100 + SkillWatch::kWaitMs + 10);
    CHECK(logged("no answer from the server"));
    s.onClientSent(kMap, ask.data(), ask.size(), 5000);
    s.takeLog();
    Bytes hit(33, 0);  // 0x01de: <skill>.W <src>.L <dst>.L ...
    wr16(hit, 0, 0x01de);
    wr16(hit, 2, 271);
    wr32(hit, 4, kSelf);
    wr32(hit, 8, 110000001);
    s.onServerData(kMap, hit.data(), hit.size(), 5100);
    CHECK(logged("the server used it in 100 ms"));
}

// 3.0.19-beta.19 (the testers: «на ходу зміню сетап а він не усоряеться» - Bloody Axe): the server's walking speed
// for us (0x00b0 SP_SPEED) in the log as it changes - the next report shows whether the server sped us up
TEST(session_logs_our_walking_speed_as_the_server_changes_it) {
    Session s{Config{}};
    connect(s);
    s.takeLog();
    const auto speed = [&s](uint32_t ms, uint32_t now) {
        Bytes b(8, 0);
        wr16(b, 0, 0x00b0);
        wr16(b, 2, 0);  // SP_SPEED
        wr32(b, 4, ms);
        s.onServerData(kMap, b.data(), b.size(), now);
    };
    const auto logged = [&s](const char* part) {
        bool found = false;
        for (const std::string& line : s.takeLog()) found = found || line.find(part) != std::string::npos;
        return found;
    };
    speed(150, 10);
    CHECK(logged("walking speed 150 ms a cell"));
    speed(150, 20);
    CHECK(!logged("walking speed"));  // the same: not again
    speed(112, 30);
    CHECK(logged("walking speed 112 ms a cell (was 150)"));
}

// 3.0.22-beta.32 (the client's MCP: «чтобы ты мог ходить»): a walk the driver asks for itself - queued as the
// controller's requests are, out at the next boundary; none with no healthy map server connection
TEST(session_takes_a_walk_of_the_driver_s_own) {
    Session none{Config{}};
    CHECK(!none.request(buildWalk(Cell{156, 204}), 0));
    Session s{Config{}};
    connect(s);
    CHECK(s.request(buildWalk(Cell{156, 204}), 100));
    const std::vector<Bytes> ready = s.takeInjectable(100);
    CHECK_EQ(ready.size(), 1u);
    CHECK(!ready.empty() && rd16(ready[0].data(), 0) == 0x00a7);
    CHECK(parseWalkRequest(ready[0]).has_value() && parseWalkRequest(ready[0])->x == 156);
}
