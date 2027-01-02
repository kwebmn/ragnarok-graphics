// 3.0.11-beta.173 (the login concept: the server's state under the window): the status line's words and colour, and
// when a failed login is tried again by itself - only after the player pressed «Увійти», every 8 s
// (core/server_status)
#include <string>

#include "core/server_status.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(server_status_line_words) {
    const auto up = srvstatus::line(srvstatus::State::Up, 52, 157, 0, settings::Lang::Uk);
    CHECK(up.text.find("157") != std::string::npos && up.text.find("52") != std::string::npos);
    const auto down = srvstatus::line(srvstatus::State::Down, -1, -1, 8, settings::Lang::Uk);
    CHECK(down.text.find("8") != std::string::npos && down.rgb != up.rgb);
    CHECK(srvstatus::line(srvstatus::State::Up, 52, -1, 0, settings::Lang::En).text.find("online") ==
          std::string::npos);  // no count when the watcher has none
    CHECK(srvstatus::line(srvstatus::State::Unknown, -1, -1, 0, settings::Lang::Uk).text.empty());
    CHECK(srvstatus::line(srvstatus::State::Down, -1, 157, 0, settings::Lang::Uk).text !=
          srvstatus::line(srvstatus::State::Down, -1, 157, 5, settings::Lang::Uk).text);  // the countdown told
}

// 3.0.29-beta.72: the account server answers «Server Closed.» while the ones behind it are still starting
TEST(server_status_line_says_the_servers_are_not_ready) {
    using settings::Lang;
    const auto down = srvstatus::line(srvstatus::State::Down, -1, -1, 5, Lang::Uk);
    for (const Lang l : {Lang::En, Lang::Uk, Lang::Ru}) {
        const auto early = srvstatus::line(srvstatus::State::NotReady, 52, 157, 5, l);
        CHECK(early.text.find("5") != std::string::npos);
        CHECK(early.text.find("157") == std::string::npos);  // not «up», whatever the probe says
        CHECK(early.text != srvstatus::line(srvstatus::State::Down, -1, -1, 5, l).text);
        CHECK(early.rgb == down.rgb);
    }
}

// A failed login goes out again after 8 s, a count told until then
TEST(server_status_a_failed_login_goes_out_again) {
    using srvstatus::State;
    CHECK(srvstatus::kProbeSec == 8);
    srvstatus::Again a;
    CHECK(!a.waits());
    CHECK(!a.due(60000, State::Up));  // no login failed: none sent
    a.failed(1000, State::NotReady);
    CHECK(a.waits() && a.why() == State::NotReady);
    CHECK_EQ(a.left(1000), 8);
    CHECK_EQ(a.left(5500), 4);
    CHECK_EQ(a.left(60000), 1);
    CHECK(!a.due(8999, State::Up));
    CHECK(a.due(9000, State::Up));
    a.sent();
    CHECK(!a.waits());
    CHECK(!a.due(60000, State::Up));  // on its way
    a.failed(61000, State::Down);
    CHECK(a.why() == State::Down);
    CHECK(!a.due(68999, State::Unknown));
    CHECK(a.due(69000, State::Unknown));  // nothing measured: by the clock alone
}

// 3.0.29-beta.72: a login sent to a server that is away takes the screen for the 15 s of the game's own deadline (all
// 20 of the players' reports) - none goes out while the probe finds nobody, the waiting one as soon as it does
TEST(server_status_no_login_goes_out_to_nobody) {
    using srvstatus::State;
    srvstatus::Again a;
    a.failed(1000, State::NotReady);
    CHECK(!a.due(9000, State::Down));
    CHECK(a.waits() && a.why() == State::Down);  // what the line says from then on
    CHECK_EQ(a.left(9000), 8);                   // its count anew
    CHECK(!a.due(16999, State::Down));
    CHECK(!a.due(17000, State::Down));
    CHECK_EQ(a.left(17000), 8);
    CHECK(a.due(19000, State::Up));  // there again: at once
    a.sent();
    // the probe's older answer is no sign that it is back: a failure with «up» told all along waits its 8 s
    a.failed(20000, State::Down);
    CHECK(!a.due(20016, State::Up));
    CHECK(!a.due(27999, State::Up));
    CHECK(a.due(28000, State::Up));
    // pressed by the player while nobody was there, and failed: the server found meanwhile is no news either
    a.failed(30000, State::Down);
    CHECK(!a.due(31000, State::Down));
    a.sent();
    a.failed(46000, State::Down);
    CHECK(!a.due(46016, State::Up));
    CHECK(a.due(54000, State::Up));
}

// Ten minutes a row - of the same login, its tries and the probe's put-offs together; then the next row has its own
TEST(server_status_a_row_of_tries_ends_after_ten_minutes) {
    using srvstatus::State;
    const uint64_t most = srvstatus::Again::kForMs;
    CHECK_EQ(int(most), 600000);
    srvstatus::Again a;
    CHECK(!a.over(5 * most));
    a.failed(1000, State::Down);
    a.sent();
    CHECK(!a.over(1000 + 2 * most));  // on its way: not given up in the middle
    a.failed(400000, State::Down);
    CHECK(!a.due(408000, State::Down));  // put off
    CHECK(!a.over(1000 + most));
    CHECK(a.over(1001 + most));
    a.stop();
    CHECK(!a.waits() && !a.over(1001 + most));
    a.failed(620000, State::Down);  // pressed anew by the player: ten minutes of its own
    CHECK(!a.over(620000 + most));
    CHECK(a.over(620001 + most));
    a.sent();
    a.failed(620000 + 2 * most, State::Down);  // the last one long ago (a game played in between)
    CHECK(!a.over(620000 + 2 * most + 1));
}
