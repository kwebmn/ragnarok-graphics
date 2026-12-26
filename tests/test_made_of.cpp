// 3.0.27-beta.74 (F179): what a thing drawn each picture was made of - core/made_of.
#include "core/made_of.hpp"

#include <cstdint>

#include "test.hpp"

using uagfx::MadeOf;

namespace {

enum class Kind : uint8_t { Flat, Waved };

struct Of {  // as the own water has it: the camera, the picture's size, the fog, the switches
    float view[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 10, 20, 30};
    int width = 1920;
    float fog = 255.0f;
    bool oneSea = true;
    Kind kind = Kind::Flat;
    uint32_t serial = 7;
};

bool same(MadeOf& m, const Of& o) {
    return m.begin().with(o.view).with(o.width).with(o.fog).with(o.oneSea).with(o.kind).with(o.serial).same();
}

}  // namespace

TEST(made_of_the_first_time_is_not_the_same) {
    MadeOf m;
    CHECK(!same(m, Of{}));
    CHECK(same(m, Of{}));
    CHECK(same(m, Of{}));
}

TEST(made_of_every_part_counts) {
    Of now;
    MadeOf m;
    same(m, now);
    const auto anewOnce = [&] {  // made anew for it, then as it was
        const bool first = same(m, now), then = same(m, now);
        return !first && then;
    };
    for (int k : {0, 5, 11}) {
        now.view[k] += 0.001f;
        CHECK(anewOnce());
    }
    now.width = 1921;
    CHECK(anewOnce());
    now.fog = 254.0f;
    CHECK(anewOnce());
    now.oneSea = false;
    CHECK(anewOnce());
    now.kind = Kind::Waved;
    CHECK(anewOnce());
    now.serial = 8;
    CHECK(anewOnce());
}

TEST(made_of_back_again_is_made_anew) {  // against the last one alone: the thing kept is the last one's
    Of here, there;
    there.view[9] = 11.0f;
    MadeOf m;
    same(m, here);
    CHECK(!same(m, there));
    CHECK(!same(m, here));
    CHECK(same(m, here));
}

TEST(made_of_a_part_more_or_less) {
    MadeOf m;
    CHECK(!m.begin().with(1).with(2).same());
    CHECK(!m.begin().with(1).same());
    CHECK(!m.begin().with(1).with(2).same());
    CHECK(m.begin().with(1).with(2).same());
}

TEST(made_of_forgotten_is_made_anew) {
    MadeOf m;
    same(m, Of{});
    m.forget();
    CHECK(!same(m, Of{}));
    CHECK(same(m, Of{}));
}
