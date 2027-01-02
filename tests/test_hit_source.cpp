// 3.0.29-beta.77: core/hit_source - a ground skill's damage (Storm Gust, a trap), sent from the skill's own unit, told
// as its caster's; one's own homunculus' and mercenary's blows told as such
#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

#include "core/hit_source.hpp"
#include "test.hpp"

using namespace uagfx;
using packets::Companion;

namespace {

constexpr uint32_t kMe = 2000000, kMate = 2000001, kMob = 110000123;

void put(std::vector<uint8_t>& p, size_t at, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) p[at + size_t(i)] = uint8_t(v >> (8 * i));
}

// A packet of `size` bytes with a word or a long at each place
std::vector<uint8_t> packet(uint16_t id, size_t size, std::initializer_list<std::pair<size_t, uint32_t>> longs) {
    std::vector<uint8_t> p(size, 0);
    put(p, 0, id, 2);
    for (const auto& [at, v] : longs) put(p, at, v, 4);
    return p;
}

void tell(hitsource::Sources& s, const std::vector<uint8_t>& p) {
    s.packet(uint16_t(p[0] | p[1] << 8), p.data(), p.size());
}

std::vector<uint8_t> unit(uint32_t id, uint32_t caster) { return packet(0x011f, 16, {{2, id}, {6, caster}}); }

// The server's own packet of a skill's damage, read as the driver reads it
packets::Hit skillHit(uint32_t source, uint32_t target) {
    std::vector<uint8_t> p = packet(0x01de, 33, {{4, source}, {8, target}, {24, 512}});
    put(p, 2, 89, 2);  // Storm Gust
    const packets::Event e = packets::parse(p.data(), p.size());
    const auto* h = std::get_if<packets::Hit>(&e);
    return h ? *h : packets::Hit{};
}

packets::Hit told(const hitsource::Sources& s, packets::Hit h) {
    s.whose(h);
    return h;
}

}  // namespace

TEST(hit_source_a_ground_skill_is_its_casters) {
    hitsource::Sources s;
    tell(s, unit(4321, kMe));
    tell(s, unit(4322, kMate));
    const packets::Hit mine = told(s, skillHit(4321, kMob)), mates = told(s, skillHit(4322, kMob));
    CHECK(mine.source == kMe && mine.ground && mine.companion == Companion::None);
    CHECK(mine.target == kMob && mine.skill == 89 && mine.damage == 512);  // the rest as it came
    CHECK(mates.source == kMate && mates.ground);
    // a blow of one's own, and a unit never told of: as the packet has them
    const packets::Hit blow = told(s, skillHit(kMe, kMob)), strange = told(s, skillHit(9999, kMob));
    CHECK(blow.source == kMe && !blow.ground);
    CHECK(strange.source == 9999 && !strange.ground);
}

// The unit's last damage may come after it is gone (a trap); its number given to another - another's
TEST(hit_source_a_unit_gone_and_its_number_again) {
    hitsource::Sources s;
    tell(s, unit(4321, kMe));
    tell(s, packet(0x0120, 6, {{2, 4321}}));
    CHECK(told(s, skillHit(4321, kMob)).source == kMe);
    tell(s, unit(4321, kMate));
    CHECK(told(s, skillHit(4321, kMob)).source == kMate && s.size() == 1);
    for (const uint16_t map : {uint16_t(0x0091), uint16_t(0x0092)}) {  // another map: nothing of the one before
        tell(s, unit(4321, kMe));
        tell(s, packet(map, 28, {}));
        CHECK(s.size() == 0 && !told(s, skillHit(4321, kMob)).ground);
    }
}

TEST(hit_source_ones_own_companions) {
    hitsource::Sources s;
    constexpr uint32_t kHomun = 110001000, kMerc = 110002000;
    const auto of = [&](uint32_t source) { return told(s, skillHit(source, kMob)).companion; };
    CHECK(of(kHomun) == Companion::None && of(0) == Companion::None);
    tell(s, packet(0x0230, 12, {{4, kHomun}}));
    tell(s, packet(0x029b, 80, {{2, kMerc}}));
    const packets::Hit h = told(s, skillHit(kHomun, kMob));
    CHECK(h.companion == Companion::Homun && h.source == kHomun && !h.ground);
    CHECK(of(kMerc) == Companion::Merc && of(kMe) == Companion::None && of(110003000) == Companion::None);
    // 3.0.29-beta.80: what these three kill is the character's kill, another's is not; no character yet - nobody's
    for (const uint32_t ours : {kMe, kHomun, kMerc}) CHECK(packets::ownSide(told(s, skillHit(ours, kMob)), kMe));
    CHECK(!packets::ownSide(told(s, skillHit(kMate, kMob)), kMe));
    CHECK(!packets::ownSide(told(s, skillHit(0, kMob)), 0) && !packets::ownSide(h, 0));
    tell(s, unit(77, kMerc));  // a mercenary archer's Arrow Shower
    const packets::Hit shower = told(s, skillHit(77, kMob));
    CHECK(shower.ground && shower.companion == Companion::Merc && shower.source == kMerc);
    tell(s, packet(0x0091, 22, {}));  // they go along to another map
    CHECK(of(kHomun) == Companion::Homun && of(kMerc) == Companion::Merc);
    tell(s, packet(0x0073, 11, {}));  // another character has none of them
    CHECK(of(kHomun) == Companion::None && of(kMerc) == Companion::None);
}

// A packet cut short is not read; the units known are never without end
TEST(hit_source_short_packets_and_many_units) {
    hitsource::Sources s;
    std::vector<uint8_t> cut = unit(5, kMe);
    cut.pop_back();
    tell(s, cut);
    std::vector<uint8_t> homun = packet(0x0230, 12, {{4, 700}}), merc = packet(0x029b, 80, {{2, 800}});
    homun.resize(11), merc.resize(5);
    tell(s, homun), tell(s, merc);
    CHECK(s.size() == 0);
    for (const uint32_t cut : {700u, 800u}) CHECK(told(s, skillHit(cut, kMob)).companion == Companion::None);
    for (uint32_t i = 0; i < 20000; ++i) {
        tell(s, unit(10 + i, kMe));
        if (i % 1000 == 0) CHECK(s.size() <= hitsource::kMostUnits && told(s, skillHit(10 + i, kMob)).ground);
    }
}
