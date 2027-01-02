#pragma once
#include <string>

#include "core/window_panel.hpp"

namespace uagfx::win::headpicture {

// 3.0.11-beta.80 (the owner: «иконки можно сделать как лица персонажей?»): a character's head as the character
// block's portrait has it (3.0.11-beta.36) - the head sprite of its sex and hair style (the session's tables of their
// folders, names and endings; else the game's plain "%d_남"), its first frame (standing, facing down) in its hair
// colour's palette (data\palette\머리\머리<name>_<colour>.pal), fitted into `side`, premultiplied. `from`: what it was
// made of, or why not (for the log). False: no such sprite in the game's files.
bool make(int sex, int head, int colour, int side, panel::Picture& out, std::string* from = nullptr);
// 3.0.18-beta.111: the head's .spr (in its hair colour's palette) and .act as make() reads them; `from` what it read
bool headFiles(int sex, int head, int colour, std::string& spr, std::string& act, std::string* from = nullptr);
// 3.0.29-beta.90: ... their names - the sprite's without its ending, its hair colour's palette ("" the sprite's own) -
// for a thread that reads them itself
struct Names {
    std::string base, palette;
};
Names namesOf(int sex, int head, int colour);
// A file of the game's (as it finds it: its archives, the updates, its folder)
bool readFile(const std::string& entry, std::string& out);
// 3.0.11-beta.196 (the tester: «треба додати портрет кафри якийсь як іконку»): an NPC's face - its sprite's
// (data\sprite\npc\<sprite>) first frame, the square at its top (spritefile::topSquare), fitted into `side`
bool npcFace(const std::string& sprite, int side, panel::Picture& out, std::string* from = nullptr);

}  // namespace uagfx::win::headpicture
