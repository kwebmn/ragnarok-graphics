#pragma once
#include <cstdint>
#include <vector>

#include "core/frame.hpp"

// 3.0.27-beta.73 (F176; core/heap_rooms): a texture made where another's texels lay begins with them, not with zeros as
// one with memory of its own does. Which of them a record does not write whole - every level - before it draws with
// them: the renderer clears those before the record plays
namespace uagfx::firstuse {

struct Made {
    uint32_t id = 0;
    int width = 0, height = 0, levels = 1;
};

std::vector<uint32_t> toClear(const std::vector<Made>& made, const FrameRecord& record);  // in the order of `made`

}  // namespace uagfx::firstuse
