#pragma once
#include <windows.h>

#include <vector>

#include "pad/core/config/config.hpp"

// What the pad does to the game's window and the Windows cursor around it.
namespace uapad::gamewindow {

// Shows the normal cursors over the title bar and the borders: the client hides the cursor on every
// WM_SETCURSOR, outside its client area too. Takes over the window procedure once per window.
void subclass(HWND game);
// On: no title bar and borders, the picture where `where` says (the old style and place are remembered).
// Off: the old style and place back. Windowed only; false when nothing could be done now.
bool setBorderless(HWND game, bool on, const WindowPlacement& where);
// Keeps the Windows cursor inside the game's client area while `on` (set again when the system drops it).
void lockCursor(HWND game, bool on);
// The Windows cursor is over the game's client area and no other program's window is on top of it there.
bool cursorOverGame(HWND game, POINT screen);
// 3.0.3-beta.8: the driver's panel of the game windows in the game's picture - its rectangle in the game window's
// client pixels (Windows' size of them), whose clicks are not the game's; all: none of them is (the panel dragged);
// nullptr: no panel. On the game's thread, as the gate. 3.0.9-beta.4: the answer card's too, each its own;
// 3.0.11-beta.1: the new minimap's (prototype). 3.0.11-beta.24: `game` - the window the rectangle is in
// 3.0.11-beta.7: «Довідник»; 3.0.11-beta.31: the new minimap's big map
// 3.0.11-beta.35: the buffs' column; 3.0.11-beta.36: the character block; 3.0.11-beta.38: the target's card;
// 3.0.11-beta.39: the party's panel; 3.0.11-beta.63: the buffs' further columns; 3.0.11-beta.70: the tracker
enum class Blocker { Panel, Card, Minimap, Reference, BigMap, Buffs, Character, Target, Party, Hotbar, Chat, Items,
                     Stats, BuffsLines, Tracker, HudEdit, PadTiles, PadAssign, Skills, Equip, Npc, Shop,
                     Storage, Trade, Menu,  // 3.0.11-beta.115, 3.0.11-beta.116, 3.0.11-beta.140
                     ItemCard, SkillCard,  // 3.0.11-beta.149
                     Ask,  // 3.0.11-beta.150
                     Message, Login,  // 3.0.11-beta.151
                     CharSelect,  // 3.0.11-beta.152
                     CharMake,  // 3.0.11-beta.153
                     Cart,  // 3.0.11-beta.154
                     Vending,  // 3.0.11-beta.156
                     Pick,  // 3.0.11-beta.157
                     PartySetup,  // 3.0.11-beta.158
                     Pet,  // 3.0.11-beta.159
                     Homun,  // 3.0.11-beta.160
                     Merc,  // 3.0.11-beta.161
                     Options,  // 3.0.11-beta.162
                     Social,  // 3.0.11-beta.163
                     Servers,  // 3.0.11-beta.164
                     Guild,  // 3.0.11-beta.165
                     MyShop,  // 3.0.11-beta.166
                     WhisperSetup,  // 3.0.11-beta.168
                     Macros,  // 3.0.11-beta.169
                     LoginBar,  // 3.0.11-beta.174
                     ShelfToast,  // 3.0.11-beta.175
                     Tip,  // 3.0.11-beta.204
                     Emotes,  // 3.0.11-beta.205
                     Commands,  // 3.0.11-beta.206
                     ChatRoom,  // 3.0.11-beta.207
                     Room,  // 3.0.11-beta.208
                     Popup,  // 3.0.11-beta.211
                     Whispers,  // 3.0.11-beta.212
                     MercBlock,  // 3.0.11-beta.216
                     Hunt,  // 3.0.11-beta.278
                     Mvp,  // 3.0.11-beta.280
                     VendSetup,  // 3.0.16-beta.33
                     Recap,  // 3.0.18-beta.120: «Що мене вбило» on its own (win/recap_window)
                     SlotCard,  // 3.0.18-beta.139: a slot's card in its own window (win/info_card)
                     Collection,  // 3.0.25-beta.22: «Колекція» (win/collection_window)
                     PartyFrames,  // 3.0.27-beta.13: the party members' own frames (win/party_frames)
                     Hotbar2, Hotbar3, HotbarOwn,  // 3.0.27-beta.15 (idea 12): the more skill bars (win/hotbar)
                     Uaui };  // 3.0.18-beta.10: uaUI's windows (win/uaui)
// 3.0.11-beta.33: their number (win/world_mouse names each)
constexpr int kBlockerCount = int(Blocker::Uaui) + 1;
void setBlocked(Blocker who, HWND game, const RECT* rect, bool all);
// 3.0.11-beta.77: a part's rectangle as it set it (the client's pixels) - false while it has none
bool blockerRect(Blocker who, RECT& out);
// 3.0.11-beta.24: the part the game's own cursor is over (x, y of the game's width x height picture), -1 for none:
// the world under it is not the cursor's then (win/world_mouse). On the game's thread.
int blockedUnder(int x, int y, int width, int height);
// 3.0.11-beta.108: the driver's windows over each other - the parts looked at first by blockedUnder and the press
// gate, the window stack's top first (win/window_stack, each frame)
void setOrder(const std::vector<Blocker>& topFirst);
// 3.0.11-beta.33: a press one of the driver's parts took in the game window's messages (bit i: the device's button
// i) - not the game's until it is let go, though the part be gone before the game's next mouse poll (its ✕); taken
// by that poll. On the game's thread.
void claimPress(uint8_t buttons);
uint8_t takeClaimed();
// Presses or lets go F1-F9 (1-9) as if on the keyboard: the client gets it like any key press.
void sendFKey(int key, bool down);
// Lets the cursor go if we confined it (the client is closing).
void releaseCursor();

}  // namespace uapad::gamewindow
