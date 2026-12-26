// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 6): what a renderer keeps of the baked
// strips - the one going up a few rows a frame (the land's rows, then the light's), shown once all are up, faded in
// over kShowFadeMs; another ask than the one shown: not shown
#include "core/real_horizon_show.hpp"
#include "test.hpp"

using namespace uagfx::realhz;

TEST(real_horizon_show_uploads_then_fades) {
    Show s;
    int layer = -1, row0 = -1, rows = -1;
    CHECK(!s.next(100, layer, row0, rows));  // nothing taken
    s.start(64, 250, "prt_fild08 4");
    CHECK(s.next(100, layer, row0, rows));
    CHECK(layer == 0 && row0 == 0 && rows == 100);
    s.advance(rows, 1000);
    CHECK(s.next(100, layer, row0, rows));
    CHECK(layer == 0 && row0 == 100 && rows == 100);
    s.advance(rows, 1010);
    CHECK(s.next(100, layer, row0, rows));
    CHECK(layer == 0 && row0 == 200 && rows == 50);  // the land's last rows: no row of the light's with them
    s.advance(rows, 1020);
    CHECK(s.next(100, layer, row0, rows));
    CHECK(layer == 1 && row0 == 0 && rows == 100);
    CHECK(s.fade("prt_fild08 4", 1030) == 0.0f);  // not all up yet
    s.advance(rows, 1030);
    s.next(100, layer, row0, rows);
    s.advance(rows, 1040);
    s.next(100, layer, row0, rows);
    CHECK(layer == 1 && row0 == 200 && rows == 50);
    s.advance(rows, 1050);
    CHECK(!s.next(100, layer, row0, rows));
    CHECK(s.fade("prt_fild08 4", 1050) == 0.0f);
    CHECK(s.fade("prt_fild08 4", 1050 + kShowFadeMs / 2) > 0.45f);
    CHECK(s.fade("prt_fild08 4", 1050 + kShowFadeMs) == 1.0f);
    CHECK(s.fade("prt_fild09 4", 1050 + kShowFadeMs) == 0.0f);  // another map's ask
}

TEST(real_horizon_show_new_strip_hides_the_old) {
    Show s;
    int layer = 0, row0 = 0, rows = 0;
    s.start(8, 4, "a");
    while (s.next(10, layer, row0, rows)) s.advance(rows, 100);
    CHECK(s.fade("a", 100 + kShowFadeMs) == 1.0f);
    s.start(8, 4, "b");  // the textures hold the old rows half overwritten: none shown till all are up
    CHECK(s.fade("a", 100 + kShowFadeMs) == 0.0f);
    CHECK(s.fade("b", 100 + kShowFadeMs) == 0.0f);
}

// 3.0.27-beta.71 (F176): its last rows up while the map loads, none of its pictures seen yet - there whole with the
// first one, nothing to ease in
TEST(real_horizon_show_unseen) {
    Show s;
    s.start(64, 4, "a");
    s.advance(4, 9000, true);
    CHECK(s.uploading && s.fade("a", 9000) == 0.0f);  // half of it
    s.advance(4, 9010, true);
    CHECK(!s.uploading);
    CHECK_EQ(s.fade("a", 9010), 1.0f);
    CHECK_EQ(s.fade("b", 9010), 0.0f);
    s.start(64, 4, "a");
    s.advance(4, 9100, true);
    s.advance(4, 9100, false);  // the rest in the map's pictures: eased in as ever
    CHECK_EQ(s.fade("a", 9100), 0.0f);
    CHECK(s.fade("a", 9100 + kShowFadeMs / 2) < 0.55f);
}
