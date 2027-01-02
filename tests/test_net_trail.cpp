// 3.0.20-beta.60 (the owner: «есть какой-то глюк, в котором клиент выбрасывает с дисконнектом, надо его отловить»;
// the server's keeper: «раньше это происходило при перелогине/смене чара ... после первого входа выкинуло или после
// перезахода? и сколько времени прошло после выхода и повторного входа»): the trail of the game's connections tells a
// drop's story - which server, how it ended, how long it lived, what was closed before it and by whom
#include <string>
#include <vector>

#include "core/net_trail.hpp"
#include "test.hpp"

using namespace uagfx;
using nettrail::Closer;
using nettrail::Mode;
using nettrail::Role;

namespace {

constexpr uint32_t kIp = 0x0100007Fu;  // 127.0.0.1

bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

// a login as the game makes it: the account server asked and left, the character server, then the map's
void login(nettrail::Trail& t, uint32_t at, uint32_t firstSocket) {
    t.connected(at, firstSocket, kIp, 6900, Role::Account, true, 0);
    t.received(at + 100, firstSocket, 79, 0);
    const uint8_t list[4] = {0x69, 0x00, 79, 0};
    t.packet(at + 100, Mode::Login, 0x0069, list, sizeof list);
    t.closed(at + 120, firstSocket, Closer::Game);
    t.connected(at + 130, firstSocket + 4, kIp, 6121, Role::Char, true, 0);
    t.received(at + 300, firstSocket + 4, 500, 0);
    const uint8_t zone[4] = {0x71, 0x00, 1, 0};
    t.packet(at + 900, Mode::Login, 0x0071, zone, sizeof zone);
    t.closed(at + 910, firstSocket + 4, Closer::Game);
    t.connected(at + 920, firstSocket + 8, kIp, 5121, Role::Zone, true, 0);
}

}  // namespace

TEST(trail_the_server_closing_after_a_relogin_tells_the_whole_story) {
    nettrail::Trail t;
    login(t, 1000, 100);
    t.received(2000, 108, 11, 0);
    const uint8_t entered[4] = {0x73, 0x00, 1, 0};
    t.packet(2000, Mode::Game, 0x0073, entered, sizeof entered);
    for (uint32_t ms = 2100; ms < 60000; ms += 100) t.polled(ms, Mode::Game, true);
    // back to the characters: the server's leave, the game shuts the map's connection itself
    const uint8_t restart[3] = {0xB3, 0x00, 1};
    t.packet(60000, Mode::Game, 0x00B3, restart, sizeof restart);
    t.closed(60010, 108, Closer::Game);
    CHECK(!t.dropPending(60010));
    t.connected(60020, 112, kIp, 6121, Role::Char, true, 0);
    t.received(60200, 112, 500, 0);
    t.closed(65700, 112, Closer::Game);
    t.connected(65710, 116, kIp, 5121, Role::Zone, true, 0);
    t.sent(65720, 116, 19, 0);
    t.received(66000, 116, 11, 0);
    t.packet(66000, Mode::Game, 0x0073, entered, sizeof entered);
    t.polled(66100, Mode::Game, true);
    // 800 ms after the second entry the server closes it: the read returns 0, the game's connection shuts the socket
    t.received(66510, 116, 0, 0);
    t.closed(66510, 116, Closer::AfterRecv);
    t.polled(66510, Mode::Game, false);
    CHECK(t.dropPending(66510));
    const nettrail::Drop d = t.takeDrop();
    CHECK(!t.dropPending(66510));
    CHECK_EQ(int(d.role), int(Role::Zone));
    CHECK_EQ(int(d.mode), int(Mode::Game));
    CHECK(d.closedByServer);
    CHECK(!d.notice);
    CHECK_EQ(d.error, 0);
    CHECK_EQ(d.ageMs, 800u);
    CHECK_EQ(d.idleInMs, 510u);
    CHECK_EQ(d.ofRole, 2);
    CHECK_EQ(d.restarts, 1);
    CHECK(d.hadBefore);
    CHECK_EQ(int(d.beforeRole), int(Role::Char));
    CHECK_EQ(int(d.beforeBy), int(Closer::Game));
    CHECK_EQ(d.sinceBeforeMs, 10u);
    CHECK_EQ(d.in, uint64_t(11));
    CHECK_EQ(d.out, uint64_t(19));
    CHECK_EQ(d.lastIds.size(), size_t(1));
    CHECK_EQ(int(d.lastIds[0]), 0x0073);
    const std::string said = t.summary(d, "prontera");
    CHECK(has(said, "сервер карти"));
    CHECK(has(said, "закрив з'єднання"));
    CHECK(has(said, "2-ге"));
    CHECK(has(said, "prontera"));
    CHECK(has(said, "повернень до вибору персонажа: 1"));
}

TEST(trail_the_servers_notice_is_a_drop_with_its_code) {
    nettrail::Trail t;
    login(t, 0, 100);
    t.received(1000, 108, 3, 0);
    const uint8_t notice[3] = {0x81, 0x00, 8};
    t.packet(1000, Mode::Game, 0x0081, notice, sizeof notice);
    CHECK(!t.dropPending(1000));  // its connection's end may follow at once: one drop of the two
    t.closed(1005, 108, Closer::Game);
    t.polled(1100, Mode::Game, true);
    CHECK(!t.dropPending(1100));
    CHECK(t.dropPending(1000 + nettrail::kNoticeJoinMs));
    const nettrail::Drop d = t.takeDrop();
    CHECK(d.notice);
    CHECK_EQ(d.noticeCode, 8);
    CHECK_EQ(int(d.role), int(Role::Zone));
    CHECK(has(t.summary(d, ""), "код 8"));
    CHECK(has(t.summary(d, ""), "пам'ятає попередній вхід"));
}

TEST(trail_a_notice_and_the_end_after_it_are_one_drop) {
    nettrail::Trail t;
    login(t, 0, 100);
    const uint8_t notice[3] = {0x81, 0x00, 2};
    t.packet(1000, Mode::Game, 0x0081, notice, sizeof notice);
    t.received(1200, 108, 0, 0);
    t.closed(1200, 108, Closer::AfterRecv);
    t.polled(1200, Mode::Game, false);
    CHECK(t.dropPending(1200));
    const nettrail::Drop d = t.takeDrop();
    CHECK(d.notice);
    CHECK_EQ(d.noticeCode, 2);
    CHECK(d.closedByServer);
    CHECK(!t.dropPending(1200 + nettrail::kNoticeJoinMs));
}

// 3.0.29-beta.72: the game shows «Someone has Logged in with this ID.» at the notice itself - what it was is asked for
// then, not three seconds later when the drop is told
TEST(trail_a_notice_is_there_to_ask_for_before_it_is_told) {
    const uint8_t notice[3] = {0x81, 0x00, 2};
    nettrail::Trail t;
    login(t, 0, 100);
    CHECK(!t.untold());
    t.ownShop(true);
    t.packet(1000, Mode::Game, 0x0081, notice, sizeof notice);
    CHECK(!t.dropPending(1000));  // its connection's end is waited for
    const nettrail::Drop* d = t.untold();
    CHECK(d != nullptr);
    if (!d) return;
    CHECK_EQ(int(d->ms), 1000);
    CHECK(d->notice && d->vending);
    CHECK_EQ(d->noticeCode, 2);
    CHECK_EQ(int(d->mode), int(Mode::Game));
    CHECK_EQ(int(d->role), int(Role::Zone));
    CHECK(d->ageMs > 0);
    t.received(1200, 108, 0, 0);
    t.closed(1200, 108, Closer::AfterRecv);
    t.polled(1200, Mode::Game, false);
    d = t.untold();
    CHECK(d != nullptr && d->noticeCode == 2 && d->ms == 1000);  // joined with its end: the same one
    t.takeDrop();
    CHECK(!t.untold());
}

// 3.0.29-beta.72: at the login it is the server asked last that answers - the account server before the characters'
TEST(trail_a_notice_at_the_login_is_of_the_server_asked_last) {
    const uint8_t closed[3] = {0x81, 0x00, 1};
    nettrail::Trail t;
    t.connected(1000, 100, kIp, 6900, Role::Account, true, 0);
    t.packet(1030, Mode::Login, 0x0081, closed, sizeof closed);
    const nettrail::Drop* d = t.untold();
    CHECK(d && d->notice && d->noticeCode == nettrail::kNoticeClosed);
    CHECK(d && d->mode == Mode::Login && d->role == Role::Account && d->ms == 1030);
    nettrail::Trail u;
    u.connected(1000, 100, kIp, 6900, Role::Account, true, 0);
    u.closed(1100, 100, Closer::Game);
    u.connected(1110, 104, kIp, 6121, Role::Char, true, 0);
    u.packet(1300, Mode::Login, 0x0081, closed, sizeof closed);
    d = u.untold();
    CHECK(d && d->notice && d->role == Role::Char);
}

TEST(trail_the_players_own_leaving_is_no_drop) {
    nettrail::Trail t;
    login(t, 0, 100);
    const uint8_t quit[4] = {0x8B, 0x01, 0, 0};
    t.packet(5000, Mode::Game, 0x018B, quit, sizeof quit);
    t.closed(5010, 108, Closer::Game);
    t.polled(5100, Mode::Game, true);
    CHECK(!t.dropPending(5100 + nettrail::kNoticeJoinMs));
    CHECK(!t.mapLost());
}

// 3.0.29-beta.71: TestHD's second window took its login; the first one, thrown out, stood behind the server's box and
// its card in the windows' panel showed the character whole, as if it played on
TEST(trail_a_character_without_its_map_server_is_told_till_the_next_map_connection) {
    const uint8_t notice[3] = {0x81, 0x00, 2};
    nettrail::Trail byNotice;
    CHECK(!byNotice.mapLost());
    login(byNotice, 0, 100);
    byNotice.polled(900, Mode::Game, true);
    CHECK(!byNotice.mapLost());
    byNotice.packet(1000, Mode::Game, 0x0081, notice, sizeof notice);
    CHECK(byNotice.mapLost());  // at the notice: the box is up, its connection's end may come seconds later
    byNotice.takeDrop();
    CHECK(byNotice.mapLost());  // told or not

    nettrail::Trail byEnd;
    login(byEnd, 0, 100);
    byEnd.received(1200, 108, 0, 0);
    byEnd.closed(1200, 108, Closer::AfterRecv);
    byEnd.polled(1200, Mode::Game, false);
    CHECK(byEnd.mapLost());
    // back through the login: the account's and the character's servers are not the map's
    byEnd.connected(5000, 112, kIp, 6900, Role::Account, true, 0);
    byEnd.connected(5100, 116, kIp, 6121, Role::Char, true, 0);
    CHECK(byEnd.mapLost());
    byEnd.connected(5200, 120, kIp, 5121, Role::Zone, false, 10061);  // did not start
    CHECK(byEnd.mapLost());
    byEnd.connected(5300, 124, kIp, 5121, Role::Zone, true, 0);
    CHECK(!byEnd.mapLost());

    nettrail::Trail atTheCharacters;  // the character list's own server lost: no character in a world
    atTheCharacters.connected(0, 104, kIp, 6121, Role::Char, true, 0);
    atTheCharacters.received(400, 104, 0, 0);
    atTheCharacters.closed(400, 104, Closer::AfterRecv);
    atTheCharacters.polled(400, Mode::Login, false);
    CHECK(!atTheCharacters.mapLost());
}

TEST(trail_a_read_that_would_block_ends_nothing) {
    nettrail::Trail t;
    login(t, 0, 100);
    t.received(1000, 108, -1, nettrail::kWouldBlock);
    t.received(1010, 108, -1, nettrail::kNotConnected);
    t.sent(1020, 108, -1, nettrail::kWouldBlock);
    t.polled(1030, Mode::Game, true);
    CHECK(!t.dropPending(1030));
    CHECK(!t.links().back().ended);
    CHECK(!t.links().back().sendFailed);
}

TEST(trail_a_reset_names_its_error) {
    nettrail::Trail t;
    login(t, 0, 100);
    t.received(1000, 108, 50, 0);
    t.received(9000, 108, -1, 10054);
    t.closed(9000, 108, Closer::AfterRecv);
    t.polled(9000, Mode::Game, false);
    const nettrail::Drop d = t.takeDrop();
    CHECK(!d.closedByServer);
    CHECK_EQ(d.error, 10054);
    CHECK(!d.sending);
    CHECK_EQ(d.idleInMs, 8000u);
    CHECK(has(t.summary(d, "payon"), "10054"));
    CHECK(has(t.summary(d, "payon"), "скинуто"));
}

TEST(trail_a_write_that_fails_drops_too) {
    nettrail::Trail t;
    login(t, 0, 100);
    t.sent(4000, 108, -1, 10053);
    t.closed(4000, 108, Closer::AfterSend);
    t.polled(4000, Mode::Game, false);
    const nettrail::Drop d = t.takeDrop();
    CHECK(d.sending);
    CHECK_EQ(d.error, 10053);
    CHECK_EQ(d.ofRole, 1);
    CHECK_EQ(d.restarts, 0);
}

TEST(trail_a_drop_in_the_login_mode_is_the_character_servers) {
    nettrail::Trail t;
    t.connected(0, 100, kIp, 6900, Role::Account, true, 0);
    t.closed(100, 100, Closer::Game);
    t.connected(110, 104, kIp, 6121, Role::Char, true, 0);
    t.received(400, 104, 0, 0);
    t.closed(400, 104, Closer::AfterRecv);
    t.polled(400, Mode::Login, false);
    const nettrail::Drop d = t.takeDrop();
    CHECK_EQ(int(d.role), int(Role::Char));
    CHECK_EQ(int(d.mode), int(Mode::Login));
    CHECK(d.hadBefore);
    CHECK_EQ(int(d.beforeRole), int(Role::Account));
    CHECK(has(t.summary(d, ""), "сервер персонажів"));
}

TEST(trail_a_connect_that_does_not_start_is_no_drop) {
    nettrail::Trail t;
    t.connected(0, 100, kIp, 6900, Role::Account, false, 10061);
    t.closed(0, 100, Closer::AfterConnect);
    t.polled(10, Mode::Login, true);
    CHECK(!t.dropPending(10 + nettrail::kNoticeJoinMs));
    CHECK_EQ(int(t.events().front().what), int(nettrail::What::ConnectFailed));
}

TEST(trail_the_loops_long_pause_before_a_drop_is_told) {
    nettrail::Trail t;
    login(t, 0, 100);
    for (uint32_t ms = 1000; ms <= 3000; ms += 100) t.polled(ms, Mode::Game, true);
    t.polled(9500, Mode::Game, true);  // the game stood for 6.5 s
    t.polled(9600, Mode::Game, true);
    t.received(9700, 108, 0, 0);
    t.closed(9700, 108, Closer::AfterRecv);
    t.polled(9700, Mode::Game, false);
    const nettrail::Drop d = t.takeDrop();
    CHECK_EQ(d.gapMs, 6500u);
    CHECK(has(t.summary(d, ""), "не опитувала мережу"));
    // a pause long ago is not this drop's
    nettrail::Trail u;
    login(u, 0, 100);
    u.polled(1000, Mode::Game, true);
    u.polled(8000, Mode::Game, true);
    for (uint32_t ms = 8100; ms <= 60000; ms += 100) u.polled(ms, Mode::Game, true);
    u.received(60100, 108, 0, 0);
    u.closed(60100, 108, Closer::AfterRecv);
    u.polled(60100, Mode::Game, false);
    CHECK_EQ(u.takeDrop().gapMs, 0u);
}

// 3.0.26-beta.26 (R-84HRND: the game's loop stood 1 min 30 s with its window behind, then the map server's read
// failed - why it stood, the drop alone could not say): Windows' clock without sleep beside the game's - the part
// of the pause the computer slept through told, the part awake left for the watchers (the drop told at once still:
// the game's «Disconnected» box reads it as it comes up)
TEST(trail_a_pause_the_computer_slept_through_says_so) {
    nettrail::Trail t;
    login(t, 0, 100);
    for (uint32_t ms = 1000; ms <= 3000; ms += 100) t.polled(ms, Mode::Game, true, 500000 + ms);
    t.polled(93000, Mode::Game, true, 505000);  // 90 s by the game's clock, 2 s awake: 88 s asleep
    t.received(93400, 108, 0, 0);
    t.closed(93400, 108, Closer::AfterRecv);
    t.polled(93400, Mode::Game, false, 505400);
    CHECK(t.dropPending(93400));
    nettrail::Drop d = t.takeDrop();
    CHECK_EQ(d.gapMs, 90000u);
    CHECK(d.sleepKnown);
    CHECK_EQ(d.sleptMs, 88000u);
    CHECK_EQ(nettrail::awakeOf(d), 2000u);  // too short to ask the watchers about
    CHECK(has(t.summary(d, ""), "не опитувала мережу 1 хв 30 с. З цієї паузи комп'ютер спав 1 хв 28 с."));
    CHECK(has(t.text(d, nettrail::Clock{}, "v", {}), "the computer asleep 1 min 28 s of it"));
    // asleep a part, the rest the whole game stood: both told
    d.sleptMs = 30000, d.wholeMs = 60000;
    CHECK_EQ(nettrail::awakeOf(d), 60000u);
    CHECK(has(t.summary(d, ""), "комп'ютер спав 30,0 с. Стояла вся гра, усі її потоки, 1 хв 00 с."));
}

TEST(trail_a_long_pause_awake_tells_what_stood) {
    nettrail::Trail t;
    login(t, 0, 100);
    for (uint32_t ms = 1000; ms <= 3000; ms += 100) t.polled(ms, Mode::Game, true, 7000 + ms);
    t.polled(93000, Mode::Game, true, 100000);  // awake all the while
    t.received(93400, 108, 0, 0);
    t.closed(93400, 108, Closer::AfterRecv);
    t.polled(93400, Mode::Game, false, 100400);
    nettrail::Drop d = t.takeDrop();
    CHECK(d.sleepKnown && d.sleptMs == 0);
    CHECK_EQ(nettrail::awakeOf(d), 90000u);
    CHECK(has(t.summary(d, ""), "Комп'ютер при цьому не спав."));
    CHECK(!has(t.summary(d, ""), "спав 1"));
    CHECK(has(t.text(d, nettrail::Clock{}, "v", {}), "the computer awake all the while"));
    d.wholeMs = 89500;  // the trail's own watcher thread stood too: the whole game
    CHECK(has(t.summary(d, ""), "Комп'ютер при цьому не спав. Стояла вся гра, усі її потоки, 1 хв 29 с."));
    CHECK(has(t.text(d, nettrail::Clock{}, "v", {}),
              "the whole game stood - the trail's watcher thread too, 1 min 29 s"));
    d.wholeMs = 0;
    d.stoodAt = "MsgWaitForMultipleObjectsEx from DDRAW.dll 99.0%, Sleep from DDRAW.dll 1.0%";
    CHECK(has(t.summary(d, ""), "Потік гри стояв у MsgWaitForMultipleObjectsEx from DDRAW.dll 99.0%."));
    CHECK(has(t.text(d, nettrail::Clock{}, "v", {}), "the game's thread stood in MsgWaitForMultipleObjectsEx from "
                                                       "DDRAW.dll 99.0%, Sleep from DDRAW.dll 1.0%"));
    // no clock without sleep given (as before): nothing said of the computer's sleep
    nettrail::Trail u;
    login(u, 0, 100);
    for (uint32_t ms = 1000; ms <= 3000; ms += 100) u.polled(ms, Mode::Game, true);
    u.polled(93000, Mode::Game, true);
    u.received(93400, 108, 0, 0);
    u.closed(93400, 108, Closer::AfterRecv);
    u.polled(93400, Mode::Game, false);
    const nettrail::Drop e = u.takeDrop();
    CHECK(!e.sleepKnown && e.sleptMs == 0);
    CHECK_EQ(nettrail::awakeOf(e), 90000u);  // all of it, as far as known
    CHECK(!has(u.summary(e, ""), "спав"));
}

TEST(trail_a_short_pause_tells_no_cause) {
    nettrail::Trail t;
    login(t, 0, 100);
    for (uint32_t ms = 1000; ms <= 3000; ms += 100) t.polled(ms, Mode::Game, true, 7000 + ms);
    t.polled(5500, Mode::Game, true, 7000 + 3100);  // 2.5 s (a map's load), 2.4 s of it asleep by the clocks
    t.received(5600, 108, 0, 0);
    t.closed(5600, 108, Closer::AfterRecv);
    t.polled(5600, Mode::Game, false, 7000 + 3200);
    CHECK(t.dropPending(5600));
    const nettrail::Drop d = t.takeDrop();
    CHECK_EQ(d.gapMs, 2500u);
    CHECK(has(t.summary(d, ""), "не опитувала мережу"));
    CHECK(!has(t.summary(d, ""), "спав"));  // under kCauseFromMs: no cause told
}

TEST(trail_keeps_its_newest_events_and_connections) {
    nettrail::Trail t;
    for (uint32_t k = 0; k < 300; ++k) {
        t.connected(k * 10, 100 + k, kIp, 5121, Role::Zone, true, 0);
        t.closed(k * 10 + 5, 100 + k, Closer::Game);
    }
    CHECK(t.events().size() <= nettrail::kMostEvents);
    CHECK(t.links().size() <= nettrail::kMostLinks);
    CHECK_EQ(t.links().back().number, 300);
    CHECK_EQ(int(t.events().back().what), int(nettrail::What::Close));
}

TEST(trail_its_text_lists_the_connections_and_the_events_by_the_clock) {
    nettrail::Trail t;
    login(t, 1000, 100);
    t.received(2000, 108, 11, 0);
    t.received(4000, 108, -1, 10060);
    t.closed(4000, 108, Closer::AfterRecv);
    t.polled(4000, Mode::Game, false);
    const nettrail::Drop d = t.takeDrop();
    nettrail::Clock clock;
    clock.ms = 4000, clock.hour = 12, clock.minute = 0, clock.second = 4, clock.milli = 0;
    const std::string text = t.text(d, clock, "3.0.20-beta.60", {"map: prontera at 150, 180"});
    CHECK(has(text, "uaRO Graphics 3.0.20-beta.60"));
    CHECK(has(text, "map: prontera at 150, 180"));
    CHECK(has(text, "#1 account 127.0.0.1:6900"));
    CHECK(has(text, "#3 map 127.0.0.1:5121"));
    CHECK(has(text, "12:00:01.000 #1 connect"));  // 3 s before the drop's 12:00:04
    CHECK(has(text, "12:00:04.000 #3 the read failed: error 10060"));
    CHECK(has(text, "closed by the game"));
    CHECK(has(text, "0x0069"));
}

TEST(trail_the_names_it_tells) {
    CHECK_EQ(std::string(nettrail::roleName(Role::Zone)), std::string("map"));
    CHECK_EQ(std::string(nettrail::roleName(Role::Char)), std::string("character"));
    CHECK(std::string(nettrail::errorName(10054)).find("reset") != std::string::npos);
    CHECK_EQ(std::string(nettrail::errorName(1)), std::string(""));
    CHECK(std::string(nettrail::noticeName(2)).find("another") != std::string::npos);
    CHECK_EQ(nettrail::ipText(kIp), std::string("127.0.0.1"));
    CHECK(std::string(nettrail::packetName(0x00B3)).size() > 0);
}

TEST(trail_the_apps_count_lets_one_go_ten_minutes_apart_six_a_day) {
    std::string next;
    CHECK(nettrail::maySend("", 100000, next));
    CHECK_EQ(next, std::string("100000\n"));
    std::string after;
    CHECK(!nettrail::maySend(next, 100000 + 599, after));
    CHECK_EQ(after, next);  // nothing added
    CHECK(nettrail::maySend(next, 100000 + 600, after));
    CHECK_EQ(after, std::string("100000\n100600\n"));
    // six in a day at most; a day later they are forgotten
    std::string day;
    for (int k = 0; k < 6; ++k) day += std::to_string(200000 + k * 1000) + "\n";
    CHECK(!nettrail::maySend(day, 200000 + 5 * 1000 + 3600, after));
    CHECK(nettrail::maySend(day, 200000 + 86400 + 1, after));
    CHECK(nettrail::maySend("rubbish\n\n", 5000, after));  // a broken file counts nothing
    CHECK_EQ(after, std::string("5000\n"));
}

TEST(trail_the_files_first_line_is_the_reports_words) {
    CHECK_EQ(nettrail::firstLine("Розрив: сервер карти.\r\n\nuaRO Graphics"), std::string("Розрив: сервер карти."));
    CHECK_EQ(nettrail::firstLine("one line"), std::string("one line"));
    CHECK_EQ(nettrail::firstLine(""), std::string(""));
}

// 3.0.20-beta.66 (R-BTF3ZP, the first drop told by itself: the character server's notice 8 a tenth of a second
// after the connect - the game had been closed on a map six seconds before and started again): the game before this
// one, from its log's last lines - when it ended and what its last connection was
TEST(trail_the_game_before_this_one_from_its_logs_end) {
    const std::string tail =
        "21:16:24.321 INFO  net trail: connection 3 - the map server 51.77.43.93:5121\n"
        "21:17:08.396 INFO  net trail: connection 6 - the character server 51.77.43.93:6121\n"
        "21:17:08.717 INFO  net trail: connection 7 - the map server 51.77.43.93:5121\n"
        "21:17:12.000 INFO  render64: draws: 600 a frame\n"
        "21:17:14.433 INFO  DirectDraw released, renderer closed\n";
    const nettrail::Before b = nettrail::beforeOf(tail);
    CHECK(b.known);
    CHECK_EQ(b.endTime, std::string("21:17:14.433"));
    CHECK_EQ(b.endMs, ((21 * 60 + 17) * 60 + 14) * 1000 + 433);
    CHECK_EQ(b.lastLink, std::string("connection 7 - the map server 51.77.43.93:5121"));
    CHECK_EQ(b.linkTime, std::string("21:17:08.717"));
    nettrail::Clock drop;
    drop.ms = 5000, drop.hour = 21, drop.minute = 17, drop.second = 20, drop.milli = 298;
    CHECK_EQ(nettrail::sinceBefore(b, drop, 5000), 5865);
    const std::string fact = nettrail::beforeFact(b, drop, 5000);
    CHECK(has(fact, "21:17:14.433"));
    CHECK(has(fact, "5.8 s before"));
    CHECK(has(fact, "connection 7 - the map server"));
    // over midnight; a day apart is not «before»
    nettrail::Clock night;
    night.ms = 0, night.hour = 0, night.minute = 0, night.second = 3, night.milli = 0;
    nettrail::Before late = b;
    late.endMs = ((23 * 60 + 59) * 60 + 58) * 1000;
    CHECK_EQ(nettrail::sinceBefore(late, night, 0), 5000);
    nettrail::Clock morning = night;
    morning.hour = 9;
    CHECK_EQ(nettrail::sinceBefore(b, morning, 0), -1);  // half a day: another sitting
    // nothing to read
    CHECK(!nettrail::beforeOf("").known);
    CHECK(!nettrail::beforeOf("no time here\n").known);
    CHECK_EQ(nettrail::beforeFact(nettrail::Before{}, drop, 5000), std::string(""));
}

TEST(trail_the_summary_tells_of_a_game_closed_just_before) {
    nettrail::Trail t;
    t.connected(0, 100, kIp, 6900, Role::Account, true, 0);
    t.closed(60, 100, Closer::Game);
    t.connected(140, 104, kIp, 6121, Role::Char, true, 0);
    const uint8_t notice[3] = {0x81, 0x00, 8};
    t.received(260, 104, 7, 0);
    t.packet(265, Mode::Login, 0x0081, notice, sizeof notice);
    t.closed(265, 104, Closer::Game);
    CHECK(t.dropPending(265 + nettrail::kNoticeJoinMs));
    const nettrail::Drop d = t.takeDrop();
    const std::string said = t.summary(d, "", 5865);
    CHECK(has(said, "Попередній запуск гри"));
    CHECK(has(said, "5,8 с"));
    CHECK(has(said, "125 мс"));  // the connection's life: under a second in milliseconds
    CHECK(!has(t.summary(d, "", -1), "Попередній запуск гри"));
    CHECK(!has(t.summary(d, "", 700000), "Попередній запуск гри"));  // long ago: not this drop's story
}

// 3.0.25-beta.19 (R-TWJ76D, R-KQNW22: code 15 one round trip after the game's own packet, twice of one computer -
// the server's @autotrade ends the game's connection by that notice): the character's own shop open at a notice is
// part of the drop, also when the connection's end joins it
TEST(trail_a_notice_while_ones_own_shop_is_open_says_so) {
    nettrail::Trail t;
    login(t, 0, 100);
    const uint8_t notice[3] = {0x81, 0x00, 15};
    t.ownShop(true);
    t.packet(1000, Mode::Game, 0x0081, notice, sizeof notice);
    t.received(1200, 108, 0, 0);
    t.closed(1200, 108, Closer::AfterRecv);
    t.polled(1200, Mode::Game, false);
    CHECK(t.dropPending(1200));
    nettrail::Drop d = t.takeDrop();
    CHECK(d.notice);
    CHECK_EQ(d.noticeCode, 15);
    CHECK(d.vending);
    nettrail::Trail u;
    login(u, 0, 100);
    u.ownShop(false);
    u.packet(1000, Mode::Game, 0x0081, notice, sizeof notice);
    CHECK(u.dropPending(1000 + nettrail::kNoticeJoinMs));
    d = u.takeDrop();
    CHECK(!d.vending);
    nettrail::Trail w;  // a connection lost with no notice: never a shop's
    login(w, 0, 100);
    w.ownShop(true);
    w.received(1200, 108, -1, 10054);
    w.polled(1200, Mode::Game, false);
    CHECK(w.dropPending(1200));
    CHECK(!w.takeDrop().vending);
}

// 3.0.27-beta.7 (R-NVPVTJ, R-MVAQD7, R-4J8WS6 - one computer's OpenKore XKore at 127.0.0.1:7300-7302, more than 30
// such since 17.11; the owner's «делай» 16.12): a drop of a connection to this computer itself is a local relay's
TEST(trail_a_drop_through_a_local_relay_says_so) {
    nettrail::Trail t;
    login(t, 0, 100);  // every connection to kIp, 127.0.0.1
    t.received(1000, 108, 50, 0);
    t.received(9000, 108, -1, 10054);
    t.closed(9000, 108, Closer::AfterRecv);
    t.polled(9000, Mode::Game, false);
    const nettrail::Drop reset = t.takeDrop();
    CHECK_EQ(reset.ip, kIp);
    CHECK(nettrail::throughLocalRelay(reset));
    nettrail::Trail n;  // R-NVPVTJ: the relay's notice 15, then the game shut the connection itself
    login(n, 0, 100);
    const uint8_t notice[3] = {0x81, 0x00, 15};
    n.packet(1000, Mode::Game, 0x0081, notice, sizeof notice);
    n.closed(1000, 108, Closer::Game);
    n.polled(1000, Mode::Game, false);
    const nettrail::Drop kicked = n.takeDrop();
    CHECK(kicked.notice);
    CHECK_EQ(kicked.noticeCode, 15);
    CHECK_EQ(kicked.ip, kIp);
    CHECK(nettrail::throughLocalRelay(kicked));
    nettrail::Drop ours = reset;
    ours.ip = 0x5D2B4D33u;  // 51.77.43.93, the game's servers
    CHECK(!nettrail::throughLocalRelay(ours));
    ours.ip = 0x0101A8C0u;  // 192.168.1.1: a home network's, not this computer's
    CHECK(!nettrail::throughLocalRelay(ours));
    const nettrail::Drop unknown;  // no connection known
    CHECK(!nettrail::throughLocalRelay(unknown));
}

// 3.0.27-beta.40 (R-UBKY32: the computer asleep 13 min 24 s before the drop; the owner's «делай» 20.12): a drop after
// the computer slept in the pause before it - the sleep ended the connection, the box's words say so, no report
TEST(trail_a_drop_after_the_computer_slept_sends_no_report) {
    nettrail::Drop d;
    d.sleepKnown = true;
    d.gapMs = 805000;
    d.sleptMs = 804000;
    CHECK(nettrail::asleepBefore(d));
    d.sleptMs = nettrail::kCauseFromMs;
    CHECK(nettrail::asleepBefore(d));
    d.sleptMs = nettrail::kCauseFromMs - 1;  // a short sleep tells no cause
    CHECK(!nettrail::asleepBefore(d));
    d.sleptMs = 804000;
    d.sleepKnown = false;  // that clock not given
    CHECK(!nettrail::asleepBefore(d));
}
