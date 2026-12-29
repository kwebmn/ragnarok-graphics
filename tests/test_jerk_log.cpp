// 3.0.28-beta.38: each jerk its own line with what came just before it (core/jerk_log)
#include "core/jerk_log.hpp"

#include <vector>

#include "test.hpp"

using namespace uagfx;
using jerklog::Kind;
using jerklog::Moment;

namespace {
std::vector<uint8_t> packet(uint16_t id, size_t size, size_t at, uint16_t value) {
    std::vector<uint8_t> p(size, 0);
    p[0] = uint8_t(id);
    p[1] = uint8_t(id >> 8);
    p[at] = uint8_t(value);
    p[at + 1] = uint8_t(value >> 8);
    return p;
}
bool is(uint16_t id, size_t size, size_t at, uint16_t value, Kind kind) {
    const auto p = packet(id, size, at, value);
    Moment m;
    return jerklog::momentOf(id, p.data(), p.size(), m) && m.kind == kind && m.id == value &&
           !jerklog::momentOf(id, p.data(), at + 1, m);
}
bool has(const std::string& s, const char* what) { return s.find(what) != std::string::npos; }
}  // namespace

TEST(jerk_log_what_the_packets_tell) {
    CHECK(is(0x013e, 24, 14, 83, Kind::Cast));
    CHECK(is(0x01de, 33, 2, 83, Kind::Skill));
    CHECK(is(0x0114, 31, 2, 5, Kind::Skill));
    CHECK(is(0x011a, 15, 2, 34, Kind::Skill));
    CHECK(is(0x0117, 18, 2, 89, Kind::Skill));
    CHECK(is(0x007c, 42, 20, 1002, Kind::Unit));
    CHECK(is(0x0078, 55, 14, 1002, Kind::Unit));
    CHECK(is(0x007b, 60, 14, 1002, Kind::Unit));
    CHECK(is(0x022a, 58, 16, 4011, Kind::Unit));
    CHECK(is(0x022b, 57, 16, 4011, Kind::Unit));
    CHECK(is(0x022c, 65, 16, 4011, Kind::Unit));
    CHECK(is(0x01f3, 10, 6, 423, Kind::Effect));
    const auto p = packet(0x011f, 16, 14, 0x86);
    Moment m;
    CHECK(jerklog::momentOf(0x011f, p.data(), p.size(), m) && m.kind == Kind::GroundUnit && m.id == 0x86);
    CHECK(jerklog::momentOf(0x0091, p.data(), p.size(), m) && m.kind == Kind::Map);
    CHECK(!jerklog::momentOf(0x0087, p.data(), p.size(), m));
    CHECK(!jerklog::momentOf(0x01de, nullptr, 33, m));
}

TEST(jerk_log_a_line_with_its_parts_and_what_came_before) {
    jerklog::Log log;
    log.note({Kind::Unit, 1002}, 1000.0);  // too long before
    log.note({Kind::Cast, 83}, 9000.0);
    log.note({Kind::Unit, 1002}, 9500.0);
    log.note({Kind::Unit, 1002}, 9600.0);
    log.note({Kind::Skill, 83}, 9990.0);
    framepace::GameFrame f;
    f.made = 41.2;
    f.ran = 40.0;
    f.own = 6.6;
    f.renderer = 1.0;
    f.draws = 494;
    f.reads = 2;
    f.readMs = 0.2;
    f.slowest = "x.bmp";
    f.slowestMs = 0.1;
    const std::string s = log.line(f, 10000.0);
    CHECK(has(s, "a jerk: 48.8 ms (16.7 usual) - the game's own 41.2 (ran 40.0), ours 6.6, the renderer's 1.0"));
    CHECK(has(s, "494 draws"));
    CHECK(has(s, "2 archive reads 0.2 ms, the slowest x.bmp 0.1"));
    CHECK(has(s, "the skill 83 (0.01 s before, the first of this game)"));
    CHECK(has(s, "a unit of the class 1002 x2 (0.40 s before)"));  // not the first: one came at 1000
    CHECK(has(s, "the skill 83 begun (1.00 s before, the first of this game)"));
    CHECK(s.find("the skill 83 (") < s.find("a unit of the class"));  // the nearest first
}

TEST(jerk_log_nothing_before_and_very_much_before) {
    jerklog::Log log;
    framepace::GameFrame f;
    f.made = 35.0;
    CHECK(has(log.line(f, 5000.0), "nothing of the server's in the 1.5 s before"));
    for (int i = 0; i < 1000; ++i) log.note({Kind::Effect, i}, 4000.0 + i);
    const std::string s = log.line(f, 5000.0);
    CHECK(has(s, "the effect 999") && has(s, " more"));
    CHECK(s.size() < 900);
}

TEST(jerk_log_a_jerk_is_measured_by_the_usual_frame) {
    CHECK(jerklog::jerkFrom(16.7) >= 30.0 && jerklog::jerkFrom(16.7) < 31.0);
    CHECK(jerklog::jerkFrom(3.0) == 30.0);
    CHECK(jerklog::jerkFrom(33.3) > 55.0);  // 30 fps: each frame is no jerk
    CHECK(jerklog::sampleFrom(16.7) > 20.0 && jerklog::sampleFrom(16.7) < jerklog::jerkFrom(16.7));
    CHECK(jerklog::sampleFrom(33.3) > 40.0);
    jerklog::Log log;
    for (int i = 0; i < 600; ++i) log.frame(33.3);
    CHECK(log.usual() > 32.0 && log.usual() < 34.0);
    log.frame(5000.0);
    CHECK(log.usual() < 40.0);
}

// 3.0.28-beta.42: what went to the renderer in it, the waits for room
TEST(jerk_log_tells_what_was_sent_and_the_waits_for_room) {
    jerklog::Log log;
    framepace::GameFrame f;
    f.made = 60.0;
    CHECK(!has(log.line(f, 5000.0), "MB sent"));
    f.sentMb = 12.34;
    CHECK(has(log.line(f, 5000.0), "; 12.3 MB sent"));
    f.full = 3;
    f.roomMs = 20.5;
    CHECK(has(log.line(f, 5000.0), "12.3 MB sent (no room for 3 messages, 20.5 ms)"));
}
