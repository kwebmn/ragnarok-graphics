#include "core/char_info.hpp"

namespace uagfx::charinfo {
namespace {

int word(const uint8_t* p) { return p[0] | p[1] << 8; }
uint32_t dword(const uint8_t* p) { return uint32_t(word(p)) | uint32_t(word(p + 2)) << 16; }

constexpr size_t kNameAt = 74, kNameSize = 24;

}  // namespace

Info read(const uint8_t* record) {
    Info i;
    const char* const name = reinterpret_cast<const char*>(record + kNameAt);
    while (i.name.size() < kNameSize && name[i.name.size()]) i.name += name[i.name.size()];
    i.jobLevel = int(dword(record + 16));
    i.options = dword(record + 28);
    i.hp = word(record + 42);
    i.maxHp = word(record + 44);
    i.sp = word(record + 46);
    i.maxSp = word(record + 48);
    i.job = word(record + 52);
    i.hair = word(record + 54);
    i.level = word(record + 58);
    i.low = word(record + 62);
    i.top = word(record + 66);
    i.middle = word(record + 68);
    i.hairColour = word(record + 70);
    i.clothes = word(record + 72);
    for (size_t k = 0; k < 6; ++k) i.stats[k] = record[98 + k];
    return i;
}

}  // namespace uagfx::charinfo
