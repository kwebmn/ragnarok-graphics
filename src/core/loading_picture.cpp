#include "core/loading_picture.hpp"

#include <climits>

#include "stb_image.h"

namespace uagfx::loadingpicture {

int next(int count, int shown, bool random, uint32_t dice) {
    if (count <= 0) return kDefault;
    if (random) return int(dice % uint32_t(count));
    return shown < count ? shown : kDefault;
}

void Texels::Free::operator()(uint32_t* p) const { stbi_image_free(p); }

bool unpack(const uint8_t* jpg, size_t size, Texels& out) {
    out = Texels{};
    if (!jpg || !size || size > size_t(INT_MAX)) return false;
    int width = 0, height = 0, channels = 0;
    unsigned char* rgba = stbi_load_from_memory(jpg, int(size), &width, &height, &channels, 4);
    if (!rgba) return false;
    out.argb.reset(reinterpret_cast<uint32_t*>(rgba));  // its texels made ours in place
    out.width = width;
    out.height = height;
    uint32_t* texel = out.argb.get();
    for (size_t left = size_t(width) * size_t(height); left; --left, ++texel) {
        const uint32_t c = *texel, r = c & 255u, g = c >> 8 & 255u, b = c >> 16 & 255u;  // (little-endian: R first)
        *texel = r >= 254 && b >= 254 && g <= 3 ? 0x000A0A0Au : 0xFF000000u | r << 16 | g << 8 | b;
    }
    return true;
}

}  // namespace uagfx::loadingpicture
