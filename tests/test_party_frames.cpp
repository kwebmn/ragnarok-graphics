#include <vector>

#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/party_frames.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

int slotOf(const partyframes::Popped& p, uint32_t account) {  // -1: not out
    for (const partyframes::Out& o : p.out)
        if (o.account == account) return o.slot;
    return -1;
}

}  // namespace

// 3.0.27-beta.13 (RO Classic+ idea 16): a right click on a member's row puts its frame out, again takes it back; each
// frame keeps the place it came to - the first slot free then - while the others go and come
TEST(party_frames_out_and_back_each_its_own_slot) {
    partyframes::Popped p;
    CHECK(p.toggle(101) && p.has(101));
    CHECK(p.toggle(102) && p.has(102));
    CHECK_EQ(p.out.size(), size_t(2));
    CHECK_EQ(slotOf(p, 101), 0);
    CHECK_EQ(slotOf(p, 102), 1);
    CHECK(p.toggle(101) && !p.has(101));  // back in
    CHECK_EQ(p.out.size(), size_t(1));
    CHECK_EQ(slotOf(p, 102), 1);  // 102 stays where it was
    CHECK(p.toggle(103));
    CHECK(p.out.size() == 2 && p.out.back().account == 103u);  // in the order put out
    CHECK_EQ(slotOf(p, 103), 0);  // the first one free
    CHECK(!p.toggle(0) && !p.has(0));  // no one
}

TEST(party_frames_no_more_than_eight) {
    partyframes::Popped p;
    for (uint32_t a = 1; a <= uint32_t(partyframes::kMost); ++a) CHECK(p.toggle(a));
    CHECK_EQ(p.out.size(), size_t(partyframes::kMost));
    CHECK(!p.toggle(99) && !p.has(99));  // full: nothing changed
    CHECK_EQ(p.out.size(), size_t(partyframes::kMost));
    CHECK(p.toggle(3) && !p.has(3));  // one taken back still
}

TEST(party_frames_go_with_the_members_who_left) {
    partyframes::Popped p;
    p.toggle(101), p.toggle(102), p.toggle(103);
    CHECK(p.keepOnly({103, 101, 555}));
    CHECK(p.has(101) && !p.has(102) && p.has(103));
    CHECK_EQ(slotOf(p, 103), 2);  // 103 where it was
    CHECK(!p.keepOnly({101, 103}));  // none went
    CHECK(p.keepOnly({}));           // the party gone
    CHECK(p.out.empty());
}

TEST(party_frames_hp_in_numbers) {
    CHECK_EQ(partyframes::hpText(3749, 5120), std::string("3749 / 5120"));
    CHECK_EQ(partyframes::hpText(0, 5120), std::string("0 / 5120"));
    CHECK_EQ(partyframes::hpText(-1, 5120), std::string(""));  // the server told none
    CHECK_EQ(partyframes::hpText(100, 0), std::string(""));
}

// A column down from the top, its right edge at `right`; past the bottom the next column to the left
TEST(party_frames_stand_in_a_column_then_the_next) {
    const int right = 800, top = 300, w = 200, h = 60, gap = 6, bottom = 440;  // 2 frames a column
    partyframes::Place p = partyframes::placeOf(0, right, top, w, h, gap, bottom);
    CHECK_EQ(p.x, 600);
    CHECK_EQ(p.y, 300);
    p = partyframes::placeOf(1, right, top, w, h, gap, bottom);
    CHECK_EQ(p.x, 600);
    CHECK_EQ(p.y, 366);
    p = partyframes::placeOf(2, right, top, w, h, gap, bottom);
    CHECK_EQ(p.x, 394);  // 600 - (200 + 6)
    CHECK_EQ(p.y, 300);
    p = partyframes::placeOf(1, right, top, w, h, gap, 426);  // two fit exactly: no gap after the last one
    CHECK_EQ(p.x, 600);
    CHECK_EQ(p.y, 366);
    p = partyframes::placeOf(3, 1400, top, w, h, gap, 310);  // no room for one: one a column still
    CHECK_EQ(p.x, 1200 - 3 * 206);
    CHECK_EQ(p.y, 300);
    p = partyframes::placeOf(7, 300, top, w, h, gap, bottom);  // never off the screen's left
    CHECK_EQ(p.x, 0);
}

TEST(party_frames_off_by_default_in_the_party_panel_s_details) {
    const uagfx::Config c = uagfx::parseConfig("");
    CHECK(!c.partyFrames);
    CHECK(uagfx::parseConfig("[interface]\nparty_frames = 1\n").partyFrames);
    CHECK(!uagfx::classicLook(uagfx::parseConfig("[interface]\nparty_frames = 1\n")).partyFrames);
    CHECK(appliesNow("interface.party_frames"));
    const settings::IniSetting* row = settings::findSetting("interface.party_frames");
    CHECK(row && row->page == settings::Page::Interface);
    const LiveUpdate u = liveUpdate(c, uagfx::parseConfig("[interface]\nparty_frames = 1\n"));
    CHECK_EQ(u.applied.size(), size_t(1));
}
