// 3.0.29-beta.86: what a panel says of the thing pointed at as RmlUi lays it out (uikit/hud_tip_live) - each line in
// its box on the tip's ground, whatever the panel's scale
#include <cmath>
#include <string>
#include <vector>

#include "core/buff_panel.hpp"
#include "core/hud_tip.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/hud_tip_live.hpp"

using namespace uagfx;
namespace live = uagfx::uikit::paneltip;

namespace {

std::vector<Rml::Element*> all(Rml::Element* from, const char* selector) {
    Rml::ElementList found;
    from->QuerySelectorAll(found, selector);
    std::vector<Rml::Element*> seen;
    for (Rml::Element* e : found)
        if (e->IsVisible(true)) seen.push_back(e);
    return seen;
}

panel::Box boxOf(Rml::Element* e) {
    const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border);
    const Rml::Vector2f size = e->GetBox().GetSize(Rml::BoxArea::Border);
    return {at.x, at.y, size.x, size.y};
}

std::string plain(uint32_t rgb) {
    char b[16];
    std::snprintf(b, sizeof b, "#%06x", unsigned(rgb));
    return b;
}

// The tip on the screen as the markup lays it: its ground at its box, its words in it, one under another
void looksLike(const hudtip::Tip& t) {
    live::Model m = live::modelOf(t, plain);
    std::string err;
    Rml::ElementDocument* doc = rmlhost::load(
        live::rml(), [&](Rml::DataModelConstructor& c) { live::bind(c, m); }, int(t.box.x), int(t.box.y), &err);
    CHECK(doc && err.empty());
    if (!doc) return;
    const std::vector<Rml::Element*> glass = all(doc, ".glass"), lines = all(doc, ".line");
    CHECK_EQ(glass.size(), size_t(1));
    CHECK_EQ(lines.size(), t.lines.size());
    const panel::Box ground = boxOf(glass[0]);
    CHECK(std::fabs(ground.x - t.box.x) < 1 && std::fabs(ground.y - t.box.y) < 1);
    CHECK(std::fabs(ground.w - t.box.w) < 1 && std::fabs(ground.h - t.box.h) < 1);
    float from = ground.y + 2;
    for (size_t i = 0; i < lines.size(); ++i) {
        const hudtip::Line& want = t.lines[i];
        const panel::Box b = boxOf(lines[i]);
        const float words = float(Rml::ElementUtilities::GetStringWidth(lines[i], want.text));
        CHECK_EQ(lines[i]->GetInnerRML(), want.text);
        CHECK(words > 0 && b.x >= ground.x + 8 * t.scale && b.x + words <= ground.x + ground.w - 8 * t.scale);
        CHECK(b.y >= from && b.y + b.h <= ground.y + ground.h - 2);
        CHECK(std::fabs(lines[i]->GetComputedValues().font_size() - want.px) < 0.1f);
        CHECK((lines[i]->GetComputedValues().font_weight() == Rml::Style::FontWeight::Bold) == want.bold);
        const Rml::Colourb c = lines[i]->GetComputedValues().color();
        CHECK_EQ(uint32_t(c.red) << 16 | uint32_t(c.green) << 8 | uint32_t(c.blue), uint32_t(want.rgb));
        from = b.y + b.h - 0.5f;
    }
    rmlhost::close(doc);
}

}  // namespace

TEST(uikit_hud_tip_its_words_on_its_ground) {
    rmlhost::plex(true);
    for (const float scale : {1.0f, 1.14f, 1.75f}) {
        hudtip::Tip t = hudtip::of({"Base 47 \xC2\xB7 Job 33", "Вага 849 / 2 630 \xC2\xB7 32 %", "Alt+V — розгорнути"},
                                   scale);
        hudtip::under(t, {10, 10, 300, 74}, 48, 1920, 1080);
        looksLike(t);
        looksLike(hudtip::of({"Base 47: до 48 рівня 64 708", "за годину 1,1 %"}, scale, true));
    }
    rmlhost::plex(false);
}

TEST(uikit_hud_tip_a_buffs_words) {
    rmlhost::plex(true);
    std::vector<buffpanel::Entry> e(2);
    e[0].name = "Improve Concentration", e[0].time = "3:59", e[0].kind = buffpanel::Kind::Buff;
    e[1].name = "Вага 70 %", e[1].kind = buffpanel::Kind::Debuff;
    buffpanel::Texts t;
    t.names = "Назви", t.star = "клік — в обрані";
    for (const float s : {1.0f, 1.75f}) {
        const buffpanel::Layout L = buffpanel::layout(e, buffpanel::Look::Column, 1900, 300, 1030, 0, s);
        for (const int at : {0, 1, buffpanel::kToggleTip}) looksLike(buffpanel::tipOf(L, e, at, t, 1920, 1080));
    }
    rmlhost::plex(false);
}
