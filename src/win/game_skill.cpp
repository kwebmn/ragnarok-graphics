#include "win/game_skill.hpp"

#include <algorithm>

#include "win/game_memory.hpp"

namespace uagfx::win::gameskill {
namespace {

// uaRO.exe's session: the skills' std::list, the levels they are used at (an int each by its id, 0 the learned one:
// FUN_006397c0), the free points
constexpr uint32_t kSession = 0x771148, kList = kSession + 0x2D8, kUseLevels = kSession + 0x534, kPoints = 0x771FA4;
constexpr int kMostNodes = 1024, kMostSkill = 0x3FD, kMostId = 0x10000, kMostLevel = 99;

struct Node {
    uint32_t next, before;
    int32_t kind, id, type, level, sp, up, range;
    uint32_t name;
};
constexpr uint32_t kRecord = 8;  // the game's own messages take a node from here on
static_assert(sizeof(Node) == 40, "a node of the game's list as its memory has it");

template <class Tell>
void each(const Tell& tell) {  // until it answers false
    const uint32_t head = read32(kList);
    uint32_t at = head ? read32(head) : 0;
    Node n{};
    for (int i = 0; at && at != head && i < kMostNodes && readGame(at, &n, sizeof n); ++i, at = n.next)
        if (n.id > 0 && n.id < kMostId && !tell(at + kRecord, n)) return;
}

Skill skillOf(uint32_t at, const Node& n) {
    Skill k;
    k.id = n.id, k.type = n.type, k.level = std::clamp(int(n.level), 0, kMostLevel);
    k.sp = n.sp, k.range = n.range, k.up = n.up != 0;
    k.at = at, k.nameAt = n.name, k.aegis = readWords(n.name);
    return k;
}

uint32_t useLevelAt(int id) {
    const uint32_t levels = id > 0 && id < kMostSkill ? read32(kUseLevels) : 0;
    return levels ? levels + 4 * uint32_t(id) : 0;
}

}  // namespace

std::vector<Skill> all() {
    std::vector<Skill> out;
    each([&out](uint32_t at, const Node& n) {
        out.push_back(skillOf(at, n));
        return true;
    });
    return out;
}

std::optional<Skill> find(int id) {
    std::optional<Skill> found;
    each([id, &found](uint32_t at, const Node& n) {
        if (n.id == id) found = skillOf(at, n);
        return !found;
    });
    return found;
}

int level(int id) {
    const std::optional<Skill> k = find(id);
    return k ? k->level : 0;
}

int points() { return int(read32(kPoints)); }

int useLevel(int id, int learned) {
    const uint32_t at = useLevelAt(id);
    const int chosen = at ? int(read32(at)) : 0;
    return chosen > 0 ? std::min(chosen, learned) : learned;
}

bool setUseLevel(int id, int level) {
    const uint32_t at = useLevelAt(id);
    return at && write32(at, uint32_t(level));
}

}  // namespace uagfx::win::gameskill
