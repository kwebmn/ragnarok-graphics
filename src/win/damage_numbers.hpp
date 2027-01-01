#pragma once
#include <cstdint>

#include "core/config_choices.hpp"

namespace uagfx::win::dmgnumwin {

// 3.0.27-beta.12 (RO Classic+ idea 15, core/damage_numbers): the damage numbers' own ways through the game's own
// digits. uaRO.exe's FUN_00557EB0 (an actor's number) and FUN_006510B0 (a number object's frame, class 0x69FD90)
// detoured at the driver's load - the game's own work first, ours after it; nothing when their bytes are another
// build's.
void install();
// Every frame on the game's thread (win/context): the switches the detours read - [interface] short_numbers,
// number_motion; [interface] miss_hidden into the game's own /miss flag (0x772D40): 0 while on, 1 at its turning off
void frame(bool shortNumbers, bool missHidden, NumberMotion motion);
// The game's 이팩트\숫자.spr and .act as its GetData reads them (win/updates_hook): the K's frame and motion added -
// whatever the switch (the game reads them once; nothing shows it but a short number). `data` itself when it is
// another file, not the format known or another build; else a copy as the game's own makes it, `data` freed.
void* withLetter(const char* name, void* data, uint32_t* size);

}  // namespace uagfx::win::dmgnumwin
