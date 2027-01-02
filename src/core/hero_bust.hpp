#pragma once
#include <functional>
#include <vector>

#include "core/circle_draw.hpp"
#include "core/sprite_file.hpp"

namespace uagfx::herobust {

// 3.0.29-beta.90: the character as its circle shows it (core/circle_draw) - to the chest, its own hair and headgear on
// it, from the game's sprites: standing and looking here and there, on its guard, struck, casting. Its head stays in
// the circle's middle: in the frames of a blow and a spell the game moves it up to 25 pixels aside - a third of that is
// let through, two units at most. Made once, off the frame: cut from frames four times the game's size (the AI pack's,
// or the game's own pixels grown smooth), for the circle's own size dot for dot

constexpr int kTimes = 4;  // the frames' pixels to a game's one

// One of its sprites: `bigger` a palette picture's frame kTimes its size
struct Piece {
    const spritefile::Sprite* sprite = nullptr;
    const spritefile::Act* act = nullptr;
    std::function<const spritefile::Image*(int)> bigger{};
};
struct Figure {
    Piece body, head, low, middle, top;
    const spritefile::Imf* layers = nullptr;  // whether the body is drawn over the head, by frames
};
// The actions it is shown in, its face to us: standing, on its guard, struck, casting
constexpr size_t kActions[4] = {0, 32, 48, 96};
// The palette pictures a sprite of it draws in them
std::vector<int> usedOf(const spritefile::Sprite& sprite, const spritefile::Act& act);

struct Cell {
    spritefile::Image im;        // straight alpha, kTimes the game's size
    std::vector<uint8_t> head;   // of each of its pixels: how much of it is the head and its headgear, 0..255
    int left = 0, top = 0;       // its corner from the head's middle, in its pixels
    float dx = 0, dy = 0;        // how far the head went in this frame, in game pixels
};
struct Bust {
    std::vector<Cell> cells;
    herocircle::Counts counts;  // the grey one of them is made with the circle's
    float left = 0, right = 0, high = 0;  // the widest of its hats in all of them, from the head's middle, game pixels
};
bool cut(const Figure& figure, Bust& out);  // false: no head to be had

// ... in the circle of this look, `hat`: its headgear over the rim (never its body, a mount's head or wing);
// premultiplied
herocircle::Figures stand(const Bust& bust, CircleLook look, bool hat, float unit);
// A class' portrait (premultiplied, square) in the circle's hole instead
herocircle::Figures portrait(const panel::Picture& art, CircleLook look, float unit);

}  // namespace uagfx::herobust
