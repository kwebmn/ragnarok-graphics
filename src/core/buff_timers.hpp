#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace uagfx::buffs {

// 3.0.4-beta.6 (the user's idea 4): the player's buffs counted down. uaRO.exe (2007) shows a buff's icon with no time
// (ZC_MSG_STATE_CHANGE 0x0196 has none); the server's own data has it (core/buff_table.hpp). The skill cast on the
// character (0x011a, another player's too) gives its level; without one - an item, or a cast missed - the longest
// time the table has for the icon. An icon the server sends again (a map change) keeps its time; one put out ends.
// 3.0.4-beta.36 (R-C8NYXS «когда каст обновляю отсчет не сбрасывается»): uAthena puts the icon on before it tells the
// cast (clif_skill_nodamage(..., sc_start(...)) - the argument first): a cast just after an icon of its skill put on
// gives that icon its time from the icon's moment - a recast anew, a first cast its level's.
// 3.0.29-beta.1 (R-DT7NNB): the item used just before an icon gives it its time and words («STR +10»); an item whose
// status has no icon of the server's (Halohalo, the resist potions) is one of the buffs by an id of its own - idOf()
// its item - until its time is out, death or a Dispell that worked.
constexpr uint16_t kEatenId = 0x8000;  // the game's icons are all under it
constexpr uint16_t idOf(uint16_t item) { return uint16_t(kEatenId | item); }
constexpr uint16_t itemOf(uint16_t id) { return id >= kEatenId ? uint16_t(id & 0x7FFF) : uint16_t(0); }
uint32_t duration(uint16_t icon, uint16_t skill, uint16_t level);  // ms; 0 none known
// 3.0.7-beta.6: an icon's buff by name - the first skill's giving it, else the item's; "" none known
const char* name(uint16_t icon);
// 3.0.11-beta.81: the skill gives this icon (the server's table) - a party member's buff one's own cast
bool gives(uint16_t skill, uint16_t icon);

class Timers {
public:
    static constexpr uint64_t kCastWindowMs = 3000;  // a cast this close before its icon gave it
    void cast(uint16_t skill, uint16_t level, uint64_t now);
    void icon(uint16_t icon, bool on, uint64_t now);
    uint32_t left(uint16_t icon, uint64_t now) const;  // ms; 0 none or ended
    void used(uint16_t item, uint64_t now);  // 3.0.29-beta.1: the character used it
    void died();
    std::vector<uint16_t> eaten(uint64_t now) const;  // the ids on now, the items' own (idOf)
    uint16_t item(uint16_t icon) const;               // the item that gave it; 0 a skill, or not known
    std::string words(uint16_t icon) const;           // what that item gives: "STR +10"; "" none
    // 3.0.11-beta.139: an icon on now, timed or not (the server's overweight states: 35, 36)
    bool on(uint16_t icon) const { return onAt_.count(icon) != 0; }
    // 3.0.7-beta.6: each buff counted - its icon, when it was put on (none known: its end less its time) and its end
    struct Running {
        uint16_t icon = 0;
        uint64_t from = 0, end = 0;
    };
    std::vector<Running> running() const;
    void clear() {  // another character: none of the last one's (3.0.4-beta.36: its icons' moments and cast too)
        ends_.clear();
        onAt_.clear();
        last_ = Cast{};
        used_ = Cast{};
        dispell_ = Cast{};
        eaten_.clear();
        items_.clear();
    }

private:
    struct Cast {
        bool known = false;
        uint16_t skill = 0, level = 0;
        uint64_t at = 0;
    };
    struct Eaten {
        uint16_t item = 0;
        int value = 0;
        uint8_t flags = 0;
        uint64_t at = 0, end = 0;
    };
    void showEaten();
    Cast last_;
    Cast used_, dispell_;               // 3.0.29-beta.1: the last item used (its number in `skill`), the last Dispell
    std::map<uint16_t, Eaten> eaten_;   // the server's status without an icon -> what gave it
    std::map<uint16_t, uint16_t> items_;  // icon -> the item that gave it
    std::map<uint16_t, uint64_t> ends_;  // icon -> when it ends
    std::map<uint16_t, uint64_t> onAt_;  // 3.0.4-beta.36: icon -> when the server last put it on
};

// What an icon shows of the time left: "45" (seconds), "4:32" (under ten minutes), "29m"; "" none
std::string label(uint32_t ms);
// 3.0.29-beta.44: another number whenever that word is another (0 none): asked each frame of each icon
uint32_t shown(uint32_t ms);

// 3.0.7-beta.6 (the user's notification 5): the buffs about to end - each at most `withinMs` from its end told once
// (cast again: a new end, told again); not those under kLeastMs long or not twice `withinMs` (a short one would be
// told as it starts)
class Ending {
public:
    static constexpr uint64_t kLeastMs = 30000;
    std::vector<uint16_t> due(const Timers& t, uint64_t now, uint32_t withinMs);

private:
    std::map<uint16_t, uint64_t> told_;  // icon -> the end told
};

}  // namespace uagfx::buffs
