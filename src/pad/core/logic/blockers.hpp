#pragma once

#include "pad/core/logic/mouse_gate.hpp"

namespace uapad {

// The driver's parts in the game's picture that take its mouse, each with a blocked rectangle of its own
// (pad/win/game_window setBlocked). 3.0.27-beta.86: out of game_window.hpp - the tests know them too.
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
                     NextStep, NextStepAsk,  // 3.0.27-beta.89: «Что дальше», its card and its window
                     Quests,  // 3.0.27-beta.92: «Квесты» (win/quests_window)
                     Uaui };  // 3.0.18-beta.10: uaUI's windows (win/uaui)
// 3.0.11-beta.33: their number (win/world_mouse names each)
constexpr int kBlockerCount = int(Blocker::Uaui) + 1;

// 3.0.27-beta.86 (F211): one of the panels «Розміщення інтерфейсу» moves - a press held on it drags it, and all the
// rest lies over it. HudEdit is the arranging itself, Uaui whichever document is under the pointer (its window or
// its panel tells its own rectangle besides): neither is anything over a panel.
bool isPanel(Blocker b);
// Something lies over the panels at (x, y) of the client's area: a press there is its own - its head, its corner, its
// scroll bar pulled -, never the drag of the panel under it. `parts` in Blocker's order.
bool overPanels(const Blocked* parts, int count, int x, int y);

}  // namespace uapad
