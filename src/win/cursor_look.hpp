#pragma once
#include <windows.h>

#include "core/config_choices.hpp"
#include "core/frame.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::cursorlook {

// 3.0.11-beta.198 (the tester: «курсор миші стандартний не дуже підходить в загальний стиль»; the owner: «да, сделай
// возможность курсор менять»): [interface] cursor - the game's cursor (its faces of the colour kCursorColour at its
// point: FUN_004f60e0) out of the frame, the interface's (core/cursor_art) drawn at its point last, over everything,
// the shape of the game's cursor action now (the mode's + 0x38); none where the game drew none (a map loading, the
// controller playing). On the game's thread.
// 3.0.28-beta.23 (the owner: «есть впечатление, что кастомные курсоры работают быстрее»): now ([interface] cursor_now)
// - either cursor drawn where the mouse is as the picture goes to the card, not where the game read it as its frame
// began (the interface's: where it was a whole frame before that)
void frame(CursorLook look, double k, bool now);
void draw(FrameRecord& record, gpu::Renderer& renderer);

}  // namespace uagfx::win::cursorlook
