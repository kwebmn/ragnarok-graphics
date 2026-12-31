#pragma once
#include <cstdint>
#include <string>

namespace uagfx::macrocard {

// 3.0.11-beta.169 (task 8 of the remaining windows: the chat's macros, Alt+M): the game's macro window (UI window
// 0x56, FUN_004534c0 / its create FUN_00452ec0) as a card in style A: ten rows «Alt+1» ... «Alt+0», each the game's
// own field (typed as before - a click gives it the keys; its words and caret shown as it has them), kept by the
// window's own Enter (its message 0 writes them), ✕ its close (6 / 0x87). The parts that need no Windows; the window
// win/macro_card.
constexpr int kFields = 10, kSaveMsg = 0, kCloseButton = 0x87;
constexpr uint32_t kFirstField = 0x64;  // the window's first field (4 apart)
std::string keyName(int i);             // «Alt+1» ... «Alt+9», «Alt+0»

}  // namespace uagfx::macrocard
