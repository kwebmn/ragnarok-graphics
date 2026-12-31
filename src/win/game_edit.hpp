#pragma once
#include <cstdint>
#include <string>

#include "core/game_field.hpp"

// 3.0.27-beta.84 (F202): the game's one-line field under a card of ours - its words, its caret, what is chosen in it.
// (The class's table 0x696394: +0x84 the words, +0x88 how many bytes, +0x4C the caret, +0x48 the other end of what is
// chosen; the field that has the keys keeps all of it in the game's one input 0x74AEA0, GetText 0x443300 brings it from
// there first. A click gives a field the keys - SetFocus 0x4CE510, its +0x60 - and chooses its words whole.) Each card
// had a copy of the reading, 63 to 127 bytes of it at most, and drew the caret at the words' end.
namespace uagfx::win::gameedit {

std::string raw(uint32_t edit);                           // its words as the game keeps them (its code page)
gamefield::Field read(uint32_t edit, unsigned codePage);  // as a card shows them
gamefield::Field hidden(uint32_t edit, const char* star = "*");  // a password's: a star a letter
void set(uint32_t edit, const std::string& text);  // other words put in (its code page), as its own class does it
bool known(uint32_t edit);  // ... that class one of core/game_edit's, not a field moved in another build

// The caret in a card's model: «caret» (its blink), «caret_at» and «caret_from» for <ua-field>'s caret and anchor
template <class Model>
void bind(Model& m, gamefield::Caret& c) {
    m.Bind("caret", &c.on), m.Bind("caret_at", &c.at), m.Bind("caret_from", &c.anchor);
}
template <class Doc>
void dirty(Doc& d) {
    d.dirty("caret"), d.dirty("caret_at"), d.dirty("caret_from");
}

}  // namespace uagfx::win::gameedit
