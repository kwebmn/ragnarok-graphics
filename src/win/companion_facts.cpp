#include "win/companion_facts.hpp"

#include <windows.h>

#include "core/merc_packet.hpp"
#include "win/code_page.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/log.hpp"

namespace uagfx::win::companionwin {
namespace {

constexpr uint32_t kHomunAt = 0x772E38, kHomunThere = 0x772EC4;
constexpr uint32_t kMercAt = 0x772EE0, kMercThere = 0x772F64, kMercId = 0x772EDC;
constexpr uint32_t kHomunList = 0x771438, kMercList = 0x771444, kSession = 0x771148;
constexpr uint32_t kHomunUses = kSession + 0x574, kMercUses = kSession + 0x584;
constexpr int kHomunFirst = 8000, kMercFirst = 0x2008, kMostUses = 256;
constexpr int kUseMsg = 0x7E, kRaiseMsg = 0x4A, kHomunDrag = 0xCB, kMercDrag = 0x10B;
constexpr size_t kMostSkills = 40;
constexpr int kNameLetters = 24;

static_assert(sizeof(Facts) == 0x6C, "as uaRO.exe lays them out");

// Where its use level is kept (0: none - the array not made, or the id out of it)
uint32_t useAt(Who w, int id) {
    const int i = id - (w == Who::Homun ? kHomunFirst : kMercFirst);
    const uint32_t array = read32(w == Who::Homun ? kHomunUses : kMercUses);
    return i >= 0 && i < kMostUses && array ? array + uint32_t(i) * 4 : 0;
}

uint32_t nodeOf(Who w, int id) {
    for (const GameSkill& k : skills(w))
        if (k.id == id) return k.node;
    return 0;
}

std::vector<companion::Skill>& seenNow() {
    static std::vector<companion::Skill> v;
    return v;
}

}  // namespace

std::string Facts::words(unsigned codePage) const {
    size_t n = 0;
    while (n < size_t(kNameLetters) && name[n]) ++n;
    return utf8Of(widened(std::string(name, n), codePage));
}

Facts facts(Who w) {
    Facts f;
    return readGame(w == Who::Homun ? kHomunAt : kMercAt, &f, sizeof f) ? f : Facts{};
}

bool present(Who w) { return read32(w == Who::Homun ? kHomunThere : kMercThere) != 0; }

void gone(uint32_t unit) {
    if (!unit || unit != read32(kMercId) || !present(Who::Merc)) return;
    const int32_t hp = facts(Who::Merc).hp;
    if (!write32(kMercThere, 0)) return;
    static int told = 0;
    if (told++ < 5) LOG_INFO("merc: gone (the server's 0x0080, HP %d) - not hired till it is seen again", hp);
}

std::vector<GameSkill> skills(Who w) {
    std::vector<GameSkill> out;
    const uint32_t head = read32(w == Who::Homun ? kHomunList : kMercList);
    if (!head) return out;
    uint32_t node = read32(head);
    for (size_t n = 0; node && node != head && n < kMostSkills; ++n, node = read32(node)) {
        int32_t r[6] = {};  // 1, the id, its kind, level, SP, can rise
        if (!readGame(node + 8, r, sizeof r)) break;
        out.push_back(GameSkill{node, r[1], r[3], (r[5] & 0xFF) != 0});
    }
    return out;
}

std::string skillName(Who w, int id) {
    const std::string name = w == Who::Homun ? companion::skillName(id) : mercpacket::skillName(id);
    return name.empty() ? "#" + std::to_string(id) : name;
}

int storedUse(Who w, int id) {
    const uint32_t at = useAt(w, id);
    return at ? int32_t(read32(at)) : 0;
}

bool setUse(Who w, int id, int level) {
    const uint32_t at = useAt(w, id);
    return at && write32(at, uint32_t(level));
}

bool use(Who w, int id, int level) {
    const uint32_t node = level > 0 ? nodeOf(w, id) : 0;
    return node && gamemode::tell(kUseMsg, int(node + 8), level, 0);
}

bool raise(int id) { return gamemode::tell(kRaiseMsg, id, 0, 0); }

const char* drop(Who w, int id, int level) {
    const uint32_t node = level > 0 ? nodeOf(w, id) : 0;
    if (!node) return "not dropped (not a skill to use)";
    return gamemode::dropAtCursor(w == Who::Homun ? kHomunDrag : kMercDrag, id, int(node + 0x24), level)
               ? "let go through the game's own drop"
               : "not dropped (no world, or no cursor)";
}

void skillsSeen(const uint8_t* packet, size_t size) {
    std::vector<companion::Skill> now;
    std::string list;
    for (const mercpacket::Skill& k : mercpacket::skills(packet, size)) {
        companion::Skill its;
        its.name = skillName(Who::Merc, k.id), its.level = k.lv, its.usable = false;
        now.push_back(std::move(its));
        list += ' ' + std::to_string(k.id) + '/' + std::to_string(k.lv);
    }
    seenNow() = std::move(now);
    LOG_INFO("merc: its skills (0x029d):%s", list.empty() ? " none" : list.c_str());
}

const std::vector<companion::Skill>& seen() { return seenNow(); }

}  // namespace uagfx::win::companionwin
