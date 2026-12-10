#pragma once
#include <cstdint>

// 3.0.25-beta.18 (R-U5M8GQ: a newbie given 1 000 000 zeny got «1 або 10» - the trade window's zeny field never took
// the words typed in «Обмін»: its class's SetText was looked for as the name field's): uaRO.exe's edit fields set
// their words by their own class's SetText (the vtable + kSetTextSlot) - the chat's words' field (class 0x696438) and
// the trade window's zeny field (0x6961A4) by 0x4431C0, the chat's name field (0x696394) by 0x446210. No Windows here.
namespace uagfx::gameedit {

constexpr uint32_t kSetTextSlot = 0x98, kSetTextWords = 0x4431C0, kSetTextName = 0x446210;

// The SetText to call for a field whose vtable holds `slot` at kSetTextSlot; 0 for any other - not a field known
uint32_t setTextFor(uint32_t slot);

}  // namespace uagfx::gameedit
