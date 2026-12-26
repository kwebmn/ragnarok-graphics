#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>

// 3.0.27-beta.76 (F181; the owner's PC: 130-190 ms at every way out of a map, more than half of the time from its last
// picture to the next one's loading picture): uaRO.exe writes the level chosen for each skill, 1075 of them, into the
// registry whenever its game mode ends, changed or not, and reads them back only as a character enters. On the way to
// another map only those the registry does not hold already are written now, as far as this process read or wrote them;
// when the game mode ends for good all of them, as ever: the names have the character's slot in them, not the character
// - another window of the game may have written its own under them
namespace uagfx::skillsaves {

class Levels {
public:
    void holds(const std::string& name, uint32_t level) { held_[name] = level; }  // read there, or written
    void lost(const std::string& name) { held_.erase(name); }                     // none there, or not written
    bool held(const std::string& name, uint32_t level) const {
        const auto it = held_.find(name);
        return it != held_.end() && it->second == level;
    }
    void clear() { held_.clear(); }  // a character enters: all of its slot's are read anew

private:
    std::unordered_map<std::string, uint32_t> held_;
};

// The game mode ends: is another map what comes? `loop`, `next`: the mode manager's going on and the kind of its next
// mode (1: the game); `closed`: the game's window is
inline bool toAnotherMap(uint32_t loop, uint32_t next, uint32_t closed) {
    return loop != 0 && next == 1 && closed == 0;
}

}  // namespace uagfx::skillsaves
