#include "core/server_status.hpp"

#include <algorithm>

#include "core/settings/strings.hpp"

namespace uagfx::srvstatus {
namespace {

constexpr uint32_t kUp = 0x4ED38A, kDown = 0xF2C46B, kUnknown = 0x9AA3B5;

}  // namespace

Line line(State s, int pingMs, int online, int retryIn, settings::Lang lang) {
    using settings::Text;
    Line l;
    if (s == State::Unknown) {
        l.rgb = kUnknown;
        return l;
    }
    if (s == State::Down) {
        l.rgb = kDown;
        l.text = retryIn > 0 ? settings::fmt(settings::tr(lang, Text::LoginStatusDown), {std::to_string(retryIn)})
                             : settings::tr(lang, Text::LoginStatusDownIdle);
        return l;
    }
    if (s == State::NotReady) {
        l.rgb = kDown;
        l.text = settings::fmt(settings::tr(lang, Text::LoginStatusNotReady), {std::to_string(retryIn)});
        return l;
    }
    l.rgb = kUp;
    if (online >= 0 && pingMs >= 0)
        l.text = settings::fmt(settings::tr(lang, Text::LoginStatusUp),
                               {std::to_string(online), std::to_string(pingMs)});
    else if (online >= 0)
        l.text = settings::fmt(settings::tr(lang, Text::LoginStatusUpCount), {std::to_string(online)});
    else
        l.text = settings::fmt(settings::tr(lang, Text::LoginStatusUpNoCount),
                               {std::to_string(pingMs < 0 ? 0 : pingMs)});
    return l;
}

void Again::failed(uint64_t nowMs, State why) {
    if (!first_ || nowMs - at_ > kForMs) first_ = nowMs;
    waits_ = true;
    nobody_ = false;
    why_ = why;
    at_ = nowMs;
}

int Again::left(uint64_t nowMs) const { return std::max(1, kProbeSec - int((nowMs - at_) / 1000)); }

bool Again::due(uint64_t nowMs, State probed) {
    if (!waits_) return false;
    const bool there = nobody_ && probed == State::Up;  // back since the last look
    nobody_ = probed == State::Down;
    if (there) return true;
    if (nowMs - at_ < uint64_t(kProbeSec) * 1000) return false;
    if (!nobody_) return true;
    why_ = State::Down;
    at_ = nowMs;
    return false;
}

bool Again::over(uint64_t nowMs) const { return waits_ && nowMs - first_ > kForMs; }

}  // namespace uagfx::srvstatus
