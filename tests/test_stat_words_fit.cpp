#include "core/settings/strings.hpp"
#include "core/stat_window.hpp"
#include "test.hpp"

#include <cstdio>
#include <set>
#include <string>
#include <vector>

using namespace uagfx;

// 3.0.27-beta.84 (F201, seen live 26.12 in Ukrainian and Russian: «План лише показує: очки вкладаєте ви самі кнопкою
// + на…» cut at the column's end): every word of «Характеристики» has the room it needs - in each language, on each
// tab, with each row explained, for characters whose lines are the longest

namespace {

statwin::Data hero(int job, int weapon, int other) {
    statwin::Data d;
    const int base[6] = {99, 97, 81, 72, 88, 60}, bonus[6] = {25, 27, 16, 16, 21, 16};
    for (int i = 0; i < 6; ++i) {
        d.base[i] = base[i];
        d.bonus[i] = bonus[i];
        d.need[i] = 11;
    }
    d.free = 1;
    d.atk = 1443, d.atk2 = 125, d.matkMin = 1188, d.matkMax = 1688, d.hit = 261, d.crit = 33;
    d.def = 58, d.def2 = 107, d.mdef = 40, d.mdef2 = 107, d.flee = 303, d.flee2 = 11, d.aspd = 171;
    d.job = job, d.baseLevel = 99, d.jobLevel = 70, d.hpMost = 26972, d.spMost = 2562;
    d.weight = 11066, d.weightMost = 17970;
    d.weapon = weapon, d.other = other;
    for (int i = 0; i < statwin::kPlanBuffs; ++i) d.learned[i] = 10, d.buffNow[i] = i % 2 == 0;
    d.map = "prt_fild08";
    d.mapMobs = {{1002, 1, 50, "Poring"}, {1261, 38, 4080, "Wild Rose"}, {1107, 9, 164, "Baby Desert Wolf"}};
    return d;
}

// Two words drawn over each other: their letters' boxes, by the width measured and the side they keep to (a chip with
// a ground of its own lies over what is under it on purpose)
bool crossed(const statwin::Words& a, const statwin::Words& b, const statwin::Measure& m) {
    if (a.groundA > 0 || b.groundA > 0) return false;
    const auto drawn = [&](const statwin::Words& w) {
        const float wide = m(w.text, w.px, w.bold), room = w.box.w - wide;
        const float x = w.box.x + (w.align == statwin::Align::Right    ? room
                                   : w.align == statwin::Align::Center ? room / 2
                                                                       : 0);
        return panel::Box{x, w.box.y + w.box.h / 2 - w.px * 0.4f, wide, w.px * 0.8f};
    };
    const panel::Box p = drawn(a), q = drawn(b);
    return p.x < q.x + q.w && q.x < p.x + p.w && p.y < q.y + q.h && q.y < p.y + p.h;
}

}  // namespace

TEST(stat_words_have_the_room_they_need) {
    const statwin::Measure measure(panel::wordsWidth);
    std::set<std::string> told;
    int words = 0;
    for (const settings::Lang lang : {settings::Lang::En, settings::Lang::Uk, settings::Lang::Ru}) {
        const statwin::Texts t = statwin::textsIn(lang);
        const std::vector<statwin::Row> battle = statwin::battleRows(hero(4011, 7, 0), t);
        for (const statwin::Data& d : {hero(4013, 1, 1), hero(4011, 7, 0), hero(24, 21, 0), hero(4008, 5, 0)})
            for (int tab = 0; tab < statwin::kTabs; ++tab)
                for (int item = -1; item < statwin::kStats + int(battle.size()); ++item) {
                    if (tab != 0 && item >= 0) break;  // the panel of the rows is the first tab's
                    statwin::Show sh;
                    sh.plan = statwin::planFrom(d);
                    if (item >= 0 && item < statwin::kStats) sh.hoverRow = item;
                    if (item >= statwin::kStats) sh.hoverBattle = item - statwin::kStats;
                    const statwin::Layout L = statwin::layout(0, 0, 1.0f, d, t, measure, tab, d.job);
                    const std::vector<statwin::Words> all = statwin::words(L, d, sh, t, measure);
                    for (size_t i = 0; i < all.size(); ++i)
                        for (size_t k = 0; k < i; ++k)
                            if (crossed(all[i], all[k], measure))
                                told.insert(std::string(settings::langToken(lang)) + ", tab " + std::to_string(tab) +
                                            ": over each other - " + all[k].text + " | " + all[i].text);
                    for (const statwin::Words& w : all) {
                        ++words;
                        const float need = measure(w.text, w.px, w.bold);
                        if (need <= w.box.w + 0.5f) continue;
                        char line[400];
                        std::snprintf(line, sizeof line, "%s, tab %d: %.0f of %.0f - %s",
                                      settings::langToken(lang), tab, need, w.box.w, w.text.c_str());
                        told.insert(line);
                    }
                }
    }
    for (const std::string& line : told) std::printf("  %s\n", line.c_str());
    CHECK(words > 5000);
    CHECK(told.empty());
}
