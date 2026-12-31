#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// 3.0.29-beta.56 (the audit 31.12, task 16): the character's skills as the game's session keeps them - those the
// server sent - and the levels they are used at. One reader for «Навички», the hotbar, the cards and the watches: each
// walked the list by itself. On the game's thread alone.
namespace uagfx::win::gameskill {

struct Skill {
    int id = 0, type = 0, level = 0;
    int sp = 0;  // of that level
    int range = 0;
    bool up = false;  // the server lets a point raise it
    std::string aegis;
    // Its record and its name's letters in the game's memory: what the game's own messages take, asked for right
    // before one - the list is made anew with each job
    uint32_t at = 0, nameAt = 0;
};
std::vector<Skill> all();
std::optional<Skill> find(int id);
int level(int id);  // the learned one; 0: not learned, or not sent
int points();       // the free ones

int useLevel(int id, int learned);  // the player's choice of it, never above the learned one
bool setUseLevel(int id, int level);

}  // namespace uagfx::win::gameskill
