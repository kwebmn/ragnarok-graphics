#pragma once
#include "core/frame.hpp"

// 3.0.27-beta.73 (F175: on a HD Graphics 6000 the interface cost three times the world drawn at half the size): how
// much of the picture a draw's triangles cover - the log tells how many times over the interface covers it
namespace uagfx::covered {

// The pixels of a `width` x `height` picture under the draw's triangles, a pixel of two of them twice
double pixels(const FrameRecord& r, const DrawCmd& d, int width, int height);

}  // namespace uagfx::covered
