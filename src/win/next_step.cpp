#include "win/next_step.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "core/game_camera.hpp"
#include "core/char_status.hpp"
#include "core/layout.hpp"
#include "core/next_step.hpp"
#include "core/reference_index.hpp"
#include "core/reference_route.hpp"
#include "core/ui_style.hpp"
#include "core/window_stack.hpp"
#include "pad/win/game_window.hpp"
#include "win/buff_column.hpp"
#include "win/char_block.hpp"
#include "win/char_figure.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/hero_picture.hpp"
#include "win/hud_edit.hpp"
#include "win/item_lists.hpp"
#include "win/log.hpp"
#include "win/minimap_proto.hpp"
#include "win/npc_talk.hpp"
#include "win/paths.hpp"
#include "win/real_ddraw.hpp"
#include "win/reference_load.hpp"
#include "win/setting_edit.hpp"
#include "win/shared_files.hpp"
#include "win/tracker.hpp"
#include "win/uaui.hpp"
#include "win/ui_live.hpp"
#include "win/ui_sheet.hpp"
#include "win/window_input.hpp"
#include "win/window_shadow.hpp"
#include "win/words.hpp"

namespace uagfx::win::nextstepwin {
namespace {

namespace ns = uagfx::nextstep;
using settings::Text;
using uapad::gamewindow::Blocker;

constexpr uint32_t kSkillList = 0x771148 + 0x2D8;  // the session's skills (win/skill_window)
constexpr int kBasicSkill = 1;                     // NV_BASIC
constexpr uint32_t kItemsCommand = 0x80, kStatsCommand = 0x7E, kSkillsCommand = 0x82;  // win/char_block pressGame
constexpr ULONGLONG kLookMs = 250;      // how often the character is looked at
constexpr ULONGLONG kGoodbyeMs = 9000;  // how long the hidden card says where it is brought back

const char* kCard = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="nsc" data-style-background-color="ground">
<div class="h"><span class="of">{{of}}</span>{{head}}</div>
<div class="t" data-if="title != ''">{{title}}</div>
<div class="d">{{body}}</div>
<div class="p" data-if="counted"><div data-for="g : segments" data-attr-class="g"></div></div>
<div class="r" data-if="button != '' || hide != ''"><span class="btn main ctl" data-if="button != ''"
  data-event-click="ns_go()">{{button}}</span><span class="btn plain ctl" data-if="hide != ''"
  data-event-click="ns_hide()">{{hide}}</span></div>
</body></rml>)RML";

const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw nsw" data-class-choice="choice" data-style-background-color="ground">
<div class="head gold">{{head}}</div>
<div class="big">{{title}}</div>
<div class="msg">{{body}}</div>
<div class="jobs" data-if="choice"><div class="job ctl" data-for="j, i : jobs" data-class-on="i == at"
  data-event-click="ns_pick(i)"><img data-if="j.pic != ''" data-attr-src="j.pic"/><div class="words">
  <div class="name">{{j.name}}</div><div class="line">{{j.line}}</div>
  <div class="town">{{j.town}}</div></div></div></div>
<div class="note" data-if="choice">{{note}}</div>
<div class="btns"><span class="btn main ctl" data-event-click="ns_yes()">{{yes}}</span><span class="btn ctl"
  data-event-click="ns_no()">{{no}}</span></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

struct JobView {
    Rml::String name, line, town, pic;
};

enum class Ask : uint8_t { None, Played, Profession };

struct State {
    // the file and the character
    bool read = false;
    ns::File file;
    std::string who;  // its key in the file; "" none
    ns::Now now;
    bool known = false;  // `now` is this character's (observe() may compare)
    ULONGLONG lookedAt = 0;
    bool metElmeen = false;
    std::string field, fieldMap;  // where to gain levels: for `fieldLevel`, looked for from `fieldMap`
    int fieldLevel = 0;
    const void* fieldIndex = nullptr;
    ns::Card card;
    // the way
    bool leading = false;
    ns::Goal ledTo;
    // the card's document
    uaui::Doc doc;
    Rml::String head, of, title, body, button, hide, ground = "#0f131bf2";
    bool counted = false;
    std::vector<Rml::String> segments;
    bool cardShown = false;
    int x = 0, y = 0, w = 0, h = 0;
    ULONGLONG goodbyeUntil = 0;
    // the window
    uilive::Window live;
    WindowShadow shadow;
    Ask ask = Ask::None, asked = Ask::None;
    bool putOff = false;       // the question closed with no answer: not again till the next time in the world
    bool offered = false;      // the choice came up by itself once
    bool windowShown = false;
    int at = 0;
    bool choice = false;
    Rml::String wHead, wTitle, wBody, wNote, yes, no, wGround = "#10141cf0";
    std::vector<JobView> jobs;
    CharFigures figures;
    std::array<std::string, ns::kGuildCount> picSrc;
    const Config* config = nullptr;
    std::string iniPath;
    bool on = false;
    float k = 1, scale = 1;
    int targetW = 0, targetH = 0;
};

State& state() {
    static State s;
    return s;
}

std::string filePath() { return layout::join(gameDir(), layout::kNextStep); }

void readFile(State& s) {
    if (s.read) return;
    s.read = true;
    std::string text;
    if (readTextFile(filePath(), text)) s.file = ns::parse(text);
}

void keep(const State& s) {
    if (!writeFileAtomic(filePath(), ns::text(s.file))) LOG_INFO("next step: %s cannot be written", filePath().c_str());
}

ns::Kept* kept(State& s) {
    const auto it = s.file.chars.find(s.who);
    return s.who.empty() || it == s.file.chars.end() ? nullptr : &it->second;
}

int basicSkill() {
    const uint32_t head = read32(kSkillList);
    if (!head) return 0;
    uint32_t node = read32(head);
    for (int n = 0; node && node != head && n < 600; ++n, node = read32(node)) {
        int32_t r[4] = {};  // its id the second number, its level the fourth (win/skill_window)
        if (!readGame(node + 8, r, sizeof r)) break;
        if (r[1] == kBasicSkill) return r[3];
    }
    return 0;
}

bool look(ns::Now& n, bool& dead) {
    charstatus::Status c;
    int w = 0, h = 0;
    if (!readOwnStatus(c) || c.baseLevel <= 0) return false;
    dead = c.hp <= 0;
    n.map = readGameMap();
    if (n.map.empty() || !readPlayerCell(n.x, n.y, w, h)) return false;
    n.job = heropicture::own().job;
    n.baseLevel = c.baseLevel, n.jobLevel = c.jobLevel, n.baseExp = c.baseExp;
    n.statusPoints = c.statusPoints, n.skillPoints = c.skillPoints;
    n.basicSkill = basicSkill();
    itemlists::gear(n.worn, n.wearable);
    return true;
}

// Where to gain levels: looked for once a stretch of levels, and anew from another town
void findField(State& s) {
    const auto ix = reference::index();
    if (!ix) return;
    const auto here = ix->maps.find(s.now.map);
    const bool town = here != ix->maps.end() &&
                      std::find(here->second.flags.begin(), here->second.flags.end(), "nopenalty") !=
                          here->second.flags.end();
    const bool anew = s.fieldIndex != ix.get() || std::abs(s.now.baseLevel - s.fieldLevel) >= 3 ||
                      (s.field.empty() && s.fieldMap != s.now.map) || (town && s.fieldMap != s.now.map);
    if (!anew) return;
    s.field = ns::field(*ix, s.now.map, s.now.x, s.now.y, s.now.baseLevel);
    s.fieldIndex = ix.get(), s.fieldLevel = s.now.baseLevel, s.fieldMap = s.now.map;
    LOG_INFO("next step: from %s at level %d - %s", s.now.map.c_str(), s.now.baseLevel,
             s.field.empty() ? "no field near" : s.field.c_str());
}

// The way there: the card's own from its button's press on, from one goal of a step to the next; taken away by the
// player (its cross in the tracker, another way set) it is theirs again
void stopWay(State& s) {
    if (!s.leading) return;
    s.leading = false;
    std::string to;
    bool walk = true;
    int x = 0, y = 0;
    if (s.ledTo.x >= 0 && minimapproto::plotted(x, y) && x == s.ledTo.x && y == s.ledTo.y) minimapproto::clearPlot();
    if (s.ledTo.x < 0 && minimapproto::following(to, walk) && to == s.ledTo.map) minimapproto::unfollow();
    s.ledTo = ns::Goal{};
}

void wayFrame(State& s) {
    if (!s.leading) return;
    const ns::Goal& g = s.card.goal;
    std::string to;
    bool walk = true;
    int x = 0, y = 0;
    const bool near_ = g.x >= 0 && std::max(std::abs(s.now.x - g.x), std::abs(s.now.y - g.y)) <= 5;
    const bool shown = g.x >= 0 ? near_ || minimapproto::plotted(x, y)
                                : minimapproto::following(to, walk) && to == g.map;
    const ns::WayTurn turn = ns::wayTurn(g, s.ledTo, s.now.map, readGameMap(), shown);
    if (turn == ns::WayTurn::Wait) {  // F219: another map - looked at in the next frame, its card's way then
        s.lookedAt = 0;
        return;
    }
    if (s.card.act != ns::Act::Way || g.map.empty()) return stopWay(s);
    if (turn == ns::WayTurn::Make) {
        if (!minimapproto::hasMap(s.now.map)) return;  // the minimap has not the new map yet
        if (g.x >= 0) {
            if (minimapproto::following(to, walk)) minimapproto::unfollow();
            if (!minimapproto::plotTo(g.x, g.y)) return;
        } else {
            minimapproto::clearPlot();
            const auto ix = reference::index();
            charstatus::Status c;
            const int zeny = readOwnStatus(c) ? c.zeny : 0;
            const bool foot = !ix || ns::onFoot(*ix, s.now.map, s.now.x, s.now.y, g.map, zeny);
            minimapproto::follow(g.map, foot);
        }
        s.ledTo = g;
        LOG_INFO("next step: the way to %s %d, %d", g.map.c_str(), g.x, g.y);
        return;
    }
    if (turn == ns::WayTurn::Lost) s.leading = false, s.ledTo = ns::Goal{};  // the player took it away
}

void hideForGood(State& s, const char* why) {
    stopWay(s);
    s.goodbyeUntil = GetTickCount64() + kGoodbyeMs;
    LOG_INFO("next step: hidden (%s) - [interface] next_step = 0", why);
    if (s.config) settingedit::set(s.iniPath, *s.config, "interface.next_step", "0");
}

void go(State& s) {
    LOG_INFO("next step: step %d's button", int(s.card.step) + 1);
    switch (s.card.act) {
        case ns::Act::Way:
            s.leading = true;
            s.ledTo = ns::Goal{};
            wayFrame(s);
            break;
        case ns::Act::Bag: charpanel::pressGame(kItemsCommand); break;
        case ns::Act::Stats: charpanel::pressGame(kStatsCommand); break;
        case ns::Act::Skills: charpanel::pressGame(kSkillsCommand); break;
        case ns::Act::Choose: s.ask = Ask::Profession; break;
        case ns::Act::Close:
        case ns::Act::None: break;
    }
}

void hidePressed(State& s) {
    ns::Kept* k = kept(s);
    if (s.card.step == ns::Step::Level && k) {  // «Понятно»: this character's last card
        k->finished = true;
        keep(s);
        stopWay(s);
        LOG_INFO("next step: finished");
        return;
    }
    hideForGood(s, "its button");
}

void answer(State& s, bool yes) {
    if (s.ask == Ask::Played) {
        s.file.asked = true;
        keep(s);
        LOG_INFO("next step: the first question - %s", yes ? "a newcomer" : "knows the game");
        if (!yes) hideForGood(s, "the first question");
    } else if (s.ask == Ask::Profession) {
        ns::Kept* k = kept(s);
        if (yes && k) {
            k->chosen = std::clamp(s.at, 0, ns::kGuildCount - 1);
            keep(s);
            s.lookedAt = 0;
            s.leading = true;  // the way to its guild at once
            s.ledTo = ns::Goal{};
            LOG_INFO("next step: the profession %d chosen", ns::kGuilds[size_t(k->chosen)].job);
        }
    }
    s.ask = Ask::None;
}

void unblock(Blocker b) { uapad::gamewindow::setBlocked(b, nullptr, nullptr, false); }

void block(const State& s, HWND game, Blocker b, int x, int y, int w, int h) {
    RECT client{};
    if (s.targetW <= 0 || s.targetH <= 0 || !GetClientRect(game, &client)) return;
    const RECT r = clientBox(client, s.targetW, s.targetH, float(x), float(y), float(w), float(h));
    uapad::gamewindow::setBlocked(b, game, &r, false);
}

void hideCard(State& s) {
    if (s.cardShown) unblock(Blocker::NextStep);
    s.cardShown = false;
    if (s.doc.made()) s.doc.show(false);
}

// What the card says: the step, or where a hidden one is brought back
void fillCard(State& s, bool goodbye) {
    const settings::Lang l = language();
    Rml::String head = say(Text::NextHead), of, title, body, button, hide;
    std::vector<Rml::String> segments;
    bool counted = false;
    if (goodbye) {
        body = say(Text::NextBack);
    } else {
        const ns::Card& c = s.card;
        title = settings::fmt(settings::tr(l, c.title), {c.titleArg});
        std::string arg = c.bodyArg;
        const auto ix = reference::index();
        const ns::Kept* k = kept(s);
        if (c.body == Text::NextGuildBody && k && k->chosen >= 0)
            arg = settings::tr(l, ns::kGuilds[size_t(k->chosen)].town);
        if (c.body == Text::NextLevelBody) arg = ix ? refindex::mapTitle(*ix, s.field) : s.field;
        body = settings::fmt(settings::tr(l, c.body), {arg});
        if (c.act != ns::Act::None) button = settings::tr(l, c.button);
        hide = say(c.step == ns::Step::Level ? Text::NextThanks : Text::NextHide);
        counted = int(c.step) < ns::kSteps;
        if (counted) {
            of = settings::fmt(say(Text::NextOf), {std::to_string(int(c.step) + 1), std::to_string(ns::kSteps)});
            for (int i = 0; i < ns::kSteps; ++i)
                segments.push_back(i == int(c.step) ? "now" : c.done[size_t(i)] ? "done" : "left");
        }
    }
    const Rml::String ground = uisheet::Sheet::ground(0x0F131B, uistyle::window(), uitheme::Group::Hud);
    if (head == s.head && of == s.of && title == s.title && body == s.body && button == s.button && hide == s.hide &&
        ground == s.ground && counted == s.counted && segments == s.segments)
        return;
    s.head = head, s.of = of, s.title = title, s.body = body, s.button = button, s.hide = hide;
    s.ground = ground, s.counted = counted, s.segments = segments;
    s.doc.dirtyAll();
}

bool makeCard(State& s) {
    return s.doc.made() || s.doc.make("nextstep", kCard, [&s](Rml::DataModelConstructor& m) {
        m.RegisterArray<std::vector<Rml::String>>();
        m.Bind("head", &s.head);
        m.Bind("of", &s.of);
        m.Bind("title", &s.title);
        m.Bind("body", &s.body);
        m.Bind("button", &s.button);
        m.Bind("hide", &s.hide);
        m.Bind("ground", &s.ground);
        m.Bind("counted", &s.counted);
        m.Bind("segments", &s.segments);
        m.BindEventCallback("ns_go", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { go(state()); });
        m.BindEventCallback("ns_hide",
                            [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { hidePressed(state()); });
    });
}

// Under the minimap; left of the buffs' column when there is one; under the tracker where it stands there
void placeCard(State& s) {
    const int gap = int(std::lround(8 * s.scale));
    int right = s.targetW - int(std::lround(10 * s.scale)), top = int(std::lround(150 * s.k));
    int mx = 0, my = 0, mw = 0, mh = 0;
    if (minimapproto::panelBox(mx, my, mw, mh)) right = mx + mw, top = my + mh + gap;
    int bx = 0, by = 0;
    if (buffcolumn::glassBox(bx, by)) right = bx - gap, top = by;
    s.x = right - s.w, s.y = top;
    int tx = 0, ty = 0, tw = 0, th = 0;
    if (trackerwin::box(tx, ty, tw, th) && tx < s.x + s.w && s.x < tx + tw && ty < s.y + s.h && s.y < ty + th)
        s.y = ty + th + gap;
    s.x = std::clamp(s.x, 0, std::max(0, s.targetW - s.w));
    s.y = std::clamp(s.y, 0, std::max(0, s.targetH - s.h));
    hudedit::place(hudlayout::Part::NextStep, s.k, s.targetW, s.targetH, s.w, s.h, s.x, s.y);
}

void cardFrame(State& s, HWND game, bool on) {
    const bool goodbye = GetTickCount64() < s.goodbyeUntil;
    const bool show = goodbye || (on && kept(s) && s.card.step != ns::Step::None && s.ask != Ask::Played);
    hudedit::setPartOff(hudlayout::Part::NextStep, !show);  // no frame for it while there is none to arrange
    if (!show || !uaui::ready() || !makeCard(s)) return hideCard(s);
    fillCard(s, goodbye);
    s.doc.zoom(hudedit::sizeOf(hudlayout::Part::NextStep));
    s.doc.show(true);
    s.doc.layNow();
    int x = 0, y = 0;
    if (!s.doc.box(x, y, s.w, s.h)) return hideCard(s);
    placeCard(s);
    s.doc.place(s.x, s.y);
    s.doc.raise(4);
    s.cardShown = true;
    block(s, game, Blocker::NextStep, s.x, s.y, s.w, s.h);
}

bool makeWindow(State& s) {
    return s.live.make("next step", kLive, [&s](Rml::DataModelConstructor& m) {
        if (auto j = m.RegisterStruct<JobView>()) {
            j.RegisterMember("name", &JobView::name);
            j.RegisterMember("line", &JobView::line);
            j.RegisterMember("town", &JobView::town);
            j.RegisterMember("pic", &JobView::pic);
        }
        m.RegisterArray<std::vector<JobView>>();
        m.Bind("jobs", &s.jobs);
        m.Bind("at", &s.at);
        m.Bind("choice", &s.choice);
        m.Bind("head", &s.wHead);
        m.Bind("title", &s.wTitle);
        m.Bind("body", &s.wBody);
        m.Bind("note", &s.wNote);
        m.Bind("yes", &s.yes);
        m.Bind("no", &s.no);
        m.Bind("ground", &s.wGround);
        m.BindEventCallback("ns_yes",
                            [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { answer(state(), true); });
        m.BindEventCallback("ns_no",
                            [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { answer(state(), false); });
        m.BindEventCallback("ns_pick", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
            if (!a.empty()) state().at = std::clamp(a[0].Get<int>(), 0, ns::kGuildCount - 1);
        });
    });
}

// The six as the player's own character would look (its sex, its hair), one new figure a frame
void fillJobs(State& s) {
    const settings::Lang l = language();
    const heropicture::Looks me = heropicture::own();
    const int side = int(std::lround(96 * uaui::dp()));
    s.figures.nextFrame();
    std::vector<JobView> jobs;
    for (int i = 0; i < ns::kGuildCount; ++i) {
        const ns::Guild& g = ns::kGuilds[size_t(i)];
        charinfo::Info who;
        who.job = g.job, who.hair = me.head, who.hairColour = me.colour;
        const panel::Picture* p = s.figures.of(who, me.sex, side, true);
        jobs.push_back(JobView{settings::tr(l, g.name), settings::tr(l, g.line), settings::tr(l, g.town),
                               p ? uaui::picture(p, uaui::stamp(p), s.picSrc[size_t(i)]) : Rml::String()});
    }
    const bool same = jobs.size() == s.jobs.size() &&
                      std::equal(jobs.begin(), jobs.end(), s.jobs.begin(), [](const JobView& a, const JobView& b) {
                          return a.name == b.name && a.line == b.line && a.town == b.town && a.pic == b.pic;
                      });
    if (!same) s.jobs = std::move(jobs), s.live.doc.dirty("jobs");
}

void windowFrame(State& s, HWND game, bool world) {
    const bool want = world && s.ask != Ask::None && uaui::ready();
    if (want && makeWindow(s)) {
        const settings::Lang l = language();
        const bool choice = s.ask == Ask::Profession;
        const auto put = [&s](Rml::String& to, const char* name, const Rml::String& v) {
            if (to != v) to = v, s.live.doc.dirty(name);
        };
        if (choice != s.choice) s.choice = choice, s.live.doc.dirty("choice");
        if (choice) fillJobs(s);
        put(s.wHead, "head", choice ? say(Text::NextHead) : say(Text::NextAskHead));
        put(s.wTitle, "title", choice ? say(Text::NextChooseAsk) : say(Text::NextAskTitle));
        put(s.wBody, "body", choice ? say(Text::NextChooseLead) : say(Text::NextAskBody));
        put(s.wNote, "note", say(Text::NextChooseNote));
        put(s.yes, "yes",
            choice ? Rml::String(settings::tr(l, ns::kGuilds[size_t(s.at)].become)) : say(Text::NextAskNew));
        put(s.no, "no", choice ? say(Text::NextLater) : say(Text::NextAskOld));
        put(s.wGround, "ground", uisheet::Sheet::ground(0x0F131B, uistyle::window(), uitheme::Group::Windows));
        s.live.doc.dirty("at");
    }
    const bool show = want && s.live.made();
    if (!show && s.windowShown) {
        unblock(Blocker::NextStepAsk);
        if (s.ask == Ask::None) s.figures.clear(), s.jobs.clear(), s.picSrc = {};
    }
    s.windowShown = show;
    const auto place = [&s](int w, int h, int& x, int& y) {  // in the middle; the question under the character
        x = (s.targetW - w) / 2;
        y = s.ask == Ask::Played ? int(std::lround(float(s.targetH) * 0.56f)) : (s.targetH - h) / 2;
        y = std::clamp(y, 0, std::max(0, s.targetH - h));
    };
    if (s.live.made()) s.live.frame(show, place, int(winstack::Win::NextStep), ".job, .btn");
    int x = 0, y = 0, w = 0, h = 0;
    if (show && s.live.box(x, y, w, h)) block(s, game, Blocker::NextStepAsk, x, y, w, h);
}

void gone(State& s) {  // out of the world, or another character
    stopWay(s);
    s.who.clear();
    s.known = s.metElmeen = s.putOff = s.offered = false;
    s.ask = Ask::None;
    s.card = ns::Card{};
    s.lookedAt = 0;
    s.field.clear(), s.fieldMap.clear();
    s.fieldLevel = 0;
}

// 3.0.27-beta.91 (F222): to the guild's room, not its map alone - doors within the map on the way
void toGuild(State& s, const ns::Kept& k) {
    const ns::Guild& g = ns::kGuilds[size_t(std::clamp(k.chosen, 0, ns::kGuildCount - 1))];
    const auto ix = reference::index();
    if (!ix || s.card.goal.map != g.map) return;  // the training ground's way out goes first
    charstatus::Status c;
    const int zeny = readOwnStatus(c) ? c.zeny : 0;
    const bool foot = s.now.map == g.map || ns::onFoot(*ix, s.now.map, s.now.x, s.now.y, g.map, zeny);
    s.card.goal = ns::leg(*ix, s.now, ns::Goal{g.map, g.x, g.y}, foot);
}

void lookFrame(State& s) {
    const ULONGLONG t = GetTickCount64();
    if (t - s.lookedAt < kLookMs) return;
    s.lookedAt = t;
    ns::Now n;
    bool dead = false;
    if (!look(n, dead)) return;
    const bool busy = dead || npcwin::shown();
    const std::string who = ns::keyOf(readOwnName());
    if (who.empty()) return;
    if (who != s.who) {
        gone(s);
        s.who = who;
        s.lookedAt = t;
    }
    ns::Kept* k = kept(s);
    if (ns::asks(s.file, n)) {
        s.now = n;
        // 3.0.27-beta.90 (F220): not over the game's «dead» menu nor an NPC's talk - after them
        if (!s.putOff) s.ask = busy ? Ask::None : Ask::Played;
        return;
    }
    if (!ns::leads(k, n)) {
        s.card = ns::Card{};
        s.now = n;
        return;
    }
    if (!k) {
        k = &(s.file.chars[who] = ns::begin(n));
        keep(s);
        LOG_INFO("next step: a newcomer met at %s, level %d / %d", n.map.c_str(), n.baseLevel, n.jobLevel);
    } else if (s.known && ns::observe(*k, s.now, n)) {
        keep(s);
    }
    s.now = n;
    s.known = true;
    if (n.map != "new_zone02") s.metElmeen = false;
    else if (npcwin::shown() && std::abs(n.x - 17) <= 6 && std::abs(n.y - 182) <= 6) s.metElmeen = true;
    findField(s);
    const ns::Step was = s.card.step;
    s.card = ns::card(*k, n, s.field, s.metElmeen);
    if (s.card.step == ns::Step::Guild) toGuild(s, *k);
    if (s.card.step != was)
        LOG_INFO("next step: step %d at %s, level %d / %d", int(s.card.step) + 1, n.map.c_str(), n.baseLevel,
                 n.jobLevel);
    if (s.card.step == ns::Step::Choose && !s.offered && s.ask == Ask::None && !busy) {
        s.offered = true;
        s.ask = Ask::Profession;
    }
    if (s.card.step != ns::Step::Choose && s.ask == Ask::Profession) s.ask = Ask::None;
    if (s.ask == Ask::Played) s.ask = Ask::None;
}

}  // namespace

void frame(HWND game, bool on, const Config& config, const std::string& iniPath, double k, int targetWidth,
           int targetHeight) {
    State& s = state();
    s.config = &config;
    if (s.iniPath != iniPath) s.iniPath = iniPath;
    if (on != s.on) {
        s.on = on;
        LOG_INFO("next step: [interface] next_step = %d", on ? 1 : 0);
        if (on) s.goodbyeUntil = 0;
    }
    readFile(s);
    const bool world = game && k > 0 && targetWidth > 0 && targetHeight > 0 && inGameWorld();
    // a map's loading has no game mode either, but the login's screens alone are another kind of mode: the way, and the
    // question put off, go on over the change of map
    const bool left = !world && read32(camera::kModeMgr + camera::kModeType) != 1;
    if (left) s.goodbyeUntil = 0;
    if (left || !on) gone(s);
    if (world) {
        s.k = float(k);
        s.scale = uistyle::partScale(k);
        s.targetW = targetWidth, s.targetH = targetHeight;
        if (on) {
            lookFrame(s);
            wayFrame(s);
        }
        cardFrame(s, game, on);
    } else {
        hideCard(s);
    }
    windowFrame(s, game, world);
}

bool leading() { return state().leading; }
bool cardShown() { return state().cardShown; }

std::vector<padpanels::Button> padButtons() {
    State& s = state();
    std::vector<padpanels::Button> out;
    if (!s.cardShown || !s.doc.doc()) return out;
    const auto add = [&](const char* what, void (*press)(State&)) {
        panel::Box b;
        if (uikit::placeOf(*s.doc.doc(), what, 0, b))
            out.push_back({panel::Box{float(s.x) + b.x, float(s.y) + b.y, b.w, b.h}, [press] { press(state()); }});
    };
    add(".btn.main", go);
    add(".btn.plain", hidePressed);
    return out;
}

bool shown() { return state().windowShown; }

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

bool box(int& x, int& y, int& w, int& h) { return state().windowShown && state().live.box(x, y, w, h); }

bool close() {
    State& s = state();
    if (!s.windowShown) return false;
    if (s.ask == Ask::Played) s.putOff = true;
    s.ask = Ask::None;
    LOG_INFO("next step: the window closed with no answer");
    return true;
}

}  // namespace uagfx::win::nextstepwin
