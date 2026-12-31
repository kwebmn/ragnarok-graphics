#include "win/skill_window.hpp"

#include <algorithm>
#include <cstdio>
#include <optional>
#include <string>
#include <utility>

#include "core/hash64.hpp"
#include "core/layout.hpp"
#include "core/pad_carry.hpp"
#include "core/pad_glyphs.hpp"
#include "core/settings/strings.hpp"
#include "core/skill_plan.hpp"
#include "core/skill_tree_view.hpp"
#include "core/skill_window.hpp"
#include "core/ui_style.hpp"
#include "core/window_drag.hpp"
#include "pad/win/runtime.hpp"
#include "win/game_camera.hpp"
#include "win/game_mode.hpp"
#include "win/game_skill.hpp"
#include "win/game_wnd.hpp"
#include "win/held_button.hpp"
#include "win/info_card.hpp"
#include "win/log.hpp"
#include "win/pad_carry.hpp"
#include "win/paths.hpp"
#include "win/placed_part.hpp"
#include "win/skill_tabs.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"
#include "uikit/skills_live.hpp"

namespace uagfx::win::skillswin {
namespace {

namespace kw = uagfx::skillwin;
namespace sl = uikit::skills;
using kw::Part;
using settings::Text;

// uaRO.exe's skill tree (UI window 0x25)
constexpr gamewnd::Known kTree{gamewnd::kManager + 0x118, 0x69B9D0, 0x4BDD90};
constexpr int kCloseButton = 0x87;
// The game mode's messages, as that window sends them: a point into a skill (its id: 0x0112 to the server), one used
// (its record, the level), its drag begun (its id, its name, the level) and let go at the cursor
constexpr int kRaiseMsg = 0x4A, kUseMsg = 0x7E, kDragMsg = 0x51, kLetGoMsg = 0x12;

constexpr ULONGLONG kReadMs = 200;
constexpr const char* kPad = "the controller:";

constexpr PlacedWindow::Kept kKept{"skills", layout::kSkillsState, {0.3f, 0.18f}, uistyle::readingScale};

kw::Texts words() {
    kw::Texts t;
    t.title = say(Text::SkillsTitle), t.hotkey = "Alt+S";
    t.points = say(Text::SkillsPoints), t.drag = say(Text::SkillsDrag);
    t.passive = say(Text::SkillsPassive), t.enemy = say(Text::SkillsEnemy), t.ground = say(Text::SkillsGround);
    t.self = say(Text::SkillsSelf), t.ally = say(Text::SkillsAlly), t.trap = say(Text::SkillsTrap);
    t.sp = say(Text::SkillsSp), t.range = say(Text::SkillsRange);
    t.needs = say(Text::SkillsNeeds), t.unlearned = say(Text::SkillsUnlearned);
    t.quest = say(Text::SkillsQuest), t.wedding = say(Text::SkillsWedding), t.soulLink = say(Text::SkillsSoulLink);
    t.earlier = say(Text::SkillsEarlier), t.afterChange = say(Text::SkillsAfterChange);
    t.use = say(Text::SkillsPadUse), t.raise = say(Text::SkillsPadRaise), t.lower = say(Text::SkillsPadLower);
    t.assign = say(Text::SkillsPadAssign), t.close = say(Text::SkillsPadClose);
    t.list = say(Text::SkillsViewList), t.tree = say(Text::SkillsViewTree);
    t.plan = say(Text::SkillsPlan), t.apply = say(Text::SkillsPlanApply), t.applying = say(Text::SkillsPlanApplying);
    t.reset = say(Text::SkillsPlanReset), t.planned = say(Text::SkillsPlanned), t.path = say(Text::SkillsPath);
    t.levelOf = say(Text::SkillsLevelOf), t.needsHead = say(Text::SkillsNeedsHead);
    t.unlocks = say(Text::SkillsUnlocks), t.spByLevel = say(Text::SkillsSpByLevel);
    t.sideHint = say(Text::SkillsSideHint);
    return t;
}

struct Window final : PlacedPart<sl::Model, kw::Layout, sl::rml, sl::bind, sl::refit> {
    Window() : PlacedPart(winstack::Win::Skills, kKept) {}

    gamewnd::Behind game{kTree, "skills: the game's skill tree"};
    kw::Data data;
    kw::Show show;

    void frame(HWND wnd, bool now, unsigned page, double pixels, int w, int h) {
        codePage_ = page;
        turn(now, "skills: [interface] skills");
        const uint32_t window = game.hold(on);
        const bool up = open(on && window, wnd, pixels, w, h);
        giveUpLost(press_);
        giveUpLost(scroll_);
        if (!on || !inGameWorld()) applying_.stop();
        if (up || applying_.on()) read();  // the plan's raises go on with the window closed
        if (!up) return closed();
        if (fresh && tell()) tellOpen();
        look();
        const auto key = [this] { return Key64().all(dataKey_, kw::keyOf(show)).value(); };
        const auto make = [this] { return kw::layout(scale, data, show); };
        lay(key(), make);
        if (show.pad && kw::inSight(show, data, layout)) lay(key(), make);
        give(key(), [this](sl::Model& m) {
            const sl::Sources from{
                [this](const panel::Picture* p) { return live.icon(p); },
                [this](int button, float high, float& wide) { return live.badge(button, high, show.sony, wide); }};
            sl::fill(m, layout, data, show, words(), from);
        });
    }

    void closed() {
        if (press_.dragging) windrag::clear();
        press_ = {}, scroll_ = {};
        pressed_ = {};
        hide();
    }

    // ---- what it shows ----

    void read() {
        const ULONGLONG now = GetTickCount64();
        if (!fresh && scale == readScale_ && page() == readPage_ && now - readAt_ < kReadMs) return;
        readAt_ = now, readScale_ = scale, readPage_ = page();
        if (std::string who = readOwnName(); who != planOf_) readPlan(std::move(who));  // another character: its own
        data = skilltabs::read(codePage_, scale > 0 ? scale : 1.0f, next_);
        skillplan::put(data, targets_);
        if (applying_.on()) raisePlanned(now);
        if (skillplan::cost(data) <= 0) stopped_.clear();  // learned since then, by the «+» of old
        if (!stopped_.empty()) data.notice = stopped_;
        show.tab = std::clamp(show.tab, 0, std::max(0, int(data.tabs.size()) - 1));
        dataKey_ = kw::keyOf(data);
    }
    // For another window's words about a skill, this one closed: it may show another character's, or none yet
    const kw::Data& asNow() {
        if (!shown) readAt_ = 0, read();
        return data;
    }
    // What its words are in: the game's code page and the player's language
    int page() const { return int(codePage_) * 8 + int(language()); }

    void tellOpen() const {
        std::string tabs;
        for (const kw::Tab& t : data.tabs)
            tabs += (tabs.empty() ? "" : ", ") + t.name + ' ' + std::to_string(t.skills.size());
        LOG_INFO("skills: «Навички» open - %s; %d free point(s)", tabs.empty() ? "no skills" : tabs.c_str(),
                 data.points);
    }

    void look() {
        const uapad::runtime::Look pad = uapad::runtime::navLook();
        show.pad = pad.shown, show.sony = pad.sony, show.keys = padglyph::keyCaps();
        show.applying = applying_.on();
        show.rows = windowstack::rowsOf(win);  // 3.0.24-beta.52: its corner's, a row a step
        windowstack::setCellStep(win, kw::rowStep(scale));
        if (show.pad) show.focus = std::clamp(show.focus, 0, std::max(0, count() - 1));
        float x = 0, y = 0;  // under the controller its own place is lit alone
        show.hover = !pad.shown && pointed(x, y) ? kw::hitTest(layout, x, y) : kw::Hit{};
    }

    int count() const {
        const kw::Tab* t = kw::tabOf(data, show.tab);
        return t ? int(t->skills.size()) : 0;
    }
    const kw::Skill* skill(int index) const { return kw::skillAt(data, show.tab, index); }

    const panel::Picture* carried() override {
        const kw::Skill* k = press_.dragging ? skilltreeview::find(data, press_.index) : nullptr;
        return k ? k->icon : nullptr;
    }

    std::string keptLines() const override {
        return "tab " + std::to_string(show.tab) + "\nview " + (show.tree ? "tree" : "list") + "\nnext " +
               std::to_string(next_) + '\n';
    }
    void keptLine(const std::string& line) override {
        int n = 0;
        if (winplace::number(line, "tab", n)) show.tab = std::max(0, n);
        if (winplace::number(line, "next", n)) next_ = std::max(0, n);
        if (line == "view tree") show.tree = true;
    }

    // ---- what is done in it ----

    void close() { gamewnd::press(kTree.now(), kCloseButton); }

    void toTop() { show.focus = show.scroll = 0, show.treeX = show.treeY = 0; }

    void toTab(int tab) {
        if (tab == show.tab || !kw::tabOf(data, tab)) return;
        show.tab = tab;
        toTop();
        keep();
    }

    void view(bool tree) {  // 3.0.11-beta.224
        if (tree == show.tree) return;
        show.tree = tree;
        show.treeX = show.treeY = 0;
        keep();
    }

    void choose(int job) {  // 3.0.11-beta.226: whose skills «Наступна» shows
        if (job == next_) return;
        next_ = job;
        readAt_ = 0;
        toTop();
        keep();
    }

    void raise(int index, const char* by) {
        const kw::Skill* k = skill(index);
        if (!k) return;
        if (show.plan) return planned(skillplan::up(data, k->id));  // 3.0.11-beta.225: nothing asked
        if (!kw::canRaise(*k, data.points)) return;
        const bool sent = gamemode::tell(kRaiseMsg, k->id);
        readAt_ = 0;
        if (tell())
            LOG_INFO("skills: %s %s %d -> %d %s", by, k->aegis.c_str(), k->level, k->level + 1,
                     sent ? "asked" : "not asked");
    }

    void lower(int index) {
        if (const kw::Skill* k = skill(index)) planned(skillplan::down(data, k->id));
    }

    void useLevel(int index, int by) {
        const kw::Skill* k = skill(index);
        if (!k || !kw::usable(*k)) return;
        const int to = std::clamp(k->use + by, 1, k->level);
        if (to != k->use && gameskill::setUseLevel(k->id, to)) readAt_ = 0;
    }

    void use(int index, const char* by) {
        const kw::Skill* k = skill(index);
        if (!k || !kw::usable(*k)) return;
        const std::optional<gameskill::Skill> now = gameskill::find(k->id);
        const bool sent = now && gamemode::tell(kUseMsg, int(now->at), k->use);
        if (tell())
            LOG_INFO("skills: %s %s used at level %d - %s", by, k->aegis.c_str(), k->use, sent ? "sent" : "not sent");
    }

    // 3.0.11-beta.195 (the tester: «опис скілів тепер не почитати»)
    void card(int index) {
        const kw::Skill* k = skill(index);
        show.focus = index;
        if (k && !k->aegis.empty()) infocardwin::showSkill(k->id);  // none the client knows: «Unknown-Skill»
    }

    // ---- «План» ----

    std::string planFile() const {  // the name's bytes in hex: any letters may stand in it
        std::string hex;
        char two[3];
        for (const unsigned char c : planOf_) std::snprintf(two, sizeof two, "%02x", c), hex += two;
        return layout::join(gameDir(), "uaro-graphics\\skills-plan-" + hex + ".txt");
    }

    void readPlan(std::string who) {
        planOf_ = std::move(who);
        applying_.stop();
        stopped_.clear();
        targets_.clear();
        std::string text;
        if (planOf_.empty() || !readTextFile(planFile(), text)) return;
        targets_ = skillplan::targetsOf(text);
        if (!targets_.empty()) LOG_INFO("skills: the plan read - %zu skill(s)", targets_.size());
    }

    // The plan on the skills is another than the kept one
    void planned(bool changed) {
        if (!changed) return;
        stopped_.clear();
        readAt_ = 0;
        dataKey_ = kw::keyOf(data);
        targets_ = skillplan::taken(data);
        if (planOf_.empty()) return;
        const std::string path = planFile();
        if (!writeFileAtomic(path, skillplan::textOf(targets_)))
            LOG_INFO("skills: %s cannot be written", path.c_str());
    }

    void plan(bool open) {
        show.plan = open;
        applying_.stop();
        stopped_.clear();
        readAt_ = 0;
    }

    void apply(const char* by) {
        const int levels = skillplan::cost(data);
        if (levels <= 0 || applying_.on()) return;
        applying_.begin();
        stopped_.clear();
        readAt_ = 0;
        LOG_INFO("skills: %s the plan applied - %d level(s)", by, levels);
    }

    void reset() {
        applying_.stop();
        skillplan::put(data, {});
        planned(true);
    }

    void raisePlanned(ULONGLONG now) {
        using End = skillplan::Applying::End;
        const End end = applying_.turn(data, uint32_t(now), [this](int id) {
            const bool sent = gamemode::tell(kRaiseMsg, id);
            if (tell()) LOG_INFO("skills: the plan raises #%d%s", id, sent ? "" : " - not sent");
        });
        if (end == End::None) return;
        planned(true);
        const int left = skillplan::cost(data);
        const kw::Skill* k = skilltreeview::find(data, applying_.skill());
        if (left > 0) stopped_ = settings::fmt(say(Text::SkillsPlanStopped), {k ? k->name : std::string()});
        LOG_INFO("skills: the plan's raises stopped - %s, %d level(s) left",
                 end == End::Done     ? "all learned"
                 : end == End::NotYet ? "none the server lets raise now"
                                      : "the server did not raise it",
                 left);
    }

    // ---- the mouse ----

    bool mouse(HWND wnd, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
        float x = 0, y = 0;
        if (!at(wnd, m, lp, x, y)) return false;
        if (dragged(m, x, y)) return result = 0, true;
        const bool moved = m == WM_MOUSEMOVE, up = m == WM_LBUTTONUP;
        if (scroll_.index >= 0 && (moved || up)) {
            scrolled(x, y);
            if (up) scroll_ = {};
            return result = 0, true;
        }
        if (press_.index >= 0 && moved) return carrying(x, y);
        if (press_.index >= 0 && up) return released(), result = 0, true;
        const kw::Hit hit = kw::hitTest(layout, x - float(layout.x), y - float(layout.y));
        const bool left = m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK;
        if (hit.part == Part::None) {
            if (left) pressed_ = {};
            return false;
        }
        if (moved) return false;
        if (m == WM_MOUSEWHEEL)
            kw::wheel(show, data, layout, GET_WHEEL_DELTA_WPARAM(wp) > 0, GetKeyState(VK_SHIFT) < 0);
        if (m == WM_RBUTTONDOWN && skillPart(hit.part)) card(hit.index);
        if (left) press(hit, m == WM_LBUTTONDBLCLK, x, y);
        return result = 0, true;
    }

    static bool skillPart(Part p) {
        return p == Part::Row || p == Part::Plus || p == Part::Minus || p == Part::Less || p == Part::More;
    }

    // `second`: a double click's - nothing when it falls on what came under it with the first one
    void press(const kw::Hit& hit, bool second, float x, float y) {
        const bool same = std::exchange(pressed_, hit) == hit;
        if (second && !same) return;
        if (skillPart(hit.part)) show.focus = hit.index;
        switch (hit.part) {
            case Part::Close: return close();
            case Part::Title: return grab(x, y);
            case Part::Tab: return toTab(hit.index);
            case Part::ViewList:
            case Part::ViewTree: return view(hit.part == Part::ViewTree);
            case Part::Choice: return choose(hit.index);
            case Part::Plan: return plan(!show.plan);
            case Part::Apply: return apply("a click:");
            case Part::Reset: return reset();
            case Part::Plus: return raise(hit.index, "a click:");
            case Part::Minus: return lower(hit.index);
            case Part::Less: return useLevel(hit.index, -1);
            case Part::More: return useLevel(hit.index, 1);
            case Part::Row:
                if (second) use(hit.index, "a double click:");
                else if (const kw::Skill* k = skill(hit.index); k && k->sent && kw::usable(*k))
                    windrag::pressed(press_, k->id, x, y);
                return;
            case Part::View:
            case Part::BarV:
            case Part::BarH:
                windrag::pressed(scroll_, int(hit.part), x, y);
                return scrolled(x, y);
            case Part::Body:
            case Part::None: return;
        }
    }

    // 3.0.11-beta.224, .245: the tree moved by its ground, a scroll bar by its thumb - till the button comes up
    void scrolled(float x, float y) {
        const Part part = Part(scroll_.index);
        if (part == Part::View) kw::scrollTree(show, layout, scroll_.x - x, scroll_.y - y);
        else kw::barTo(show, data, layout, part == Part::BarH, x - float(layout.x), y - float(layout.y));
        scroll_.x = x, scroll_.y = y;
    }

    // 3.0.11-beta.106, .110: a skill pressed is a drag of our own once it moves - the hotbar's cells lit for it -, the
    // game's begun and let go where the cursor is when the button comes up
    bool carrying(float x, float y) {
        const bool already = press_.dragging;
        if (!windrag::moved(press_, x, y, scale)) return false;
        if (!already) windrag::set({windrag::Kind::Skill, press_.index, 0, 0});
        return true;
    }

    void released() {
        const int id = windrag::released(press_);
        if (id < 0) return;  // a click
        windrag::clear();
        const kw::Skill* k = skilltreeview::find(data, id);
        const std::optional<gameskill::Skill> now = gameskill::find(id);
        int cx = 0, cy = 0;
        const bool sent = k && now && now->nameAt && readGameCursor(cx, cy) &&
                          gamemode::tell(kDragMsg, id, int(now->nameAt), k->use) && gamemode::tell(kLetGoMsg, cx, cy);
        if (tell())
            LOG_INFO("skills: %s dragged and let go - %s", k ? k->aegis.c_str() : "?",
                     sent ? "by the game's own drop" : "not dropped");
    }

    // ---- the controller ----

    void pad(PadCommand c) {
        if (data.tabs.empty() && c != PadCommand::Close && c != PadCommand::Start) return;
        switch (c) {
            case PadCommand::Up: return step(0, -1);
            case PadCommand::Down: return step(0, 1);
            case PadCommand::Less: return step(-1, 0);
            case PadCommand::More: return step(1, 0);
            case PadCommand::TabBack: return turnTab(-1);
            case PadCommand::TabOn: return turnTab(1);
            case PadCommand::Use: return show.plan ? void() : use(show.focus, kPad);
            case PadCommand::Raise: return raise(show.focus, kPad);
            case PadCommand::Assign: return show.plan ? lower(show.focus) : takeUp();
            case PadCommand::Plan: return plan(!show.plan);
            case PadCommand::View: return view(!show.tree);
            case PadCommand::Start: return show.plan ? apply(kPad) : close();
            case PadCommand::Close: return close();
        }
    }

    void step(int dx, int dy) {
        const int n = count();
        if (layout.tree) show.focus = kw::treeStep(layout, show.focus, dx, dy);  // 3.0.11-beta.227
        else if (dx) useLevel(show.focus, dx);
        else if (n) show.focus = (std::clamp(show.focus, 0, n - 1) + n + dy) % n;
    }

    void turnTab(int by) {
        const int n = int(data.tabs.size());
        toTab((show.tab + n + by) % n);
    }

    // 3.0.11-beta.121: «Взяти» - carried to a place of the hotbar (win/pad_carry)
    void takeUp() {
        const kw::Skill* k = skill(show.focus);
        if (!k || !kw::usable(*k) || k->aegis.empty()) return;
        padcarry::Thing t;
        t.from = padcarry::From::Skill, t.value = "##" + k->aegis, t.level = k->use;
        const panel::Box icon = kw::iconBox(layout, show.focus);
        padcarrywin::begin(t, float(layout.x) + icon.x + icon.w / 2, float(layout.y) + icon.y + icon.h / 2, k->icon,
                           k->name);
        if (tell()) LOG_INFO("skills: %s %s taken up at level %d", kPad, k->aegis.c_str(), k->use);
    }

private:
    unsigned codePage_ = 0;
    uint64_t dataKey_ = 0;  // of `data`, reckoned once a read: the descriptions are long
    ULONGLONG readAt_ = 0;
    float readScale_ = 0;
    int readPage_ = 0;
    int next_ = 0;            // «Наступна»: of two jobs the one shown
    windrag::Press press_;    // a skill: its id
    windrag::Press scroll_;   // what is scrolled: its Part; where the pointer was last
    kw::Hit pressed_;         // what the last left press was on
    std::string planOf_;      // the character's name
    skillplan::Targets targets_;
    skillplan::Applying applying_;
    std::string stopped_;     // why the plan was not applied whole
};

Window& state() {
    static Window s;
    return s;
}

}  // namespace

PlacedWindow& window() { return state(); }

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    state().frame(game, on, codePage, k, targetWidth, targetHeight);
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) { return state().mouse(game, m, wp, lp, result); }

void beforeGameDraw() {
    if (state().on) state().game.hold(true);
}

void padCommand(PadCommand c) {
    if (state().shown) state().pad(c);
}

std::vector<std::string> cardFactsOf(const std::string& aegis) {
    if (aegis.empty() || !inGameWorld()) return {};
    const kw::Data& d = state().asNow();
    for (const kw::Tab& tab : d.tabs)
        for (const kw::Skill& k : tab.skills)
            if (k.aegis == aegis) return kw::cardFacts(d, words(), k.id);
    return {};
}

}  // namespace uagfx::win::skillswin
