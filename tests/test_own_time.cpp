#include <string>
#include <vector>

#include "core/own_time.hpp"
#include "test.hpp"

using namespace uagfx;
using callers64::Caller;

TEST(own_time_tells_each_function_with_what_it_calls_and_alone) {
    const std::vector<stackscan::Module> images = {{0x1000, 0x1000, "ours.exe"}, {0x9000, 0x1000, "d3d12.dll"},
                                                   {0xA000, 0x1000, "ntdll.dll"}};
    owntime::Tally t;
    CHECK(t.report(1.0).empty());
    const Caller loop{0, 0x100, 0x110}, draw{0, 0x200, 0x220}, card{1, 0x300, 0x310}, wait{2, 0x40, 0x44};
    for (int i = 0; i < 5; ++i) t.add({wait, loop}, images, 0);
    for (int i = 0; i < 3; ++i) t.add({draw, draw, loop}, images, 0);  // calls itself: one look all the same
    t.add({card, draw, loop}, images, 0);
    t.add({card}, images, 0);  // its callers lost
    CHECK_EQ(t.looks(), 10u);
    const std::vector<std::string> lines = t.report(2.0);
    CHECK_EQ(lines.size(), 3u);
    if (lines.size() == 3) {
        CHECK_EQ(lines[0], "10 looks in 2.0 s, 10.0% with none of ours among its callers - it stood in "
                           "ntdll.dll 50.0%, ours.exe 30.0%, d3d12.dll 20.0%");
        CHECK_EQ(lines[1], "our functions with all they call - +0x100 90.0% +0x200 40.0%");
        CHECK_EQ(lines[2], "our functions, their own and what they ask of others - +0x100 50.0% (ntdll.dll 50.0%) "
                           "+0x200 40.0% (d3d12.dll 10.0%)");
    }
    CHECK_EQ(t.looks(), 0u);  // begun anew
    t.add({draw}, images, 0);
    const auto again = t.report(1.0);
    CHECK_EQ(again.size(), 3u);
    if (again.size() == 3) CHECK_EQ(again[1], "our functions with all they call - +0x200 100.0%");
}

TEST(own_time_of_many_functions_in_lines_the_log_takes) {
    const std::vector<stackscan::Module> images = {{0x1000, 0x100000, "ours.exe"}, {0x900000, 0x1000, "d3d12.dll"}};
    owntime::Tally t;
    for (uint32_t f = 1; f <= 300; ++f)
        for (uint32_t k = 0; k < f; ++k) t.add({Caller{1, 0, 5}, Caller{0, f * 0x100, f * 0x100 + 4}}, images, 0);
    const auto lines = t.report(10.0);
    size_t told = 0;
    for (const std::string& l : lines) {
        CHECK(l.size() < 1000);
        for (size_t at = l.find("+0x"); at != std::string::npos; at = l.find("+0x", at + 1)) ++told;
    }
    CHECK_EQ(told, 240u);  // the longest 120 of each kind
    CHECK(lines.size() > 4 && lines[1].find("- +0x12c00 ") != std::string::npos);
}

// 3.0.27-beta.75 (F180): of a map's load the longest of the game's messages alone
TEST(own_time_of_the_longest_message_alone) {
    const std::vector<stackscan::Module> images = {{0x1000, 0x1000, "ours.exe"}, {0x9000, 0x1000, "d3d12.dll"}};
    const Caller loop{0, 0x100, 0x110}, draw{0, 0x200, 0x220}, room{0, 0x300, 0x310}, card{1, 0x30, 0x34};
    owntime::Longest l;
    CHECK(l.report().empty());
    double ms = 100.0;
    for (int i = 0; i < 20; ++i) l.add(1, ms += 1.0, {draw, loop}, images, 0);  // 19 ms
    for (int i = 0; i < 90; ++i) l.add(0, ms += 1.0, {loop}, images, 0);        // waits for the game: no message
    for (int i = 0; i < 9; ++i) l.add(2, ms += 5.0, {card, room, loop}, images, 0);  // 40 ms, fewer looks at it
    for (int i = 0; i < 31; ++i) l.add(3, ms += 1.0, {draw, loop}, images, 0);       // 30 ms
    const std::vector<std::string> lines = l.report();
    CHECK_EQ(lines.size(), 3u);
    if (lines.size() == 3) {
        CHECK_EQ(lines[0], "9 looks in 40 ms, 0.0% with none of ours among its callers - it stood in d3d12.dll 100.0%");
        CHECK_EQ(lines[1], "our functions with all they call - +0x100 100.0% +0x300 100.0%");
        CHECK_EQ(lines[2], "our functions, their own and what they ask of others - +0x300 100.0% (d3d12.dll 100.0%)");
    }
    CHECK(l.report().empty());  // told once
}

TEST(own_time_the_longest_message_may_be_the_last_or_the_first) {
    const std::vector<stackscan::Module> images = {{0x1000, 0x1000, "ours.exe"}};
    const Caller first{0, 0x100, 0x110}, second{0, 0x200, 0x220};
    const auto told = [&](int one, int two) {
        owntime::Longest l;
        double ms = 0.0;
        for (int i = 0; i < one; ++i) l.add(7, ms += 1.0, {first}, images, 0);
        for (int i = 0; i < two; ++i) l.add(8, ms += 1.0, {second}, images, 0);
        const std::vector<std::string> lines = l.report();
        return lines.size() == 3 ? lines[1] : std::string();
    };
    CHECK_EQ(told(30, 40), "our functions with all they call - +0x200 100.0%");
    CHECK_EQ(told(40, 30), "our functions with all they call - +0x100 100.0%");
    CHECK_EQ(told(1, 0), "our functions with all they call - +0x100 100.0%");  // one look alone
    CHECK_EQ(told(30, 30), "our functions with all they call - +0x100 100.0%");
    owntime::Longest l;
    l.add(7, 1.0, {first}, images, 0);
    l.add(7, 50.0, {first}, images, 0);
    CHECK_EQ(l.report().size(), 3u);
    l.add(7, 900.0, {second}, images, 0);  // the next load's, whatever its number
    l.add(7, 910.0, {second}, images, 0);
    const std::vector<std::string> next = l.report();
    CHECK_EQ(next.size(), 3u);
    if (next.size() == 3) {
        CHECK_EQ(next[0], "2 looks in 10 ms, 0.0% with none of ours among its callers - it stood in ours.exe 100.0%");
        CHECK_EQ(next[1], "our functions with all they call - +0x200 100.0%");
    }
}
