// 3.0.29-beta.78 (seen live: the first monster killed after entering showed no experience): core/exp_count - what each
// packet of the experience gives, told from what the game had till then; over a new level too
#include "core/exp_count.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// The game and the server of it: a packet told to the counter first, then taken by the game
struct Game {
    expcount::Counter counter;
    charstatus::Status own;

    void status(uint16_t type, uint32_t value, uint64_t ms) {  // 0x00b0
        packets::Event e = packets::Status{type, value};
        counter.packet(e, own, ms);
        (type == 11 ? own.baseLevel : type == 55 ? own.jobLevel : own.hp) = int(value);
    }
    uint32_t told(uint16_t type, uint32_t value, uint64_t ms) {  // 0x00b1
        packets::Event e = packets::StatusLong{type, value};
        counter.packet(e, own, ms);
        (type == 1 ? own.baseExp : type == 2 ? own.jobExp : type == 22 ? own.baseNext : type == 23 ? own.jobNext
                                                                                                     : own.zeny) =
            int(value);
        return std::get<packets::StatusLong>(e).gained;
    }
};

Game entered() {  // as the character list has it
    Game g;
    g.own.baseLevel = 47, g.own.baseExp = 1000, g.own.baseNext = 5000;
    g.own.jobLevel = 33, g.own.jobExp = 200, g.own.jobNext = 900;
    return g;
}

}  // namespace

TEST(exp_count_the_first_kill_of_a_session_too) {
    Game g = entered();
    CHECK_EQ(g.told(1, 1027, 100), 27u);
    CHECK_EQ(g.told(2, 215, 100), 15u);
    CHECK_EQ(g.told(1, 1054, 900), 27u);
    CHECK_EQ(g.told(1, 1054, 950), 0u);  // told again
    CHECK_EQ(g.told(1, 804, 2000), 0u);  // a death took some
    CHECK_EQ(g.told(1, 814, 3000), 10u);
    CHECK_EQ(g.told(20, 5000, 3000), 0u);  // the zeny is none
    Game none;  // nothing known of the character: nothing to count from
    CHECK_EQ(none.told(1, 5000, 100), 0u);
    Game large = entered();
    large.own.baseExp = int(3000000000u);
    CHECK_EQ(large.told(1, 3000000500u, 100), 500u);
}

// uAthena pc.c: the level, the need of it, then the experience over it
TEST(exp_count_a_kill_that_gives_a_level) {
    Game g = entered();
    g.told(1, 4990, 50);
    g.status(11, 48, 100);
    g.told(22, 6000, 100);
    CHECK_EQ(g.told(1, 17, 100), 27u);  // 10 to the level, 17 over it
    CHECK_EQ(g.told(1, 44, 900), 27u);
    g.told(2, 890, 950);
    g.status(55, 34, 1000);
    g.told(23, 1200, 1000);
    CHECK_EQ(g.told(2, 5, 1010), 15u);
    CHECK_EQ(g.told(1, 71, 1020), 27u);  // the job's level is not the character's

    Game low = entered();  // as much as the whole level took, and more: the number over is above the one before
    low.own.baseLevel = 1, low.own.baseExp = 2, low.own.baseNext = 9;
    low.status(11, 2, 100), low.told(22, 16, 100);
    CHECK_EQ(low.told(1, 3, 100), 10u);

    Game many = entered();  // several at once: what those between took is not known
    many.status(11, 50, 100), many.told(22, 9000, 100);
    CHECK_EQ(many.told(1, 8000, 100), 0u);
    CHECK_EQ(many.told(1, 8100, 200), 100u);

    Game given = entered();  // levels a game master gave, a kill long after: the experience went on from where it was
    given.status(11, 48, 100), given.told(22, 6000, 100);
    CHECK_EQ(given.told(1, 1027, 1100), 27u);
    Game same = entered();  // the level told again is no new one
    same.status(11, 47, 100), same.status(5, 300, 100);
    CHECK_EQ(same.told(1, 1027, 100), 27u);
}
