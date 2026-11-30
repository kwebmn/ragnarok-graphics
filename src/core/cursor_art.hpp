#pragma once
#include <cstdint>

#include "core/config.hpp"
#include "core/spr.hpp"
#include "core/window_panel.hpp"

namespace uagfx::cursorart {

// 3.0.11-beta.198 (the tester: «курсор миші стандартний не дуже підходить в загальний стиль»; the owner: «да, сделай
// возможность курсор менять»): the cursor in the interface's style, [interface] cursor - drawn in place of the game's
// (win/cursor_look), a shape for each of its actions: smooth shapes in a 24-unit box, their edge 1.4 units, a soft
// shadow under them; «Темний» dark glass in the interface's gold, «Світлий» white in a dark edge. No Windows here.
// 3.0.19-beta.10: TargetHot - the 3D view's crosshair over a monster (red, a little bolder)
enum class Shape : uint8_t { Arrow, Hand, Grab, Talk, Attack, Rotate, Door, Invalid, Target, TargetHot, kCount };
// The game's cursor actions (data\sprite\cursors.act; the mode's + 0x38, FUN_004f5a50 sets it) as the shapes: 0 the
// arrow, 1 talk, 2 a window's button, 3 a gem falling onto the arrow, 4 the camera turned, 5 and 6 attack, 7 and 12 a
// warp, 8 not there, 9 pick up, 10 and 11 a target, 13 the arrow
Shape shapeOf(int action);
// 3.0.19-beta.10: the 3D view's crosshair (win/view3d holds the game's cursor at the screen's middle) by the game's own
// action there: attack -> the red target; talk, a window's button, a warp, not there, pick up -> the game's shapes;
// the rest (the arrow, the gem, the camera turned, a target) -> the target
Shape lookShapeOf(int action);
struct Art {
    panel::Picture picture;    // premultiplied
    float hotX = 0, hotY = 0;  // the game's cursor's point in the picture
};
// The shape in the look, its 24-unit box `size` pixels wide; the game's look: nothing
Art make(Shape shape, CursorLook look, float size);

// 3.0.24-beta.116 (the 3D combat concept https://uaro.kiev.ua/docs/combat-3d/, the owner: «уголки или кольцо… выбор в
// настройках», «прицел ... стилизовать под игру»): the 3D view's crosshair in the game's cursors' style, a square 48
// game cursor pixels wide (`px` screen pixels each) with the crosshair's point in the middle. Corners: four corners
// (6 long, at 12 idle / 9 aimed / 8 locked from the middle) in the cursors' dark rim; Ring: a round ring (radius 11 /
// 9 / 8) - the locked one's with four gems (cursors.spr frame 6) pointing in at 45 degrees. Both about the game's dot
// (frame 18) tinted as the cursors are: its pale parts toward the colour, the rest the rim. Pale idle, warm a monster
// aimed, red the locked one aimed.
enum class Hold : uint8_t { Idle, Aimed, Locked };
panel::Picture crosshair(CrosshairStyle style, Hold hold, const spr::Image& dot, const spr::Image& gem, int px);
// A picture of the game's tinted as the crosshair of `hold` is (the lock's marks: Locked, red)
panel::Picture tinted(const spr::Image& im, Hold hold);
// 3.0.24-beta.117 (the 3D combat concept: the locked one off the screen): an arrow pointing up, red in the cursors'
// dark rim, 14 x 14 cursor pixels of `px` screen pixels (turned to its way by the screen's document)
panel::Picture edgeArrow(int px);

}  // namespace uagfx::cursorart
