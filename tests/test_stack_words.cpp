#include <vector>

#include "core/stack_words.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.29-beta.69 (R-RB5EUQ): a stopped thread's stack read by another - never its guard page
namespace {

std::vector<stackwords::Region> g_memory;

bool ask(uint64_t at, stackwords::Region& out) {
    for (const stackwords::Region& r : g_memory)
        if (at >= r.base && at - r.base < r.size) {
            const uint64_t page = at & ~uint64_t(0xFFF);  // as Windows tells it: from the asked address's page on
            out = {page, r.base + r.size - page, r.open, r.guard};
            return true;
        }
    return false;
}

// the stack of the crash, as its minidump tells it: its room from 0xB0000, the guard page 0x16E000, in use from
// 0x16F000 on
void stackOfTheCrash() {
    g_memory = {{0xB0000, 0xBE000, false, false},
                {0x16E000, 0x1000, false, true},
                {0x16F000, 0x41000, true, false},
                {0x1B0000, 0x1000, false, false}};
}

bool is(const stackwords::Words& w, size_t blank, size_t bytes) { return w.blank == blank && w.bytes == bytes; }

}  // namespace

TEST(stack_words_from_the_top_to_the_stack_s_start) {
    stackOfTheCrash();
    CHECK(is(stackwords::readable(0x1A0010, 65536, ask), 0, 0x1B0000 - 0x1A0010));
    CHECK(is(stackwords::readable(0x170000, 4096, ask), 0, 4096));
    CHECK(is(stackwords::readable(0x16F000, 65536, ask), 0, 65536));  // its last word of the open page
}

// 1.01.2027: ESP 0x16EFEC, on the page not opened yet - five words not written, the rest of the stack after them
TEST(stack_words_never_of_the_guard_page) {
    stackOfTheCrash();
    CHECK(is(stackwords::readable(0x16EFEC, 65536, ask), 0x14, 65536 - 0x14));
    CHECK(is(stackwords::readable(0x16E000, 0x100000, ask), 0x1000, 0x41000));
    CHECK(is(stackwords::readable(0x16E000, 0x1004, ask), 0x1000, 4));
    CHECK(is(stackwords::readable(0x16E000, 0x1000, ask), 0, 0));  // no room for more than what is not written
}

// three guard pages at once (a stack that asked for more room at its end): one region of them
TEST(stack_words_past_a_wide_guard) {
    g_memory = {{0x10000, 0x3000, false, true}, {0x13000, 0x2000, true, false}};
    CHECK(is(stackwords::readable(0x11008, 65536, ask), 0x1FF8, 0x2000));
}

TEST(stack_words_none_where_nothing_can_be_read) {
    stackOfTheCrash();
    CHECK(is(stackwords::readable(0x100000, 4096, ask), 0, 0));  // its room, not in use
    CHECK(is(stackwords::readable(0x900000, 4096, ask), 0, 0));  // nobody's
    g_memory = {{0x10000, 0x1000, false, true}, {0x11000, 0x1000, false, false}};  // a guard with nothing above it
    CHECK(is(stackwords::readable(0x10800, 65536, ask), 0, 0));
    g_memory = {{0x10000, 0x1000, false, true}, {0x11000, 0x1000, true, true}};  // and one more: not read either
    CHECK(is(stackwords::readable(0x10800, 65536, ask), 0, 0));
    g_memory = {{0x10000, 0x1000, false, true}};
    CHECK(is(stackwords::readable(0x10800, 65536, ask), 0, 0));
}
