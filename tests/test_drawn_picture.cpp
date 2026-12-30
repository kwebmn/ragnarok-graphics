#include "core/drawn_picture.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.29-beta.8: the pictures of the anime world's houses and ground
TEST(drawn_picture_sizes) {
    const drawnpic::Plan big = drawnpic::planFor(1024, 512, 1024);
    CHECK_EQ(big.width, 1024);
    CHECK_EQ(big.height, 512);
    CHECK_EQ(big.levels, 11);
    CHECK(big.ownLevel == 0.0f && big.stepLevel == 0.0f && big.step > 1.5f && big.step < 1.7f);
    const drawnpic::Plan halved = drawnpic::planFor(1024, 512, 512);
    CHECK_EQ(halved.width, 512);
    CHECK_EQ(halved.height, 256);
    CHECK(halved.ownLevel == 1.0f && halved.step == big.step);  // the same drawing, smaller
    const drawnpic::Plan small = drawnpic::planFor(64, 64, 1024);
    CHECK_EQ(small.width, 256);  // the game's own small one: finer, four times at most
    CHECK(small.step < 0.4f);
    CHECK_EQ(drawnpic::planFor(256, 128, 1024).width, 512);
    CHECK_EQ(drawnpic::planFor(0, 0, 512).height >= 1, true);
    CHECK(drawnpic::planFor(4096, 4096, 1024).stepLevel == 2.0f);
}

TEST(drawn_picture_share_of_a_frame) {
    drawnpic::Counter c;
    const drawnpic::Plan p = drawnpic::planFor(1024, 1024, 1024);
    CHECK(c.room(p.texels, 1000));  // one always, however large
    c.take(p);
    CHECK(!c.room(p.texels, 1000));
    CHECK(c.room(p.texels, 3u << 20));
    int told = 0;
    for (int i = 0; i < 200; ++i) told += c.next() ? 1 : 0;
    CHECK_EQ(told, 1);  // the log's line once
    CHECK(c.room(p.texels, 1000));
}
