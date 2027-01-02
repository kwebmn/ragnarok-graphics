#include "core/companion_card.hpp"

#include <algorithm>

#include "core/hash64.hpp"

namespace uagfx::companion {
namespace {

const Skill* at(const Info& i, int row) {
    return row >= 0 && row < int(i.skills.size()) ? &i.skills[size_t(row)] : nullptr;
}

}  // namespace

Kind kindOf(int cls) {
    if (cls >= 6017 && cls <= 6026) return Kind::Archer;
    if (cls >= 6037 && cls <= 6046) return Kind::Spearman;
    return Kind::Swordsman;
}

uint64_t keyOf(const Info& i) {
    Key64 key;
    key.all(i.who, i.name, i.level, i.hp, i.maxHp, i.sp, i.maxSp, i.stats, i.delay, i.exp, i.maxExp, i.hunger,
            i.intimacy, i.points, i.kind, i.ends, i.loyalty, i.summons, i.kills, i.skills.size());
    for (const Skill& k : i.skills) key.all(k.name, k.level, k.use, k.up, k.usable);
    return key.value();
}

uint64_t keyOf(const Show& s) {
    return Key64().all(s.over.part, s.over.index, s.pad, s.sony, s.keys, s.row).value();
}

int intimacyState(int intimacy) {
    const int edges[7] = {3, 10, 100, 250, 750, 910, 1000};
    for (int i = 0; i < 7; ++i)
        if (intimacy <= edges[i]) return i;
    return 7;
}

int aspd(int delay) { return (2000 - delay) / 10; }

std::string skillName(int id) {
    static const char* const kNames[] = {"Healing Touch",  "Avoid",          "Brain Surgery", "Change",
                                         "Castling",       "Defense",        "Adamantium Skin", "Bloodlust",
                                         "Moonlight",      "Fleeting Move",  "Speed",         "S.B.R.44",
                                         "Caprice",        "Benediction of Chaos", "Instruct", "Bio Explosion"};
    const int i = id - 8001;
    return i >= 0 && i < int(sizeof kNames / sizeof kNames[0]) ? kNames[i] : "";
}

int useOf(int stored, int level) { return stored >= 1 && stored <= level ? stored : std::max(level, 0); }

int stepped(int use, int level, int by) { return level < 1 ? use : std::clamp(use + by, 1, level); }

bool usable(const Info& i, int row) {
    const Skill* k = at(i, row);
    return k && k->usable && k->level > 0;
}

bool rises(const Info& i, int row) {
    const Skill* k = at(i, row);
    return k && k->up && i.points > 0;
}

bool stepsUse(const Info& i, int row) {
    const Skill* k = at(i, row);
    return k && k->usable && k->level > 1;
}

std::string levelWords(const Skill& k) {
    const int use = k.usable ? useOf(k.use, k.level) : k.level;
    return (use < k.level ? std::to_string(use) + "/" : std::string()) + std::to_string(k.level);
}

int gameButton(Who who, Part part) {
    const bool homun = who == Who::Homun;
    if (part == Part::Feed) return homun ? 0xe0 : 0;
    if (part == Part::Remove) return homun ? 0xe1 : 0x11c;
    return part == Part::Close ? 0x87 : 0;
}

int rowFrom(const Info& i, int row, int by) {
    const int rows = int(i.skills.size());
    if (i.who == Who::Homun) return std::clamp(row + by, -1, rows - 1);
    const auto usable = [&](int r) { return r >= 0 && r < rows && i.skills[size_t(r)].usable; };
    if (!usable(row)) {  // nowhere yet, or the rows are others: the first
        for (int r = 0; r < rows; ++r)
            if (usable(r)) return r;
        return -1;
    }
    const int step = by < 0 ? -1 : 1;
    for (int r = row + step; by != 0 && r >= 0 && r < rows; r += step)
        if (usable(r)) return r;
    return row;
}

void Attendance::mapChange(bool open) {
    carried_ = carried_ || open;  // two warps in a row: it has not been opened again yet
    carriedFor_ = 0;
}

Turn Attendance::turn(const Seen& now, uint64_t nowMs) {
    if (now.starting) return Turn::Stay;
    constexpr uint64_t kFrameMs = 250;  // a longer one is a loading's
    const uint64_t passed = nowMs > last_ ? std::min(nowMs - last_, kFrameMs) : 0;
    last_ = nowMs;
    if (carried_ && (carriedFor_ += passed) > kBackMs) carried_ = false;
    if (!now.there) {
        const bool before = away_ >= kBackMs;
        away_ += passed;
        return !before && away_ >= kBackMs ? Turn::Close : Turn::Stay;
    }
    away_ = 0;
    if (!carried_ || now.window) return Turn::Stay;  // (the window of the map before, not taken away yet)
    carried_ = false;
    return Turn::Open;
}

}  // namespace uagfx::companion
