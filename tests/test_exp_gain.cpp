// 3.0.11-beta.237 (the owner: «когда убиваешь моба … временно показывалось на сколько добавилось опыта и над мобом
// было типа + столько то опыта»): core/exp_gain - a kill of the character's and the experience it gave paired in
// either order, the floater over the monster rising and fading, the label by the bars; a gain with no kill the label
// alone
#include <cmath>
#include <string>

#include "core/exp_gain.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {
expgain::Place over(float x, float y) {
    expgain::Place p;
    p.x = x, p.y = y;
    return p;
}
}  // namespace

TEST(exp_gain_a_kill_and_its_experience) {
    expgain::Tracker t;
    t.hit(77);
    CHECK(t.died(77) && !t.died(78));  // 78 not the character's
    t.killedAt(over(400, 300), 1000);
    t.gained(false, 250, 1050);  // two packets
    t.gained(true, 40, 1060);
    t.step(1100);
    CHECK(t.floaters().size() == 1 && t.floaters()[0].base == 250 && t.floaters()[0].job == 40);
    CHECK(t.floaters()[0].at.x == 400 && t.label().base == 250 && t.label().ms == 1050);
    // the experience first, its kill after
    t.gained(false, 50, 2000);
    t.hit(80);
    t.died(80);
    t.killedAt(over(100, 100), 2200);
    t.step(2250);
    CHECK(t.floaters().size() == 2 && t.floaters()[1].base == 50);
    // a gain with no kill (the party's share): the label alone after a short wait
    t.gained(false, 100, 5000);
    t.step(5100);
    CHECK(t.label().ms == 0 || t.label().base != 100);  // still waiting
    t.step(5500);
    CHECK(t.label().base == 100 && t.floaters().empty());  // the old floaters gone by now
    t.gained(false, 0, 6000);  // less than it was (a death): nothing
    t.step(7000);
    CHECK(t.label().base == 100 && t.waiting().base == 0);
    t.step(9000);
    CHECK(t.label().ms == 0);
}

TEST(exp_gain_rising_fading_and_words) {
    const expgain::Floater f{{}, 10, 0, 1000};
    CHECK(expgain::rise(f, 1000) == 0 && expgain::rise(f, 1000 + expgain::kFloatMs) == expgain::kRise);
    CHECK(expgain::rise(f, 1400) > expgain::kRise * 0.25f);  // quick first
    CHECK(expgain::opacity(1000, 1500, expgain::kFloatMs, expgain::kFadeMs) == 1);
    CHECK(expgain::opacity(1000, 2300, expgain::kFloatMs, expgain::kFadeMs) < 1);
    CHECK(expgain::opacity(1000, 2700, expgain::kFloatMs, expgain::kFadeMs) == 0);
    CHECK(expgain::text(1234, 567, ',') == "+1\xC2\xA0" "234 Base \xC2\xB7 +567 Job");
    CHECK(expgain::text(0, 567, ',') == "+567 Job");
    CHECK(expgain::text(1234, 0, ',', 0.0005) == "+1\xC2\xA0" "234 Base (0,05\xC2\xA0%)");
    CHECK(expgain::text(2, 1, ',', 0.00003, 0.0002) == "+2 Base \xC2\xB7 +1 Job (0,02\xC2\xA0%)");  // .29-beta.79
}

// 3.0.11-beta.246 (R-Q2C54N «строка опыта появляется перед тем как моб убит»): the server deals the hit at once, the
// game shows it after the swing - the gain waits for that
TEST(exp_gain_waits_for_the_swing) {
    expgain::Tracker t;
    t.hit(90, 1000 + 600);  // the packet at 1000, the swing 600 ms
    uint64_t at = 0;
    CHECK(t.died(90, &at) && at == 1600);
    t.killedAt(over(50, 60), 1010, at);
    t.gained(false, 30, 1020);
    t.step(1030);
    CHECK(t.floaters().empty() && t.label().ms == 0);  // the game has not shown it yet
    t.step(1599);
    CHECK(t.floaters().empty());
    t.step(1600);
    CHECK(t.floaters().size() == 1 && t.floaters()[0].base == 30 && t.floaters()[0].ms == 1600);
    CHECK(t.label().base == 30 && t.label().ms == 1600);
    // a swing past reason taken at most kSwingMostMs
    t.hit(91, 5000 + 60000);
    CHECK(t.died(91, &at));
    t.killedAt(over(0, 0), 5000, at);
    t.gained(false, 10, 5000);
    t.step(5000 + expgain::kSwingMostMs);
    CHECK(t.floaters().size() == 1 && t.floaters().back().ms == 5000 + expgain::kSwingMostMs);
}

namespace {

// What the server says of one kill, in its order: the blow, the base, the job, the death
struct Server {
    expgain::Tracker& t;
    uint32_t id = 1;
    void gain(uint32_t b, uint32_t j, uint64_t ms) {
        t.gained(false, b, ms);
        t.gained(true, j, ms);
    }
    void dies(float x, uint64_t ms, float y = 0) {
        t.hit(++id);
        uint64_t shown = 0;
        t.died(id, &shown);
        t.killedAt(over(x, y), ms, shown);
    }
};

}  // namespace

// 3.0.29-beta.77: a Storm Gust's tick - several dead in one picture, each with its own experience over it; by the bars
// all of it
TEST(exp_gain_several_killed_at_once_each_its_own) {
    expgain::Tracker t;
    Server s{t};
    for (int i = 1; i <= 5; ++i) {
        s.gain(uint32_t(100 * i), uint32_t(10 * i), 5000);
        s.dies(float(100 * i), 5000);
    }
    CHECK(t.waiting().base == 1500 && t.waiting().job == 150);
    t.step(5010);
    CHECK(t.floaters().size() == 5 && t.waiting().base == 0);
    for (size_t i = 0; i < t.floaters().size(); ++i) {
        const expgain::Floater& f = t.floaters()[i];
        CHECK(f.at.x == 100 * float(i + 1) && f.base == 100 * (long long)(i + 1) && f.job == 10 * (long long)(i + 1));
    }
    CHECK(t.label().base == 1500 && t.label().job == 150);
}

// The clock goes on between the packets of one kill (its tick is 16 ms); the base in one picture, the job in the next
TEST(exp_gain_the_clock_between_the_packets) {
    expgain::Tracker t;
    Server s{t};
    s.gain(10, 1, 5000), s.dies(100, 5016);
    s.gain(20, 2, 5016), s.dies(200, 5032);
    s.gain(30, 3, 5032), s.dies(300, 5032);
    t.step(5040);
    CHECK(t.floaters().size() == 3);
    for (size_t i = 0; i < t.floaters().size(); ++i)
        CHECK(t.floaters()[i].at.x == 100 * float(i + 1) && t.floaters()[i].base == 10 * (long long)(i + 1));
    s.gain(40, 0, 9000);
    t.step(9001);
    s.gain(0, 4, 9016), s.dies(4, 9016);
    t.step(9017);
    CHECK(t.floaters().size() == 1 && t.floaters()[0].base == 40 && t.floaters()[0].job == 4);
    s.gain(50, 0, 13000), s.dies(500, 13000);  // one gives base alone, the next job alone
    s.gain(0, 6, 13000), s.dies(600, 13000);
    t.step(13001);
    CHECK(t.floaters().size() == 2 && t.floaters()[0].base == 50 && t.floaters()[0].job == 0);
    CHECK(t.floaters()[1].at.x == 600 && t.floaters()[1].base == 0 && t.floaters()[1].job == 6);
}

// The party's share told right before one's own kill is not that kill's; a monster that gives nothing (a plant) takes
// no one's
TEST(exp_gain_the_partys_share_and_a_plant) {
    expgain::Tracker t;
    Server s{t};
    s.gain(7, 3, 5000);  // a mate's monster: no death of the character's
    s.gain(50, 20, 5000), s.dies(1, 5000);
    t.step(5001);
    CHECK(t.floaters().size() == 1 && t.floaters()[0].base == 50 && t.floaters()[0].job == 20);
    CHECK(t.waiting().base == 7);
    t.step(5401);
    CHECK(t.floaters().size() == 1 && t.waiting().base == 0 && t.label().base == 57);  // alone: by the bars
    s.dies(9, 8000);  // the plant
    t.step(8001);
    s.gain(60, 30, 8900), s.dies(2, 8900);
    t.step(8901);
    CHECK(t.floaters().size() == 1 && t.floaters()[0].at.x == 2 && t.floaters()[0].base == 60);
    s.dies(9, 12000);  // ... dead of the same skill, right before the other
    s.gain(70, 35, 12000), s.dies(3, 12000);
    t.step(12001);
    CHECK(t.floaters().size() == 1 && t.floaters()[0].at.x == 3);
    s.dies(9, 20000);  // ... and no picture since (a window minimised): a quest's reward is not its
    s.gain(5, 0, 23000);
    t.step(23001), t.step(23401);
    CHECK(t.floaters().empty() && t.label().base == 5);
}

// However many die at once: the last ones over them, the whole by the bars; the window without a picture for long
TEST(exp_gain_a_crowd_dies) {
    expgain::Tracker few;
    Server f{few};
    for (int i = 0; i < 12; ++i) f.gain(5, 1, 5000), f.dies(float(100 * i), 5000);
    few.step(5001);
    CHECK_EQ(few.floaters().size(), size_t(12));
    expgain::Tracker t;
    Server s{t};
    for (int i = 0; i < 200; ++i) s.gain(5, 1, 5000), s.dies(float(100 * i), 5000);
    t.step(5001);
    CHECK(t.floaters().size() == expgain::kMostShown);
    CHECK(t.floaters().front().at.x == 100.0f * float(200 - expgain::kMostShown) && t.floaters().back().at.x == 19900);
    t.step(5401);
    CHECK(t.label().base == 1000 && t.label().job == 200 && t.waiting().base == 0);
}

// Dead of one skill near one another: one number for them all, in their middle; the ones further off, and the next to
// fall there, have their own. How near is what the numbers take: wider ones sooner
TEST(exp_gain_near_ones_have_one_number) {
    const auto room = [](long long base, long long) {  // as wide as the number has figures
        return expgain::Room{20.0f * float(std::to_string(base).size()), 15};
    };
    expgain::Tracker t;
    Server s{t};
    s.gain(10, 1, 5000), s.dies(100, 5000), s.gain(20, 0, 5000), s.dies(139, 5000);
    s.gain(30, 2, 5016), s.dies(220, 5016), s.gain(40, 0, 5016), s.dies(100, 5016, 15);
    t.step(5020, room);
    CHECK_EQ(t.floaters().size(), size_t(3));
    CHECK(t.floaters()[0].base == 30 && t.floaters()[0].job == 1 && t.floaters()[0].at.x == 119.5f);
    CHECK(t.floaters()[0].kills == 2 && t.floaters()[1].kills == 1 && t.floaters()[1].at.x == 220);
    CHECK(t.label().base == 100 && t.label().job == 3);
    s.gain(5, 0, 5299), s.dies(125, 5299);  // the next one, before the first has come into sight; then after that
    t.step(5299, room);
    CHECK(t.floaters().size() == 3 && t.floaters()[0].base == 35 && t.floaters()[0].ms == 5000);
    CHECK(t.floaters()[0].kills == 3 && std::fabs(t.floaters()[0].at.x - (100 + 139 + 125) / 3.0f) < 0.01f);
    s.gain(5, 0, 5330), s.dies(125, 5330);
    t.step(5330, room);
    CHECK(t.floaters().size() == 4 && t.floaters()[3].base == 5);

    // three figures and more by the sum: it reaches the next one, and that one the last
    expgain::Tracker sum;
    Server q{sum};
    q.gain(60, 0, 5000), q.dies(100, 5000), q.gain(70, 0, 5000), q.dies(130, 5000);
    q.gain(80, 0, 5000), q.dies(162, 5000), q.gain(90, 0, 5000), q.dies(178, 5000);
    sum.step(5001, room);
    CHECK(sum.floaters().size() == 1 && sum.floaters()[0].base == 300 && sum.floaters()[0].at.x == 142.5f);
    // two that meet in their middle reach the first, whom neither met
    expgain::Tracker back;
    Server b{back};
    b.gain(1, 2, 5000), b.dies(100, 5000, 100), b.gain(1, 3, 5000), b.dies(145, 5000, 110);
    b.gain(1, 4, 5000), b.dies(115, 5000, 126);
    back.step(5001);
    CHECK_EQ(back.floaters().size(), size_t(1));
    CHECK(back.floaters()[0].kills == 3 && back.floaters()[0].base == 3 && back.floaters()[0].job == 9);
    CHECK(std::fabs(back.floaters()[0].at.x - 120) < 0.01f && std::fabs(back.floaters()[0].at.y - 112) < 0.01f);

    // a great number and a small one: half of each between them, whichever came first
    const auto two = [](bool greatFirst, float across, float down) {
        expgain::Tracker t;
        Server s{t};
        s.gain(greatFirst ? 1000 : 1, 0, 5000), s.dies(100, 5000, 100);
        s.gain(greatFirst ? 1 : 1000, 0, 5000), s.dies(100 + across, 5000, 100 + down);
        t.step(5001, [](long long base, long long) {
            return base >= 1000 ? expgain::Room{100, 60} : expgain::Room{40, 20};
        });
        return t.floaters().size();
    };
    for (const bool greatFirst : {true, false}) {
        CHECK(two(greatFirst, 69, 0) == 1 && two(greatFirst, 71, 0) == 2);
        CHECK(two(greatFirst, 0, 39) == 1 && two(greatFirst, 0, 41) == 2);
    }

    expgain::Tracker own;  // nothing said of the room: about a name's
    Server o{own};
    o.gain(1, 0, 5000), o.dies(100, 5000), o.gain(1, 0, 5000), o.dies(139, 5000), o.gain(1, 0, 5000);
    o.dies(200, 5000);
    own.step(5001);
    CHECK(own.floaters().size() == 2 && own.floaters()[0].kills == 2);
}

// The middle in the world too, where both are known there; else the one that is
TEST(exp_gain_the_middle_of_them_in_the_world) {
    expgain::Tracker t;
    const auto falls = [&](uint32_t id, float x, bool world) {
        expgain::Place at = over(x, 300);
        at.world = world;
        at.feet[0] = x * 2, at.feet[1] = -5, at.feet[2] = 40;
        at.dx = x / 10, at.dy = -30, at.rhw = 0.01f;
        t.gained(false, 10, 5000), t.hit(id), t.died(id), t.killedAt(at, 5000, 5000);
    };
    falls(1, 100, true), falls(2, 120, true);
    t.step(5001);
    CHECK(t.floaters().size() == 1 && t.floaters()[0].at.world && t.floaters()[0].at.x == 110);
    CHECK(t.floaters()[0].at.feet[0] == 220 && t.floaters()[0].at.feet[1] == -5 && t.floaters()[0].at.feet[2] == 40);
    CHECK(t.floaters()[0].at.dx == 11 && t.floaters()[0].at.dy == -30 && t.floaters()[0].at.rhw == 0.01f);
    t.reset();
    falls(3, 100, false), falls(4, 120, true);
    t.step(5001);
    CHECK(t.floaters().size() == 1 && t.floaters()[0].at.world && t.floaters()[0].at.feet[0] == 240);
}
