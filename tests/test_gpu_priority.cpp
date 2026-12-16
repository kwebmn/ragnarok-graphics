// 3.0.27-beta.9 (#290, RO Classic+'s gpuprio.c; the owner 16.12 «можно», «приступай»): [renderer] gpu_priority - the
// 64-bit renderer's process asks the card's scheduler for HIGH while the game is in front (ABOVE_NORMAL where Windows
// refuses HIGH), NORMAL behind other windows; off by default (measured with OBS first), at once from the settings
#include <string>

#include "core/config.hpp"
#include "core/gpu_priority.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(gpu_priority_high_in_front_normal_behind) {
    using gpuprio::Class;
    CHECK(gpuprio::wanted(true, true, false) == Class::High);
    CHECK(gpuprio::wanted(true, false, false) == Class::Normal);   // behind other windows
    CHECK(gpuprio::wanted(false, true, false) == Class::Normal);   // off
    CHECK(gpuprio::wanted(true, true, true) == Class::AboveNormal);  // Windows refused HIGH once
    CHECK(gpuprio::wanted(true, false, true) == Class::Normal);
    // D3DKMT_SCHEDULINGPRIORITYCLASS's own numbers
    CHECK_EQ(int(Class::Normal), 2);
    CHECK_EQ(int(Class::AboveNormal), 3);
    CHECK_EQ(int(Class::High), 4);
    CHECK_EQ(std::string(gpuprio::nameOf(Class::High)), std::string("HIGH"));
    CHECK_EQ(std::string(gpuprio::nameOf(Class::AboveNormal)), std::string("ABOVE_NORMAL"));
    CHECK_EQ(std::string(gpuprio::nameOf(Class::Normal)), std::string("NORMAL"));
}

TEST(gpu_priority_off_by_default_and_at_once) {
    CHECK(!parseConfig("").gpuPriority);
    CHECK(parseConfig("[renderer]\ngpu_priority = 1\n").gpuPriority);
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[renderer]\ngpu_priority = 1\n"));
    CHECK(u.next.gpuPriority);
    CHECK(u.applied.size() == 1 && u.applied[0] == "gpu_priority 0 -> 1");
    CHECK(appliesNow("renderer.gpu_priority"));
    const settings::IniSetting* row = settings::findSetting("renderer.gpu_priority");
    CHECK(row != nullptr);
    CHECK(row && row->page == settings::Page::Render && row->control == settings::Control::Check);
}
