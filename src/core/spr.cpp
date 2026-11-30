#include "core/spr.hpp"

#include <algorithm>

namespace uagfx::spr {
namespace {

int rd16(const std::vector<uint8_t>& b, size_t at) { return int(b[at]) | (int(b[at + 1]) << 8); }

}  // namespace

std::vector<Image> decode(const std::vector<uint8_t>& file, std::string& error) {
    constexpr size_t kPalette = 1024;
    if (file.size() < 6 || file[0] != 'S' || file[1] != 'P') {
        error = "not a sprite (no «SP»)";
        return {};
    }
    const int version = int(file[3]) * 10 + int(file[2]);  // 2.1 -> 21
    if (version < 11) {
        error = "version " + std::to_string(file[3]) + "." + std::to_string(file[2]) + " has no palette";
        return {};
    }
    if (file.size() < (version >= 20 ? 8u : 6u) + kPalette) {
        error = "cut short before its palette";
        return {};
    }
    const size_t end = file.size() - kPalette;  // the images' data ends where the palette begins
    const int count = rd16(file, 4);
    size_t at = version >= 20 ? 8 : 6;
    std::vector<Image> out;
    out.reserve(size_t(count));
    for (int n = 0; n < count; ++n) {
        if (at + 4 > end) {
            error = "image " + std::to_string(n) + " cut short";
            return {};
        }
        Image im;
        im.width = rd16(file, at);
        im.height = rd16(file, at + 2);
        at += 4;
        const size_t pixels = size_t(im.width) * size_t(im.height);
        std::vector<uint8_t> index;
        index.reserve(pixels);
        if (version >= 21) {
            if (at + 2 > end) {
                error = "image " + std::to_string(n) + " cut short";
                return {};
            }
            const size_t size = size_t(rd16(file, at));
            at += 2;
            if (at + size > end) {
                error = "image " + std::to_string(n) + " cut short";
                return {};
            }
            for (size_t i = at; i < at + size && index.size() < pixels; ++i) {
                if (file[i] != 0) {
                    index.push_back(file[i]);
                    continue;
                }
                const size_t run = i + 1 < at + size ? std::max<size_t>(1, file[++i]) : 1;
                index.insert(index.end(), std::min(run, pixels - index.size()), uint8_t(0));
            }
            at += size;
        } else {
            if (at + pixels > end) {
                error = "image " + std::to_string(n) + " cut short";
                return {};
            }
            index.assign(file.begin() + long(at), file.begin() + long(at + pixels));
            at += pixels;
        }
        index.resize(pixels, 0);
        im.rgba.resize(pixels * 4, 0);
        for (size_t i = 0; i < pixels; ++i) {
            const uint8_t k = index[i];
            if (k == 0) continue;
            const size_t p = end + size_t(k) * 4;
            im.rgba[i * 4] = file[p];
            im.rgba[i * 4 + 1] = file[p + 1];
            im.rgba[i * 4 + 2] = file[p + 2];
            im.rgba[i * 4 + 3] = 255;
        }
        out.push_back(std::move(im));
    }
    return out;
}

}  // namespace uagfx::spr
