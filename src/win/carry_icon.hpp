#pragma once
#include <cstdint>

#include "core/window_panel.hpp"

namespace uagfx {
class FrameRecord;
namespace gpu { class Renderer; }
}  // namespace uagfx

namespace uagfx::win::carryicon {

// 3.0.18-beta.91 (the owner: «тащу итем ... внутри окна вещи вещь мышкой не тянется с курсором, но когда вывожу мышку
// за окно то вещь под курсором»): a dragged thing's icon is drawn over all the windows - the window drew it with the
// stack, under uaUI's layer of the windows drawn after it. Put from a window's draw (its picture and texture kept by
// the window), drawn once after the windows' layers, just before the cursor.
void put(panel::Picture& pic, uint32_t& texture, int& texW, int& texH, bool& upload, int x, int y, float k);
void draw(FrameRecord& record, gpu::Renderer& renderer);

// 3.0.29-beta.52: a window's own thing under the game's cursor while it is dragged - its icon as its list has it
class Carried {
public:
    void show(const panel::Picture* icon, int cursorX, int cursorY, float k);  // none: nothing carried this frame

private:
    const panel::Picture* of_ = nullptr;
    panel::Picture picture_;  // kept: drawn after the windows' frame, its texture its own
    uint32_t texture_ = 0;
    int texW_ = 0, texH_ = 0;
    bool upload_ = false;
};

}  // namespace uagfx::win::carryicon
