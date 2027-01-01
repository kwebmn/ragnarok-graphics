#include "win/guild_facts.hpp"

#include <algorithm>
#include <utility>

#include "core/char_block.hpp"
#include "win/code_page.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"

namespace uagfx::win::guildfacts {
namespace {

// Its words are strings: a pointer, a count
constexpr uint32_t kName = 0x74B654, kMaster = 0x74B664, kTerritory = 0x74B6A8, kLevel = 0x74B690;
constexpr uint32_t kMost = 0x74B69C, kAverage = 0x74B6A0, kExp = 0x74B6B4, kNextExp = 0x74B6B8, kTax = 0x74B6C0;
constexpr uint32_t kRights = 0x74B6D0;  // 3.0.11-beta.210: the tabs' (FUN_0049c4d0 checks them)
constexpr uint32_t kId = 0x74B6D4, kEmblem = 0x74B6D8;  // 3.0.19-beta.1: 0x01b6's +2 and +0x2A (FUN_00590c60)
constexpr uint32_t kMembers = 0x74B70C;
// 3.0.22-beta.26: its skills are a std::list at the session + 0x2E4 (FUN_00642940), the points 0x0162's handler's
constexpr uint32_t kSkills = 0x771148 + 0x2E4, kPoints = 0x771FA8, kOwnAccount = 0x771F7C;
constexpr int kFirstSkill = 10000, kPastSkills = 10100;
constexpr size_t kMostMembers = 100, kMostSkills = 40, kMostLetters = 64;

struct Word {
    uint32_t at, size;
};
struct Mate {  // a member, as a node of the list keeps it
    uint32_t account, character, f2;
    Word name;
    uint32_t f5, hair, colour, job, sex, f10, f11;
    Word title;
    uint32_t f14, level, f16[6], online;
};
static_assert(sizeof(Mate) == 0x5C, "as uaRO.exe lays it out");
struct Learned {
    int32_t f0, id, inf, level, sp, up, range;
    uint32_t name;
};

// Each record of a list: its node's next, the one before, itself. f(record, where it is) true: enough
template <class Record, class F>
void each(uint32_t list, size_t most, const F& f) {
    const uint32_t head = read32(list);
    uint32_t node = head ? read32(head) : 0;
    Record r;
    for (size_t n = 0; node && node != head && n < most; ++n, node = read32(node))
        if (!readGame(node + 8, &r, sizeof r) || f(r, node + 8)) return;
}

std::string words(const Word& w, unsigned codePage) {
    char buf[kMostLetters] = {};
    if (!w.at || !w.size || w.size > kMostLetters || !readGame(w.at, buf, w.size)) return {};
    return utf8Of(widened(std::string(buf, w.size), codePage));
}
std::string wordsAt(uint32_t at, unsigned codePage) { return words({read32(at), read32(at + 4)}, codePage); }

}  // namespace

uint32_t id() { return read32(kId); }
uint32_t emblem() { return read32(kEmblem); }
uint32_t rights() { return read32(kRights); }
uint32_t ownAccount() { return read32(kOwnAccount); }

int points() {
    const int left = int32_t(read32(kPoints));
    return left >= 0 && left <= 1000 ? left : 0;
}

guildcard::Info info(unsigned codePage) {
    const auto number = [](uint32_t at) { return int32_t(read32(at)); };
    guildcard::Info g;
    g.name = wordsAt(kName, codePage), g.master = wordsAt(kMaster, codePage);
    g.territory = wordsAt(kTerritory, codePage);
    g.level = number(kLevel), g.most = number(kMost), g.average = number(kAverage), g.tax = number(kTax);
    g.exp = number(kExp), g.nextExp = number(kNextExp);
    return g;
}

std::vector<guildcard::Member> members(unsigned codePage) {
    std::vector<guildcard::Member> all;
    each<Mate>(kMembers, kMostMembers, [&](const Mate& m, uint32_t) {
        guildcard::Member to;
        const char* job = charblock::jobName(int(m.job));
        to.name = words(m.name, codePage), to.title = words(m.title, codePage);
        to.job = job && *job ? job : "#" + std::to_string(m.job);
        to.level = int(m.level), to.online = m.online != 0;
        to.account = m.account, to.character = m.character;
        all.push_back(std::move(to));
        return false;
    });
    return all;
}

std::vector<Skill> skills() {
    std::vector<Skill> all;
    each<Learned>(kSkills, kMostSkills, [&](const Learned& k, uint32_t at) {
        if (k.id >= kFirstSkill && k.id < kPastSkills)
            all.push_back({at, k.name, k.id, k.inf, k.level, k.sp, k.up != 0});
        return false;
    });
    return all;
}

std::string mateName(uint32_t account) {
    std::string name;
    if (account)
        each<Mate>(kMembers, kMostMembers, [&](const Mate& m, uint32_t) {
            if (m.account != account && m.character != account) return false;
            name = words({m.name.at, std::min<uint32_t>(m.name.size, kMostLetters)}, gameCodePage());
            static bool told = false;
            if (!std::exchange(told, true))
                LOG_INFO("guild: a mate's name on the map from the members' list (by its %s)",
                         m.account == account ? "account" : "character");
            return true;
        });
    return name;
}

bool mateLook(uint32_t account, MateLook& out) {
    bool known = false;
    if (account)
        each<Mate>(kMembers, kMostMembers, [&](const Mate& m, uint32_t) {
            if (m.account != account) return false;
            out = {m.sex ? 1 : 0, int(m.hair), int(m.colour), int(m.job), int(m.level)};
            known = out.hair > 0 && out.hair < 1000;
            return true;
        });
    return known;
}

}  // namespace uagfx::win::guildfacts
