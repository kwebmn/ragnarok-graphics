#include "core/hit_source.hpp"

#include "core/bytes.hpp"
#include "core/ground_units.hpp"

namespace uagfx::hitsource {

using bytes::rd32;

void Sources::packet(uint16_t id, const uint8_t* p, size_t size) {
    switch (id) {
        case 0x011f:
            if (groundunits::Seen s; groundunits::readSeen(p, size, s)) {
                if (casters_.size() >= kMostUnits) casters_.clear();
                casters_[s.unit] = s.caster;
            }
            break;
        case 0x0230:  // <type>.W <homunculus>.L <value>.L
            if (size >= 12) homun_ = rd32(p, 4);
            break;
        case 0x029b:  // <mercenary>.L ...
            if (size >= 6) merc_ = rd32(p, 2);
            break;
        case 0x0091:  // another map: the units in sight are told anew
        case 0x0092: casters_.clear(); break;
        case 0x0073: *this = Sources{}; break;  // another character
        default: break;
    }
}

void Sources::whose(packets::Hit& h) const {
    if (const auto it = casters_.find(h.source); it != casters_.end()) h.source = it->second, h.ground = true;
    if (h.source && h.source == homun_) h.companion = packets::Companion::Homun;
    if (h.source && h.source == merc_) h.companion = packets::Companion::Merc;
}

}  // namespace uagfx::hitsource
