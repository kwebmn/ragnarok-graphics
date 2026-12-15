#pragma once
#include <cstdint>

#include "core/window_panel.hpp"

// 3.0.11-beta.26: the interface concept's line icons (its style A mock-ups' own drawings, tools/ui_icons.py) - drawn
// as lines at any size, sharp at every interface scale.
namespace uagfx::uiicons {

enum class Icon : uint8_t {
    Search, Monster, Item, Location, Quest, Npc, Mvp, Pet, Craft, World, Tables, Back, External, Route,
    Dungeon, Minus, Plus, Expand, Warn,  // 3.0.11-beta.29: the world map's
    Home,                                // 3.0.11-beta.30: the first screen
    Stats, Equip, Bag, Skill, Friends, Gear,  // 3.0.11-beta.36: the character block's buttons
    Edit, Done,                               // 3.0.11-beta.40: the hotbar's
    Down,                                     // 3.0.11-beta.41: the chat's channel
    Blocked,                                  // 3.0.11-beta.45: the hotbar's «не тут»
    PadCross, PadCircle, PadSquare, PadTriangle,  // 3.0.11-beta.86: the controller's (core/pad_glyphs)
    PadUp, PadRight, PadDown, PadLeft,
    Gamepad,  // 3.0.11-beta.90: the windows' tile's «Контролер»
    Battle,   // 3.0.11-beta.147: the hotbar's battle mode button
    ViewBehind, ViewEyes,  // 3.0.21-beta.12: the 3D view's looks on the character block - a camera, an eye
    Star,                  // 3.0.24-beta.20: the items' «обране» (a drawn star, no letter the font lacks)
    Again,                 // 3.0.24-beta.26: «Полювання»'s «begin anew» (no ↺ in the font)
    Grid, Card, Box,       // 3.0.24-beta.50: «Речі»'s tabs (all, cards, misc)
    Mic,                   // 3.0.26-beta.14: the chat's microphone
    Talk, PersonAdd,       // 3.0.27-beta.3: «Гільдія»'s member card (a speech bubble, a person and a plus)
    kCount
};

// The icon over a picture (inside its clip): its 24 x 24 drawing `size` pixels wide with its top left at (x, y), its
// lines `stroke` of the 24 wide (the concept's 2; 2.2 the search's, 2.4 «back»), `rgb` at `a`
void draw(panel::Picture& p, Icon icon, float x, float y, float size, uint32_t rgb, float a = 1.0f,
          float stroke = 2.0f);

}  // namespace uagfx::uiicons
