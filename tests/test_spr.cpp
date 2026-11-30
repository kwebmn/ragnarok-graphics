// 3.0.24-beta.116 (the 3D combat concept, the looks: the crosshair and the lock's marks from the game's own
// data/sprite/cursors.spr): the game's sprite pictures - the palette images of an SPR file
#include <cstdint>
#include <string>
#include <vector>

#include "core/spr.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

void put16(std::vector<uint8_t>& b, int v) {
    b.push_back(uint8_t(v & 0xFF));
    b.push_back(uint8_t((v >> 8) & 0xFF));
}

// A palette: index 5 (10, 20, 30), 7 (200, 100, 50), 255 (1, 2, 3); the rest black
void palette(std::vector<uint8_t>& b) {
    std::vector<uint8_t> p(1024, 0);
    const auto set = [&](int i, uint8_t r, uint8_t g, uint8_t bl) {
        p[size_t(i) * 4] = r, p[size_t(i) * 4 + 1] = g, p[size_t(i) * 4 + 2] = bl, p[size_t(i) * 4 + 3] = 0;
    };
    set(5, 10, 20, 30);
    set(7, 200, 100, 50);
    set(255, 1, 2, 3);
    b.insert(b.end(), p.begin(), p.end());
}

std::vector<uint8_t> v21() {  // one 3 x 2 image: 5 0 0 / 0 7 0 - its zeros as runs
    std::vector<uint8_t> b{'S', 'P', 0x01, 0x02};
    put16(b, 1);
    put16(b, 0);
    put16(b, 3);
    put16(b, 2);
    const std::vector<uint8_t> rle{5, 0, 3, 7, 0, 1};
    put16(b, int(rle.size()));
    b.insert(b.end(), rle.begin(), rle.end());
    palette(b);
    return b;
}

bool pixel(const spr::Image& im, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    const size_t i = (size_t(y) * size_t(im.width) + size_t(x)) * 4;
    return im.rgba[i] == r && im.rgba[i + 1] == g && im.rgba[i + 2] == b && im.rgba[i + 3] == a;
}

}  // namespace

TEST(spr_21_rle_run_decoded) {
    std::string error;
    const std::vector<spr::Image> im = spr::decode(v21(), error);
    CHECK(error.empty());
    CHECK(im.size() == 1);
    CHECK(im[0].width == 3 && im[0].height == 2 && im[0].rgba.size() == 24);
    CHECK(pixel(im[0], 0, 0, 10, 20, 30, 255));
    CHECK(pixel(im[0], 1, 0, 0, 0, 0, 0));  // index 0: clear
    CHECK(pixel(im[0], 2, 0, 0, 0, 0, 0));
    CHECK(pixel(im[0], 0, 1, 0, 0, 0, 0));
    CHECK(pixel(im[0], 1, 1, 200, 100, 50, 255));
    CHECK(pixel(im[0], 2, 1, 0, 0, 0, 0));
}

TEST(spr_20_plain_decoded) {
    std::vector<uint8_t> b{'S', 'P', 0x00, 0x02};
    put16(b, 1);
    put16(b, 0);
    put16(b, 2);
    put16(b, 1);
    b.push_back(7);
    b.push_back(0);
    palette(b);
    std::string error;
    const std::vector<spr::Image> im = spr::decode(b, error);
    CHECK(error.empty() && im.size() == 1);
    CHECK(pixel(im[0], 0, 0, 200, 100, 50, 255));
    CHECK(pixel(im[0], 1, 0, 0, 0, 0, 0));
}

TEST(spr_palette_from_the_end) {
    std::vector<uint8_t> b{'S', 'P', 0x01, 0x02};
    put16(b, 2);
    put16(b, 0);
    for (int k = 0; k < 2; ++k) {  // two 1 x 1 images: 255, then 5
        put16(b, 1);
        put16(b, 1);
        put16(b, 1);
        b.push_back(k == 0 ? 255 : 5);
    }
    palette(b);
    std::string error;
    const std::vector<spr::Image> im = spr::decode(b, error);
    CHECK(error.empty() && im.size() == 2);
    CHECK(pixel(im[0], 0, 0, 1, 2, 3, 255));
    CHECK(pixel(im[1], 0, 0, 10, 20, 30, 255));
}

TEST(spr_truncated_is_an_error) {
    std::vector<uint8_t> b = v21();
    b.resize(14);  // cut inside the first image
    std::string error;
    CHECK(spr::decode(b, error).empty());
    CHECK(!error.empty());
    std::vector<uint8_t> bad = v21();
    bad[0] = 'X';
    error.clear();
    CHECK(spr::decode(bad, error).empty());
    CHECK(!error.empty());
}
