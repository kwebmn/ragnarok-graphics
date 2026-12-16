#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "pad/core/proto/events.hpp"

namespace uapad {

struct Actor {
    uint32_t id = 0;
    uint16_t cls = 0;
    uint16_t hair = 0;
    uint16_t speed = 150;  // ms per cell
    Cell from;
    Cell to;
    uint32_t moveStartMs = 0;
    uint16_t opt1 = 0;  // its state as the server last showed it (the pad's own target mark aside)
    uint16_t opt2 = 0;
    uint32_t option = 0;
};

struct GroundItem {
    uint32_t id = 0;
    uint16_t item = 0;
    Cell pos;
};

// 3.0.11-beta.88 (the concept «Контроллер в интерфейсе uaRO», stage 4): the map's cells one walks on (the driver's,
// from the server's own .gat) - row by row from y 0 (south), 1 walked on; none known: every cell counts as walkable
struct GroundGrid {
    int w = 0, h = 0;
    std::vector<uint8_t> walk;
    bool known() const { return w > 0 && h > 0 && walk.size() == size_t(w) * size_t(h); }
    bool at(int x, int y) const {
        return x >= 0 && y >= 0 && x < w && y < h && walk[size_t(y) * size_t(w) + size_t(x)] != 0;
    }
};

constexpr int kHotkeySlots = 27;
// "F3" for the first row, "F3 of row 2" for the others (for the log).
inline std::string hotkeyName(int slot) {
    const std::string key = "F" + std::to_string(slot % 9 + 1);
    return slot < 9 ? key : key + " of row " + std::to_string(slot / 9 + 1);
}
constexpr int kClientBarSlots = kHotkeySlots;  // all three rows of F1-F9

// A hotkey slot as the client itself keeps it. The uaRO client never sends its bar (no 0x02b9 / 0x02ba),
// so the pad reads it from the client's memory.
struct ClientBarSlot {
    enum class Kind { Empty, Skill, Item };
    Kind kind = Kind::Empty;
    std::string name;        // Skill: the skill_db name ("AC_DOUBLE"); Item: the client's item name
    uint16_t level = 0;      // Skill: the level on the bar, 0 = as learned
    uint16_t itemIndex = 0;  // Item: inventory index of an identified item of that name, 0 = none left
};
inline bool operator==(const ClientBarSlot& a, const ClientBarSlot& b) {
    return a.kind == b.kind && a.name == b.name && a.level == b.level && a.itemIndex == b.itemIndex;
}

// What the client knows about the map, rebuilt from the map server's packets.
class WorldState {
public:
    void reset(uint32_t selfId);  // new map server connection
    void apply(const Event& ev, uint32_t nowMs);
    void setHotkey(int slot, const Hotkey& key);

    uint32_t selfId() const { return selfId_; }
    bool inGame() const { return inGame_; }
    Cell selfPos(uint32_t nowMs) const;
    uint16_t selfSpeed() const { return selfSpeed_; }  // 3.0.11-beta.102: ms a cell (0x00b0 SP_SPEED)
    bool selfMoving(uint32_t nowMs) const { return selfPos(nowMs) != selfTo_; }
    Cell selfDest() const { return selfTo_; }  // where the server is walking us (our cell when standing)
    bool sitting() const { return sitting_; }
    // Our last step on this map as a vector (destination - start), nothing before the first one.
    std::optional<Cell> lastMove() const { return lastMove_; }
    bool dead() const { return dead_; }
    // 3.0.27-beta.11 (RO Classic+ idea 10): `id` killed (0x0080 type 1) within kDiedMs - not just gone from sight
    static constexpr uint32_t kDiedMs = 3000;
    bool diedLately(uint32_t id, uint32_t nowMs) const;

    const std::unordered_map<uint32_t, Actor>& actors() const { return actors_; }
    std::optional<Cell> actorPos(uint32_t id, uint32_t nowMs) const;
    bool isMonster(const Actor& a) const;
    // 0.7: an NPC one can talk to - a sprite of the NPC range, not hidden; NPCs dressed as players come as 0x022a,
    // which the pad does not read, and those dressed as monsters look like monsters.
    bool isNpc(const Actor& a) const;
    std::optional<uint32_t> lastHitMs(uint32_t target) const;  // last time *we* hit `target`
    // 3.0.24-beta.115 (the 3D combat concept: «кто бьет»): the last time `id` hit or attacked *us* (an action of
    // 0x008a on us but sit, stand and pick up - a dodge counts; a skill of 0x01de/0x0114/0x0115 on us not ours)
    std::optional<uint32_t> hitMeMs(uint32_t id) const;
    // 3.0.27-beta.10 (#291, Tab's «not another player's monsters»): monster `id`'s last fight with another player -
    // the player hit it, or it hit or attacked the player (0x008a but sit, stand and pick up; 0x01de/0x0114/0x0115).
    // A player: an account's id (uAthena's START_ACCOUNT_NUM 2000000 to END_ACCOUNT_NUM 1000000000; its monsters,
    // pets, homunculi and NPCs from START_NPC_NUM 1100000000 on), not ours, not a monster or an NPC in sight
    struct Fight {
        uint32_t player = 0;
        uint32_t ms = 0;
    };
    std::optional<Fight> othersFight(uint32_t id) const;

    const std::unordered_map<uint32_t, GroundItem>& groundItems() const { return items_; }
    std::optional<InvEntry> findUsable(uint16_t itemId) const;
    std::optional<SkillInfo> skill(uint16_t id) const;
    std::optional<SkillInfo> skillByName(const std::string& name) const;
    const Hotkey& hotkey(int slot) const;
    // Why a slot from the client's bar could not be used (an unknown skill, no item left); empty otherwise.
    const std::string& hotkeyNote(int slot) const;
    void setClientBar(const std::array<ClientBarSlot, kClientBarSlots>& bar);
    // What each slot of the client's bar holds (skill or item name), empty when unknown: for the menu.
    std::array<std::string, kHotkeySlots> clientBarNames() const;
    // False until the server sends 0x02b9; uAthena only does with HOTKEY_SAVING enabled.
    bool hotkeysKnown() const { return hotkeysKnown_; }

private:
    static Cell interpolate(Cell from, Cell to, uint16_t speed, uint32_t startMs, uint32_t nowMs);
    void clearMap();

    uint32_t selfId_ = 0;
    bool inGame_ = false;
    Cell selfFrom_;
    Cell selfTo_;
    uint32_t selfMoveStartMs_ = 0;
    uint16_t selfSpeed_ = 150;  // ms per cell, from 0x00b0 SP_SPEED
    std::optional<Cell> lastMove_;
    bool sitting_ = false;
    bool dead_ = false;
    uint32_t ownPet_ = 0;
    std::unordered_map<uint32_t, Actor> actors_;
    std::unordered_map<uint32_t, uint32_t> lastHit_;
    std::unordered_map<uint32_t, uint32_t> lastHitMe_;  // 3.0.24-beta.115: hitMeMs
    std::unordered_map<uint32_t, Fight> othersFight_;   // 3.0.27-beta.10: othersFight
    std::unordered_map<uint32_t, uint32_t> died_;  // 3.0.27-beta.11: id -> when killed (kDiedMs kept)
    bool player(uint32_t id) const;                     // another player's id (othersFight)
    void noteFight(uint32_t src, uint32_t dst, uint32_t nowMs);
    std::unordered_map<uint32_t, GroundItem> items_;
    std::unordered_map<uint16_t, InvEntry> inventory_;  // by protocol index
    std::unordered_map<uint16_t, SkillInfo> skills_;
    std::array<Hotkey, kHotkeySlots> hotkeys_{};
    std::array<std::string, kHotkeySlots> hotkeyNotes_{};
    std::array<ClientBarSlot, kClientBarSlots> clientBar_{};
    bool hotkeysKnown_ = false;
};

}  // namespace uapad
