#include "core/game_edit.hpp"

namespace uagfx::gameedit {

uint32_t setTextFor(uint32_t slot) { return slot == kSetTextWords || slot == kSetTextName ? slot : 0; }

}  // namespace uagfx::gameedit
