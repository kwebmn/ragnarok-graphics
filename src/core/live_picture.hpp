#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

#include "core/image.hpp"

namespace uagfx {

// 3.0.29-beta.45 (the code audit's task 7): a picture painted into in its place and shown all the while - the
// rectangles painted since they were sent last go to the card alone, its texture stays (win/uaui::live)
struct LivePicture {
    int width = 0, height = 0;
    std::vector<uint32_t> px;  // premultiplied 0xAARRGGBB, rows top down
    unsigned serial = 0;       // another one: a picture of its own (another texture)
    std::vector<Rect> changed;

    // Cleared, of this size: another picture from now on
    void start(int w, int h) {
        width = std::max(1, w), height = std::max(1, h);
        px.assign(size_t(width) * size_t(height), 0u);
        another();
    }
    // Higher by empty rows under what it has: another picture too
    void grow(int h) {
        height = std::max(height, h);
        px.resize(size_t(width) * size_t(height), 0u);
        another();
    }
    void touch(const Rect& r) {
        if (r.empty()) return;
        changed.push_back(r);
        if (changed.size() <= kMost) return;
        Rect all = changed.front();  // many small ones: the one round them
        for (const Rect& c : changed) {
            all.left = std::min(all.left, c.left), all.top = std::min(all.top, c.top);
            all.right = std::max(all.right, c.right), all.bottom = std::max(all.bottom, c.bottom);
        }
        changed.assign(1, all);
    }
    // One of the rectangles' pixels, its rows together (the card's upload)
    void cut(const Rect& r, std::vector<uint32_t>& out) const {
        out.clear();
        out.reserve(size_t(r.width()) * size_t(r.height()));
        for (int y = r.top; y < r.bottom; ++y) {
            const auto row = px.begin() + ptrdiff_t(size_t(y) * size_t(width));
            out.insert(out.end(), row + r.left, row + r.right);
        }
    }

private:
    void another() {
        static unsigned serials = 0;
        serial = ++serials;
        changed.clear();
    }
    static constexpr size_t kMost = 24;
};

}  // namespace uagfx
