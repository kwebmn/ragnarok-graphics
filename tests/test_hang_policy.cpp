#include <cstdint>
#include <vector>

#include "core/bridge_protocol.hpp"
#include "core/hang_policy.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.22-beta.8 (R-JW5W4N: the 64-bit renderer gone with 0xC0000409 after 2.2 s in one CreateTexture, two seconds
// into prontera; a fast fail leaves no dump): a texture's creation or release never takes a second - told from one
// second, and the renderer writes its own minidump at that first tell, once a game; the other messages (a frame's
// draws at a map, the pipelines made at the start) from two seconds, no dump
TEST(hang_policy_a_texture_told_at_a_second_with_a_dump) {
    using bridge::Msg;
    const std::vector<uint64_t> texture = {1000, 2000, 6000, 20000}, other = {2000, 6000, 20000};
    CHECK(hangpolicy::tellsFor(uint32_t(Msg::CreateTexture)) == texture);
    CHECK(hangpolicy::tellsFor(uint32_t(Msg::ReleaseTexture)) == texture);
    CHECK(hangpolicy::tellsFor(uint32_t(Msg::Execute)) == other);
    CHECK(hangpolicy::tellsFor(uint32_t(Msg::PreparePipelines)) == other);
    // 3.0.28-beta.6: a present is told from 0.7 s (five stands of 2.03 s in the reports, one with its stack)
    const std::vector<uint64_t> present = {700, 2000, 6000, 20000};
    CHECK(hangpolicy::tellsFor(uint32_t(Msg::Present)) == present);
    CHECK(!hangpolicy::dumpAt(uint32_t(Msg::Present), 0, false));
    CHECK(hangpolicy::tellsFor(0) == other);  // the look at DLSS's start in the background
    CHECK(hangpolicy::dumpAt(uint32_t(Msg::CreateTexture), 0, false));
    CHECK(hangpolicy::dumpAt(uint32_t(Msg::ReleaseTexture), 0, false));
    CHECK(!hangpolicy::dumpAt(uint32_t(Msg::CreateTexture), 0, true));   // once a game
    CHECK(!hangpolicy::dumpAt(uint32_t(Msg::CreateTexture), 1, false));  // its first tell only
    CHECK(!hangpolicy::dumpAt(uint32_t(Msg::Execute), 0, false));
    CHECK(!hangpolicy::dumpAt(uint32_t(Msg::PreparePipelines), 0, false));
}

// 3.0.25-beta.18 (R-5CCAWA: 4.5 s in one CreateTexture and the watch told nothing - its look at the thread's registers
// waited while the thread stood inside the graphics driver): the look given up after kTakeMs; the thread then told
// by its processor time over the stand - busy inside Windows or the driver (half the time or more), else waiting
TEST(hang_policy_a_thread_inside_a_system_call_busy_or_waiting) {
    CHECK(hangpolicy::kTakeMs == 300);
    CHECK(hangpolicy::insideBy(0, 1000) == hangpolicy::Inside::Waiting);
    CHECK(hangpolicy::insideBy(499, 1000) == hangpolicy::Inside::Waiting);
    CHECK(hangpolicy::insideBy(500, 1000) == hangpolicy::Inside::Busy);
    CHECK(hangpolicy::insideBy(980, 1000) == hangpolicy::Inside::Busy);
    CHECK(hangpolicy::insideBy(0, 0) == hangpolicy::Inside::Waiting);  // no stand seen yet
}
