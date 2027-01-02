#include <array>
// 3.0.11-beta.36: the character's block (core/char_block) - its words, its three views and two looks, the mouse over
// it, its picture (the bars, the rings, low HP)
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/char_block.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

bool inside(const panel::Box& outer, const panel::Box& inner) {
    return inner.x >= outer.x - 1e-3f && inner.y >= outer.y - 1e-3f && inner.x + inner.w <= outer.x + outer.w + 1e-3f &&
           inner.y + inner.h <= outer.y + outer.h + 1e-3f;
}

charblock::Data sora() {
    charblock::Data d;
    d.name = "Sora";
    d.job = charblock::jobName(9);
    d.baseLevel = 72;
    d.jobLevel = 41;
    d.hp = 3412;
    d.hpMost = 4120;
    d.sp = 812;
    d.spMost = 1560;
    d.baseExp = 0.463f;
    d.jobExp = 0.718f;
    d.weight = 38;
    d.zeny = 1482300;
    d.statusPoints = 3;
    return d;
}

charblock::Texts texts() {
    charblock::Texts t;
    t.weight = "Вага";
    t.points = "очко|очки|очок";
    t.lowHp = "Мало HP \xC2\xB7 {1} %";
    for (int i = 0; i < charblock::kButtons; ++i) t.buttons[i] = "Button " + std::to_string(i);
    t.skillPoints = "очко навичок|очки навичок|очок навичок";  // 3.0.11-beta.141
    t.expMax = "макс.";
    t.hour = "год";
    t.minute = "хв";
    t.toNext = "До {1} рівня: {2}";
    t.levelIn = "Рівень через ~{1}";
    t.perHour = "За годину +{1}";
    t.session = "За сесію +{1}";
    t.lastGain = "Остання здобич +{1}";
    t.fold = "Alt+V \xE2\x80\x94 згорнути";
    t.unfold = "Alt+V \xE2\x80\x94 розгорнути";
    return t;
}

}  // namespace

TEST(char_block_words_of_the_game) {
    using V = charblock::View;
    CHECK(charblock::nextView(V::Full) == V::Compact && charblock::nextView(V::Compact) == V::Icon &&
          charblock::nextView(V::Icon) == V::Full);
    CHECK(std::string(charblock::jobName(9)) == "Wizard" && std::string(charblock::jobName(4008)) == "Lord Knight");
    CHECK(std::string(charblock::jobName(23)) == "Super Novice" && std::string(charblock::jobName(4049)) ==
                                                                        "Soul Linker");
    CHECK(std::string(charblock::jobName(4045)) == "Super Baby" && std::string(charblock::jobName(13)) == "Knight");
    CHECK(std::string(charblock::jobName(12345)).empty() && std::string(charblock::jobName(-1)).empty());
    CHECK(charblock::grouped(1482300) == "1\xC2\xA0" "482\xC2\xA0" "300" && charblock::grouped(812) == "812");
    CHECK(charblock::grouped(0) == "0" && charblock::grouped(1000) == "1\xC2\xA0" "000");
    CHECK(charblock::percent(0.463f, ',') == "46,3\xC2\xA0%" && charblock::percent(1.0f, '.') == "100.0\xC2\xA0%");
    charblock::Data d = sora();
    CHECK(!charblock::lowHp(d));
    d.hp = 742;
    CHECK(charblock::lowHp(d));
    d.hpMost = 0;  // not known: not low
    CHECK(!charblock::lowHp(d));
}

TEST(char_block_full) {
    const charblock::Layout L = charblock::layout(charblock::View::Full, charblock::Look::Bars, 10, 12, 1.0f);
    CHECK(L.x == 10 && L.y == 12 && L.block.x == 0 && L.block.y == 0);
    CHECK(L.block.w >= 360 && L.block.h > 150 && L.w >= int(L.block.w) && L.h > int(L.block.h));
    CHECK(L.portrait.w == 54 && L.portrait.h == 54 && inside(L.block, L.portrait));
    CHECK(L.name.x > L.portrait.x + L.portrait.w && L.levels.x + L.levels.w <= L.block.w);
    CHECK(L.info.y > L.name.y && L.hpBar.y > L.info.y + L.info.h - 1);
    CHECK(inside(L.block, L.hpBar) && inside(L.block, L.spBar) && L.spBar.y > L.hpBar.y + L.hpBar.h);
    CHECK(L.hpText.x > L.hpBar.x + L.hpBar.w && L.hpLabel.x + L.hpLabel.w <= L.hpBar.x);
    CHECK(L.expBar.y > L.spBar.y + L.spBar.h && L.expBar.h < L.hpBar.h && L.baseText.y >= L.expBar.y + L.expBar.h);
    // 3.0.11-beta.141: the points' own line under the info; the job's bar under the base's numbers, its numbers under
    // it
    CHECK(L.points.y >= L.info.y + L.info.h - 1 && L.hpBar.y > L.points.y + L.points.h - 1);
    CHECK(L.jobBar.y > L.baseText.y + L.baseText.h - 1 && L.jobBar.h == L.expBar.h && L.jobText.y >= L.jobBar.y +
                                                                                                       L.jobBar.h);
    CHECK(L.jobBar.x == L.expBar.x && L.expBar.x == L.hpBar.x && L.expBar.w == L.hpBar.w);  // under HP and SP
    CHECK(L.basePct.x > L.expBar.x + L.expBar.w && L.baseLabel.x + L.baseLabel.w <= L.expBar.x);
    CHECK(L.baseText.x == L.expBar.x && L.baseText.x + L.baseText.w > L.basePct.x);  // its numbers the row's width
    for (int i = 0; i < charblock::kButtons; ++i) {
        CHECK(inside(L.block, L.buttons[i]) && L.buttons[i].y >= L.jobText.y + L.jobText.h);
        if (i) CHECK(L.buttons[i].x > L.buttons[i - 1].x + L.buttons[i - 1].w);
    }
    CHECK(L.under.y >= L.block.y + L.block.h && L.under.y + L.under.h <= float(L.h));
    const charblock::Layout L2 = charblock::layout(charblock::View::Full, charblock::Look::Rings, 20, 24, 2.0f);
    CHECK(L2.portrait.w == 108 && std::fabs(L2.block.w - 2 * L.block.w) < 1.0f && L2.x == 20);  // twice the scale
}

TEST(char_block_compact_and_icon) {
    using V = charblock::View;
    using K = charblock::Look;
    const charblock::Layout full = charblock::layout(V::Full, K::Bars, 0, 0, 1.0f);
    const charblock::Layout bars = charblock::layout(V::Compact, K::Bars, 0, 0, 1.0f);
    CHECK(bars.block.h < full.block.h / 2 && bars.block.w < full.block.w);
    CHECK(bars.hpBar.x > bars.portrait.x + bars.portrait.w && bars.spBar.y > bars.hpBar.y);
    CHECK(bars.hpText.y >= bars.spBar.y + bars.spBar.h && bars.spText.x > bars.hpText.x);
    CHECK(bars.buttons[0].w == 0);  // the compact block: no buttons
    // 3.0.11-beta.141: the experience's two thin lines at its foot - the base's, the job's under it
    CHECK(bars.expBar.w > bars.hpBar.w && bars.expBar.h <= 4 && bars.expBar.y >= bars.hpText.y + bars.hpText.h);
    CHECK(bars.jobBar.y > bars.expBar.y + bars.expBar.h - 1 && inside(bars.block, bars.jobBar));
    const charblock::Layout rings = charblock::layout(V::Compact, K::Rings, 0, 0, 1.0f);
    CHECK(std::fabs(rings.cx - (rings.portrait.x + rings.portrait.w / 2)) < 0.5f && rings.hpR > rings.spR);
    CHECK(rings.spR - rings.spW >= rings.portrait.w / 2);  // the rings round the portrait, not over it
    CHECK(rings.badge.w > 0 && rings.badge.y > rings.cy && std::fabs(rings.badge.x + rings.badge.w / 2 - rings.cx) <
                                                               0.5f);
    CHECK(rings.hpBar.w == 0 && inside(rings.block, rings.portrait));
    const charblock::Layout icon = charblock::layout(V::Icon, K::Bars, 0, 0, 1.0f);  // the icon: rings whatever looks
    CHECK(icon.hpR > 0 && icon.hpR < rings.hpR && icon.block.w < rings.block.w && icon.badge.w > 0);
}

// What each view says of what is pointed at: a small one's whole block what it does not show itself, the rings (and the
// icon) the HP and SP too; the rings' dot the count of the points; the full block's experience rows their own words
TEST(char_block_what_it_says) {
    using V = charblock::View;
    using K = charblock::Look;
    charblock::Data d = sora();
    d.baseNow = 463, d.baseNext = 1000, d.weightNow = 760, d.weightMost = 2000;
    charblock::Texts t = texts();
    t.tipPoints = "click - Status", t.tipWeight = "half the weight: no regen", t.overweight1 = "no natural regen";
    const std::string levels = "Base 72 \xC2\xB7 Job 41", weight = "Вага 760 / 2\xC2\xA0" "000 \xC2\xB7 38\xC2\xA0%";
    const charblock::Model bars = charblock::model(d, t, V::Compact, K::Bars, false);
    CHECK(bars.bodyTip.size() == 5 && bars.bodyTip[0] == levels && bars.bodyTip[3] == weight);
    CHECK(bars.bodyTip[1].find("Base") == 0 && bars.bodyTip[2].find("Job") == 0 && bars.bodyTip[4] == t.unfold);
    CHECK(bars.portraitTip == t.unfold);
    for (const auto& zone : bars.zoneTips) CHECK(zone.empty());  // its parts say nothing of their own
    for (const charblock::Model& m : {charblock::model(d, t, V::Compact, K::Rings, false),
                                      charblock::model(d, t, V::Icon, K::Bars, false)}) {
        CHECK(m.bodyTip.size() == 7 && m.bodyTip[0].find("HP 3\xC2\xA0" "412") == 0);
        CHECK(m.bodyTip.size() == 7 && m.bodyTip[1].find("SP 812") == 0);
        CHECK(m.bodyTip[2] == levels && m.bodyTip[5] == weight && m.bodyTip[6] == t.unfold);
        const std::vector<std::string>& points = m.zoneTips[int(charblock::Zone::Points)];
        CHECK(points.size() == 2 && points[0].find("3 ") != std::string::npos && points[1] == t.tipPoints);
    }
    const charblock::Model full = charblock::model(d, t, V::Full, K::Bars, false);
    CHECK(full.bodyTip.empty() && full.portraitTip == t.fold);
    CHECK(full.zoneTips[int(charblock::Zone::Points)] == std::vector<std::string>{t.tipPoints});
    CHECK(!full.zoneTips[int(charblock::Zone::Weight)].empty());
    CHECK(!full.baseExp.tip.empty() && full.baseExp.tip == charblock::expWords(d, t, false).tip);
    CHECK(!full.jobExp.tip.empty() && full.jobExp.tip == charblock::expWords(d, t, true).tip);
    d.overweight = 1;
    CHECK(charblock::model(d, t, V::Compact, K::Bars, false).bodyTip[4] == t.overweight1);
    d.hpMost = 0;  // not known yet: no «0 / 0»
    CHECK(charblock::model(d, t, V::Icon, K::Bars, false).bodyTip.empty());
}

// 3.0.11-beta.141 (the owner: «блок с персонажем должен работать от альт-V»): Alt+V as the game's Basic Info window's
// own key - the full block to the small one last used (compact or the icon), a small one to the full
TEST(char_block_alt_v) {
    using V = charblock::View;
    CHECK(charblock::altV(V::Full, V::Compact) == V::Compact && charblock::altV(V::Full, V::Icon) == V::Icon);
    CHECK(charblock::altV(V::Compact, V::Compact) == V::Full && charblock::altV(V::Icon, V::Icon) == V::Full);
    CHECK(charblock::altV(V::Full, V::Full) == V::Compact);  // no small one known: compact
}

// 3.0.11-beta.141: the time to the level - minutes under an hour, hours and minutes under ten hours, whole hours on
TEST(char_block_durations) {
    CHECK(charblock::duration(50, "год", "хв") == "50 хв" && charblock::duration(0, "год", "хв") == "1 хв");
    CHECK(charblock::duration(125, "год", "хв") == "2 год 5 хв" && charblock::duration(120, "год", "хв") == "2 год");
    CHECK(charblock::duration(768, "год", "хв") == "13 год" && charblock::duration(70000, "год", "хв") == "> 999 год");
}

// 3.0.29-beta.79 (seen in the game: «+2 (0.00 %)», «This session +3 · 0.0 %», «+34/h · ~> 999 h»): what would read as
// nothing is not said
TEST(char_block_nothing_that_reads_as_none) {
    using charblock::ofLevel;
    CHECK(ofLevel(0.0004, ',') == " (0,04\xC2\xA0%)" && ofLevel(0.123, '.') == " (12.3\xC2\xA0%)");
    CHECK(ofLevel(0.00006, ',') == " (0,01\xC2\xA0%)" && ofLevel(0.00004, ',').empty());
    CHECK(ofLevel(-1, ',').empty() && ofLevel(0, ',').empty());
    charblock::Data d = sora();
    d.baseLevel = 47, d.jobLevel = 33;
    d.baseNow = 4431, d.baseNext = 69892, d.basePerHour = 34, d.baseSession = 3, d.baseLast = 2;
    d.jobNow = 32970, d.jobNext = 43088, d.jobPerHour = 4309, d.jobSession = 431, d.jobLast = 15;
    const auto model = [&] {
        return charblock::model(d, texts(), charblock::View::Full, charblock::Look::Bars, false);
    };
    const auto all = [](const std::vector<std::string>& lines) {
        std::string out;
        for (const std::string& l : lines) out += l + "|";
        return out;
    };
    charblock::Model m = model();
    CHECK_EQ(m.baseExp.right, std::string("+34/год"));  // 1 925 hours away
    CHECK_EQ(m.jobExp.right, std::string("+10,0\xC2\xA0%/год \xC2\xB7 ~2 год 21 хв"));
    const std::string base = all(m.baseExp.tip), job = all(m.jobExp.tip);
    CHECK(base.find("За годину +34|") != std::string::npos && base.find("За сесію +3|") != std::string::npos);
    CHECK(base.find("Рівень через") == std::string::npos);
    CHECK(base.find("|До 48 рівня: 65\xC2\xA0" "461|") != std::string::npos);  // .87: not «До рівня 65 461»
    CHECK(job.find("|До 34 рівня: 10\xC2\xA0" "118|") != std::string::npos);
    CHECK(job.find("За годину +4\xC2\xA0" "309 \xC2\xB7 10,0\xC2\xA0%|") != std::string::npos);
    CHECK(job.find("За сесію +431 \xC2\xB7 1,0\xC2\xA0%|") != std::string::npos);
    CHECK(job.find("Рівень через ~2 год 21 хв|") != std::string::npos);
    d.gainBase = 2, d.gainJob = 15, d.gainShown = 1;
    m = model();
    CHECK(m.baseExp.right == "+2" && m.jobExp.right == "+15 (0,03\xC2\xA0%)");
}

// 3.0.24-beta.50 (the audit 28.11, item 8: «+4 очки» a word alone on its line): the free points are buttons - the
// stats' opens «Характеристики», the skills' «Навички»; the other chips (arrows, broken things) words as before
TEST(char_block_free_points_are_buttons) {
    charblock::Data d = sora();
    d.skillPoints = 2;
    d.ammo = 3;
    charblock::Texts t = texts();
    t.ammo = "Стріли";
    const charblock::Model m = charblock::model(d, t, charblock::View::Full, charblock::Look::Bars, false);
    CHECK_EQ(m.points.size(), size_t(3));
    CHECK(m.points.size() == 3 && m.points[0].act == "stats" && m.points[1].act == "skills" && m.points[2].act.empty());
}

// 3.0.27-beta.86 (F208: the game's blue «UP» pictures in the screen's bottom corners after a new level): the block's
// small views show a button for each of them while the game keeps it - the free points, «Характеристики» or «Навички»
TEST(char_block_a_new_level_s_marks_beside_the_small_views) {
    charblock::Data d = sora();
    d.statusPoints = 12;
    d.skillPoints = 1;
    const auto of = [&](charblock::View v) {
        return charblock::model(d, texts(), v, charblock::Look::Rings, false).marks;
    };
    CHECK(of(charblock::View::Icon).empty());  // points left from before: no button of the game's
    d.newBase = d.newJob = true;
    CHECK(of(charblock::View::Full).empty());  // the full block has the points among its own
    for (const charblock::View v : {charblock::View::Icon, charblock::View::Compact}) {
        const std::vector<charblock::Mark> m = of(v);
        CHECK_EQ(m.size(), size_t(2));
        if (m.size() != 2) continue;
        CHECK(m[0].count == "12" && m[0].act == "stats" && m[1].count == "1" && m[1].act == "skills");
        CHECK(m[0].tip.size() == 2 && m[0].tip[0] == "+12 очок" && m[0].tip[1] == "Button 0");
        CHECK(m[1].tip.size() == 2 && m[1].tip[0] == "+1 очко навичок" && m[1].tip[1] == "Button 3");
        CHECK(m[0].left == 0 && m[1].left >= m[0].width + 3);  // side by side, apart
        CHECK(m[0].width > m[1].width);                        // two figures
    }
    d.newBase = false;
    const std::vector<charblock::Mark> job = of(charblock::View::Icon);
    CHECK(job.size() == 1 && job[0].act == "skills" && job[0].left == 0);
    d.skillPoints = 0;  // spent meanwhile: the picture alone
    const std::vector<charblock::Mark> none = of(charblock::View::Icon);
    CHECK(none.size() == 1 && none[0].count.empty() && none[0].width < job[0].width && none[0].tip.size() == 1);
}
