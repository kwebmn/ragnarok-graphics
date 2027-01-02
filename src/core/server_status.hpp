#pragma once
#include <cstdint>
#include <string>

#include "core/settings/lang.hpp"

namespace uagfx::srvstatus {

// 3.0.11-beta.173 (the login concept: the server's state under the window): what the login screen's status line
// says - the login server reached (its ping) and the players online (the watcher's online.json), or not answering
// with the next try's countdown; a login the server could not be reached for is tried again by itself only after the
// player pressed «Увійти», every kProbeSec seconds (no storm of the game's «Failed to Connect to Server.» boxes)
// 3.0.29-beta.72: NotReady - it answers, but the one behind it is not up yet (a restart; core/net_reconnect tryLater)
enum class State : uint8_t { Unknown, Up, Down, NotReady };
constexpr int kProbeSec = 8;
struct Line {
    std::string text;  // UTF-8; "" nothing to say yet
    uint32_t rgb = 0;  // the dot's colour
};
// pingMs < 0: not measured; online < 0: not known; retryIn: seconds to the next try (0: none waiting)
Line line(State s, int pingMs, int online, int retryIn, settings::Lang lang);

// A login the server did not take for want of an answer, sent again by itself: every kProbeSec seconds, for kForMs from
// the first failure of its row. 3.0.29-beta.72: a row ends with the login gone through, refused, another one pressed or
// given up - the next has ten minutes of its own. A login sent to a server that is away takes the screen for the 15 s
// of the game's own deadline: while the probe (win/server_probe) finds nobody there none goes out, and the one that
// waits goes as soon as it does
class Again {
public:
    static constexpr uint64_t kForMs = 10 * 60 * 1000;
    void failed(uint64_t nowMs, State why);  // the login just sent: Down or NotReady
    bool waits() const { return waits_; }    // failed, its next try to come
    State why() const { return why_; }
    int left(uint64_t nowMs) const;          // seconds to the next try, 1 at least
    bool due(uint64_t nowMs, State probed);  // asked each frame while it waits: the next try is now
    bool over(uint64_t nowMs) const;         // the row's ten minutes gone
    void sent() { waits_ = false; }          // tried again: the row goes on
    void stop() { waits_ = false, first_ = 0; }

private:
    bool waits_ = false, nobody_ = false;  // ... the probe found nobody the last time
    State why_ = State::Down;
    uint64_t at_ = 0, first_ = 0;
};

}  // namespace uagfx::srvstatus
