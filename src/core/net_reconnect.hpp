#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/net_trail.hpp"
#include "core/settings/strings.hpp"

// 3.0.22-beta.3 (the owner's «ок» to ideas 1 and 2): the game's «Disconnected from Server.» says what happened - the
// trail's drop (core/net_trail) in the player's words; after a drop of the network's on a map the game logs in again
// by itself (win/msg_box's countdown, win/login_card's «Одразу в гру») - not after a kick, nor when another device
// took the account, nor in a loop.
namespace uagfx::reconnect {

// 3.0.25-beta.19 (R-TWJ76D, R-KQNW22): Autotrade - notice 15 with the character's own shop open: the server's
// @autotrade left the shop trading without the game; its words say so, no report, never logged in again (a new
// login to the account ends the shop: the char server's kick map_quits an autotrader)
enum class Cause : uint8_t {
    OtherLogin, Gm, StillOnline, ServerNotice, ServerClosed, Network, Unknown, Autotrade, NightlyRestart
};
Cause causeOf(const nettrail::Drop& d);

// 3.0.27-beta.7 (R-D5SUK7 and 13 more of 5 computers since 17.11; the owner's «делай» 16.12): the server restarts
// every night at 03:00 Kyiv time (its cron, on Europe/Kyiv) - a drop of the server's or the network's then
// (Drop::nightly, told by the caller) is NightlyRestart: its words say so, no report, no logging in again by itself
// (the servers are not up yet)
struct Utc {
    int year = 0, month = 0, day = 0, hour = 0, minute = 0;
};
// Kyiv's wall clock's minute of the day: EET (+2), EEST (+3) from March's last Sunday 01:00 UTC to October's
int kyivMinuteOfDay(const Utc& t);
constexpr int kRestartFromMin = 3 * 60, kRestartToMin = 3 * 60 + 5;  // 03:00-03:04 there
bool nightlyRestart(const Utc& t);

constexpr uint32_t kSettledMs = 60000;  // a map's connection younger than this: dropped again soon - not by itself
// The map server's connection, in the game's mode, lived a minute or more, lost by the network or closed with no
// notice: worth logging in again by itself
bool worthy(const nettrail::Drop& d);

constexpr int kCountdownS = 10;
constexpr int kMostTries = 3;
constexpr uint64_t kTriesWindowMs = 600000;  // kMostTries in this long at most
class Tries {
public:
    bool allow(uint64_t nowMs) const;
    void tried(uint64_t nowMs);

private:
    std::vector<uint64_t> at_;
};

std::string words(const nettrail::Drop& d, settings::Lang l);  // "" for an unknown cause
std::string countdown(int seconds, settings::Lang l);

}  // namespace uagfx::reconnect
