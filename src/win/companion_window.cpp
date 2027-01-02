#include "win/companion_window.hpp"

#include <ctime>
#include <string>
#include <vector>

#include "core/companion_card.hpp"
#include "core/hotbar_panel.hpp"
#include "core/layout.hpp"
#include "core/pad_glyphs.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "core/window_drag.hpp"
#include "win/uaui.hpp"
#include "uikit/companion_live.hpp"
#include "pad/win/runtime.hpp"
#include "win/client_tables.hpp"
#include "win/companion_facts.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/held_button.hpp"
#include "win/log.hpp"
#include "win/map_start.hpp"
#include "win/placed_part.hpp"
#include "win/words.hpp"

namespace uagfx::win::companionwin {
namespace {

namespace cp = uagfx::companion;
namespace cl = uagfx::uikit::companion;
using cp::Part;
using settings::Text;

constexpr uint32_t kSkillPoints = 0x771FAC;  // a homunculus', the server's 0x022e at 67
constexpr cp::Hit kGround{Part::Body, -1};
constexpr int kCarriedIcon = 24;  // at scale 1

constexpr PlacedWindow::Kept kKept[] = {
    {"homun", layout::kHomunState, {0.96f, 0.5f}, uistyle::readingScale},
    {"merc", layout::kMercState, {0.96f, 0.5f}, uistyle::readingScale}};

cp::Texts words(const cp::Info& i) {
    constexpr Text kKinds[] = {Text::MercArcher, Text::MercSpearman, Text::MercSwordsman};
    constexpr Text kClose[] = {Text::HomunClose0, Text::HomunClose1, Text::HomunClose2, Text::PetClose1,
                               Text::PetClose2,   Text::PetClose3,   Text::PetClose4,   Text::HomunClose7};
    const bool homun = i.who == Who::Homun;
    cp::Texts t;
    t.title = say(homun ? Text::HomunTitle : kKinds[size_t(i.kind)]);
    t.level = say(Text::PetLevel), t.skillLevel = say(Text::MercLevelShort);
    t.skillsHead = say(homun ? Text::HomunSkillsHead : Text::HomunSkills);
    t.remove = say(homun ? Text::HomunDelete : Text::MercDismiss);
    t.feed = say(Text::PetFeed), t.hunger = say(Text::PetHunger), t.closeness = say(Text::PetIntimacy);
    t.close = say(kClose[cp::intimacyState(i.intimacy)]);
    t.facts[0] = say(Text::MercEnds), t.facts[1] = say(Text::MercLoyalty);
    t.facts[2] = say(Text::MercSummons), t.facts[3] = say(Text::MercKills);
    t.use = say(Text::SkillsPadUse), t.raise = say(Text::SkillsPadRaise), t.shut = say(Text::SkillsPadClose);
    return t;
}

struct Window final : PlacedPart<cl::Model, cp::Layout, cl::rml, cl::bind, cl::refit> {
    explicit Window(Who of)
        : PlacedPart(of == Who::Homun ? winstack::Win::Homun : winstack::Win::Merc, kKept[size_t(of)]),
          its_(of == Who::Homun ? kHomun : kMerc),
          behind(its_, of == Who::Homun ? "homun: the game's homunculus window" : "merc: the game's mercenary window") {
        info.who = of;
    }

private:
    const gamewnd::Known its_;

public:
    gamewnd::Behind behind;
    cp::Info info;
    cp::Show show;

    void frame(HWND wnd, bool now, unsigned page, double pixels, int w, int h) {
        codePage_ = page;
        turn(now, info.who == Who::Homun ? "homun: [interface] homun" : "merc: [interface] merc");
        const uint32_t window = behind.hold(on);
        if (!window) back = false;
        const Facts its = attend(window) && window && on ? facts(info.who) : Facts{};
        const bool up = open(its.here(), wnd, pixels, w, h);
        giveUpLost(press_);
        if (!up) return closed();
        if (fresh) show = {};
        read(its);
        look();
        give(Key64().all(cp::keyOf(info), cp::keyOf(show)).value(), [this](cl::Model& m) {
            cl::fill(m, info, show, words(info), scale, live.pictures(show.sony));
        });
        if (fresh && tell()) LOG_INFO("%s: its window open - %zu skill(s)", name(), info.skills.size());
    }

    // 3.0.29-beta.79: has the game the companion now - and its window opened or closed by that (cp::Attendance). A
    // homunculus gone the game sees to itself
    bool attend(uint32_t window) {
        if (!inGameWorld()) return true;
        const bool homun = info.who == Who::Homun, its = present(info.who);
        const cp::Turn turn = attendance_.turn({mapStarting(), window != 0, its}, GetTickCount64());
        if (turn == cp::Turn::Open) {
            back = gamewnd::make(homun ? kHomunWindow : kMercWindow) != 0;
            if (tell())
                LOG_INFO("%s: its window %s after the map's change", name(), back ? "open again" : "NOT opened");
        } else if (turn == cp::Turn::Close && !homun) {
            const bool own = gamewnd::remove(kMercWindow), skills = gamewnd::remove(kMercSkillsWindow);
            if (own || skills) LOG_INFO("merc: its window closed - it is gone");
        }
        return homun || its;
    }
    void mapChange() { attendance_.mapChange(on && its_.now() != 0); }

    void closed() {
        if (press_.dragging) windrag::clear();
        press_ = {};
        hide();
    }

    // ---- what it shows ----

    void read(const Facts& f) {
        info.name = f.words(codePage_);
        info.level = f.level, info.hp = f.hp, info.maxHp = f.maxHp, info.sp = f.sp, info.maxSp = f.maxSp;
        for (int i = 0; i < 7; ++i) info.stats[i] = f.stats[i];
        info.delay = f.delay;
        if (info.who == Who::Homun) {
            info.exp = f.own[kExp], info.maxExp = f.own[kMaxExp];
            info.hunger = f.own[kHunger], info.intimacy = f.own[kIntimacy];
            info.points = int32_t(read32(kSkillPoints));
        } else {
            info.kind = cp::kindOf(f.known);
            info.loyalty = f.own[kLoyalty], info.summons = f.own[kSummons], info.kills = f.own[kKills];
            info.ends = dateOf(f.own[kEnds]);
        }
        ids_.clear(), info.skills.clear();
        for (const GameSkill& k : skills(info.who)) {
            cp::Skill s;
            s.name = skillName(info.who, k.id), s.level = k.level, s.up = k.up;
            s.use = cp::useOf(storedUse(info.who, k.id), k.level);
            ids_.push_back(k.id), info.skills.push_back(std::move(s));
        }
        if (ids_.empty() && info.who == Who::Merc) info.skills = seen();
    }

    static std::string dateOf(int32_t when) {
        const time_t at = when;
        const std::tm* local = when > 0 ? std::localtime(&at) : nullptr;
        char out[32] = {};
        return local && std::strftime(out, sizeof out, "%d.%m %H:%M", local) ? out : std::string();
    }

    void look() {
        const uapad::runtime::Look pad = uapad::runtime::navLook();
        show.pad = pad.shown, show.sony = pad.sony, show.keys = padglyph::keyCaps();
        show.row = cp::rowFrom(info, show.row, 0);
        float x = 0, y = 0;  // under the controller its own place is lit alone
        show.over = press_.dragging                 ? cp::Hit{Part::Skill, rowOf(press_.index)}
                    : !pad.shown && pointed(x, y) ? panel::hitAt(layout, x, y, kGround)
                                                  : cp::Hit{};
    }

    int idOf(int row) const { return row >= 0 && row < int(ids_.size()) ? ids_[size_t(row)] : 0; }  // 0: told of only
    int rowOf(int id) const {
        for (size_t i = 0; i < ids_.size(); ++i)
            if (ids_[i] == id) return int(i);
        return -1;
    }

    const panel::Picture* carried() override {  // 3.0.29-beta.58: a skill dragged shows itself at the cursor
        const std::string file = press_.dragging ? clienttables::skillAegis(press_.index) : std::string();
        return file.empty() ? nullptr
                            : clienttables::icon(hotbar::lowered(file), int(kCarriedIcon * scale), 4 * scale);
    }

    // ---- what is done with it ----

    void press(Part part) {  // the game's own button under it
        const int button = cp::gameButton(info.who, part);
        const uint32_t window = button ? its_.now() : 0;
        if (!window) return;
        if (tell())
            LOG_INFO("%s: %s - the window's 0x%X", name(),
                     part == Part::Feed     ? "its meal (the game asks first)"
                     : part == Part::Remove ? "sent away (the game asks first)"
                                            : "closed",
                     unsigned(button));
        gamewnd::press(window, button);
    }

    void use(int row) {
        const int id = idOf(row);
        if (!id || !cp::usable(info, row)) return;
        const int level = info.skills[size_t(row)].use;
        const bool sent = companionwin::use(info.who, id, level);
        if (tell())
            LOG_INFO("%s: its skill %d used at level %d %s", name(), id, level,
                     sent ? "(0x7E, as the game's own skills window)" : "- not sent");
    }

    void raiseIt(int row) {
        if (info.who != Who::Homun || !idOf(row) || !cp::rises(info, row)) return;
        const bool sent = companionwin::raise(idOf(row));
        if (tell()) LOG_INFO("%s: its skill %d +1 %s", name(), idOf(row), sent ? "asked (0x4A)" : "not asked");
    }

    void useLevel(int row, int by) {  // kept where the game's own window keeps it
        if (!idOf(row)) return;
        const cp::Skill& k = info.skills[size_t(row)];
        const int to = cp::stepped(k.use, k.level, by);
        if (to == k.use || !setUse(info.who, idOf(row), to)) return;
        if (tell()) LOG_INFO("%s: its skill %d used at level %d now", name(), idOf(row), to);
    }

    // ---- the mouse ----

    bool mouse(HWND wnd, UINT m, LPARAM lp, LRESULT& result) {
        float x = 0, y = 0;
        if (!at(wnd, m, lp, x, y)) return false;
        if (dragged(m, x, y)) return result = 0, true;
        const bool moved = m == WM_MOUSEMOVE;
        if (press_.index >= 0 && moved) return carrying(x, y);
        if (press_.index >= 0 && m == WM_LBUTTONUP) return released(x, y), result = 0, true;
        const cp::Hit hit = panel::hitAt(layout, x - float(layout.x), y - float(layout.y), kGround);
        if (hit.part == Part::None || moved) return false;
        if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) pressed(hit, m == WM_LBUTTONDBLCLK, x, y);
        return result = 0, true;
    }

    void pressed(const cp::Hit& hit, bool second, float x, float y) {
        switch (hit.part) {
            case Part::Close:
            case Part::Feed:
            case Part::Remove: return press(hit.part);
            case Part::Plus: return raiseIt(hit.index);
            case Part::Less: return useLevel(hit.index, -1);
            case Part::More: return useLevel(hit.index, 1);
            case Part::Skill:  // used when the button comes up, unless it is dragged; a double click: once
                if (const int id = idOf(hit.index); id && !second) windrag::pressed(press_, id, x, y);
                return;
            case Part::Title:
            case Part::Body: return second ? void() : grab(x, y);  // 3.0.18-beta.92: moved by any empty place of it
            case Part::None: return;
        }
    }

    bool carrying(float x, float y) {
        const bool already = press_.dragging;
        if (!windrag::moved(press_, x, y, scale)) return false;
        if (!already) windrag::set({windrag::Kind::Skill, press_.index, 0, 0});
        return true;
    }

    void released(float x, float y) {
        const int id = press_.index, row = rowOf(id);
        if (windrag::released(press_) < 0) return use(row);
        windrag::clear();
        if (row < 0 || onGlass(x, y)) return;  // let go at home
        const char* what = drop(info.who, id, info.skills[size_t(row)].use);
        if (tell()) LOG_INFO("%s: its skill %d dragged off - %s", name(), id, what);
    }

    // ---- the controller ----

    void pad(PadCommand c) {
        switch (c) {
            case PadCommand::Up: show.row = cp::rowFrom(info, show.row, -1); return;
            case PadCommand::Down: show.row = cp::rowFrom(info, show.row, 1); return;
            case PadCommand::Left: return useLevel(show.row, -1);
            case PadCommand::Right: return useLevel(show.row, 1);
            case PadCommand::Press: return show.row >= 0 ? use(show.row) : press(Part::Feed);
            case PadCommand::Raise: return raiseIt(show.row);
            case PadCommand::Close: return press(Part::Close);
        }
    }

private:
    cp::Attendance attendance_;
    unsigned codePage_ = 0;
    std::vector<int> ids_;  // the skills' in the rows' order; none of those only told of
    windrag::Press press_;  // a skill: its id
};

Window& state(Who of) {
    static Window homun(Who::Homun), merc(Who::Merc);
    return of == Who::Homun ? homun : merc;
}

}  // namespace

void mapChange() {
    for (const Who w : {Who::Homun, Who::Merc}) state(w).mapChange();
}

template <Who W>
PlacedWindow& Of<W>::window() {
    return state(W);
}

template <Who W>
void Of<W>::frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    state(W).frame(game, on, codePage, k, targetWidth, targetHeight);
}

template <Who W>
bool Of<W>::mouse(HWND game, UINT m, WPARAM, LPARAM lp, LRESULT& result) {
    return state(W).mouse(game, m, lp, result);
}

template <Who W>
void Of<W>::beforeGameDraw() {
    if (state(W).on) state(W).behind.hold(true);
}

template <Who W>
void Of<W>::padCommand(PadCommand c) {
    if (state(W).shown) state(W).pad(c);
}

template struct Of<Who::Homun>;
template struct Of<Who::Merc>;

}  // namespace uagfx::win::companionwin
