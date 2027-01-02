#pragma once
#include <array>
#include <cstdint>

#include "core/char_status.hpp"
#include "core/game_packets.hpp"

namespace uagfx::expcount {

// 3.0.29-beta.78: what a packet of the experience gives, for every watcher alike (packets::StatusLong::gained). The
// server tells the whole of the level each time (0x00b1 type 1 the character's, 2 the job's), so a gain is what it is
// more by than what the game had till then. Two were lost before: the first of a session - counted from the first
// packet, where the game has it of the character list already - and the one that gives a new level (0x00b0 types 11, 55
// right before it): what the level left behind still lacked, and what is over it. One of several levels at once is not
// told: what the levels between took the client does not know.
class Counter {
public:
    // A packet before the game handles it; `own` what the game has of the character till then
    void packet(packets::Event& e, const charstatus::Status& own, uint64_t ms);

private:
    struct Level {
        int up = 0;    // so many levels told since the last experience; 0 none
        int need = 0;  // the one's left behind
        uint64_t ms = 0;
    };
    std::array<Level, 2> level_;  // the character's, the job's
};

}  // namespace uagfx::expcount
