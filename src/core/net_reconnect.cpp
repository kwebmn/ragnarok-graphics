#include "core/net_reconnect.hpp"

#include "core/settings/strings.hpp"

namespace uagfx::reconnect {

Cause causeOf(const nettrail::Drop& d) {
    if (d.notice) {
        if (d.noticeCode == nettrail::kNoticeOtherLogin) return Cause::OtherLogin;
        if (d.noticeCode == nettrail::kNoticeLeave) return d.vending ? Cause::Autotrade : Cause::Gm;
        if (d.noticeCode == 8) return Cause::StillOnline;
        if (d.nightly) return Cause::NightlyRestart;
        const bool atLogin = d.noticeCode == nettrail::kNoticeClosed && d.mode == nettrail::Mode::Login;
        return atLogin ? Cause::NotReady : Cause::ServerNotice;
    }
    if (d.nightly) return Cause::NightlyRestart;  // 3.0.27-beta.7: the server's or the network's, in its minutes
    if (d.closedByServer) return Cause::ServerClosed;
    if (d.error) return Cause::Network;
    return Cause::Unknown;
}

bool tryLater(const nettrail::Drop& d) {
    return d.notice && d.noticeCode == nettrail::kNoticeClosed && d.mode == nettrail::Mode::Login;
}

bool withoutBox(const nettrail::Drop& d) {
    return d.notice && d.noticeCode == nettrail::kNoticeLeave && d.mode == nettrail::Mode::Game;
}

bool ownBox(const nettrail::Drop& d, uint32_t sinceMs) {
    return !withoutBox(d) && (!d.notice || sinceMs <= kOwnBoxMs);
}

namespace {

// days from 1.1.1970 to a date (H. Hinnant's days_from_civil)
int64_t daysOf(int y, int m, int d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const int64_t ofEra = y - era * 400;
    const int64_t ofYear = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + ofEra * 365 + ofEra / 4 - ofEra / 100 + ofYear - 719468;
}

// a 31-day month's last Sunday (1.1.1970 was a Thursday)
int lastSunday(int y, int m) {
    const int64_t days = daysOf(y, m, 31);
    return 31 - int((days % 7 + 7 + 4) % 7);
}

}  // namespace

int kyivMinuteOfDay(const Utc& t) {
    const int64_t at = daysOf(t.year, t.month, t.day) * 1440 + t.hour * 60 + t.minute;
    const int64_t summerFrom = daysOf(t.year, 3, lastSunday(t.year, 3)) * 1440 + 60;
    const int64_t summerTo = daysOf(t.year, 10, lastSunday(t.year, 10)) * 1440 + 60;
    const int64_t there = at + (at >= summerFrom && at < summerTo ? 180 : 120);
    return int((there % 1440 + 1440) % 1440);
}

bool nightlyRestart(const Utc& t) {
    const int m = kyivMinuteOfDay(t);
    return m >= kRestartFromMin && m < kRestartToMin;
}

bool worthy(const nettrail::Drop& d) {
    const Cause c = causeOf(d);
    return (c == Cause::Network || c == Cause::ServerClosed) && d.mode == nettrail::Mode::Game &&
           d.role == nettrail::Role::Zone && d.ageMs >= kSettledMs;
}

bool Tries::allow(uint64_t nowMs) const {
    int recent = 0;
    for (uint64_t t : at_)
        if (nowMs < t + kTriesWindowMs) ++recent;
    return recent < kMostTries;
}

void Tries::tried(uint64_t nowMs) {
    at_.push_back(nowMs);
    std::vector<uint64_t> kept;
    for (uint64_t t : at_)
        if (nowMs < t + kTriesWindowMs) kept.push_back(t);
    at_.swap(kept);
}

std::string words(const nettrail::Drop& d, settings::Lang l) {
    using settings::Text;
    switch (causeOf(d)) {
        case Cause::OtherLogin:
            return d.ownWindow > 0 ? settings::fmt(settings::tr(l, Text::DropOwnWindow), {std::to_string(d.ownWindow)})
                                   : settings::tr(l, Text::DropOtherLogin);
        case Cause::Gm: return settings::tr(l, Text::DropGm);
        case Cause::Autotrade: return settings::tr(l, Text::DropAutotrade);
        case Cause::StillOnline: return settings::tr(l, Text::DropStillOnline);
        case Cause::ServerNotice:
            return settings::fmt(settings::tr(l, Text::DropServerNotice), {std::to_string(d.noticeCode)});
        case Cause::ServerClosed: return settings::tr(l, Text::DropServerClosed);
        case Cause::Network: return settings::fmt(settings::tr(l, Text::DropNetwork), {std::to_string(d.error)});
        case Cause::NightlyRestart: return settings::tr(l, Text::DropNightlyRestart);
        case Cause::NotReady: return settings::tr(l, Text::DropNotReady);
        case Cause::Unknown: break;
    }
    return {};
}

std::string countdown(int seconds, settings::Lang l) {
    return settings::fmt(settings::tr(l, settings::Text::ReconnectIn), {std::to_string(seconds)});
}

}  // namespace uagfx::reconnect
