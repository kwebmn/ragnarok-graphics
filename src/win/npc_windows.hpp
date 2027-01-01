#pragma once
#include <cstdint>

#include "win/game_wnd.hpp"

// uaRO.exe's windows of an NPC's talk: its words (UI window 0x10) - the button Enter presses, whose talk its buttons
// answer, and whether the next words begin a new page (set as «Next» is pressed: its SendMsg, 0x1A); its menu (0x11);
// a number (0x38) and a line of text (0x64) to type
namespace uagfx::win::npcwindows {

constexpr gamewnd::Known kSay{gamewnd::kManager + 0xA4, 0x698CF0, 0x476EE0},
    kMenu{gamewnd::kManager + 0xA8, 0x699080, 0x47B530}, kNumber{gamewnd::kManager + 0x160, 0x6989F8, 0x4759E0},
    kLine{gamewnd::kManager + 0x164, 0x698A90, 0x475DB0};
constexpr uint32_t kDefaultButton = 0x58, kSayNpc = 0x80, kNewPage = 0x88;
constexpr int kBtnNext = 0x98, kBtnClose = 0x87;

}  // namespace uagfx::win::npcwindows
