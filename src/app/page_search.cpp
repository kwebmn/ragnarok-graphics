#include <algorithm>
#include <utility>

#include "app/page.hpp"
#include "app/setting_ids.hpp"
#include "core/effect_groups.hpp"
#include "core/settings/catalogue.hpp"
#include "core/settings/effects_layout.hpp"
#include "core/settings/game_settings.hpp"
#include "core/settings/search.hpp"
#include "core/settings/strings.hpp"

namespace uagfx::app {
namespace {

using namespace settings;

constexpr int kGoFirst = 3000;  // + the hit's number: "to its page"

bool isEffects(const IniSetting& s) { return std::string(s.section) == "effects"; }

// The Effects page's group of an [effects] key: the group's own box and strength, an effect's switch, or a check or
// a slider of an effect (its box's group); -1 none.
int effectGroupOf(const std::string& key) {
    for (int g = 0; g < kEffectGroups; ++g) {
        const std::string word = std::string("effects.group_") + effect_groups::groupWord(g);
        if (key == word || key == word + "_strength") return g;
    }
    if (const effect_groups::Member* m = effect_groups::memberOf(key)) return m->group;
    const EffectLayout* fx = effectLayout();
    for (int e = 0; e < effectLayoutCount(); ++e) {
        bool mine = false;
        for (int k = 0; k < kLayoutChecks && fx[e].checks[k]; ++k) mine = mine || key == fx[e].checks[k];
        for (int k = 0; k < 5 && fx[e].sliders[k]; ++k) mine = mine || key == fx[e].sliders[k];
        if (mine)
            if (const effect_groups::Member* m = effect_groups::memberOf(fx[e].box)) return m->group;
    }
    return -1;
}

// 2.6: what the header's search found (core/settings/search) - each row as its page makes it, changed in place
// (the Effects page's rows by that page, the rest by a page of the schema's rows), or its name; under each the
// button to its page, "View › group".
class SearchPage : public Page {
public:
    SearchPage(PageHost& host, std::string query)
        : Page(host), query_(std::move(query)), rows_(makeSettingsPage(host, {})), effects_(makeEffectsPage(host)) {}

    void build(Panel& p) override {
        if (buildList(p)) return;  // 3.0.17-beta.6
        hits_ = findSettings(query_, host_.lang(), host_.mode());
        const Machine machine = host_.model().machine();  // 2.15: what this computer cannot use is not found
        hits_.erase(std::remove_if(hits_.begin(), hits_.end(),
                                   [&](const Hit& h) {
                                       return h.kind == HitKind::Ini &&
                                              !fitsMachine(sectionKey(iniSettings()[h.index]), machine);
                                   }),
                    hits_.end());
        if (hits_.empty()) {
            p.heading(tf(Text::SearchNothing, {query_}));
            return;
        }
        p.heading(tf(Text::SearchFound, {std::to_string(hits_.size()), query_}));
        p.note(t(Text::SearchHow));
        if (hits_.size() >= 80) p.note(tf(Text::SearchMany, {std::to_string(hits_.size())}), Tone::Warn);
        for (size_t n = 0; n < hits_.size(); ++n) {
            const Hit& h = hits_[n];
            p.gap(8);
            if (!buildHit(p, h)) p.note(t(labelOf(h)), Tone::Normal);
            where(p, n);
        }
    }

    // 3.0.21-beta.6 (variant 4, step 4): under a found row - the button to its page, or, for a row that lives in the
    // game, where it is there («У грі: Alt+O → Картинка → Вода»)
    void where(Panel& p, size_t n) {
        const Hit& h = hits_[n];
        if (h.elsewhere && h.kind == HitKind::Ini) {
            const std::string place = gamePlace(iniSettings()[h.index], host_.lang());
            if (!place.empty()) p.note(tf(Text::SearchInGame, {place}), Tone::Normal);
            return;
        }
        if (h.kind == HitKind::Ini) under(p, sectionKey(iniSettings()[h.index]));
        p.buttons({{kGoFirst + int(n), whereOf(h)}});
    }

    // 3.0.28-beta.36: DLSS's own size found with DLSS off - its page has no such row yet, and what brings it
    void under(Panel& p, const std::string& key) {
        const Model& m = host_.model();
        const auto token = [&m](const std::string& k) { return m.token(*findSetting(k)); };
        const SystemInfo& sys = m.system();
        const Under u = hiddenUnder(key, token, !(sys.d3d12Probed && sys.d3d12.ok));
        if (u.key.empty()) return;
        const IniSetting& by = *findSetting(u.key);
        const std::string name = utf8(t(by.label));
        for (size_t i = 0; i < by.choices.size() && i < by.tokens.size(); ++i)
            if (u.want == by.tokens[i]) return void(p.note(tf(Text::SearchUnder, {name, utf8(t(by.choices[i]))})));
        p.note(tf(Text::SearchUnderOn, {name}));
    }

    // 3.0.17-beta.6 (the concept «простой старт»: «Нові можливості», «Лише змінені»): the rows new to the player, or
    // those set otherwise than recommended - each changed in place, its page's button under it
    bool buildList(Panel& p) {
        const bool fresh = query_ == utf8(kNewQuery), changed = query_ == utf8(kChangedQuery);
        if (!fresh && !changed) return false;
        Model& m = host_.model();
        hits_.clear();
        const Machine machine = m.machine();
        for (size_t i = 0; i < iniSettings().size(); ++i) {
            const IniSetting& s = iniSettings()[i];
            if (!inLists(s, machine)) continue;
            const std::string rec = changed ? m.recommended(s) : "";
            if (fresh ? !m.isNew(sectionKey(s)) : rec.empty() || rec == m.token(s)) continue;
            hits_.push_back(Hit{HitKind::Ini, i, placeOf(s), levelOf(s), !inApp(s)});
        }
        const Text head = fresh ? Text::NewListHead : Text::ChangedListHead;
        p.heading(hits_.empty() ? t(fresh ? Text::NewListNone : Text::ChangedListNone)
                                : tf(head, {std::to_string(hits_.size())}));
        if (!hits_.empty()) p.note(t(fresh ? Text::NewListNote : Text::ChangedListNote));
        for (size_t n = 0; n < hits_.size(); ++n) {
            const Hit& h = hits_[n];
            p.gap(8);
            if (!buildHit(p, h)) p.note(t(labelOf(h)), Tone::Normal);
            where(p, n);
        }
        return true;
    }

    void command(int id, int code) override {
        if (id >= kGoFirst && id < kGoFirst + int(hits_.size())) {
            const Hit& h = hits_[size_t(id - kGoFirst)];
            if (code != BN_CLICKED || h.elsewhere) return;
            host_.showView(h.place.view, h.place.tab);
            return;
        }
        const IniSetting* s = settingOfId(id);
        (s && isEffects(*s) ? effects_ : rows_)->command(id, code);
    }

    void scroll(int id, int code, int pos) override {
        const IniSetting* s = settingOfId(id);
        (s && isEffects(*s) ? effects_ : rows_)->scroll(id, code, pos);
    }

private:
    bool buildHit(Panel& p, const Hit& h) {
        if (h.kind == HitKind::Reg) return rows_->buildRow(p, "reg:" + regKey(regSettings()[h.index]));
        if (h.kind != HitKind::Ini) return false;
        const IniSetting& s = iniSettings()[h.index];
        const std::string key = sectionKey(s);
        if (isEffects(s)) return effects_->buildRow(p, key);
        // 3.0.28-beta.35: the safe mode is «Сервіс»'s button - it takes back one the game turned on by itself too
        if (key == "renderer.safe_mode") return false;
        return key != "stats.send" && rows_->buildRow(p, key);  // the answer goes through its own page (its id)
    }

    static Text labelOf(const Hit& h) {
        switch (h.kind) {
            case HitKind::Ini: return iniSettings()[h.index].label;
            case HitKind::Reg: return regSettings()[h.index].label;
            case HitKind::Action: break;
        }
        return actions()[h.index].label;
    }

    std::wstring whereOf(const Hit& h) const {
        std::wstring group;
        const View v = h.place.view;
        if (tabCount(v) > 1) {
            group = t(tabName(v, h.place.tab));
        } else if (h.kind == HitKind::Ini && isEffects(iniSettings()[h.index])) {
            const int g = effectGroupOf(sectionKey(iniSettings()[h.index]));
            if (g >= 0) group = t(effectGroupName(g));
        } else if (partsOf(v, 0).size() > 1 && h.kind != HitKind::Action) {  // Graphics, Game and chat, Service
            group = t(pageName(h.kind == HitKind::Ini ? iniSettings()[h.index].page : regSettings()[h.index].page));
        }
        if (h.kind == HitKind::Ini && sectionKey(iniSettings()[h.index]) == "renderer.safe_mode") group.clear();
        if (group == t(viewName(v))) group.clear();  // not «Сервіс › Сервіс»
        return t(viewName(v)) + (group.empty() ? L"" : L" › " + group) + L"  →";
    }

    std::string query_;
    std::unique_ptr<Page> rows_;     // the schema's and the game key's rows, built and changed as their pages do
    std::unique_ptr<Page> effects_;  // the Effects page's
    std::vector<Hit> hits_;          // this build's
};

}  // namespace

std::unique_ptr<Page> makeSearchPage(PageHost& host, const std::string& query) {
    return std::make_unique<SearchPage>(host, query);
}

}  // namespace uagfx::app
