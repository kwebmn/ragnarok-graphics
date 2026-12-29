// 3.0.28-beta.37: the sizes of the game's own words kept (core/text_sizes)
#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "core/text_sizes.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(text_sizes_kept_by_font_and_letters) {
    TextSizes s;
    CHECK(!s.find(7, u"Poring", 6));
    s.keep(7, u"Poring", 6, {40, 12});
    const TextSizes::Size* known = s.find(7, u"Poring", 6);
    CHECK(known && known->width == 40 && known->height == 12);
    CHECK(!s.find(8, u"Poring", 6));  // another font
    CHECK(!s.find(7, u"Porinh", 6));
    CHECK(!s.find(7, u"Poring", 5));  // the first letters alone
    CHECK(!s.find(7, u"", 0));
}

TEST(text_sizes_from_a_buffer_used_again) {
    TextSizes s;
    char16_t buffer[8] = u"Drops";  // the game puts all its words through one buffer
    s.keep(7, buffer, 5, {30, 12});
    buffer[0] = u'C';
    CHECK(!s.find(7, buffer, 5));
    CHECK(s.find(7, u"Drops", 5));
}

TEST(text_sizes_very_long_and_very_many) {
    TextSizes s;
    const std::u16string line(size_t(TextSizes::kMostLetters) + 1, u'a');
    s.keep(7, line.data(), int(line.size()), {900, 12});
    CHECK(s.kept() == 0 && !s.find(7, line.data(), int(line.size())));
    CHECK(!s.find(7, line.data(), -1));
    for (uintptr_t f = 1; f <= TextSizes::kMostKept + 1; ++f) s.keep(f, u"a", 1, {int32_t(f), 1});
    CHECK(s.kept() >= 1 && s.kept() <= TextSizes::kMostKept);
    CHECK(s.find(TextSizes::kMostKept + 1, u"a", 1));  // the newest is known
}

TEST(config_text_sizes_on_by_default) {
    CHECK(parseConfig("").textSizes);
    CHECK(!parseConfig("[debug]\ntext_sizes = 0\n").textSizes);
    const settings::IniSetting* row = settings::findSetting("debug.text_sizes");
    CHECK(row && settings::tokenOf(*row, parseConfig("")) == "1");
    CHECK(appliesNow("debug.text_sizes"));
    CHECK(!liveUpdate(parseConfig(""), parseConfig("[debug]\ntext_sizes = 0\n")).next.textSizes);
}

// 3.0.28-beta.39: the effects' record was every beta's - it alone made the jerks at each skill's first cast
TEST(config_record_effects_off_by_default) {
    CHECK(!parseConfig("").recordEffects);
    CHECK(parseConfig("[debug]\nrecord_effects = 1\n").recordEffects);
    CHECK(appliesNow("debug.record_effects"));
    CHECK(liveUpdate(parseConfig(""), parseConfig("[debug]\nrecord_effects = 1\n")).next.recordEffects);
}
