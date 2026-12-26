// 3.0.27-beta.78 (F184): a map's loading picture unpacked ahead - which one the game shows next, and its texels as the
// game's own loader makes them
#include <vector>

#include "core/ijl.hpp"
#include "core/loading_picture.hpp"
#include "test.hpp"

using namespace uagfx;

// uaRO.exe 0x46B4EF: its list in turn, then loading00.jpg by a name of its own and the list from its first
TEST(loading_picture_the_next_one_as_the_games_window_picks_it) {
    int shown = 0;
    std::vector<int> seen;
    for (int k = 0; k < 9; ++k) {
        const int pick = loadingpicture::next(3, shown, false, 7);
        seen.push_back(pick);
        shown = pick == loadingpicture::kDefault ? 0 : shown + 1;  // as the window counts
    }
    CHECK(seen == std::vector<int>({0, 1, 2, -1, 0, 1, 2, -1, 0}));
    CHECK_EQ(loadingpicture::next(3, 5, false, 7), loadingpicture::kDefault);  // a shorter list since
    // /loading: any of them; no list: loading00.jpg always
    CHECK_EQ(loadingpicture::next(3, 5, true, 7), 1);
    CHECK_EQ(loadingpicture::next(3, 0, true, 0xFFFFFFFFu), 0);
    CHECK_EQ(loadingpicture::next(0, 0, true, 7), loadingpicture::kDefault);
    CHECK_EQ(loadingpicture::next(0, 0, false, 7), loadingpicture::kDefault);
}

// 0x42BF50 through our ijl15.dll: the picture's rows blue first, three bytes a texel, then a texel at a time - the
// colour its pictures are cut out by (254 of red and of blue, 3 of green at most) clear, any other whole
TEST(loading_picture_unpacked_as_the_games_loader_has_it) {
    const int width = 80, height = 20;
    std::vector<uint8_t> bgr(size_t(width * height * 3));
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            uint8_t* p = &bgr[size_t(y * width + x) * 3];
            // whole blocks of the key's colour, of one too green and of one not blue enough for it; a slope round them
            const int block = x / 16;
            if (block == 1) p[0] = 255, p[1] = 0, p[2] = 255;
            if (block == 2) p[0] = 255, p[1] = 40, p[2] = 255;
            if (block == 3) p[0] = 100, p[1] = 0, p[2] = 255;
            if (block == 0 || block == 4) p[0] = uint8_t(x * 3), p[1] = uint8_t(y * 12), p[2] = uint8_t(200 - x);
        }
    ijl::Dib dib;
    dib.bytes = bgr.data(), dib.width = width, dib.height = height;
    dib.padBytes = 0, dib.channels = 3, dib.color = ijl::kBgr;
    std::vector<uint8_t> jpg;
    CHECK_EQ(ijl::writeImage(dib, 100, jpg), int(ijl::kOk));
    CHECK_EQ(ijl::readImage(jpg.data(), jpg.size(), dib), int(ijl::kOk));  // what the game is given of it
    loadingpicture::Texels t;
    CHECK(loadingpicture::unpack(jpg.data(), jpg.size(), t));
    CHECK(t.width == width && t.height == height && t.bytes() == size_t(width * height * 4) && t.argb);
    size_t clear = 0, wrong = 0;
    for (int i = 0; t.argb && i < width * height; ++i) {
        const uint32_t b = bgr[size_t(i) * 3], g = bgr[size_t(i) * 3 + 1], r = bgr[size_t(i) * 3 + 2];
        const bool cut = r >= 0xFE && g <= 3 && b >= 0xFE;
        wrong += t.argb.get()[i] != (cut ? 0x000A0A0Au : 0xFF000000u | r << 16 | g << 8 | b);
        clear += cut;
    }
    CHECK_EQ(wrong, size_t(0));
    CHECK(clear > 200 && clear < 340);  // of the one block of it, 16 x 20
    // not a JPEG, half of one's head, nothing: none, and nothing of the last one left
    CHECK(!loadingpicture::unpack(bgr.data(), bgr.size(), t) && !t.argb && !t.width && !t.height);
    CHECK(!loadingpicture::unpack(jpg.data(), 30, t) && !loadingpicture::unpack(nullptr, 9, t));
    CHECK(!loadingpicture::unpack(jpg.data(), 0, t));
}
