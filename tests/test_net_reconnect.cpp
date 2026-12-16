// 3.0.22-beta.3 (the owner's «ок» to ideas 1 and 2: «Disconnected from Server.» says what happened; after a drop
// the game logs in again by itself with a countdown and Esc to cancel): a drop's cause for the player and whether it is
// worth logging in again (core/net_reconnect)
#include <string>

#include "core/net_reconnect.hpp"
#include "core/net_trail.hpp"
#include "core/settings/strings.hpp"
#include "test.hpp"

using namespace uagfx;
using reconnect::Cause;

namespace {
nettrail::Drop mapDrop() {
    nettrail::Drop d;
    d.mode = nettrail::Mode::Game;
    d.role = nettrail::Role::Zone;
    d.link = 3;
    d.ageMs = 600000;
    return d;
}
}  // namespace

TEST(net_reconnect_the_drops_cause) {
    nettrail::Drop d = mapDrop();
    d.notice = true;
    d.noticeCode = nettrail::kNoticeOtherLogin;
    CHECK(reconnect::causeOf(d) == Cause::OtherLogin);
    d.noticeCode = 15;
    CHECK(reconnect::causeOf(d) == Cause::Gm);
    d.noticeCode = 8;
    CHECK(reconnect::causeOf(d) == Cause::StillOnline);
    d.noticeCode = 0;
    CHECK(reconnect::causeOf(d) == Cause::ServerNotice);
    d = mapDrop();
    d.closedByServer = true;
    CHECK(reconnect::causeOf(d) == Cause::ServerClosed);
    d = mapDrop();
    d.error = 10054;
    CHECK(reconnect::causeOf(d) == Cause::Network);
    CHECK(reconnect::causeOf(mapDrop()) == Cause::Unknown);
}

TEST(net_reconnect_worth_logging_in_again) {
    nettrail::Drop d = mapDrop();
    d.error = 10054;
    CHECK(reconnect::worthy(d));  // the network: yes
    d = mapDrop();
    d.closedByServer = true;
    CHECK(reconnect::worthy(d));  // closed with no notice (a relay, a router, the server's own close)
    d.notice = true;
    d.noticeCode = nettrail::kNoticeOtherLogin;
    CHECK(!reconnect::worthy(d));  // another device took the account: it would take it back
    d.noticeCode = 15;
    CHECK(!reconnect::worthy(d));  // a game master's
    d = mapDrop();
    d.error = 10054;
    d.role = nettrail::Role::Char;
    CHECK(!reconnect::worthy(d));  // not on a map
    d.role = nettrail::Role::Zone;
    d.mode = nettrail::Mode::Login;
    CHECK(!reconnect::worthy(d));
    d = mapDrop();
    d.error = 10054;
    d.ageMs = 5000;  // dropped within seconds of entering: the same again - not by itself
    CHECK(!reconnect::worthy(d));
}

TEST(net_reconnect_three_tries_in_ten_minutes) {
    reconnect::Tries t;
    CHECK(t.allow(0));
    t.tried(1000);
    t.tried(2000);
    t.tried(3000);
    CHECK(!t.allow(4000));
    CHECK(t.allow(3000 + reconnect::kTriesWindowMs + 1));  // the first one past the window
}

TEST(net_reconnect_its_words) {
    using settings::Lang;
    nettrail::Drop d = mapDrop();
    d.notice = true;
    d.noticeCode = nettrail::kNoticeOtherLogin;
    CHECK_EQ(reconnect::words(d, Lang::Uk),
             std::string("Під цим обліковим записом увійшли з іншого місця — сервер від'єднує того, хто вже грав."));
    d.noticeCode = 3;
    CHECK_EQ(reconnect::words(d, Lang::Uk), std::string("Сервер завершив з'єднання (код 3)."));
    d = mapDrop();
    d.error = 10054;
    CHECK_EQ(reconnect::words(d, Lang::Uk), std::string("Зв'язок із сервером обірвався (мережа, помилка 10054)."));
    CHECK_EQ(reconnect::countdown(7, Lang::Uk), std::string("Повторний вхід через 7 с · Esc — скасувати"));
    CHECK_EQ(reconnect::countdown(7, Lang::En), std::string("Logging in again in 7 s · Esc to cancel"));
}

// 3.0.25-beta.19 (R-TWJ76D, R-KQNW22): code 15 with one's own shop open is the server's @autotrade - the shop trades on
// without the game; never a game master's in its words, never logged in again (the shop would close)
TEST(net_reconnect_autotrade_is_not_a_game_master) {
    nettrail::Drop d = mapDrop();
    d.notice = true;
    d.noticeCode = 15;
    d.vending = true;
    CHECK(reconnect::causeOf(d) == Cause::Autotrade);
    CHECK(!reconnect::worthy(d));
    const std::string uk = reconnect::words(d, settings::Lang::Uk);
    CHECK(uk.find("@autotrade") != std::string::npos);
    CHECK(uk.find("майстер") == std::string::npos);
    d.vending = false;
    CHECK(reconnect::causeOf(d) == Cause::Gm);
    d.noticeCode = 2;
    d.vending = true;  // another login while selling: still the other login
    CHECK(reconnect::causeOf(d) == Cause::OtherLogin);
}

// 3.0.27-beta.7 (R-D5SUK7 and 13 more of 5 computers since 17.11; the owner's «делай» 16.12): the server restarts
// every night at 03:00 Kyiv time (its cron on Europe/Kyiv) - Kyiv's clock from UTC, winter and summer
TEST(net_reconnect_kyiv_clock_winter_and_summer) {
    using reconnect::Utc;
    CHECK_EQ(reconnect::kyivMinuteOfDay(Utc{2026, 12, 16, 1, 1}), 3 * 60 + 1);  // EET, +2 (R-D5SUK7: 02:01 in France)
    CHECK_EQ(reconnect::kyivMinuteOfDay(Utc{2026, 7, 1, 0, 2}), 3 * 60 + 2);    // EEST, +3
    CHECK_EQ(reconnect::kyivMinuteOfDay(Utc{2026, 12, 31, 23, 30}), 60 + 30);   // the next day there
    // the switches: March's last Sunday 01:00 UTC (29.03.2026, 28.03.2027), October's (25.10.2026)
    CHECK_EQ(reconnect::kyivMinuteOfDay(Utc{2026, 3, 29, 0, 59}), 2 * 60 + 59);
    CHECK_EQ(reconnect::kyivMinuteOfDay(Utc{2026, 3, 29, 1, 0}), 4 * 60);
    CHECK_EQ(reconnect::kyivMinuteOfDay(Utc{2026, 10, 25, 0, 59}), 3 * 60 + 59);
    CHECK_EQ(reconnect::kyivMinuteOfDay(Utc{2026, 10, 25, 1, 0}), 3 * 60);
    CHECK_EQ(reconnect::kyivMinuteOfDay(Utc{2027, 3, 28, 0, 59}), 2 * 60 + 59);
    CHECK_EQ(reconnect::kyivMinuteOfDay(Utc{2027, 3, 28, 1, 0}), 4 * 60);
    CHECK_EQ(reconnect::kyivMinuteOfDay(Utc{2027, 3, 21, 1, 0}), 3 * 60);  // a Sunday, not the last one
}

TEST(net_reconnect_the_nightly_restarts_minutes) {
    using reconnect::Utc;
    CHECK(!reconnect::nightlyRestart(Utc{2026, 12, 16, 0, 59}));  // 02:59 Kyiv
    CHECK(reconnect::nightlyRestart(Utc{2026, 12, 16, 1, 0}));     // 03:00
    CHECK(reconnect::nightlyRestart(Utc{2026, 12, 16, 1, 4}));     // 03:04
    CHECK(!reconnect::nightlyRestart(Utc{2026, 12, 16, 1, 5}));    // 03:05
    CHECK(reconnect::nightlyRestart(Utc{2026, 7, 1, 0, 1}));       // summer: 03:01 EEST is 00:01 UTC
    CHECK(!reconnect::nightlyRestart(Utc{2026, 7, 1, 1, 1}));      // 04:01 EEST
}

TEST(net_reconnect_a_drop_in_the_nightly_restart_says_so) {
    nettrail::Drop d = mapDrop();
    d.closedByServer = true;  // R-D5SUK7: the map server closed it at 03:01:17 Kyiv, while it was stopping
    d.nightly = true;
    CHECK(reconnect::causeOf(d) == Cause::NightlyRestart);
    CHECK(!reconnect::worthy(d));  // the servers are not up yet: no logging in again by itself
    const std::string uk = reconnect::words(d, settings::Lang::Uk);
    CHECK(uk.find("03:00") != std::string::npos);
    CHECK(uk.find("перезапуск") != std::string::npos);
    CHECK(reconnect::words(d, settings::Lang::En).find("restart") != std::string::npos);
    CHECK(reconnect::words(d, settings::Lang::Ru).find("перезапуск") != std::string::npos);
    d.closedByServer = false, d.error = 10054;  // reset then: the same restart
    CHECK(reconnect::causeOf(d) == Cause::NightlyRestart);
    d.error = 0, d.notice = true, d.noticeCode = 1;  // the server's own notice then
    CHECK(reconnect::causeOf(d) == Cause::NightlyRestart);
    d.noticeCode = nettrail::kNoticeOtherLogin;  // another login at 03:02 is that login
    CHECK(reconnect::causeOf(d) == Cause::OtherLogin);
    d.noticeCode = 15;
    CHECK(reconnect::causeOf(d) == Cause::Gm);
    d.notice = false, d.closedByServer = true, d.nightly = false;  // the same drop at another hour
    CHECK(reconnect::causeOf(d) == Cause::ServerClosed);
}
