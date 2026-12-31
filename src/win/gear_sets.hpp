#pragma once
#include <string>

#include "core/equip_sets.hpp"

// 3.0.18-beta.154 (the later clients' Equip Switch), .219, .220 (the owner: «сделай явно чтобы было понятно»): the
// three sets of gear of the character that plays (core/equip_sets), each kept in its file, put on thing by thing by
// the server's answers, what came of it told. «Спорядження»'s rows and - 3.0.27-beta.15 (RO Classic+ idea 12: «кнопка
// комплекта экипировки на панели») - the hotbar's chips are both of these. On the game's thread.
namespace uagfx::win::gearsets {

// Each frame, windows or none. `seen`: «Спорядження» is on the screen and shows the note; else it goes to the chat
void frame(unsigned codePage, bool seen);

void put(int set);
void keep(int set);  // what is worn, into it
void clear(int set);
void click(int set, bool keep);  // the hotbar's chip: a kept one put on, an empty one keeps; `keep` - its right button
int look(int set);               // core/hotbar_panel SetLook: 0 nothing kept, 1 kept, 2 all of it worn now

const equipsets::Set& set(int set);
std::string words(const equipsets::Thing& t);  // «+7 Jur»
const std::string& note();                     // what came of the last press, for a while

}  // namespace uagfx::win::gearsets
