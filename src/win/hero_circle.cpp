#include "win/hero_circle.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/circle_draw.hpp"
#include "core/hero_bust.hpp"
#include "core/ui_motion.hpp"
#include "core/xbr.hpp"
#include "win/class_pictures.hpp"
#include "win/game_camera.hpp"
#include "win/game_files.hpp"
#include "win/game_memory.hpp"
#include "win/hero_picture.hpp"
#include "win/log.hpp"
#include "win/pack_frames.hpp"
#include "win/pack_pictures.hpp"
#include "win/paths.hpp"
#include "win/threads.hpp"
#include "win/uaui.hpp"
#include "uikit/triangles.hpp"

namespace uagfx::win::herocirclewin {
namespace {

namespace hc = uagfx::herocircle;
namespace cb = uagfx::charblock;

constexpr uint32_t kOwnAccount = 0x771F7C, kActorAction = 0x24;  // an actor's action: its kind times eight

// ---- what the thread makes: the circle's still pictures first - it stands at once -, then who looks out of it ----

struct Order {
    CircleLook look = CircleLook::Plain;
    float unit = 0;
    bool sheet = false, figures = false;  // which of them
    heropicture::Files files;
    const panel::Picture* art = nullptr;  // the class' portrait instead; it stands until the game ends
    bool hat = true;
    std::string gameDir;
};

struct Maker {
    CRITICAL_SECTION lock;
    Order order;
    bool waiting = false, busy = false;
    std::unique_ptr<hc::Sheet> sheet;
    std::unique_ptr<hc::Figures> figures;
    std::unique_ptr<gamefiles::Reader> files;  // the thread's alone
    Maker() { InitializeCriticalSection(&lock); }
};
Maker& maker() {  // its thread may outlive the statics' end
    static Maker* m = new Maker;
    return *m;
}

// A sprite's files and its frames four times their size: the AI pack's, else its own pixels grown smooth (core/xbr)
struct Loaded {
    std::string spr;
    spritefile::Sprite sprite;
    spritefile::Act act;
    packframes::Frames big;
    int sharp = 0;
    bool ok = false;
};

bool readFile(gamefiles::Reader& files, const std::string& entry, std::string& out) {
    std::vector<uint8_t> bytes;
    if (entry.empty() || !files.read(entry, bytes)) return false;
    out.assign(bytes.begin(), bytes.end());
    return true;
}

Loaded load(gamefiles::Reader& files, const std::string& base, const std::string& palette = "") {
    Loaded l;
    std::string act, pal;
    if (base.empty() || !readFile(files, base + ".spr", l.spr) || !readFile(files, base + ".act", act)) return l;
    if (readFile(files, palette, pal)) spritefile::dye(l.spr, pal);
    l.ok = spritefile::readSpr(l.spr, l.sprite) && spritefile::readAct(act, l.act);
    if (!l.ok) return l;
    const std::vector<int> used = herobust::usedOf(l.sprite, l.act);
    l.big = packframes::of(l.spr, l.sprite, used, herobust::kTimes);
    l.sharp = int(l.big.big.size());
    for (const int i : used) {
        const spritefile::Image& own = l.sprite.palette[size_t(i)];
        if (own.w <= 0 || own.h <= 0 || l.big.big.count(i)) continue;
        spritefile::Image& to = l.big.big[i];
        to.w = own.w * herobust::kTimes, to.h = own.h * herobust::kTimes;
        to.argb = xbr::scale4(own.argb.data(), own.w, own.h);
    }
    return l;
}

herobust::Piece pieceOf(const Loaded& l) {
    herobust::Piece p;
    if (l.ok) p.sprite = &l.sprite, p.act = &l.act, p.bigger = [&l](int i) { return l.big.at(i); };
    return p;
}

std::unique_ptr<hc::Figures> figuresOf(gamefiles::Reader& files, const Order& o) {
    const ULONGLONG t0 = GetTickCount64();
    if (o.art) return std::make_unique<hc::Figures>(herobust::portrait(*o.art, o.look, o.unit));
    const Loaded body = load(files, o.files.body, o.files.cloth), head = load(files, o.files.head, o.files.hair);
    const Loaded low = load(files, o.files.low), middle = load(files, o.files.middle), top = load(files, o.files.top);
    std::string bytes;
    spritefile::Imf layers;
    const bool laid = readFile(files, o.files.imf, bytes) && spritefile::readImf(bytes, layers);
    const herobust::Figure figure{pieceOf(body), pieceOf(head),  pieceOf(low),
                                  pieceOf(middle), pieceOf(top), laid ? &layers : nullptr};
    herobust::Bust bust;
    if (!herobust::cut(figure, bust)) {
        LOG_INFO("character circle: no head to be had of %s - nobody in it", o.files.head.c_str());
        return std::make_unique<hc::Figures>();
    }
    auto made = std::make_unique<hc::Figures>(herobust::stand(bust, o.look, o.hat, o.unit));
    const int gears = int(low.ok) + int(middle.ok) + int(top.ok);
    LOG_INFO("character circle: %s, %s and %d headgear(s) in %zu pictures (%d from the AI pack), %dx%d, in %llu ms",
             body.ok ? o.files.body.c_str() : "no body", o.files.head.c_str(), gears, bust.cells.size(),
             body.sharp + head.sharp + low.sharp + middle.sharp + top.sharp, made->picture.width, made->picture.height,
             static_cast<unsigned long long>(GetTickCount64() - t0));
    return made;
}

DWORD WINAPI make(void*) {
    Maker& m = maker();
    for (;;) {
        EnterCriticalSection(&m.lock);
        const bool more = m.waiting;
        const Order o = more ? m.order : Order{};
        m.waiting = false, m.busy = more;
        LeaveCriticalSection(&m.lock);
        if (!more) return 0;
        const auto give = [&](auto& to, auto made) {
            EnterCriticalSection(&m.lock);
            to = std::move(made);
            LeaveCriticalSection(&m.lock);
        };
        if (o.sheet)
            attempt("character circle", [&] { give(m.sheet, std::make_unique<hc::Sheet>(hc::paint(o.look, o.unit))); });
        if (o.figures)
            attempt("character circle", [&] {
                if (!m.files) m.files = std::make_unique<gamefiles::Reader>(o.gameDir);
                give(m.figures, figuresOf(*m.files, o));
            });
    }
}

// ---- the circle on the screen ----

// The figures come out from behind it, its level stands on its plate; the rest is triangles (uikit/triangles)
const char* kDoc = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="herocircle" data-model="herocircle" data-class-light="light">
<div class="figures" data-if="numbers" data-style-left="middle + 'px'" data-style-top="middle - 15 * one + 'px'"
  data-style-width="middle + wide * one + 'px'">
 <span class="row hp" data-class-low="low" data-style-left="middle + 5 * one + 'px'">{{hp}}<span
   class="most">/&#xA0;{{hp_most}}</span></span>
 <span class="row sp" data-style-left="middle + 5 * one + 'px'">{{sp}}<span
   class="most">/&#xA0;{{sp_most}}</span></span>
</div>
<ua-mesh id="under" style="position: absolute; left: 0px; top: 0px;"></ua-mesh>
<ua-mesh id="person" style="position: absolute; left: 0px; top: 0px;"></ua-mesh>
<ua-mesh id="over" style="position: absolute; left: 0px; top: 0px;"></ua-mesh>
<span id="level" class="level" style="color: #ffffff;" data-style-left="middle - 20 * unit + 'px'"
  data-style-top="middle + (plate - 10) * unit + 'px'" data-style-width="40 * unit + 'px'"
  data-style-height="20 * unit + 'px'" data-style-line-height="20 * unit + 'px'"
  data-style-font-size="10.6 * unit + 'px'">{{level}}</span>
</body></rml>)RML";

// What it is made for now; another - made again
struct Wanted {
    CircleLook look = CircleLook::Plain;
    float unit = 0;
    heropicture::Looks who;
    const panel::Picture* art = nullptr;
    bool hat = true;
    int pack = 0;  // the AI pack's list: its stamp (0 while it is not read: the game's own pixels till then)
    bool sameSheet(const Wanted& o) const { return look == o.look && unit == o.unit; }
    bool sameFigures(const Wanted& o) const {
        return sameSheet(o) && art == o.art && hat == o.hat && (art || (who == o.who && pack == o.pack));
    }
};

struct State {
    Look look;
    bool told = false;
    Wanted wanted;
    bool asked = false;
    uint64_t askedAt = 0;  // for the circle itself
    float unitSeen = 0;
    uint64_t unitAt = 0;
    std::unique_ptr<hc::Sheet> sheet;
    std::unique_ptr<hc::Figures> figures;
    int generation = 0;
    std::string sheetSource, figuresSource;
    hc::Life life;
    std::string name;  // whose it is
    bool begun = false;
    hc::Shown shown;
    bool drawnOnce = false;
    float drawnUnit = 0;
    hc::Drawn drawn;
    // its document's
    uaui::Doc doc;
    Rml::String level, hp, hpMost, sp, spMost;
    bool low = false, numbers = false, light = false;
    float middle = 31, one = 1, unit = 1, wide = 0, plate = 24.8f;
    // the figures' width, kept for what it was measured of
    std::string wideOf;
    float wideIs = 0;
};
State& state() {
    static State s;
    return s;
}

// Who it is: of the looks only what its bust is made of
heropicture::Looks whoNow() {
    heropicture::Looks l = heropicture::own();
    l.job = heropicture::shownJob(l.job, l.options);
    l.options = 0, l.weapon = l.shield = 0;
    return l;
}

void ask(State& s, const Look& look, float unit, uint64_t now) {
    // another size once it stands: a corner being pulled moves it every frame
    if (std::fabs(unit - s.unitSeen) > 0.0005f) s.unitSeen = unit, s.unitAt = now;
    Wanted w;
    w.look = look.look, w.hat = look.hat;
    w.unit = !s.asked || now - s.unitAt >= 300 ? unit : s.wanted.unit;
    w.who = whoNow();
    if (look.inside == CircleInside::Art) w.art = classpictures::forJob(heropicture::own().job);
    w.pack = packpictures::iconsStamp();
    const bool sheet = !s.asked || !w.sameSheet(s.wanted), figures = !s.asked || !w.sameFigures(s.wanted);
    if (!sheet && !figures) return;
    if (sheet) s.askedAt = now;
    s.asked = true, s.wanted = w;
    Order o;
    o.look = w.look, o.unit = w.unit, o.hat = w.hat, o.art = w.art, o.gameDir = gameDir();
    o.sheet = sheet, o.figures = figures;
    if (!w.art) o.files = heropicture::filesOf(w.who);
    Maker& m = maker();
    EnterCriticalSection(&m.lock);
    if (m.waiting) o.sheet |= m.order.sheet, o.figures |= m.order.figures;  // one not begun: this one in its place
    m.order = std::move(o), m.waiting = true;
    const bool start = !std::exchange(m.busy, true);
    LeaveCriticalSection(&m.lock);
    if (!start) return;
    const HANDLE t = startThread("character circle", &make);
    if (t) {
        SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL);
        CloseHandle(t);
        return;
    }
    LOG_ERROR("character circle: no thread to make it on (error %lu)", GetLastError());
    EnterCriticalSection(&m.lock);
    m.busy = m.waiting = false;
    LeaveCriticalSection(&m.lock);
}

// What the thread has made, to the card; only the pictures' sizes are needed after
void take(State& s) {
    Maker& m = maker();
    std::unique_ptr<hc::Sheet> sheet;
    std::unique_ptr<hc::Figures> figures;
    EnterCriticalSection(&m.lock);
    sheet = std::move(m.sheet), figures = std::move(m.figures);
    LeaveCriticalSection(&m.lock);
    if (sheet && sheet->look == s.wanted.look) {
        s.sheet = std::move(sheet), s.drawnOnce = false;
        uaui::picture(&s.sheet->picture, ++s.generation, s.sheetSource);
        std::vector<uint32_t>().swap(s.sheet->picture.px);
    }
    if (figures) {
        s.figures = std::move(figures), s.drawnOnce = false;
        if (s.figures->picture.width > 0) uaui::picture(&s.figures->picture, ++s.generation, s.figuresSource);
        std::vector<uint32_t>().swap(s.figures->picture.px);
    }
}

int poseNow() {
    const uint32_t player = actorAddress(read32(kOwnAccount));
    uint32_t action = 0;
    return player && readGame(player + kActorAction, &action, sizeof action) ? int(action / 8) : 0;
}

bool makeDoc(State& s) {
    if (s.doc.made()) return true;
    s.doc.passive = true;  // the block over it takes the pointer
    return s.doc.make("herocircle", kDoc, [&](Rml::DataModelConstructor& m) {
        m.Bind("level", &s.level);
        m.Bind("hp", &s.hp);
        m.Bind("hp_most", &s.hpMost);
        m.Bind("sp", &s.sp);
        m.Bind("sp_most", &s.spMost);
        m.Bind("low", &s.low);
        m.Bind("light", &s.light);
        m.Bind("numbers", &s.numbers);
        m.Bind("middle", &s.middle);
        m.Bind("one", &s.one);
        m.Bind("unit", &s.unit);
        m.Bind("wide", &s.wide);
        m.Bind("plate", &s.plate);
    });
}

}  // namespace

float figuresWide(const Look& look, const cb::Data& d, float one) {
    if (!look.numbers || look.look == CircleLook::Plain || one <= 0) return 0;
    State& s = state();
    const std::string hp = cb::grouped(std::max(d.hp, d.hpMost)), sp = cb::grouped(std::max(d.sp, d.spMost));
    const std::string of = hp + '/' + sp + '/' + std::to_string(one);
    if (of == s.wideOf) return s.wideIs;
    float most = 0;
    for (const std::string& v : {hp, sp})
        most = std::max(most, uaui::textWidth(v, 12 * one, true) + uaui::textWidth("/\xC2\xA0" + v, 9.5f * one, false));
    if (most <= 0) return 60;  // no words yet
    s.wideOf = of, s.wideIs = std::ceil(5 + most / one + 3 + 8);
    return s.wideIs;
}

void hide() {
    State& s = state();
    s.doc.show(false);
    s.begun = false;  // what happens meanwhile is not shown after
}

bool frame(const Look& look, const Place& at, const cb::Data& d) {
    State& s = state();
    if (!s.told || look.look != s.look.look || look.inside != s.look.inside || look.hat != s.look.hat ||
        look.numbers != s.look.numbers) {
        s.told = true, s.look = look;
        LOG_INFO("character circle: [interface] circle_look = %s, circle_inside = %s, circle_hat = %d, "
                 "circle_numbers = %d", circleLookToken(look.look), circleInsideToken(look.inside), look.hat ? 1 : 0,
                 look.numbers ? 1 : 0);
    }
    const float unit = at.across / hc::kAcross;
    if (look.look == CircleLook::Plain || unit <= 0 || !uaui::ready() || !makeDoc(s)) {
        hide();
        return false;
    }
    const uint64_t now = GetTickCount64();
    ask(s, look, unit, now);
    take(s);
    if (!s.sheet || s.sheet->look != look.look) {  // in a moment - unless there is no making it
        s.doc.show(false);
        return now - s.askedAt < 3000;
    }

    if (!s.begun || d.name != s.name) s.begun = true, s.name = d.name, s.life.begin();
    hc::Now n;
    n.hp = d.hp, n.hpMost = d.hpMost, n.sp = d.sp, n.spMost = d.spMost;
    n.low = cb::lowHp(d), n.pose = poseNow();
    static const hc::Figures kNobody;
    const hc::Figures& figures = s.figures ? *s.figures : kNobody;
    n.pictures = figures.counts;
    // 3.0.29-beta.91 (seen live): by [interface] animations, which is on - by uaui_motion, off at first, it stood still
    const hc::Shown& shown = s.life.step(n, now, motion::on());

    const auto say = [&](auto& was, const auto& is, const char* variable) {
        if (was != is) was = is, s.doc.dirty(variable);
    };
    const float middle = float(std::lround(hc::kHalf * unit));
    say(s.middle, middle, "middle"), say(s.one, at.one, "one"), say(s.unit, unit, "unit");
    say(s.plate, hc::plateOf(look.look).down, "plate");
    say(s.wide, figuresWide(look, d, at.one), "wide");
    say(s.level, Rml::String(std::to_string(d.baseLevel)), "level");
    say(s.numbers, look.numbers, "numbers");
    say(s.low, n.low, "low");
    say(s.light, uaui::themeOf(uitheme::Group::Hud).greys == uitheme::Greys::Light, "light");
    if (look.numbers) {
        say(s.hp, Rml::String(cb::grouped(d.hp)), "hp"), say(s.hpMost, Rml::String(cb::grouped(d.hpMost)), "hp_most");
        say(s.sp, Rml::String(cb::grouped(d.sp)), "sp"), say(s.spMost, Rml::String(cb::grouped(d.spMost)), "sp_most");
    }
    if (!s.drawnOnce || unit != s.drawnUnit || !(shown == s.shown)) {
        if (Rml::Element* level = s.doc.byId("level"); level && (shown.bump != s.shown.bump || !s.drawnOnce)) {
            char scale[32];
            std::snprintf(scale, sizeof scale, "scale(%.3f)", double(shown.bump));
            level->SetProperty("transform", shown.bump == 1 ? "none" : scale);
            level->SetProperty("color", look.look == CircleLook::Arcs ? "#ffeeb8" : "#ffffff");
        }
        s.drawnOnce = true, s.drawnUnit = unit, s.shown = shown;
        hc::draw(*s.sheet, figures, shown, middle, middle, unit, s.drawn);
        uikit::showTriangles(s.doc.byId("under"), s.sheetSource, s.drawn.under);
        uikit::showTriangles(s.doc.byId("person"), s.figuresSource, s.drawn.person);
        uikit::showTriangles(s.doc.byId("over"), s.sheetSource, s.drawn.over);
    }
    s.doc.prop("font-size", std::to_string(14 * at.one) + "px");
    s.doc.prop("width", std::to_string(2 * middle + s.wide * at.one) + "px");
    s.doc.prop("height", std::to_string(2 * middle) + "px");
    s.doc.place(at.x, at.y);
    s.doc.raise(3);
    s.doc.show(true);
    return true;
}

void level() { state().life.level(GetTickCount64()); }

void packet(const packets::Event& e) {
    const uint32_t me = read32(kOwnAccount);
    if (!me) return;
    const uint64_t now = GetTickCount64();
    hc::Life& life = state().life;
    if (const auto* h = std::get_if<packets::Hit>(&e)) {
        if (h->target == me && h->source != me && h->damage > 0) life.struck(now);
        else if (h->source == me && h->target != me) h->skill && !h->ground ? life.skill(now) : life.fought(now);
    } else if (const auto* c = std::get_if<packets::SkillCast>(&e)) {
        if (c->source == me) life.skill(now);
    }
}

}  // namespace uagfx::win::herocirclewin
