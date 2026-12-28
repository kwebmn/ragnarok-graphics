// 3.0.28-beta.23 (the owner: «есть впечатление, что кастомные курсоры мыши работают быстрее»): [interface] cursor_now,
// [frames] third_list
#include <array>
#include <cstring>

#include "core/config.hpp"
#include "core/frame.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(record_moves_one_draws_corners_alone) {
    FrameRecord r;
    DrawSetup st;
    st.ui = true;
    float v[2][3 * 8] = {};
    for (int d = 0; d < 2; ++d) {
        for (int i = 0; i < 3; ++i) v[d][i * 8] = float(10 * i), v[d][i * 8 + 1] = 5.0f, v[d][i * 8 + 2] = 0.5f;
        DrawCmd c;
        c.state = r.addState(st);
        c.primitive = d3d7::PT_TRIANGLELIST;
        c.fvf = d3d7::FVF_TL1;
        r.draw(c, v[d], 3, nullptr, 0);
    }
    const size_t last = r.commands().size() - 1;
    r.moveDraw(last, 3.0f, -2.0f);
    r.moveDraw(999, 1.0f, 1.0f);  // none there
    const auto corner = [&](size_t draw, int i) {
        const DrawCmd& d = r.draws()[draw];
        std::array<float, 3> p{};
        std::memcpy(p.data(), r.vertexBytes().data() + d.vertexOffset + size_t(i) * FrameRecord::stride(d.fvf), 12);
        return p;
    };
    CHECK(corner(1, 2)[0] == 23.0f && corner(1, 2)[1] == 3.0f && corner(1, 2)[2] == 0.5f);
    CHECK(corner(0, 2)[0] == 20.0f && corner(0, 2)[1] == 5.0f);
}

TEST(config_cursor_now_on_third_list_off) {
    CHECK(parseConfig("").cursorNow);
    CHECK(!parseConfig("").thirdList);
    CHECK(parseConfig("[frames]\nthird_list = 1\n").thirdList);
    for (const char* key : {"interface.cursor_now", "frames.third_list"}) {
        const settings::IniSetting* row = settings::findSetting(key);
        CHECK(row != nullptr);
        CHECK(appliesNow(key));
    }
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[interface]\ncursor_now = 0\n"));
    CHECK(u.applied.size() == 1 && u.applied[0] == "cursor_now 1 -> 0");
}
