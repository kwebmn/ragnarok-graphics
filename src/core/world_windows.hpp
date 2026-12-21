#pragma once
#include <cstdint>

namespace uagfx::worldwindows {

// 3.0.11-beta.191 (R-FG9GCX), 3.0.11-beta.195 (the tester: a skill's shout over a monk's head over «Навички»):
// uaRO.exe's windows of the world, not of the interface - each put at its list's front for a character on the map
// (FUN_004cca30: drawn first): its HP/SP gauge (60 x 9, class 0x696D4C), its other gauge (60 x 5, 0x696CB4), its
// cast's (60 x 6, 0x696C18; the actor's message 0x52), the words over its head (the chat and a skill's shout, the
// actor's message 7; the hovered one's name, the game mode's + 0x2E4: 0x696068), its chat room's sign ("%s (%d/%d)",
// message 0x20: 0x6966A4) and its shop's (message 0x37: 0x69673C). Drawn under the driver's windows, as the world is.
bool worldWindow(uint32_t vtable);
// 3.0.24-beta.153 (R-G24V3K): a world window, but not the game mode's own tooltip - `modeTip` the balloon at the mode's
// + 0x1C (0: none), made by CMode 0x4F5880 for a hover over the game's windows (the old inventory's item names): of the
// words' class, yet the interface's - drawn in the game's order, over the window it tells about
bool worldWindowOf(uint32_t vtable, uint32_t window, uint32_t modeTip);
// 3.0.27-beta.43: the NPC's picture (a script's cutin), the windows' manager's + 0x198 (made by FUN_004ab7e0)
constexpr uint32_t kNpcPicture = 0x69B048, kNpcPictureAt = 0x198;
// A window of the game's never moved off the driver's panels as it opens (win/windows_draw keepGameWindowsApart): the
// world's, and the NPC's picture - drawn to stand on the screen's bottom edge, at the left, in the middle or at the
// right, as its script says
bool staysPut(uint32_t vtable);

}  // namespace uagfx::worldwindows
