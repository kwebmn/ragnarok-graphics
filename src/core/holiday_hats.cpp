#include "core/holiday_hats.hpp"

#include <algorithm>

namespace uagfx::holiday {
namespace {

constexpr uint32_t kFirstAccount = 2000000, kPastAccounts = 100000000;  // uAthena's mmo.h START/END_ACCOUNT_NUM
constexpr uint8_t kLookClass = 0, kLookTop = 4;                          // map.h enum _look

uint16_t rd16(const uint8_t* p, size_t at) { return uint16_t(p[at] | p[at + 1] << 8); }
uint32_t rd32(const uint8_t* p, size_t at) {
    return uint32_t(p[at]) | uint32_t(p[at + 1]) << 8 | uint32_t(p[at + 2]) << 16 | uint32_t(p[at + 3]) << 24;
}
void wr16(uint8_t* p, size_t at, uint16_t v) {
    p[at] = uint8_t(v);
    p[at + 1] = uint8_t(v >> 8);
}
bool account(uint32_t unit) { return unit >= kFirstAccount && unit < kPastAccounts; }
bool playerClass(uint16_t job) { return job <= 25 || (job >= 4001 && job <= 4049); }

// the top at `top` of a character of `job`: the hat when there is none
int hatOn(uint8_t* p, size_t top, uint16_t job) {
    if (!playerClass(job) || rd16(p, top) != 0) return 0;
    wr16(p, top, kSantaHatView);
    return 1;
}

void noteOutfit(Outfits& outfits, uint32_t unit, uint16_t job) {
    if (job == kXmasClass)
        outfits.xmas.insert(unit);
    else
        outfits.xmas.erase(unit);
}

}  // namespace

bool hatWearer(uint32_t unit, uint16_t job) { return account(unit) && playerClass(job); }

int withHats(uint16_t id, uint8_t* p, size_t size, Outfits& outfits) {
    switch (id) {
        case 0x022a:
        case 0x022b:
        case 0x022c: {
            const size_t whole = id == 0x022c ? 64 : id == 0x022a ? 58 : 57;
            if (!p || size < whole) return 0;
            const uint32_t unit = rd32(p, 2);
            const uint16_t job = rd16(p, 16);
            if (account(unit)) noteOutfit(outfits, unit, job);
            return hatWearer(unit, job) ? hatOn(p, id == 0x022c ? 30 : 26, job) : 0;
        }
        case 0x01d7: {
            if (!p || size < 11) return 0;
            const uint32_t unit = rd32(p, 2);
            if (!account(unit)) return 0;
            if (p[6] == kLookClass) {  // the class changed: Santa's Bag's outfit on or off
                noteOutfit(outfits, unit, rd16(p, 7));
                return 0;
            }
            if (p[6] != kLookTop || rd16(p, 7) != 0 || outfits.xmas.count(unit)) return 0;
            wr16(p, 7, kSantaHatView);
            return 1;
        }
        case 0x006b: {
            if (!p || size < 4) return 0;
            const size_t len = std::min<size_t>(rd16(p, 2), size);
            if (len <= 24) return 0;
            const size_t each = (len - 24) % 108 == 0 ? 108 : (len - 24) % 106 == 0 ? 106 : 0;
            if (!each) return 0;  // not whole characters of a size known: as it is
            int put = 0;
            for (size_t at = 24; at + each <= len; at += each) put += hatOn(p, at + 66, rd16(p, at + 52));
            return put;
        }
        case 0x006d:
            if (!p || size < 2 + 106) return 0;
            return hatOn(p, 2 + 66, rd16(p, 2 + 52));
        default:
            return 0;
    }
}

}  // namespace uagfx::holiday
