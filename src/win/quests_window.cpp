#include "win/quests_window.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "core/char_status.hpp"
#include "core/game_camera.hpp"
#include "core/next_step.hpp"
#include "core/quest_log.hpp"
#include "core/quest_towns.hpp"
#include "core/reference_index.hpp"
#include "core/ui_style.hpp"
#include "core/window_stack.hpp"
#include "pad/win/game_window.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"
#include "win/minimap_proto.hpp"
#include "win/quest_progress_win.hpp"
#include "win/real_ddraw.hpp"
#include "win/reference_load.hpp"
#include "win/reference_window.hpp"
#include "win/uaui.hpp"
#include "win/ui_live.hpp"
#include "win/ui_sheet.hpp"
#include "win/way_lead.hpp"
#include "win/window_input.hpp"
#include "win/window_shadow.hpp"
#include "win/words.hpp"

namespace uagfx::win::questswin {
namespace {

namespace ql = uagfx::questlog;
using settings::Text;
using uapad::gamewindow::Blocker;

constexpr ULONGLONG kLookMs = 250;    // how often the character is looked at while it is led
constexpr size_t kFindFrom = 8;       // more quests than fit at once: the search over them
constexpr ULONGLONG kIndexMs = 8000;  // the reference's texts not read by then: the quests by the names there are

const char* kDoc = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw qw" data-style-background-color="ground">
<div class="qhead"><span class="title">{{title}}</span><span class="qtab ctl" data-for="t, i : tabs"
  data-class-on="i == tab" data-event-click="qw_tab(i)">{{t}}</span></div>
<div class="x ctl" data-event-click="qw_close()"><span class="cxa"></span><span class="cxb"></span></div>
<div class="empty" data-if="empty != ''">{{empty}}</div>
<div class="cols" data-if="empty == ''"><div class="qleft"><div class="qfind" data-if="finds"><input class="ctl"
  type="text" data-value="query"/><span class="ph" data-if="query == ''">{{hint}}</span></div>
<div class="none" data-if="none != ''">{{none}}</div>
<div class="qlist"><div class="quest ctl" data-for="q, i : quests" data-class-town="q.town" data-class-open="q.open"
  data-class-on="i == at" data-event-click="qw_pick(i)"><div class="name">{{q.name}}</div><div class="n"
  data-if="q.town">{{q.count}}</div><div class="step" data-if="q.step != ''">{{q.step}}</div><div class="bar"
  data-if="q.step != ''"><div class="fill" data-style-width="q.percent + '%'"></div></div></div></div></div>
<div class="side"><div class="over">{{over}}</div><div class="big">{{heading}}</div>
<div class="words"><div class="d" data-if="body != ''">{{body}}</div>
<div class="note" data-if="note != ''">{{note}}</div>
</div><div class="who" data-if="npc != ''"><div class="name">{{npc}}</div><div class="place">{{place}}</div></div>
<div class="qbtns"><span class="btn main ctl" data-if="way != ''" data-event-click="qw_way()">{{way}}</span><span
  class="btn ctl" data-if="more != ''" data-event-click="qw_more()">{{more}}</span></div></div></div>
<div class="lag" data-if="empty == ''">{{lag}}</div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

struct QuestView {
    Rml::String name, step;
    int percent = 0, count = 0;
    bool town = false, open = false;  // 3.0.27-beta.93: a town's row
    bool operator==(const QuestView& o) const {
        return name == o.name && step == o.step && percent == o.percent && count == o.count && town == o.town &&
               open == o.open;
    }
};

struct State {
    bool open = false, shown = false;
    bool tabChosen = false;  // by the player since it was opened: else the first that has quests
    ULONGLONG openedAt = 0;
    std::vector<ql::Entry> all;
    std::vector<ql::Row> list;  // the tab's rows (3.0.27-beta.93: «Не начато» by towns)
    int sel = -1;               // the chosen quest, a place in `all`
    std::string last;           // the slug of the one shown last
    std::vector<int> towns;     // the towns unfolded
    int here = -1;              // the character's town as the window was opened
    Rml::String found;          // the words `list` was made for
    int generation = -1;
    const void* index = nullptr;
    settings::Lang lang = settings::Lang::Uk;
    bool made = false;           // `all` read since the window was opened
    std::string slug[ql::kTabs];  // the chosen one's of each tab
    // the way
    WayLead way{"quests"};
    std::string ledSlug;
    nextstep::Goal goal;
    nextstep::Now now;
    ULONGLONG lookedAt = 0;
    // the document
    uilive::Window live;
    WindowShadow shadow;
    int tab = 0, at = 0;
    Rml::String query, hint, none;
    bool finds = false;
    Rml::String title, empty, over, heading, body, note, npc, place, wayWords, more, lag, ground = "#0f131bf2";
    std::vector<Rml::String> tabs;
    std::vector<QuestView> quests;
    float k = 1, scale = 1;
};

State& state() {
    static State s;
    return s;
}

const ql::Entry* chosen(const State& s) {
    return s.sel >= 0 && size_t(s.sel) < s.all.size() ? &s.all[size_t(s.sel)] : nullptr;
}

void listOf(State& s) {
    const ql::View view{ql::Tab(s.tab), s.query, s.towns, s.here};
    s.found = s.query;
    s.list = ql::rows(s.all, view, s.lang);
    // the one chosen before; else the first in sight; else (every town folded, nothing found) the one shown last
    const std::vector<int> all = ql::of(s.all, ql::Tab(s.tab));
    int before = -1, first = -1, last = -1;
    for (const int i : all) {
        if (s.all[size_t(i)].slug == s.slug[s.tab]) before = i;
        if (s.all[size_t(i)].slug == s.last) last = i;
    }
    bool seen = false;
    for (const ql::Row& r : s.list) {
        if (r.entry >= 0 && first < 0) first = r.entry;
        seen = seen || (r.entry >= 0 && r.entry == before);
    }
    const bool searching = !s.query.empty();
    s.sel = before >= 0 && (seen || !searching || first < 0) ? before
            : first >= 0 ? first : last >= 0 ? last : all.empty() ? -1 : all.front();
    if (s.sel >= 0) s.last = s.all[size_t(s.sel)].slug;
    s.at = -1;
    for (size_t i = 0; i < s.list.size(); ++i)
        if (s.sel >= 0 && s.list[i].entry == s.sel) s.at = int(i);
}

void clearSearch(State& s) {
    if (s.query.empty()) return;
    s.query.clear();
    s.live.doc.dirty("query");
}

void pickTab(State& s, int tab) {
    s.tab = std::clamp(tab, 0, ql::kTabs - 1);
    s.tabChosen = true;
    clearSearch(s);
    listOf(s);
}

void pickQuest(State& s, int i) {
    if (i < 0 || size_t(i) >= s.list.size()) return;
    const ql::Row row = s.list[size_t(i)];
    if (row.entry < 0) {  // a town: folded or unfolded; found by the search it stays open
        if (!s.query.empty()) return;
        const auto it = std::find(s.towns.begin(), s.towns.end(), row.town);
        if (it != s.towns.end()) s.towns.erase(it);
        else s.towns.push_back(row.town);
        listOf(s);
        return;
    }
    s.at = i, s.sel = row.entry;
    s.slug[s.tab] = s.last = s.all[size_t(row.entry)].slug;
}

bool leads(const State& s, const ql::Entry& e) { return s.way.on() && s.ledSlug == e.slug; }

void wayPressed(State& s) {
    const ql::Entry* e = chosen(s);
    if (!e || !e->way) return;
    if (leads(s, *e)) {
        s.way.stop();
        return;
    }
    s.ledSlug = e->slug;
    s.goal = nextstep::Goal{e->map, e->x, e->y};
    s.lookedAt = 0;
    s.way.start();
    LOG_INFO("quests: %s, step %d of %d - the way asked", e->slug.c_str(), e->step, e->steps);
}

void morePressed(State& s) {
    const ql::Entry* e = chosen(s);
    if (e && !e->card.empty()) referencewin::openQuest(e->card);
}

void closeIt(State& s, const char* why) {
    if (!s.open) return;
    s.open = false;
    LOG_INFO("quests: «Квесты» closed (%s)", why);
}

// The way goes on with the window closed, over the changes of map, till the NPC is near
void wayFrame(State& s) {
    if (!s.way.on()) return;
    const ULONGLONG t = GetTickCount64();
    static nextstep::Goal leg;
    if (t - s.lookedAt >= kLookMs) {
        nextstep::Now n;
        int w = 0, h = 0;
        n.map = readGameMap();
        if (n.map.empty() || !readPlayerCell(n.x, n.y, w, h)) return;
        s.lookedAt = t;
        s.now = n;
        const auto ix = reference::index();
        charstatus::Status c;
        const int zeny = readOwnStatus(c) ? c.zeny : 0;
        leg = !ix ? (n.map == s.goal.map ? s.goal : nextstep::Goal{s.goal.map, -1, -1})
                  : nextstep::leg(*ix, n, s.goal,
                                  n.map == s.goal.map || nextstep::onFoot(*ix, n.map, n.x, n.y, s.goal.map, zeny));
    }
    if (!s.way.frame(s.now, leg)) {
        s.lookedAt = 0;
        return;
    }
    // 3.0.27-beta.93: five cells off through a wall may be fourteen on foot - there once the way itself is walked out
    int px = 0, py = 0;
    if (s.way.on() && s.now.map == s.goal.map && !minimapproto::plotted(px, py) &&
        std::max(std::abs(s.now.x - s.goal.x), std::abs(s.now.y - s.goal.y)) <= 5) {
        LOG_INFO("quests: there - %s %d, %d", s.goal.map.c_str(), s.goal.x, s.goal.y);
        s.way.end();
    }
}

bool make(State& s) {
    return s.live.make("quests", kDoc, [&s](Rml::DataModelConstructor& m) {
        if (auto q = m.RegisterStruct<QuestView>()) {
            q.RegisterMember("name", &QuestView::name);
            q.RegisterMember("step", &QuestView::step);
            q.RegisterMember("percent", &QuestView::percent);
            q.RegisterMember("count", &QuestView::count);
            q.RegisterMember("town", &QuestView::town);
            q.RegisterMember("open", &QuestView::open);
        }
        m.RegisterArray<std::vector<Rml::String>>();
        m.RegisterArray<std::vector<QuestView>>();
        m.Bind("title", &s.title);
        m.Bind("tabs", &s.tabs);
        m.Bind("tab", &s.tab);
        m.Bind("quests", &s.quests);
        m.Bind("at", &s.at);
        m.Bind("query", &s.query);
        m.Bind("hint", &s.hint);
        m.Bind("none", &s.none);
        m.Bind("finds", &s.finds);
        m.Bind("empty", &s.empty);
        m.Bind("over", &s.over);
        m.Bind("heading", &s.heading);
        m.Bind("body", &s.body);
        m.Bind("note", &s.note);
        m.Bind("npc", &s.npc);
        m.Bind("place", &s.place);
        m.Bind("way", &s.wayWords);
        m.Bind("more", &s.more);
        m.Bind("lag", &s.lag);
        m.Bind("ground", &s.ground);
        using Args = const Rml::VariantList&;
        m.BindEventCallback("qw_tab", [](Rml::DataModelHandle, Rml::Event&, Args a) {
            if (!a.empty()) pickTab(state(), a[0].Get<int>());
        });
        m.BindEventCallback("qw_pick", [](Rml::DataModelHandle, Rml::Event&, Args a) {
            if (!a.empty()) pickQuest(state(), a[0].Get<int>());
        });
        m.BindEventCallback("qw_way", [](Rml::DataModelHandle, Rml::Event&, Args) { wayPressed(state()); });
        m.BindEventCallback("qw_more", [](Rml::DataModelHandle, Rml::Event&, Args) { morePressed(state()); });
        m.BindEventCallback("qw_close", [](Rml::DataModelHandle, Rml::Event&, Args) { closeIt(state(), "its cross"); });
    });
}

// The quests anew when the site has answered, the reference is read or the language is another
void read(State& s) {
    const auto ix = reference::index();
    const auto* states = questprogresswin::states();
    const settings::Lang l = language();
    if (!states || (!ix && GetTickCount64() - s.openedAt < kIndexMs)) {
        s.made = false;
        s.all.clear(), s.list.clear(), s.sel = -1;
        return;
    }
    if (s.made && s.generation == questprogresswin::generation() && s.index == ix.get() && s.lang == l) {
        if (s.found != s.query) listOf(s);  // a letter typed
        return;
    }
    const bool opened = !s.made;
    static const std::vector<refquests::Quest> kNone;
    s.all = ql::entries(*states, ix ? ix->quests : kNone, l);
    s.generation = questprogresswin::generation(), s.index = ix.get(), s.lang = l;
    s.made = true;
    if (!s.tabChosen) s.tab = int(ql::of(s.all, ql::Tab::Now).empty() ? ql::Tab::New : ql::Tab::Now);
    if (opened) {  // the character's own town unfolded, the first one where nothing begins
        s.here = ql::townOf(readGameMap());
        s.towns.clear();
        const std::vector<ql::Row> fresh = ql::rows(s.all, {ql::Tab::New, "", {}, s.here}, l);
        if (!fresh.empty()) s.towns.push_back(fresh.front().town);
    }
    listOf(s);
}

Text whyEmpty(const State& s) {
    using Known = questprogresswin::Known;
    switch (questprogresswin::known()) {
        case Known::SignIn: return Text::QuestsSignIn;
        case Known::NotYours: return Text::QuestsNotYours;
        case Known::Failed: return Text::QuestsFailed;
        case Known::Asking: return Text::QuestsAsking;
        case Known::Here: break;
    }
    if (!s.made) return Text::QuestsAsking;
    return s.tab == int(ql::Tab::Now) ? Text::QuestsNoneNow
           : s.tab == int(ql::Tab::New) ? Text::QuestsNoneNew : Text::QuestsNoneDone;
}

void fill(State& s) {
    const auto put = [&s](Rml::String& to, const char* name, const std::string& v) {
        if (to != v) to = v, s.live.doc.dirty(name);
    };
    put(s.title, "title", say(Text::CharOwnQuests));
    put(s.lag, "lag", say(Text::QuestsLag));
    put(s.ground, "ground", uisheet::Sheet::ground(0x0F131B, uistyle::window(), uitheme::Group::Windows));
    std::vector<Rml::String> tabs;
    if (s.made) {
        const Text names[ql::kTabs] = {Text::QuestsNow, Text::QuestsNew, Text::QuestsDone};
        for (int i = 0; i < ql::kTabs; ++i)
            tabs.push_back(settings::fmt(say(names[i]), {std::to_string(ql::of(s.all, ql::Tab(i)).size())}));
    }
    if (tabs != s.tabs) s.tabs = std::move(tabs), s.live.doc.dirty("tabs");
    s.live.doc.dirty("tab");
    s.live.doc.dirty("at");
    std::vector<QuestView> quests;
    for (const ql::Row& r : s.list) {
        QuestView q;
        if (r.entry < 0) {
            q.name = r.name, q.count = r.count, q.town = true, q.open = r.open;
            quests.push_back(std::move(q));
            continue;
        }
        const ql::Entry& e = s.all[size_t(r.entry)];
        q.name = e.title;
        if (e.tab == ql::Tab::Now)
            q.step = settings::fmt(say(Text::QuestsStep), {std::to_string(e.step), std::to_string(e.steps)});
        q.percent = e.percent;
        quests.push_back(std::move(q));
    }
    if (!(quests == s.quests)) s.quests = std::move(quests), s.live.doc.dirty("quests");
    const bool finds = !s.query.empty() || ql::of(s.all, ql::Tab(s.tab)).size() > kFindFrom;
    if (finds != s.finds) s.finds = finds, s.live.doc.dirty("finds");
    put(s.hint, "hint", say(Text::QuestsFind));
    put(s.none, "none", s.list.empty() && finds ? std::string(say(Text::QuestsFindNone)) : std::string());
    const ql::Entry* e = chosen(s);
    put(s.empty, "empty", e ? std::string() : say(whyEmpty(s)));
    if (!e) return;
    put(s.over, "over", e->over);
    put(s.heading, "heading", e->heading);
    put(s.body, "body", e->text);
    put(s.note, "note", e->note);
    const auto ix = reference::index();
    const bool npc = !e->npc.empty() && !e->map.empty() && e->x >= 0;
    put(s.npc, "npc", npc ? e->npc : std::string());
    put(s.place, "place", npc ? (ix ? refindex::mapTitle(*ix, e->map) : e->map) + ", " + std::to_string(e->x) + ", " +
                                    std::to_string(e->y)
                              : std::string());
    put(s.wayWords, "way", !e->way ? std::string() : say(leads(s, *e) ? Text::QuestsWayOff : Text::QuestsWay));
    put(s.more, "more", e->card.empty() ? std::string() : say(Text::QuestsMore));
}

}  // namespace

bool isOpen() { return state().open; }

void toggle(const char* why) {
    State& s = state();
    if (s.open) return closeIt(s, why);
    s.open = true;
    s.tabChosen = s.made = false;
    clearSearch(s);
    s.openedAt = GetTickCount64();
    LOG_INFO("quests: «Квесты» opened (%s)", why);
}

void frame(HWND game, bool on, double k, int targetWidth, int targetHeight) {
    State& s = state();
    const bool world = game && k > 0 && targetWidth > 0 && targetHeight > 0 && inGameWorld();
    if (!on) closeIt(s, "[interface] quests = 0"), s.way.stop();
    // out of the world, not a map's loading: the way was that character's
    if (!world && read32(camera::kModeMgr + camera::kModeType) != 1) s.open = false, s.way.stop();
    if (world) wayFrame(s);
    const bool want = world && s.open && uaui::ready();
    if (want && make(s)) {
        s.k = float(k);
        s.scale = uistyle::partScale(k);
        read(s);
        fill(s);
    }
    const bool show = want && s.live.made();
    if (!show && s.shown) uapad::gamewindow::setBlocked(Blocker::Quests, nullptr, nullptr, false);
    s.shown = show;
    const auto place = [targetWidth, targetHeight](int w, int h, int& x, int& y) {
        x = std::max(0, (targetWidth - w) / 2);
        y = std::max(0, (targetHeight - h) * 2 / 5);
    };
    if (s.live.made()) s.live.frame(show, place, int(winstack::Win::Quests), ".qtab, .quest, .btn, .x");
    int x = 0, y = 0, w = 0, h = 0;
    RECT client{};
    if (!show || !s.live.box(x, y, w, h) || !GetClientRect(game, &client)) return;
    const RECT r = clientBox(client, targetWidth, targetHeight, float(x), float(y), float(w), float(h));
    uapad::gamewindow::setBlocked(Blocker::Quests, game, &r, false);
}

bool shown() { return state().shown; }

void draw(FrameRecord& record, gpu::Renderer& renderer) {
    State& s = state();
    if (s.live.shown) s.live.draw(s.shadow, record, renderer, s.scale, s.k);
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    State& s = state();
    if (!s.live.shown || !s.live.mouse(game, m, wp, lp)) return false;
    result = 0;
    return true;
}

bool box(int& x, int& y, int& w, int& h) { return state().shown && state().live.box(x, y, w, h); }

bool close() {
    if (!state().shown) return false;
    closeIt(state(), "the windows' stack");
    return true;
}

}  // namespace uagfx::win::questswin
