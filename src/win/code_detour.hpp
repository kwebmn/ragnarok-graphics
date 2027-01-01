#pragma once
#include <cstddef>
#include <cstdint>

namespace uagfx::win::codedetour {

// A function of uaRO.exe sent to ours: its first instructions (exactly `code`, else nothing is touched) copied to a
// block that goes on to the rest, a jump to `ours` in their place. The copy's address (call it for the game's own
// work), 0 when the bytes are not this build's. 3.0.11-beta.151 in win/msg_box; shared since 3.0.11-beta.172.
uintptr_t detour(uint32_t at, const uint8_t* code, size_t size, const void* ours);

// A call of `to` in place of the instructions at `at` (exactly `code`, five bytes at least; else nothing is touched):
// `to` does their work and returns
bool callInstead(uint32_t at, const uint8_t* code, size_t size, const void* to);

// The game's code at `at` is exactly `code` (sixteen bytes at most)
bool holds(uint32_t at, const uint8_t* code, size_t size);

// The call at `call` (its E8 and four bytes) sent to `to` (win/buff_column, win/world_mouse); with `was`, only where
// it calls that
bool redirect(uint32_t call, const void* to);
bool redirect(uint32_t call, uint32_t was, const void* to);

}  // namespace uagfx::win::codedetour
