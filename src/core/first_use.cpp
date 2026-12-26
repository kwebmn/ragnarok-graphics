#include "core/first_use.hpp"

#include <algorithm>
#include <unordered_map>

namespace uagfx::firstuse {

std::vector<uint32_t> toClear(const std::vector<Made>& made, const FrameRecord& record) {
    struct Seen {
        const Made* of = nullptr;
        uint32_t missing = 0;  // a bit a level not written yet
        bool early = false;    // drawn while some were
    };
    std::unordered_map<uint32_t, Seen> seen;
    for (const Made& m : made) seen[m.id] = {&m, (1u << m.levels) - 1, false};
    for (const Command& c : record.commands()) {
        if (c.type == Cmd::Upload) {
            const UploadCmd& u = record.uploads()[c.index];
            const auto it = seen.find(u.texture);
            if (it == seen.end()) continue;
            const Made& m = *it->second.of;
            const Rect whole{0, 0, std::max(1, m.width >> u.level), std::max(1, m.height >> u.level)};
            if (u.rect == whole) it->second.missing &= ~(1u << u.level);
        } else if (c.type == Cmd::Draw) {
            const DrawCmd& d = record.draws()[c.index];
            for (uint32_t id : {d.texture[0], d.texture[1], d.twin, d.sharpArt}) {
                const auto it = seen.find(id);
                if (it != seen.end() && it->second.missing) it->second.early = true;
            }
        }
    }
    std::vector<uint32_t> ids;
    for (const Made& m : made)
        if (seen[m.id].missing || seen[m.id].early) ids.push_back(m.id);
    return ids;
}

}  // namespace uagfx::firstuse
