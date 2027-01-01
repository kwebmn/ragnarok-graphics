#include <algorithm>
#include <cstdlib>
#include <optional>

#include "app/page.hpp"
#include "core/settings/strings.hpp"

namespace uagfx::app {
namespace {

using namespace settings;

constexpr int kFullscreen = 1201;
constexpr int kWindow = 1202;
constexpr int kMonitor = 1203;
constexpr int kUi = 1205;
constexpr int kUiExact = 1206;
constexpr int kSize = 1207;
constexpr int kWidth = 1208;  // kWidth + 1: the height

void fill(HDC dc, const RECT& r, COLORREF colour) {
    HBRUSH b = CreateSolidBrush(colour);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

// 3.0.29-beta.29: the monitor with its task bar and the game over it, to scale - larger than its room red
void drawScreen(HDC dc, SIZE size, const MonitorInfo& mon, Size out, bool whole, const std::wstring& desk) {
    const auto x = [&](int v) { return int(MulDiv(v, size.cx, mon.pixels.width)); };
    const auto y = [&](int v) { return int(MulDiv(v, size.cy, mon.pixels.height)); };
    fill(dc, RECT{0, 0, size.cx, size.cy}, RGB(70, 76, 84));  // the monitor's rim
    fill(dc, RECT{2, 2, size.cx - 2, size.cy - 2}, RGB(214, 224, 234));
    const int bar = y(mon.work.height > 0 ? mon.pixels.height - mon.work.height : 0);
    if (bar > 0) fill(dc, RECT{2, size.cy - 2 - bar, size.cx - 2, size.cy - 2}, RGB(168, 180, 192));
    SetBkMode(dc, TRANSPARENT);
    if (out.width > 0 && out.height > 0) {
        const bool over = !whole && (out.width > mon.work.width || out.height > mon.work.height);
        const int title = whole ? 0 : std::max(3, y(MulDiv(30, mon.scale, 100)));
        const int w = whole ? size.cx - 4 : std::min(int(size.cx) - 4, x(out.width));
        const int h = whole ? size.cy - 4 : std::min(int(size.cy) - 4, y(out.height) + title);
        const int left = (size.cx - w) / 2, top = whole ? 2 : std::max(2, (int(size.cy) - bar - h) / 2);
        const RECT game{left, top, left + w, top + h};
        fill(dc, game, over ? RGB(196, 43, 28) : RGB(0, 95, 184));
        if (title > 0) {
            const RECT caption{game.left, game.top, game.right, game.top + title};
            fill(dc, caption, RGB(250, 250, 250));
        }
        RECT words{game.left, game.top + title, game.right, game.bottom};
        SetTextColor(dc, RGB(255, 255, 255));
        const std::wstring text = std::to_wstring(out.width) + L"\u00d7" + std::to_wstring(out.height);
        DrawTextW(dc, text.c_str(), int(text.size()), &words, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SIZE line{};
        GetTextExtentPoint32W(dc, desk.c_str(), int(desk.size()), &line);
        if (!whole && game.top - 2 > line.cy) {  // the monitor's own size where there is room over the window
            RECT over_{4, 3, size.cx - 4, game.top};
            SetTextColor(dc, RGB(60, 70, 80));
            DrawTextW(dc, desk.c_str(), int(desk.size()), &over_, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
        }
    }
}

// The Screen page (stage 2 spec §5): how the game is shown, on which monitor, how large its interface is.
class ScreenPage : public Page {
public:
    explicit ScreenPage(PageHost& host) : Page(host) {}

    void build(Panel& p) override {
        Model& m = host_.model();
        const std::vector<MonitorInfo>& monitors = m.system().monitors;
        const ScreenChoice c = m.screenChoice();
        p.heading(t(Text::PageScreen));
        if (!gameKeyExists(m.now().registry)) p.note(t(Text::ScreenFirstRun), Tone::Warn);
        if (monitors.empty()) return;
        const int index = c.monitor >= 0 && size_t(c.monitor) < monitors.size() ? c.monitor : 0;
        const MonitorInfo& mon = monitors[size_t(index)];
        // ROExt sizes the window, and its ini is written only while the game is closed (spec §4.1): until then what
        // changes the window is grey (0.6.0 review M4). The full screen never needs it (0.6.1 minor 6).
        const Snapshot& snap = m.now();
        const bool roext = snap.roext.active && (snap.roext.lock || snap.roext.size.width > 0) &&
                           (snap.roextModule >= 0 || snap.roextInDriver);  // 3.0.1-beta.8: or the driver's [roext]
        const bool open = !m.screenWaits();

        // 3.0.2-beta.6: the hints «Довідка» shows too
        p.radio(kFullscreen, t(Text::ScreenShow), t(Text::ScreenFullscreen), c.show == Show::Fullscreen, true,
                t(Text::ScreenShowHint));
        p.radio(kWindow, L"", t(Text::ScreenWindow), c.show == Show::Window, false, t(Text::ScreenShowHint));
        p.gap(6);
        std::vector<std::wstring> items;
        for (size_t i = 0; i < monitors.size(); ++i)
            items.push_back(tf(Text::MonitorItem, {num(long(i) + 1), num(monitors[i].pixels.width),
                                                   num(monitors[i].pixels.height), num(monitors[i].scale)}) +
                            (monitors[i].primary ? t(Text::MonitorMain) : L""));
        p.choice(kMonitor, t(Text::ScreenMonitor), items, index, t(Text::ScreenMonitorHint),
                 monitors.size() > 1 && open);

        const Size out = c.show == Show::Fullscreen ? mon.pixels : c.window;
        const Lang l = host_.lang();
        if (c.show == Show::Window) {  // 3.0.29-beta.29: the window first, by how much of the screen it takes
            sizes_ = windowSizes(mon, m.system().frame);
            const Size usual = defaultWindow(mon, m.system().frame);
            if (c.window.width > 0 && std::find(sizes_.begin(), sizes_.end(), c.window) == sizes_.end())
                sizes_.push_back(c.window);
            std::sort(sizes_.begin(), sizes_.end(), [](Size x, Size y) {
                return x.width != y.width ? x.width > y.width : x.height > y.height;
            });
            items.clear();
            int selected = -1;
            for (size_t i = 0; i < sizes_.size(); ++i) {
                const Size s = sizes_[i];
                const std::string more = s.height * 4 == s.width * 3 ? " · 4:3" : std::string();
                items.push_back(
                    tf(Text::WindowShare, {num(widthShare(s, mon)), num(s.width), num(s.height), more}) +
                    (s == usual ? t(Text::WindowShareUsual) : L""));
                if (s == c.window) selected = int(i);
            }
            items.push_back(t(Text::WindowOwnSize));
            if (ownSize()) selected = int(sizes_.size());
            p.choice(kSize, t(Text::ScreenWindowSize), items, selected, t(Text::ScreenWindowSizeHint), open);
            if (std::find(sizes_.begin(), sizes_.end(), mon.pixels) == sizes_.end())
                p.note(tf(Text::WindowWholeScreen, {num(mon.pixels.width), num(mon.pixels.height)}), Tone::Normal);
            if (ownSize())
                p.pair(kWidth, t(Text::WindowOwnSizeFields), c.window.width, c.window.height,
                       t(Text::ScreenWindowSizeHint), open);
        }
        uis_ = uiChoices(c, monitors, snap.roext, m.system().frame);
        if (std::find(uis_.begin(), uis_.end(), c.ui) == uis_.end()) {
            uis_.push_back(c.ui);
            std::sort(uis_.begin(), uis_.end());
        }
        items.clear();
        for (int u : uis_) {  // 0.41: x2, x3 - each game pixel a whole square of the screen's
            const Size game = gameSize(out, u);  // as the plan rounds it (0.6.0 review M15)
            items.push_back(tf(Text::UiItem, {num(u), num(game.width), num(game.height)}) +
                            (u == mon.scale ? t(Text::UiItemWindows) : L"") +
                            (u % 100 == 0 && u >= 200 ? t(Text::ScreenCrispest) : L""));
        }
        items.push_back(t(Text::UiOwn));
        p.choice(kUi, t(Text::ScreenUi), items,
                 ownUi() ? int(uis_.size()) : int(std::find(uis_.begin(), uis_.end(), c.ui) - uis_.begin()),
                 t(Text::ScreenUiHint), open);
        if (ownUi()) p.number(kUiExact, t(Text::ScreenUiExact), wide(num(c.ui)), t(Text::ScreenUiHint), open);
        if (mon.pixels.width > 0 && mon.pixels.height > 0) {
            const int w = 260;
            p.picture(w, std::clamp(w * mon.pixels.height / mon.pixels.width, 60, 260), [&](HDC dc, SIZE size, HFONT) {
                drawScreen(dc, size, mon, out, c.show == Show::Fullscreen,
                           tf(Text::ScreenPictureDesk, {num(mon.pixels.width), num(mon.pixels.height)}));
            });
        }

        if (told() && *told() == c)
            p.note(c.show == Show::Window
                       ? tf(Text::ScreenSettledWindow, {num(c.window.width), num(c.window.height), num(c.ui)})
                       : tf(Text::ScreenSettledFull, {num(c.ui)}),
                   Tone::Warn);
        const ScreenPlan plan = m.screenPlan();
        if (plan.problem != ScreenProblem::None) {
            p.note(t(problemText(plan.problem)), Tone::Bad);
        } else {
            std::wstring line =
                c.show == Show::Window
                    ? tf(Text::ScreenResultWindow, {num(widthShare(out, mon)), num(plan.game.width),
                                                    num(plan.game.height), scaleText(plan.s, l)})
                    : tf(Text::ScreenResult, {num(plan.game.width), num(plan.game.height), num(out.width),
                                              num(out.height), scaleText(plan.s, l)});
            if (c.show == Show::Fullscreen && integerScale(plan.s)) line += t(Text::ScreenCrispest);
            p.note(line, Tone::Normal);
        }
        if (c.show == Show::Fullscreen) p.note(t(Text::ScreenAltTab));
        p.gap(6);
        const ScreenNow now = m.screenNow();
        if (now.game.width > 0 && !(now.choice == c)) {  // 3.0.29-beta.29: what it is till then, where it changes
            if (now.choice.show == Show::Window)
                p.note(tf(Text::ScreenNowWindow, {num(now.choice.window.width), num(now.choice.window.height),
                                                  num(now.choice.ui), num(now.game.width), num(now.game.height)}));
            else
                p.note(tf(Text::ScreenNowFullscreen, {num(now.game.width), num(now.game.height), num(now.choice.ui)}));
        }
        if (roext) {
            if (!snap.roextInDriver)  // 3.0.29-beta.33: the driver makes the window itself, no ROExt to tell of
                p.note(tf(Text::ScreenRoext, {snap.modules[size_t(snap.roextModule)].info.ini}));
            if (!open) p.note(t(Text::ErrGameRunning), Tone::Warn);  // spec §4.1
        }
        p.note(t(Text::AfterRestart));
    }

    void command(int id, int code) override {
        Model& m = host_.model();
        ScreenChoice c = m.screenChoice();
        bool closed = false;  // a field of one's own number put away
        HWND ctl = GetDlgItem(host_.window(), id);
        const LRESULT sel = SendMessageW(ctl, CB_GETCURSEL, 0, 0);
        // A list's pick is taken when the list is closed: while it is open the arrows go through its items, and a
        // rebuild would close it under them (0.6.0 review M6).
        const bool picked =
            code == CBN_CLOSEUP || (code == CBN_SELCHANGE && !SendMessageW(ctl, CB_GETDROPPEDSTATE, 0, 0));
        const std::vector<MonitorInfo>& monitors = m.system().monitors;
        if ((id == kFullscreen || id == kWindow) && code == BN_CLICKED) {
            c.show = id == kFullscreen ? Show::Fullscreen : Show::Window;
            if (c.show == Show::Window && c.window.width <= 0 && !monitors.empty())
                c.window = defaultWindow(monitors[0], m.system().frame);
        } else if (id == kMonitor && picked && sel >= 0 && size_t(sel) < monitors.size()) {
            c.monitor = int(sel);
            const std::vector<Size> fit = windowSizes(monitors[size_t(sel)], m.system().frame);
            if (c.show == Show::Window && std::find(fit.begin(), fit.end(), c.window) == fit.end())
                c.window = defaultWindow(monitors[size_t(sel)], m.system().frame);
        } else if ((id == kUi && picked && sel >= 0 && size_t(sel) == uis_.size()) ||
                   (id == kSize && picked && sel >= 0 && size_t(sel) == sizes_.size())) {
            bool& own = id == kUi ? ownUi() : ownSize();  // 3.0.29-beta.29: the fields, for a number of one's own
            if (own) return;
            own = true;
            host_.rebuild();
            return;
        } else if (id == kUi && picked && sel >= 0 && size_t(sel) < uis_.size()) {
            c.ui = uis_[size_t(sel)];
            closed = ownUi();
            ownUi() = false;
        } else if (id == kUiExact && code == EN_KILLFOCUS) {
            const int v = std::atoi(controlText(ctl).c_str());
            if (v >= kUiMin && v <= kUiMax) c.ui = v;
        } else if (id == kSize && picked && sel >= 0 && size_t(sel) < sizes_.size()) {
            c.window = sizes_[size_t(sel)];
            closed = ownSize();
            ownSize() = false;
        } else if ((id == kWidth || id == kWidth + 1) && code == EN_KILLFOCUS) {
            const int w = std::atoi(controlText(GetDlgItem(host_.window(), kWidth)).c_str());
            const int h = std::atoi(controlText(GetDlgItem(host_.window(), kWidth + 1)).c_str());
            if (w > 0 && h > 0) c.window = Size{w, h};
        } else {
            return;
        }
        // 3.0.29-beta.29: what the game would not start with never stays - the nearest that works, and it is told
        const ScreenChoice works = settled(c, monitors, m.now().roext, m.system().frame);
        if (!(works == c)) told() = works;
        c = works;
        if (c == m.screenChoice()) {
            // Nothing changed: no rebuild, it would take down the control the focus goes to - only a field that shows
            // something else than its value (a number out of range, "0175") gets the value back.
            if (closed || (code == EN_KILLFOCUS && !fieldsShow(c))) host_.rebuild();
            return;
        }
        m.setScreen(c);
        host_.changed();
        host_.rebuild();  // the result, the problem and the lists follow the choice
    }

private:
    // The fields for a number of one's own open - kept while the app runs, the page is made anew by every change
    static bool& ownSize() {
        static bool open = false;
        return open;
    }
    static bool& ownUi() {
        static bool open = false;
        return open;
    }

    // The choice put in place of one the game would not start with: its note stays while the choice does
    static std::optional<ScreenChoice>& told() {
        static std::optional<ScreenChoice> c;
        return c;
    }

    // Whether the number fields there are show the choice as build() writes it.
    bool fieldsShow(const ScreenChoice& c) const {
        const HWND w = host_.window();
        const HWND exact = GetDlgItem(w, kUiExact);
        const HWND width = GetDlgItem(w, kWidth);
        const HWND height = GetDlgItem(w, kWidth + 1);
        return (!exact || controlText(exact) == num(c.ui)) && (!width || controlText(width) == num(c.window.width)) &&
               (!height || controlText(height) == num(c.window.height));
    }

    std::vector<int> uis_;
    std::vector<Size> sizes_;
};

}  // namespace

std::unique_ptr<Page> makeScreenPage(PageHost& host) { return std::make_unique<ScreenPage>(host); }

}  // namespace uagfx::app
