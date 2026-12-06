// 3.0.24-beta.153 (R-WVP27C «дуже довго почалось прогружати склад»): the icons' first reads told by bursts
#include <string>

#include "core/icon_reads.hpp"
#include "test.hpp"

using namespace uagfx;
namespace ir = uagfx::iconreads;

TEST(icon_reads_a_burst_told_once_it_is_quiet) {
    ir::Burst b;
    for (int i = 0; i < 20; ++i) ir::read(b, 10.0 * (i + 1), ir::From::Pack, 5.0, "x.bmp from the AI texture pack");
    for (int i = 0; i < 4; ++i) ir::read(b, 210.0 + 10.0 * i, ir::From::Game, 2.0, "y.bmp from the game's .bmp");
    ir::read(b, 250.0, ir::From::None, 9.0, "z.bmp not found");
    for (int i = 0; i < 3; ++i) ir::waited(b);
    CHECK(ir::over(b, 1000.0).empty());  // 750 ms quiet only: it goes on
    CHECK(b.reads == 25);
    const std::string line = ir::over(b, 2300.0);
    CHECK(line.find("25 icons read over 0.2 s") != std::string::npos);
    CHECK(line.find("put off to the next frames 3 times") != std::string::npos);
    CHECK(line.find("117.0 ms of reading") != std::string::npos);
    CHECK(line.find("the AI texture pack's 20 in 100.0 ms") != std::string::npos);
    CHECK(line.find("the game's own 4 in 8.0 ms") != std::string::npos);
    CHECK(line.find("1 not found") != std::string::npos);
    CHECK(line.find("the slowest 9.0 ms (z.bmp not found)") != std::string::npos);
    CHECK(b.reads == 0 && b.waits == 0 && b.ms == 0.0);  // begun anew
    CHECK(ir::over(b, 9000.0).empty());                  // nothing more to tell
}

TEST(icon_reads_a_small_burst_dropped_untold) {
    ir::Burst b;
    for (int i = 0; i < 5; ++i) ir::read(b, 10.0 * (i + 1), ir::From::Game, 1.0, "a.bmp from the game's .bmp");
    CHECK(ir::over(b, 3000.0).empty());  // 5 reads: under kTellFrom
    CHECK(b.reads == 0);                 // yet begun anew
}
