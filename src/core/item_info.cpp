#include "core/item_info.hpp"

#include "core/bytes.hpp"

namespace uagfx::iteminfo {

Info of(const uint8_t raw[kSize]) {
    using bytes::rd32;
    Info i;
    i.type = int(rd32(raw, 0x00));
    // 3.0.29-beta.72: the arrows of the login's list have no place there (the packet tells only where a thing is worn),
    // the ones picked up later have: «Спорядження» took neither a drag of the first nor showed them in its list
    i.location = isAmmo(i.type) ? kArrows : rd32(raw, 0x04);
    i.index = int(rd32(raw, 0x08));
    i.worn = rd32(raw, 0x0C);
    i.count = int(rd32(raw, 0x10));
    i.price = int32_t(rd32(raw, 0x18));
    for (size_t c = 0; c < 4; ++c) i.cards[c] = int(rd32(raw, 0x1C + c * 4));
    i.digits = rd32(raw, 0x30);
    i.length = rd32(raw, 0x34);
    i.identified = raw[0x3C] != 0;
    i.refineRaw = int(rd32(raw, 0x40));
    i.refine = i.refineRaw > 0 && i.refineRaw <= 20 ? i.refineRaw : 0;
    return i;
}

void wearArrows(Info& t, uint32_t place) {
    t.worn &= ~kArrows;
    if (place && uint32_t(t.index) == place) t.worn |= kArrows;
}

}  // namespace uagfx::iteminfo
