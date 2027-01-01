#include "app/main_window.hpp"

#include <cmath>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <memory>

#include "app/app_disk.hpp"
#include "app/check_notify.hpp"
#include "app/client_patch.hpp"
#include "app/files.hpp"
#include "app/installer.hpp"
#include "app/mcp_watch.hpp"
#include "app/mnemonic.hpp"
#include "app/notes_window.hpp"
#include "app/report_send.hpp"
#include "app/reports.hpp"
#include "app/status_info.hpp"
#include "app/launcher.hpp"
#include "app/modes.hpp"
#include "app/update.hpp"
#include "app/update_run.hpp"
#include "app/update_window.hpp"
#include "core/settings/strings.hpp"
#include "core/update_words.hpp"
#include "core/graphics_test.hpp"
#include "core/layout.hpp"
#include "core/notify.hpp"
#include "core/report_answers.hpp"
#include "core/report_texts.hpp"
#include "core/settings/choice_presets.hpp"
#include "core/settings/search.hpp"
#include "core/start_failures.hpp"
#include "core/update_check.hpp"
#include "core/version.hpp"
#include "win/threads.hpp"

namespace uagfx::app {
namespace {

using namespace settings;

const wchar_t* const kClass = kAppWindowClass;  // 3.0.24-beta.45: the update finds it by it (app/update_run)
const wchar_t kViewClass[] = L"uaroGraphicsPage";
constexpr int kWidth = 880;  // the client area at 96 DPI: the least (2.6: it was the only size)
constexpr int kHeight = 600;
constexpr int kStartWidth = 1100;  // 2.6: the first start's, where the screen has room
constexpr int kStartHeight = 720;
constexpr int kSidebar = 10;
constexpr int kLang = 11;
constexpr int kApply = 20;
constexpr int kPlay = 21;
constexpr int kUndo = 22;
constexpr int kCloseButton = 23;
constexpr int kModeFirst = 30;     // 2.6: the three modes' buttons, 30-32
constexpr int kSearch = 33;        // the search field
constexpr int kReportButton = 34;  // 2.13: «Звернення» (0.51-2.12: "Report a problem")
constexpr int kTabFirst = 40;      // a view's tabs, 40-43: the page view's children, made with the page
constexpr int kResetView = 44;     // "Reset the page to the recommended values", made with the page
constexpr int kStrip = 26;         // 2.6: the status bar's height at 96 DPI
constexpr int kStripUpdate = 45;   // 2.10: the status bar's "Update"
constexpr int kHeader = 52;        // 2.6: the header's height at 96 DPI
constexpr int kList = 200;         // the list's width
constexpr int kAnswerOpen = 46;    // 3.0.9-beta.4: the answer strip's «Відкрити»
constexpr int kAnswerStrip = 40;   // its height at 96 DPI
constexpr int kBackButton = 47;    // 3.0.18-beta.193: «← До гри» - the launcher again
constexpr int kBackWidth = 120;    // its width at 96 DPI
constexpr UINT kRebuild = WM_APP + 1;
constexpr UINT kShowPage = WM_APP + 7;  // 1.6: wParam the page; 2.6: the view, lParam its tab
constexpr UINT kAskStats = WM_APP + 8;  // 2.2.1: once, the window shown: may the statistics (and the reports) go
constexpr UINT kAskMachine = WM_APP + 9;  // 2.12: the card or the screen changed since the settings were picked
constexpr UINT kOpenReports = WM_APP + 10;  // 2.13: --report - «Нове звернення» once the window is up
constexpr UINT kChecked = WM_APP + 11;  // 3.0.1-beta.8: a start check's answer is in (app/check_notify)
constexpr UINT kNotice = WM_APP + 12;   // 3.0.10-beta.3: our notification's icon - its balloon or itself clicked
// 2.13: WM_COPYDATA of a second app the game's Ctrl+Shift+F10 started: "<shot>\n<map>" in UTF-8
constexpr ULONG_PTR kReportData = 0x52505254;
constexpr ULONG_PTR kAnswerData = 0x52504E41;  // 3.0.9-beta.4: a second app's --answer (the code)

// 2.2.1: the day's statistics, on a thread of its own (the network may take seconds); the folder's copy its own.
DWORD WINAPI sendStats(void* folder) {
    std::unique_ptr<std::wstring> dir(static_cast<std::wstring*>(folder));
    std::string error;
    sendUsage(*dir, false, error);
    return 0;
}
constexpr UINT_PTR kTimer = 1;
constexpr UINT_PTR kTickTimer = 2;  // 0.43: a page's tick()
constexpr UINT_PTR kSearchTimer = 3;  // 2.6: the search runs once the typing stops for a moment
constexpr UINT_PTR kMoreGames = 4;    // 3.0.4-beta.4: the set's next game window ([windows] start_count)
constexpr UINT_PTR kAnswersTimer = 5;  // 3.0.10-beta.3: the developer's answers asked again (recheckReports)
constexpr UINT_PTR kUndoTimer = 6;     // 3.0.18-beta.194: the look picker's «Скасувати» gone after 5 s
constexpr UINT kUndoMs = 5000;
constexpr UINT kAnswersEveryMs = 5 * 60 * 1000;

// 3.0.18-beta.193 (the launcher: «это игра, а не приложение»): Windows' own frame dark - DWM's dark title bar
// (DWMWA_USE_IMMERSIVE_DARK_MODE: 20, 19 before Windows 10 2004) and on Windows 11 the caption in the launcher's ground
// (DWMWA_CAPTION_COLOR 35); dwmapi by LoadLibrary (the app's imports as they were). Snap, sizing, the buttons stay
// Windows'.
void darkFrame(HWND hwnd) {
    static const HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    using SetFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    static const SetFn set =
        reinterpret_cast<SetFn>(reinterpret_cast<void*>(GetProcAddress(dwm, "DwmSetWindowAttribute")));
    if (!set) return;
    const BOOL on = TRUE;
    if (FAILED(set(hwnd, 20, &on, sizeof on))) set(hwnd, 19, &on, sizeof on);
    const COLORREF caption = RGB(0x0B, 0x0E, 0x14);
    set(hwnd, 35, &caption, sizeof caption);
}

}  // namespace

int MainWindow::run(HINSTANCE inst, int show) {
    if (HWND other = FindWindowW(kClass, nullptr)) {  // one settings app at a time: two would write over each other
        if (startReport_ && !reportStart_.code.empty()) {  // 3.0.9-beta.4: the open app shows the game's answer
            std::string& code = reportStart_.code;
            COPYDATASTRUCT cd{kAnswerData, DWORD(code.size()), code.data()};
            SendMessageW(other, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&cd));
        } else if (startReport_) {  // 2.13: the open app makes the game's report
            const std::string text = utf8(reportStart_.shot) + "\n" + reportStart_.map;
            COPYDATASTRUCT cd{kReportData, DWORD(text.size()), const_cast<char*>(text.data())};
            SendMessageW(other, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&cd));
        }
        ShowWindow(other, SW_RESTORE);
        SetForegroundWindow(other);
        return 0;
    }
    model_ = std::make_unique<Model>();
    const auto saved = model_->savedLanguage();
    // 0.48: English until one is chosen; 2.12: Windows' language until then (uk, ru, else en)
    lang_ = settings::windowLang(saved, PRIMARYLANGID(GetUserDefaultUILanguage()));
    mode_ = model_->startMode();  // 2.6
    shown_ = viewsOf(mode_).front();
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));  // IDC_ARROW
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = kClass;
    RegisterClassExW(&wc);
    WNDCLASSEXW vc = wc;  // the page view (0.22.1)
    vc.lpfnWndProc = viewProc;
    vc.hIcon = vc.hIconSm = nullptr;
    vc.lpszClassName = kViewClass;
    RegisterClassExW(&vc);
    // 2.6: a window that grows and is maximized, as it was closed the last time
    hwnd_ = CreateWindowExW(0, kClass, wtr(lang_, Text::AppTitle).c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                            CW_USEDEFAULT, CW_USEDEFAULT, kWidth, kHeight, nullptr, nullptr, inst, this);
    if (!hwnd_) return 1;
    if (const auto place = model_->savedPlace()) {
        RECT r{place->left, place->top, place->right, place->bottom};
        if (MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) {  // a monitor that is gone: the default place
            WINDOWPLACEMENT wp{};
            wp.length = sizeof wp;
            GetWindowPlacement(hwnd_, &wp);
            wp.rcNormalPosition = r;
            wp.showCmd = SW_HIDE;
            SetWindowPlacement(hwnd_, &wp);
            if (place->maximized && (show == SW_SHOWNORMAL || show == SW_SHOWDEFAULT || show == SW_SHOW))
                show = SW_SHOWMAXIMIZED;
        }
    }
    ShowWindow(hwnd_, show);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_MOUSEWHEEL && wheelToPage(msg)) continue;
        if (msg.message == WM_KEYDOWN && msg.wParam == 'F' && GetKeyState(VK_CONTROL) < 0 && search_ &&
            !launcherOn_) {  // 2.6; 3.0.18-beta.193: the settings' search, not the launcher's
            SetFocus(search_);
            SendMessageW(search_, EM_SETSEL, 0, -1);
            continue;
        }
        // 3.0.18-beta.211 (the keyboard concept, stage 7): Ctrl+PgUp / PgDn - the page before / after in the list
        if (msg.message == WM_KEYDOWN && (msg.wParam == VK_PRIOR || msg.wParam == VK_NEXT) &&
            GetKeyState(VK_CONTROL) < 0 && !launcherOn_) {
            const std::vector<settings::View> views = settings::viewsOf(mode_);
            if (!views.empty()) {
                const auto at = std::find(views.begin(), views.end(), shown_);
                const int n = int(views.size()), i = at == views.end() ? 0 : int(at - views.begin());
                showView(views[size_t((i + (msg.wParam == VK_NEXT ? 1 : n - 1)) % n)], 0);
            }
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == 'D' && GetKeyState(VK_CONTROL) < 0 &&
            GetKeyState(VK_SHIFT) < 0) {  // 2.15: the Developer mode, whose button players do not see
            developerShown_ = true;
            setMode(Mode::Developer);
            continue;
        }
        if (IsDialogMessageW(hwnd_, &msg)) {  // Tab, arrows and Alt+letter between the controls
            if (msg.message == WM_KEYDOWN || msg.message == WM_SYSCHAR || msg.message == WM_CHAR) showFocused();
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return int(msg.wParam);
}

LRESULT CALLBACK MainWindow::proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* self = static_cast<MainWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    return self ? self->handle(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK MainWindow::viewProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* self = static_cast<MainWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    return self && self->view_ == hwnd ? self->handleView(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

// The page's controls report to the main window as before; the view scrolls by its bar and the wheel.
LRESULT MainWindow::handleView(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_COMMAND:
        case WM_NOTIFY:
        case WM_HSCROLL:
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            return handle(msg, wp, lp);
        case WM_VSCROLL: {
            if (lp) return 0;  // a control's own, not the view's bar
            SCROLLINFO si{};
            si.cbSize = sizeof si;
            si.fMask = SIF_ALL;
            GetScrollInfo(view_, SB_VERT, &si);
            int y = scroll_;
            switch (LOWORD(wp)) {
                case SB_LINEUP: y -= px(40, dpi_); break;
                case SB_LINEDOWN: y += px(40, dpi_); break;
                case SB_PAGEUP: y -= int(si.nPage); break;
                case SB_PAGEDOWN: y += int(si.nPage); break;
                case SB_THUMBTRACK:
                case SB_THUMBPOSITION: y = si.nTrackPos; break;
                case SB_TOP: y = 0; break;
                case SB_BOTTOM: y = pageHeight_; break;
                default: break;
            }
            scrollTo(y);
            return 0;
        }
        case WM_MOUSEWHEEL:  // 120 a notch: 60 pixels at 96 DPI; a touchpad's smaller steps as smoothly
            scrollTo(scroll_ - int(short(HIWORD(wp))) * px(60, dpi_) / WHEEL_DELTA);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(view_, msg, wp, lp);
}

void MainWindow::scrollTo(int y) {
    RECT r;
    GetClientRect(view_, &r);
    y = std::clamp(y, 0, std::max(0, pageHeight_ - int(r.bottom)));
    if (y == scroll_) return;
    ScrollWindowEx(view_, 0, scroll_ - y, nullptr, nullptr, nullptr, nullptr,
                   SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
    scroll_ = y;
    SetScrollPos(view_, SB_VERT, y, TRUE);
    if (panel_) panel_->moveTips();
}

// The bar's range is the page's height; a page that fits shows no bar.
void MainWindow::updateScrollBar() {
    RECT r;
    GetClientRect(view_, &r);
    SCROLLINFO si{};
    si.cbSize = sizeof si;
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = std::max(0, pageHeight_ - 1);
    si.nPage = UINT(std::max(0L, r.bottom));
    si.nPos = scroll_;
    SetScrollInfo(view_, SB_VERT, &si, TRUE);
}

void MainWindow::showFocused() {
    HWND f = GetFocus();
    if (!view_ || !f || !IsChild(view_, f)) return;
    RECT r;
    GetWindowRect(f, &r);
    MapWindowPoints(nullptr, view_, reinterpret_cast<POINT*>(&r), 2);
    RECT c;
    GetClientRect(view_, &c);
    const int margin = px(8, dpi_);
    if (r.top < margin)
        scrollTo(scroll_ + r.top - margin);
    else if (r.bottom > c.bottom - margin)
        scrollTo(scroll_ + r.bottom - c.bottom + margin);
}

bool MainWindow::wheelToPage(const MSG& m) {
    if (!view_) return false;
    const POINT at{short(LOWORD(m.lParam)), short(HIWORD(m.lParam))};  // screen coordinates
    HWND under = WindowFromPoint(at);
    if (!under || (under != view_ && !IsChild(view_, under))) return false;
    // A list scrolls itself (the tables of the AI textures and of the diagnostics); an open combo box's list is a
    // window of its own, outside the view.
    wchar_t cls[32] = {};
    GetClassNameW(under, cls, 32);
    if (lstrcmpiW(cls, WC_LISTVIEWW) == 0 || lstrcmpiW(cls, L"ListBox") == 0) return false;
    SendMessageW(view_, WM_MOUSEWHEEL, m.wParam, m.lParam);
    return true;
}

void MainWindow::makeFonts() {
    if (!pageFont_) {  // the page keeps its fonts until it is made again (buildPage)
        pageFont_ = font_;
        pageHeading_ = heading_;
    } else {  // made at a DPI change before: nothing but the bar keeps them, and layout() gives it the new ones
        if (font_) DeleteObject(font_);
        if (heading_) DeleteObject(heading_);
    }
    font_ = makeFont(dpi_, false);
    heading_ = makeFont(dpi_, true, 115);
    if (bold_) DeleteObject(bold_);  // the list's own: drawn with it
    bold_ = makeFont(dpi_, true);
}

void MainWindow::create() {
    dpi_ = windowDpi(hwnd_);
    makeFonts();
    HINSTANCE inst = GetModuleHandleW(nullptr);
    auto child = [&](const wchar_t* cls, DWORD style, int id, DWORD ex = 0) {
        HWND c = CreateWindowExW(ex, cls, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        return c;
    };
    // 2.6: the header - the modes, «Звернення» (2.13); the list of the mode's views, drawn here
    for (int i = 0; i < kModeCount; ++i)
        modes_[i] =
            child(L"BUTTON", BS_AUTORADIOBUTTON | BS_PUSHLIKE | WS_TABSTOP | (i ? 0 : WS_GROUP), kModeFirst + i);
    search_ = child(L"EDIT", ES_AUTOHSCROLL | WS_TABSTOP | WS_GROUP, kSearch, WS_EX_CLIENTEDGE);
    stripLeft_ = child(L"STATIC", SS_LEFT | SS_CENTERIMAGE | SS_NOPREFIX | SS_ENDELLIPSIS, 0);
    stripRight_ = child(L"STATIC", SS_RIGHT | SS_CENTERIMAGE | SS_NOPREFIX, 0);
    stripUpdate_ = child(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, kStripUpdate);
    markPrimary(stripUpdate_);  // 3.0.2: the important buttons blue
    ShowWindow(stripUpdate_, SW_HIDE);
    stripBrush_ = CreateSolidBrush(RGB(243, 243, 243));
    report_ = child(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP | WS_GROUP, kReportButton);
    back_ = child(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP | WS_GROUP, kBackButton);  // 3.0.18-beta.193: «← До гри»
    answerText_ = child(L"STATIC", SS_LEFT | SS_CENTERIMAGE | SS_NOPREFIX | SS_ENDELLIPSIS, 0);  // 3.0.9-beta.4
    answerOpen_ = child(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, kAnswerOpen);
    markPrimary(answerOpen_);
    ShowWindow(answerText_, SW_HIDE);
    ShowWindow(answerOpen_, SW_HIDE);
    answerBrush_ = CreateSolidBrush(RGB(255, 244, 232));
    listBrush_ = CreateSolidBrush(RGB(247, 247, 247));
    lineBrush_ = CreateSolidBrush(RGB(227, 227, 227));
    chosenBrush_ = CreateSolidBrush(RGB(230, 230, 230));
    accentBrush_ = CreateSolidBrush(toneColor(Tone::Accent));
    sidebar_ = child(L"LISTBOX",
                     LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_TABSTOP | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
                     kSidebar);
    // The page view: its controls are a group of the window's for Tab (control parent); it scrolls them.
    view_ = CreateWindowExW(WS_EX_CONTROLPARENT, kViewClass, L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_VSCROLL,
                            0, 0, 10, 10, hwnd_, nullptr, inst, this);
    langBox_ = child(WC_COMBOBOXW, CBS_DROPDOWNLIST | WS_TABSTOP, kLang);
    for (int i = 0; i < kLangCount; ++i)
        SendMessageW(langBox_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide(langName(Lang(i))).c_str()));
    SendMessageW(langBox_, CB_SETCURSEL, WPARAM(lang_), 0);
    banner_ = child(L"STATIC", SS_LEFT | SS_NOPREFIX, 0);
    ShowWindow(banner_, model_->system().elevated ? SW_SHOW : SW_HIDE);
    status_ = child(L"STATIC", SS_LEFT | SS_CENTERIMAGE | SS_NOPREFIX | SS_ENDELLIPSIS, 0);
    apply_ = child(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, kApply);
    markPrimary(apply_);  // blue while there is something to apply (grey, disabled, without)
    play_ = child(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, kPlay);
    markPrimary(play_);  // «Застосувати й грати» blue too (the user)
    undo_ = child(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, kUndo);
    close_ = child(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, kCloseButton);
    tooltip_ = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                               CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, hwnd_, nullptr, inst, nullptr);
    SendMessageW(tooltip_, TTM_SETMAXTIPWIDTH, 0, px(380, dpi_));
    SendMessageW(tooltip_, TTM_SETDELAYTIME, TTDT_AUTOPOP, 20000);
    // 2.6: a client area of 1100 x 720 at this DPI where the screen has room, else 880 x 600
    RECT r{0, 0, px(kStartWidth, dpi_), px(kStartHeight, dpi_)};
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    if (GetMonitorInfoW(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &mi)) {
        const int workWidth = mi.rcWork.right - mi.rcWork.left;
        const int workHeight = mi.rcWork.bottom - mi.rcWork.top;
        if (r.right > workWidth * 9 / 10 || r.bottom > workHeight * 9 / 10)
            r = RECT{0, 0, px(kWidth, dpi_), px(kHeight, dpi_)};
    }
    AdjustWindowRectEx(&r, DWORD(GetWindowLongPtrW(hwnd_, GWL_STYLE)), FALSE, 0);
    SetWindowPos(hwnd_, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
    // 3.0.18-beta.193: the launcher over the whole client, in front from the start; the frame dark
    darkFrame(hwnd_);
    std::string seen;
    readFile(model_->paths().dir + L"\\" + wide(layout::kSeenVersion), seen);
    while (!seen.empty() && (seen.back() == '\n' || seen.back() == '\r' || seen.back() == ' ')) seen.pop_back();
    seen_ = seen;
    launcher_.create(hwnd_, *this, model_->paths().dir + L"\\" + wide(layout::kLauncherArt));
    layout();
    retext();
    // 2.4.2: the game's key this app's from its start, setup.exe out of it - written when there is none (the game would
    // start setup.exe and wait for it), setup.exe's values taken over while the game is closed
    const std::wstring owned = model_->ownGameKey(lang_);
    if (!owned.empty()) message(owned, true);
    model_->recordChannel(lang_);  // 3.0.0-beta.2: a beta build's install stays on «Бета» after a release build
    installer::atStart(model_->paths().dir);  // 3.0.1: an unpacked client's shortcut; this folder's Apps entry right
    syncLibraries();  // 3.0.1-beta.5: our own libraries in the game's root as their switches say
    // 3.0.1-beta.8: the checks first, the page while they ask; each wakes the window with its answer (kChecked)
    setCheckWindow(hwnd_, kChecked);
    startUpdateCheck();  // 2.10: at every start, on a thread of its own (about a second)
    startLauncherCheck(lang_);  // 2.11: the news and the online count of «Гра»
    startClientPatchCheck(model_->paths().dir);  // 2.14: the game's new files
    siteAsked_ = updateAsked_ = GetTickCount64();
    // 3.0.24-beta.35 (the owner: «давай все через mcp»): the watchdog's MCP at the game's [mcp] port + 1
    if (model_->now().config.mcpEnabled)
        mcpwatch::start(hwnd_, model_->now().config.mcpPort + 1, model_->paths().dir, model_->paths().ini);
    // 2.13: the waiting reports sent, the answers counted
    startReportsCheck(model_->paths().dir, computerKey(model_->paths().dir));
    buildPage();
    showSettingsControls();  // 3.0.18-beta.193: the launcher in front, the settings' controls hidden under it
    SetTimer(hwnd_, kTimer, 2000, nullptr);  // whether the game was started or closed meanwhile
    SetTimer(hwnd_, kAnswersTimer, kAnswersEveryMs, nullptr);  // 3.0.10-beta.3
    // 2.12: a fresh install set up for this computer at once («Гра» says so), a changed card or screen asked about
    if (model_->startSetup(lang_) == settings::FirstStart::Ask) PostMessageW(hwnd_, kAskMachine, 0, 0);
    // 3.0.18-beta.199 (the owner: «автоопределение видеокарты надо делать сразу при первом запуске»): the first start's
    // card looked at and its picture and textures put in at once - the cards over the launcher only change them
    if (seen_.empty() && !model_->playedHere()) {
        bool changes = false;
        for (const auto& [key, token] : cardSet(false))
            if (const settings::IniSetting* s = settings::findSetting(key))
                if (model_->token(*s) != token) {
                    model_->setToken(*s, token);
                    changes = true;
                }
        if (changes) {
            model_->apply(lang_);
            reload();
        }
    }
    PostMessageW(hwnd_, kAskStats, 0, 0);
    if (startReport_) PostMessageW(hwnd_, kOpenReports, 0, 0);
}

// 2.6: the page view right of the list, between the header and the buttons' row; the page's own left margin holds
// the "changed" dots
RECT MainWindow::pageArea() const {
    RECT client;
    GetClientRect(hwnd_, &client);
    return RECT{px(kList + 8, dpi_), contentTop() + px(8, dpi_), client.right - px(8, dpi_),
                rowTop() - px(9 + 8, dpi_)};
}

int MainWindow::answerTop() const { return px(kHeader, dpi_) + 1 + (model_->system().elevated ? px(48, dpi_) : 0); }

int MainWindow::contentTop() const { return answerTop() + (answerShown() ? px(kAnswerStrip, dpi_) : 0); }

int MainWindow::rowTop() const {
    RECT c;
    GetClientRect(hwnd_, &c);
    return c.bottom - px(kStrip + 46, dpi_);
}

void MainWindow::layout() {
    RECT c;
    GetClientRect(hwnd_, &c);
    const int w = c.right;
    auto at = [&](int v) { return px(v, dpi_); };
    for (HWND ctl : {sidebar_, langBox_, banner_, status_, apply_, play_, undo_, close_, report_, search_, modes_[0],
                     modes_[1], modes_[2], stripLeft_, stripRight_, answerText_, answerOpen_, back_})
        SendMessageW(ctl, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    // 3.0.18-beta.193: the launcher over the whole client; «← До гри» first in the settings' header
    if (launcher_.hwnd()) MoveWindow(launcher_.hwnd(), 0, 0, w, c.bottom, TRUE);
    MoveWindow(back_, at(16), at(11), at(kBackWidth), at(30), TRUE);
    // 2.6: the modes, the search (what the rest leaves of 300), "Report a problem" and the language on the right
    int x = at(16 + kBackWidth + 12);
    for (int i = 0; i < kModeCount; ++i) {  // 2.15: the Developer mode's button while it is the mode, or Ctrl+Shift+D
        const bool shown = modeShown(i);
        ShowWindow(modes_[i], shown && !launcherOn_ ? SW_SHOW : SW_HIDE);
        if (!shown) continue;
        MoveWindow(modes_[i], x, at(11), at(100), at(30), TRUE);
        x += at(100) + at(2);
    }
    const int right = w - at(16 + 130 + 12 + 170 + 12);
    MoveWindow(search_, x + at(10), at(12), std::clamp(right - x - at(10), at(120), at(300)), at(28), TRUE);
    MoveWindow(langBox_, w - at(16) - at(130), at(14), at(130), at(240), TRUE);
    MoveWindow(report_, w - at(16 + 130 + 12 + 170), at(11), at(170), at(30), TRUE);
    MoveWindow(banner_, at(16), at(kHeader) + at(5), w - at(32), at(40), TRUE);
    const int ay = answerTop();  // 3.0.9-beta.4: the answer strip, under the header (and the banner)
    MoveWindow(answerOpen_, w - at(16 + 120), ay + at(6), at(120), at(28), TRUE);
    MoveWindow(answerText_, at(16), ay, w - at(16 + 120 + 12 + 16), at(kAnswerStrip), TRUE);
    const int top = contentTop();
    const int by = rowTop();
    MoveWindow(sidebar_, 0, top + at(8), at(kList), by - at(9) - top - at(8), TRUE);
    SendMessageW(sidebar_, LB_SETITEMHEIGHT, 0, at(32));
    const int bh = at(32);
    x = w - at(12);
    for (auto b : {std::make_pair(close_, 110), std::make_pair(undo_, 120), std::make_pair(play_, 220),
                   std::make_pair(apply_, 130)}) {
        x -= at(b.second);
        MoveWindow(b.first, x, by, at(b.second), bh, TRUE);
        x -= at(8);
    }
    MoveWindow(status_, at(12), by, x - at(12), bh, TRUE);
    // 2.6: the status bar - the driver and the pack on the left, the game on the right
    const int sy = c.bottom - at(kStrip);
    MoveWindow(stripRight_, w - at(16 + 220), sy, at(220), at(kStrip), TRUE);
    MoveWindow(stripUpdate_, w - at(16 + 220 + 8 + 110), sy + at(2), at(110), at(kStrip - 4), TRUE);
    MoveWindow(stripLeft_, at(16), sy, w - at(16 + 220 + 8 + 110 + 16 + 16), at(kStrip), TRUE);
    const RECT page = pageArea();
    MoveWindow(view_, page.left, page.top, page.right - page.left, page.bottom - page.top, TRUE);
    InvalidateRect(hwnd_, nullptr, TRUE);  // the lines and the list's ground move with them
}

// 2.6: the header's line, the list's ground and edge, the line over the buttons' row
void MainWindow::paint() {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd_, &ps);
    RECT c;
    GetClientRect(hwnd_, &c);
    const int top = contentTop();
    const int bottom = rowTop() - px(9, dpi_);
    const int list = px(kList, dpi_);
    const RECT header{0, px(kHeader, dpi_), c.right, px(kHeader, dpi_) + 1};
    const RECT ground{0, top, list, bottom};
    const RECT edge{list, top, list + 1, bottom};
    const RECT foot{0, bottom, c.right, bottom + 1};
    const RECT strip{0, c.bottom - px(kStrip, dpi_), c.right, c.bottom};
    const RECT stripLine{0, strip.top, c.right, strip.top + 1};
    FillRect(dc, &header, lineBrush_);
    FillRect(dc, &ground, listBrush_);
    FillRect(dc, &edge, lineBrush_);
    FillRect(dc, &foot, lineBrush_);
    FillRect(dc, &strip, stripBrush_);
    FillRect(dc, &stripLine, lineBrush_);
    if (answerShown()) {  // 3.0.9-beta.4: the answer strip's ground and its line
        const RECT answer{0, answerTop(), c.right, answerTop() + px(kAnswerStrip, dpi_)};
        const RECT answerLine{0, answer.bottom - 1, c.right, answer.bottom};
        FillRect(dc, &answer, answerBrush_);
        FillRect(dc, &answerLine, lineBrush_);
    }
    EndPaint(hwnd_, &ps);
}

// 2.6: the status bar's words - the driver's version and its update, the texture pack, the game
void MainWindow::updateStrip() {
    const Snapshot& now = model_->now();
    const std::string installed = now.installedVersion.substr(0, now.installedVersion.find(' '));
    std::wstring left = wtrf(lang_, Text::MainDriver, {installed.empty() ? std::string(kVersion) : installed});
    const UpdateState u = updateState();
    if (u.kind == UpdateState::Checking) left += L" · " + wtr(lang_, Text::UpdateChecking);
    const bool offered = u.kind == UpdateState::Done && !u.offer.empty();
    if (u.kind == UpdateState::Done)
        left += L" · " + (offered ? wtrf(lang_, u.back ? Text::MainUpdateBack : Text::MainUpdateNew, {u.offer})
                                  : wtr(lang_, Text::MainUpdateNone));
    if (offered) {  // 3.0.5-beta.1: «Повернутися» when the offer takes a beta back to the release
        const std::wstring word = wtr(lang_, u.back ? Text::UpdateBackDo : Text::UpdateDo);
        wchar_t shown[64] = {};
        GetWindowTextW(stripUpdate_, shown, 64);
        if (word != shown) SetWindowTextW(stripUpdate_, word.c_str());
    }
    const bool strip = offered && !launcherOn_;  // 3.0.18-beta.193: hidden under the launcher
    if (strip != (IsWindowVisible(stripUpdate_) != 0)) ShowWindow(stripUpdate_, strip ? SW_SHOW : SW_HIDE);
    const PackSummary pack = packSummary(model_->paths().dir);
    left += L"     ";
    if (!pack.exists)
        left += wtr(lang_, Text::StripNoPack);
    else if (pack.counted)
        left += wtrf(lang_, Text::MainPack, {num((long long)pack.pictures), sizeText(pack.bytes, lang_)});
    else
        left += wtrf(lang_, Text::PackWriting, {sizeText(pack.bytes, lang_)});
    SetWindowTextW(stripLeft_, left.c_str());
    SetWindowTextW(stripRight_, wtr(lang_, now.gameRunning ? Text::StatusRunning : Text::StatusClosed).c_str());
}

// 2.6: "Reset the page to the recommended values" - every row of the view's tab the mode shows, as the player's
// change (Apply writes them)
void MainWindow::resetView() {
    if (!ask(wtr(lang_, Text::ResetPageAsk))) return;
    for (const settings::IniSetting& s : iniSettings()) {
        const settings::Place at = placeOf(s);
        // 3.0.21-beta.6: the rows the page holds - not those of its old pages that live in the game now
        if (at.view != shown_ || at.tab != tab_ || levelOf(s) > mode() || !inApp(s)) continue;
        const std::string want = model_->recommended(s);
        if (!want.empty() && want != model_->token(s)) model_->setToken(s, want);
    }
    changed();
    rebuild();
}

void MainWindow::drawListItem(const DRAWITEMSTRUCT& d) {
    if (d.itemID == UINT(-1)) return;  // an empty list's focus
    HDC dc = d.hDC;
    const RECT r = d.rcItem;
    FillRect(dc, &r, listBrush_);
    const int item = d.itemID < listItems_.size() ? listItems_[d.itemID] : -1;
    const bool chosen = (d.itemState & ODS_SELECTED) && item >= 0;
    const RECT box{r.left + px(6, dpi_), r.top + px(2, dpi_), r.right - px(6, dpi_), r.bottom - px(2, dpi_)};
    if (chosen) {  // grey under it, the accent's bar on its left
        const RECT bar{box.left, box.top, box.left + px(3, dpi_), box.bottom};
        FillRect(dc, &box, chosenBrush_);
        FillRect(dc, &bar, accentBrush_);
    }
    const LRESULT n = SendMessageW(sidebar_, LB_GETTEXTLEN, d.itemID, 0);
    std::wstring text(size_t(n > 0 ? n : 0) + 1, L'\0');
    if (n > 0) SendMessageW(sidebar_, LB_GETTEXT, d.itemID, reinterpret_cast<LPARAM>(&text[0]));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, item < 0                            ? RGB(119, 119, 119)
                     : developerView(settings::View(item)) ? RGB(122, 75, 0)
                                                           : GetSysColor(COLOR_WINDOWTEXT));
    HGDIOBJ old = SelectObject(dc, chosen ? bold_ : font_);
    RECT t{r.left + px(item < 0 ? 14 : 20, dpi_), r.top, r.right - px(8, dpi_), r.bottom};
    DrawTextW(dc, text.c_str(), -1, &t, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(dc, old);
    if ((d.itemState & ODS_FOCUS) && item >= 0) DrawFocusRect(dc, &box);
}

void MainWindow::fillList() {
    SendMessageW(sidebar_, LB_RESETCONTENT, 0, 0);
    listItems_.clear();
    int chosen = -1;
    for (settings::View v : viewsOf(mode_)) {
        if (developerView(v) && std::find(listItems_.begin(), listItems_.end(), -1) == listItems_.end()) {
            SendMessageW(sidebar_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wtr(lang_, Text::DeveloperOnly).c_str()));
            listItems_.push_back(-1);
        }
        if (v == shown_) chosen = int(listItems_.size());
        SendMessageW(sidebar_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wtr(lang_, viewName(v)).c_str()));
        listItems_.push_back(int(v));
    }
    SendMessageW(sidebar_, LB_SETCURSEL, WPARAM(chosen), 0);  // -1: a view off the list, none chosen
    listSel_ = chosen;
    for (int i = 0; i < kModeCount; ++i)
        SendMessageW(modes_[i], BM_SETCHECK, i == int(mode_) ? BST_CHECKED : BST_UNCHECKED, 0);
}

bool MainWindow::listed(settings::View v) const {
    const std::vector<settings::View> list = viewsOf(mode_);
    return std::find(list.begin(), list.end(), v) != list.end();
}

// The search finds what the mode shows; a view off the mode's list shows at least the Detailed level.
Mode MainWindow::mode() const {
    return !query_.empty() || listed(shown_) ? mode_ : std::max(mode_, Mode::Detailed);
}

std::wstring MainWindow::searchText() const {
    const int n = GetWindowTextLengthW(search_);
    std::wstring text(size_t(n) + 1, L'\0');
    GetWindowTextW(search_, &text[0], n + 1);
    text.resize(size_t(n));
    return text;
}

// 3.0.17-beta.6: a list asked by a button - the search field shows it, its page now
void MainWindow::search(const std::wstring& text) {
    SetWindowTextW(search_, text.c_str());
    KillTimer(hwnd_, kSearchTimer);
    query_ = text;
    scroll_ = 0;
    buildPage();
}

// 2.6: the search's text gone - the view back (made by the caller)
void MainWindow::clearSearch() {
    KillTimer(hwnd_, kSearchTimer);
    query_.clear();
    if (GetWindowTextLengthW(search_) > 0) SetWindowTextW(search_, L"");
    KillTimer(hwnd_, kSearchTimer);  // its EN_CHANGE set it again
}

// The view stays when the new mode lists it, else the mode's first; the mode is kept for the next start.
void MainWindow::setMode(Mode m) {
    if (m == mode_) return;
    mode_ = m;
    model_->saveMode(m);
    layout();  // 2.15: the Developer mode's button shows with its mode
    if (!listed(shown_)) {
        shown_ = viewsOf(m).front();
        tab_ = 0;
        scroll_ = 0;
    }
    fillList();
    buildPage();
}

std::unique_ptr<Page> MainWindow::makeView() {
    using P = settings::Page;
    switch (shown_) {
        case settings::View::Play:  // 3.0.18-beta.193: «Гра» is the launcher now (app/launcher_view), out of the list
        case settings::View::Main: return makeMainPage(*this);
        case settings::View::Help: return makeHelpPage(*this);  // 3.0.2-beta.6: «Довідка»
        case settings::View::Graphics:
            return makeSettingsPage(*this, {P::Render, P::Quality}, {P::Smoothing, P::Frames});
        case settings::View::Screen: {  // 3.0.21-beta.6: «Екран і рендер» - the screen, then what draws the game
            std::vector<std::unique_ptr<Page>> parts;
            parts.push_back(makeScreenPage(*this));
            parts.push_back(makeSettingsPage(*this, {P::Render, P::Quality}, {P::Smoothing, P::Frames}));
            return makePartsPage(*this, std::move(parts));
        }
        case settings::View::Effects: return makeEffectsPage(*this);
        case settings::View::Ai:
            if (tab_ == 2) return makePackPage(*this);
            if (tab_ == 3) return makeAiCachePage(*this);
            return makeAiPage(*this, tab_ == 1 ? AiPart::Models : AiPart::What);
        case settings::View::Sound: return makeSettingsPage(*this, {P::Sound});
        case settings::View::Pad: return makePadPage(*this);
        case settings::View::GameChat: return makeSettingsPage(*this, {P::Game, P::Chat});
        case settings::View::Interface: return makeSettingsPage(*this, {P::Interface});  // 3.0.11-beta.3
        case settings::View::Service: {
            std::vector<std::unique_ptr<Page>> parts;
            parts.push_back(makeServicePage(*this));
            parts.push_back(makeDiagnosticsPage(*this));
            return makePartsPage(*this, std::move(parts));
        }
        case settings::View::Debug: break;
    }
    return makeDebugPage(*this);
}

void MainWindow::retext() {
    SetWindowTextW(hwnd_, wtr(lang_, Text::AppTitle).c_str());
    fillList();
    for (int i = 0; i < kModeCount; ++i) SetWindowTextW(modes_[i], wtr(lang_, modeName(Mode(i))).c_str());
    retextReports();
    updateAnswers(answers_);  // 3.0.9-beta.4: the strip's words in the new language
    SetWindowTextW(stripUpdate_, wtr(lang_, updateState().back ? Text::UpdateBackDo : Text::UpdateDo).c_str());
    SendMessageW(search_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(wtr(lang_, Text::SearchCue).c_str()));
    SetWindowTextW(banner_, wtr(lang_, Text::ElevatedBanner).c_str());
    SetWindowTextW(apply_, wtr(lang_, Text::Apply).c_str());
    SetWindowTextW(play_, wtr(lang_, Text::ApplyAndPlay).c_str());
    SetWindowTextW(undo_, wtr(lang_, Text::Revert).c_str());
    SetWindowTextW(close_, wtr(lang_, Text::Close).c_str());
    SetWindowTextW(back_, wtr(lang_, Text::LauncherBack).c_str());  // 3.0.18-beta.193
    refreshLauncher();
}

void MainWindow::buildPage() {
    rebuilds_.begin();  // every request from here on is served by this rebuild; the page's notifications are quiet
    HWND focus = GetFocus();
    const int focusId = focus && IsChild(hwnd_, focus) ? GetDlgCtrlID(focus) : 0;
    // A number field keeps its caret and selection: Tab selected all of it, typing goes on where it was.
    const bool field = focusId >= 1000 && (SendMessageW(focus, WM_GETDLGCODE, 0, 0) & DLGC_HASSETSEL);
    DWORD selStart = 0;
    DWORD selEnd = 0;
    if (field) SendMessageW(focus, EM_GETSEL, reinterpret_cast<WPARAM>(&selStart), reinterpret_cast<LPARAM>(&selEnd));
    if (focusId >= 1000 && current_) {
        current_->command(focusId, EN_KILLFOCUS);  // a number being typed is kept, not lost with its field
        SetFocus(sidebar_);
    }
    current_.reset();
    panel_.reset();
    // The page is laid out in the view from its top, scroll_ above the view's: where it was before it was made again.
    RECT view;
    GetWindowRect(view_, &view);
    using SystemMetricsForDpiFn = int(WINAPI*)(int, UINT);
    static const SystemMetricsForDpiFn metrics = reinterpret_cast<SystemMetricsForDpiFn>(reinterpret_cast<void*>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetSystemMetricsForDpi")));
    const int bar = metrics ? metrics(SM_CXVSCROLL, UINT(dpi_)) : GetSystemMetrics(SM_CXVSCROLL);
    const RECT area{px(16, dpi_), -scroll_, view.right - view.left - bar - px(8, dpi_),
                    view.bottom - view.top - scroll_};
    builtWidth_ = view.right - view.left;  // 2.6: made again when the window's width changes
    panel_ = std::make_unique<Panel>(view_, font_, heading_, tooltip_, dpi_, area, windowLetters());
    if (tabCount(shown_) > 1 && query_.empty()) {  // 2.6: the view's tabs over its page
        std::vector<std::wstring> names;
        for (int i = 0; i < tabCount(shown_); ++i) names.push_back(wtr(lang_, tabName(shown_, i)));
        panel_->tabs(kTabFirst, names, tab_);
    }
    if (query_.empty() && resettable(shown_, tab_)) {  // 2.6: the rows of this view back to the recommended
        panel_->buttons({{kResetView, wtr(lang_, Text::ResetPage)}});
        panel_->note(wtr(lang_, Text::DotLegend));
        panel_->gap(4);
    }
    current_ = query_.empty() ? makeView() : makeSearchPage(*this, utf8(query_));  // 2.6: the search over the view
    current_->build(*panel_);
    if (current_->ticks())
        SetTimer(hwnd_, kTickTimer, 500, nullptr);
    else
        KillTimer(hwnd_, kTickTimer);
    pageHeight_ = panel_->height() + px(8, dpi_);
    updateScrollBar();
    scrollTo(scroll_);  // a page that got shorter: back up to its end
    for (HWND w : {apply_, play_, undo_, close_, langBox_})  // after the page in the Tab order (0.6.0 review M6)
        SetWindowPos(w, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    typing_ = false;  // a number being typed was taken above
    if (pageFont_) DeleteObject(pageFont_);
    if (pageHeading_) DeleteObject(pageHeading_);
    pageFont_ = pageHeading_ = nullptr;
    rebuilds_.end();
    if (focusId >= 1000)
        if (HWND f = GetDlgItem(view_, focusId)) {
            SetFocus(f);
            if (field) SendMessageW(f, EM_SETSEL, selStart, selEnd);
        }
    updateStatus();
}

void MainWindow::updateStatus() {
    const size_t pending = model_->pendingCount();
    std::wstring text = flash_;  // 2.6: the game's state is the status bar's
    if (text.empty() && pending) text = wtrf(lang_, Text::StatusPending, {num(static_cast<long long>(pending))});
    SetWindowTextW(status_, text.c_str());
    updateStrip();
    EnableWindow(apply_, model_->canApply() || typing_);
    EnableWindow(play_, !model_->system().elevated);
    EnableWindow(undo_, model_->canRevert());
}

void MainWindow::changed() {
    flash_.clear();
    updateStatus();
}

void MainWindow::showPage(settings::Page which) {
    const settings::Place p = placeOf(which);
    showView(p.view, p.tab);
}

void MainWindow::showView(settings::View view, int tab) { PostMessageW(hwnd_, kShowPage, WPARAM(view), LPARAM(tab)); }

void MainWindow::rebuild() {
    // After this message: the control that asked is not taken down under it.
    if (rebuilds_.request()) PostMessageW(hwnd_, kRebuild, 0, 0);
}

void MainWindow::reload() {
    retext();
    rebuild();  // the page asking may be the one taken down: it goes when its code is done
}

// While the box waits, its own message loop runs: the page whose code opened it is not made again under it.
int MainWindow::box(const std::wstring& text, UINT type) {
    rebuilds_.boxOpened();
    const int answer = MessageBoxW(hwnd_, text.c_str(), wtr(lang_, Text::AppTitle).c_str(), type);
    if (rebuilds_.boxClosed()) PostMessageW(hwnd_, kRebuild, 0, 0);
    return answer;
}

void MainWindow::openReports(bool fresh) {
    ReportStart s = startReport_ ? reportStart_ : ReportStart{};
    s.fresh = s.fresh || fresh;
    startReport_ = false;
    reportsOpen_ = true;
    hideNotice();  // 3.0.10-beta.3: the answers are read now
    std::vector<reports::Answer> answers;
    const int unread = showReports(hwnd_, *model_, lang_, dpi_, s, &answers);
    reportsOpen_ = false;
    roundTaken_ = reportsRound();  // the window's count is newer than the checks done meanwhile
    if (unread >= 0) {
        unread_ = unread;
        updateAnswers(answers);
        knownAnswer_ = std::max(knownAnswer_, answers::newestId(answers));
    }
    retextReports();
}

// 3.0.10-beta.3: a check's answer (the start's, then one every 5 minutes) - the button's number, the strip, and a new
// answer told by Windows' notification while the player is elsewhere (answers::toAnnounce)
void MainWindow::takeChecked() {
    const int round = reportsRound();
    if (round == roundTaken_ || reportsOpen_) return;
    roundTaken_ = round;
    const int unread = reportsUnread();
    if (unread < 0) return;  // the site did not answer yet
    const std::vector<reports::Answer> list = reportsAnswers();
    unread_ = unread;
    retextReports();
    updateAnswers(list);
    const Config& c = model_->now().config;
    const bool front = GetForegroundWindow() == hwnd_ && !IsIconic(hwnd_);
    const bool wanted = notify::wanted(c.notify, notify::Kind::Answer, false, true);
    if (const auto a = answers::toAnnounce(list, knownAnswer_, wanted, model_->now().gameRunning, front))
        showNotice(*a);
    knownAnswer_ = std::max(knownAnswer_, answers::newestId(list));
}

void MainWindow::showNotice(const reports::Answer& a) {
    // its words: «Відповідь на звернення R-XXXXXX: <status>» over the developer's words (or what to do), one line
    std::string words = a.text.empty() ? reporttexts::hint(lang_, a) : a.text;
    for (char& ch : words)
        if (ch == '\n' || ch == '\r') ch = ' ';
    const std::wstring title =
        wide(notify::text(lang_, notify::Kind::Answer, a.code, reporttexts::status(lang_, a.status, a.fixedIn)));
    const auto put = [](wchar_t* to, size_t room, const std::wstring& from) {
        const size_t n = std::min(from.size(), room - 1);
        std::copy(from.begin(), from.begin() + std::ptrdiff_t(n), to);
        to[n] = L'\0';
    };
    NOTIFYICONDATAW d{};
    d.cbSize = sizeof d;
    d.hWnd = hwnd_;
    d.uID = 1;
    d.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE | NIF_INFO;
    d.uCallbackMessage = kNotice;
    const HICON icon = reinterpret_cast<HICON>(GetClassLongPtrW(hwnd_, GCLP_HICON));
    d.hIcon = icon ? icon : LoadIconW(nullptr, reinterpret_cast<LPCWSTR>(IDI_APPLICATION));
    put(d.szTip, sizeof d.szTip / sizeof d.szTip[0], title);
    put(d.szInfoTitle, sizeof d.szInfoTitle / sizeof d.szInfoTitle[0], title);
    put(d.szInfo, sizeof d.szInfo / sizeof d.szInfo[0], wide(words));
    d.dwInfoFlags = NIIF_INFO | (model_->now().config.notify.sound ? 0u : DWORD(NIIF_NOSOUND));  // [notify] sound
    noticeIcon_ = Shell_NotifyIconW(noticeIcon_ ? NIM_MODIFY : NIM_ADD, &d) != FALSE || noticeIcon_;
    noticeCode_ = a.code;
    FLASHWINFO f{sizeof f, hwnd_, FLASHW_TRAY | FLASHW_TIMERNOFG, 0, 0};  // the taskbar button until it is in front
    FlashWindowEx(&f);
}

void MainWindow::hideNotice() {
    if (!noticeIcon_) return;
    NOTIFYICONDATAW d{};
    d.cbSize = sizeof d;
    d.hWnd = hwnd_;
    d.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &d);
    noticeIcon_ = false;
}

// 3.0.9-beta.4: the strip «Є відповідь на звернення R-XXXXXX · <status> — <what to do>» for the newest answer
void MainWindow::updateAnswers(const std::vector<reports::Answer>& list) {
    const bool was = answerShown();
    answers_ = list;
    const bool now = answerShown();
    if (now) {
        SetWindowTextW(answerText_, wide(reporttexts::strip(lang_, answers_.front())).c_str());
        SetWindowTextW(answerOpen_, wtr(lang_, Text::AnswerOpen).c_str());
    }
    ShowWindow(answerText_, now && !launcherOn_ ? SW_SHOW : SW_HIDE);  // 3.0.18-beta.193: not over the launcher
    ShowWindow(answerOpen_, now && !launcherOn_ ? SW_SHOW : SW_HIDE);
    if (was != now) layout();  // the list and the page start under it
}

void MainWindow::retextReports() {
    SetWindowTextW(report_, unread_ > 0 ? wtrf(lang_, Text::ReportsButtonUnread, {std::to_string(unread_)}).c_str()
                                        : wtr(lang_, Text::ReportsButton).c_str());
    SendMessageW(report_, WM_SETFONT, reinterpret_cast<WPARAM>(unread_ > 0 && bold_ ? bold_ : font_), TRUE);
    refreshLauncher();  // 3.0.18-beta.193: «Звернення»'s red count there too
}

void MainWindow::showNotes(const std::wstring& text) {
    rebuilds_.boxOpened();  // its own message loop runs like a message box's
    app::showNotes(hwnd_, wtr(lang_, Text::AppTitle), text, font_, dpi_);
    if (rebuilds_.boxClosed()) PostMessageW(hwnd_, kRebuild, 0, 0);
}

void MainWindow::message(const std::wstring& text, bool error) {
    box(text, error ? MB_ICONWARNING : MB_ICONINFORMATION);
}

bool MainWindow::ask(const std::wstring& text) { return box(text, MB_YESNO | MB_ICONQUESTION) == IDYES; }

std::wstring MainWindow::pickFile(bool save) {
    return pickPath(save, wtr(lang_, Text::FileFilterReg), L"*.reg", save ? L"uaro-game-settings.reg" : L"");
}

std::wstring MainWindow::pickPath(bool save, const std::wstring& filterName, const std::wstring& pattern,
                                  const std::wstring& offered) {
    wchar_t file[MAX_PATH] = {};
    offered.copy(file, MAX_PATH - 1);
    std::wstring filter = filterName;
    filter += L'\0';
    filter += pattern;
    filter += L'\0';  // and c_str()'s own: the list ends with two
    const size_t dot = pattern.find(L"*.");
    const std::wstring ext =  // the first pattern's: the name typed without one gets it
        dot == std::wstring::npos ? L"" : pattern.substr(dot + 2, pattern.find(L';', dot) - dot - 2);
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o;
    o.hwndOwner = hwnd_;
    o.lpstrFilter = filter.c_str();
    o.lpstrFile = file;
    o.nMaxFile = MAX_PATH;
    o.lpstrDefExt = ext.empty() ? nullptr : ext.c_str();
    o.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    rebuilds_.boxOpened();  // its own message loop runs like a message box's
    const BOOL ok = save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o);
    if (rebuilds_.boxClosed()) PostMessageW(hwnd_, kRebuild, 0, 0);
    return ok ? std::wstring(file) : std::wstring();
}

std::wstring MainWindow::pickFolder(const std::wstring& title) {
    BROWSEINFOW b{};
    b.hwndOwner = hwnd_;
    b.lpszTitle = title.c_str();
    b.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;  // COM is the thread's since main()
    rebuilds_.boxOpened();
    LPITEMIDLIST id = SHBrowseForFolderW(&b);
    if (rebuilds_.boxClosed()) PostMessageW(hwnd_, kRebuild, 0, 0);
    if (!id) return {};
    wchar_t path[MAX_PATH] = {};
    const bool ok = SHGetPathFromIDListW(id, path) != FALSE;
    CoTaskMemFree(id);
    return ok ? std::wstring(path) : std::wstring();
}

bool MainWindow::confirmClose() { return model_->pendingCount() == 0 || ask(wtr(lang_, Text::AskUnsaved)); }

// 2.6: the window's place for the next start - written when it changed
void MainWindow::savePlace() {
    WINDOWPLACEMENT wp{};
    wp.length = sizeof wp;
    if (!GetWindowPlacement(hwnd_, &wp)) return;
    const RECT& r = wp.rcNormalPosition;
    const bool maximized = wp.showCmd == SW_SHOWMAXIMIZED || (wp.showCmd == SW_SHOWMINIMIZED &&
                                                               (wp.flags & WPF_RESTORETOMAXIMIZED));
    const WindowPlace p{int(r.left), int(r.top), int(r.right), int(r.bottom), maximized};
    const auto saved = model_->savedPlace();
    if (!saved || placeToken(*saved) != placeToken(p)) model_->savePlace(p);
}

int MainWindow::viewWidth() const {
    RECT r;
    GetWindowRect(view_, &r);
    return r.right - r.left;
}

std::wstring MainWindow::windowLetters() const {
    std::wstring taken;
    for (Text t : {Text::Apply, Text::ApplyAndPlay, Text::Revert, Text::Close}) takeMnemonic(wtr(lang_, t), taken);
    return taken;
}

// 3.0.1-beta.5: the game's root's libraries as [client] says (core/client_libs.hpp) - nothing while the game runs
void MainWindow::syncLibraries() {
    installer::Result r;
    installer::syncClientLibs(model_->paths().dir, false, r);
    if (!r.log.empty()) model_->load();  // 3.0.1-beta.8: ROExt's dinput8.dll moved: its window now the driver's
}

void MainWindow::doApply(bool play, bool test, bool noUpdate) {
    std::wstring err = model_->apply(lang_);
    if (err.empty()) syncLibraries();  // a library's switch changed: put in now (the game closed)
    bool closing = false;
    if (err.empty() && play) {  // 2.11: an offered update first (it starts the game after it), else the game
        // 2.14: the game's new files before either (a failure is told and the game starts as it is; Cancel stops)
        const PatchState patch = clientPatchState();
        if (patch.kind == PatchState::Done && patch.check.work()) {  // 3.0.1: or files to take away only
            std::wstring why;
            const auto work = [&](const Report& report, std::wstring& e) {
                std::string error;
                const auto step = [&](uint64_t done, uint64_t total) {
                    Step s;
                    s.done = done;
                    s.total = total;
                    return report(s);
                };
                const bool put = applyClientPatch(model_->paths().dir, patch.check, step, error);
                if (!put) e = wide(error);
                return put;
            };
            const bool put = runWithProgress(hwnd_, wtr(lang_, Text::PatchApplying), lang_, false, work, why);
            if (!put && why == L"stopped") {
                reload();
                return;
            }
            if (!put) message(wtrf(lang_, Text::PatchFailed, {update::words(lang_, utf8(why))}), true);
            startClientPatchCheck(model_->paths().dir);
        }
        const UpdateState u = updateState();
        // 3.0.5-beta.7: «Тест графіки» - the game (or the update that starts it) takes the mark; none after it
        if (test) SetEnvironmentVariableA(graphics_test::kStartMark, "1");
        const bool viaUpdate = u.kind == UpdateState::Done && !noUpdate;  // 3.0.18-beta.193: «Грати без оновлення»
        err = playNow(*model_, viaUpdate ? u.offer : "", lang_, closing);
        if (test) SetEnvironmentVariableA(graphics_test::kStartMark, nullptr);
        // 3.0.4-beta.4: a set of game windows - the rest one every 1.5 s (each its own log, place and panel card);
        // 3.0.5-beta.7: one window for the test - the others would draw beside it on the same card
        const bool started = err.empty() && !closing && !viaUpdate;  // the game itself started
        moreGames_ = started && !test ? model_->pendingConfig().windowStartCount - 1 : 0;
        if (moreGames_ > 0) SetTimer(hwnd_, kMoreGames, 1500, nullptr);
    }
    if (closing) {
        PostMessageW(hwnd_, WM_CLOSE, 0, 0);
        return;
    }
    if (!err.empty())
        message(err, true);
    else
        flash_ = wtr(lang_, Text::StatusApplied);
    reload();
}

LRESULT MainWindow::handle(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg != 0 && msg == closeForUpdateMessage()) {
        // 3.0.24-beta.45 (the owner: «нажал руками обновить, оно не закрыло лаунчер и начало устанавливать»): the
        // update asks this app to close before its files go in - as «ОНОВИТИ»: the settings' changes kept, no question
        // (changes that could not be kept: the close asks as it does)
        if (closingForUpdate_) return 0;
        closingForUpdate_ = true;
        const std::wstring err = model_->apply(lang_);
        updateLog(model_->paths().dir, err.empty() ? "the settings app: closing for the update"
                                                   : "the settings app: its changes not kept - the close asks");
        if (!err.empty()) {
            PostMessageW(hwnd_, WM_CLOSE, 0, 0);
            return 0;
        }
        savePlace();
        DestroyWindow(hwnd_);
        return 0;
    }
    switch (msg) {
        case WM_CREATE:
            create();
            return 0;
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            const int code = HIWORD(wp);
            if (id == kSidebar && code == LBN_SELCHANGE) {
                int sel = int(SendMessageW(sidebar_, LB_GETCURSEL, 0, 0));
                if (sel >= 0 && size_t(sel) < listItems_.size() && listItems_[size_t(sel)] < 0) {
                    // 2.6: the "Developer only" heading is no entry: on past it the way the arrow went
                    sel += sel > listSel_ ? 1 : -1;
                    if (sel < 0 || size_t(sel) >= listItems_.size()) sel = listSel_;
                    SendMessageW(sidebar_, LB_SETCURSEL, WPARAM(sel), 0);
                }
                listSel_ = sel;
                const int item = sel >= 0 && size_t(sel) < listItems_.size() ? listItems_[size_t(sel)] : -1;
                if (item >= 0 && (settings::View(item) != shown_ || !query_.empty())) {
                    clearSearch();
                    shown_ = settings::View(item);
                    tab_ = 0;
                    scroll_ = 0;  // another page starts at its top
                    buildPage();
                }
            } else if (id >= kModeFirst && id < kModeFirst + kModeCount && code == BN_CLICKED) {
                // 3.0.21-beta.6: the developer's button alone is shown - a press switches it on and off
                setMode(mode_ == Mode::Developer ? Mode::Detailed : Mode::Developer);
            } else if (id == kSearch && code == EN_CHANGE) {
                SetTimer(hwnd_, kSearchTimer, 250, nullptr);
            } else if (id == kResetView && code == BN_CLICKED) {
                resetView();
            } else if (id == kStripUpdate && code == BN_CLICKED) {  // 2.10: as the Service page's "Update now"
                if (box(wtr(lang_, Text::UpdateAsk), MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;
                Args a;
                a.mode = Args::Mode::Update;
                a.then = Args::Then::App;
                const std::string err = startMode(a);
                if (err.empty())
                    PostMessageW(hwnd_, WM_CLOSE, 0, 0);
                else
                    message(wtrf(lang_, Text::UpdateError, {err}), true);
            } else if (id == kReportButton && code == BN_CLICKED) {
                openReports(false);
            } else if (id == kBackButton && code == BN_CLICKED) {  // 3.0.18-beta.193: «← До гри»
                showLauncher(true);
            } else if (id == kAnswerOpen && code == BN_CLICKED && answerShown()) {  // 3.0.9-beta.4: that answer
                reportStart_ = ReportStart{};
                reportStart_.code = answers_.front().code;
                startReport_ = true;
                openReports(false);
            } else if (id >= kTabFirst && id < kTabFirst + tabCount(shown_) && code == BN_CLICKED) {
                if (id - kTabFirst != tab_) {
                    tab_ = id - kTabFirst;
                    scroll_ = 0;
                    rebuild();  // posted: the tab that was clicked is not taken down under its own message
                }
            } else if (id == kLang && (code == CBN_CLOSEUP ||
                                       (code == CBN_SELCHANGE && !SendMessageW(langBox_, CB_GETDROPPEDSTATE, 0, 0)))) {
                const LRESULT sel = SendMessageW(langBox_, CB_GETCURSEL, 0, 0);  // taken when its list is closed
                if (sel >= 0 && sel < kLangCount) setLanguage(Lang(sel));
            } else if (id == kApply && code == BN_CLICKED) {
                doApply(false);
            } else if (id == kPlay && code == BN_CLICKED) {
                doApply(true);
            } else if (id == kUndo && code == BN_CLICKED) {
                const std::wstring err = model_->revert(lang_);
                if (!err.empty()) message(err, true);
                flash_.clear();
                model_->load();
                reload();
            } else if (id == kCloseButton && code == BN_CLICKED) {
                showLauncher(true);  // 3.0.18-beta.200 (the owner): «Закрити» closes the settings, not the launcher
            } else if (id == IDOK && GetFocus() == search_) {  // 2.6: Enter in the search - the first one's page
                const auto hits = findSettings(utf8(searchText()), lang_, mode_);
                // 3.0.21-beta.6: a row that lives in the game has no page here - it is changed in the results
                if (!hits.empty() && !hits.front().elsewhere)
                    showView(hits.front().place.view, hits.front().place.tab);
            } else if (id == IDCANCEL && GetFocus() == search_ && GetWindowTextLengthW(search_) > 0) {
                clearSearch();  // Esc in the search: the view back
                buildPage();
            } else if (id == IDOK) {  // Enter: a number field takes what was typed
                HWND focus = GetFocus();
                const int focusId = focus ? GetDlgCtrlID(focus) : 0;
                if (focusId >= 1000 && current_) {
                    typing_ = false;
                    current_->command(focusId, EN_KILLFOCUS);
                    updateStatus();
                }
            } else if (id == IDCANCEL) {  // 3.0.18-beta.200: Esc in the settings - back to the launcher
                if (!launcherOn_)
                    showLauncher(true);
                else
                    PostMessageW(hwnd_, WM_CLOSE, 0, 0);
            } else if (id >= 1000 && current_ && !rebuilds_.quiet()) {
                // A number being typed counts for Apply, which takes it first: the field loses the focus to the
                // button and takes the number (0.6.0 review M5).
                if (code == EN_CHANGE || code == EN_KILLFOCUS) typing_ = code == EN_CHANGE;
                current_->command(id, code);
                if (code == EN_CHANGE || code == EN_KILLFOCUS) updateStatus();
            }
            return 0;
        }
        case WM_HSCROLL:
            if (lp && current_ && !rebuilds_.quiet()) {
                HWND ctl = reinterpret_cast<HWND>(lp);
                current_->scroll(GetDlgCtrlID(ctl), LOWORD(wp), int(SendMessageW(ctl, TBM_GETPOS, 0, 0)));
            }
            return 0;
        case WM_NOTIFY: {
            const auto* n = reinterpret_cast<const NMHDR*>(lp);
            LRESULT drawn = 0;
            if (drawPrimary(n, drawn)) return drawn;  // 3.0.2: a blue button, the page's or the window's own
            if (n && n->idFrom >= 1000 && current_ && !rebuilds_.quiet()) return current_->notify(n);
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC dc = reinterpret_cast<HDC>(wp);
            HWND ctl = reinterpret_cast<HWND>(lp);
            Tone tone = Tone::Normal;
            if (ctl == answerText_) {  // 3.0.9-beta.4: the answer strip's words on its orange
                SetTextColor(dc, RGB(70, 40, 0));
                SetBkMode(dc, TRANSPARENT);
                return reinterpret_cast<LRESULT>(answerBrush_);
            }
            if (ctl == stripLeft_ || ctl == stripRight_) {  // 2.6: the status bar's ground
                SetTextColor(dc, RGB(85, 85, 85));
                SetBkMode(dc, TRANSPARENT);
                return reinterpret_cast<LRESULT>(stripBrush_);
            }
            if (ctl == banner_)
                SetTextColor(dc, toneColor(Tone::Bad));
            else if (panel_ && panel_->toneOf(ctl, tone))
                SetTextColor(dc, toneColor(tone));
            SetBkMode(dc, TRANSPARENT);
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
        }
        case kShowPage:
            if (int(wp) < settings::kViewCount) {
                const auto view = settings::View(wp);
                const int tab = std::clamp(int(lp), 0, tabCount(view) - 1);
                if (view != shown_ || tab != tab_ || !query_.empty()) {
                    clearSearch();
                    shown_ = view;
                    tab_ = tab;
                    scroll_ = 0;
                    fillList();  // chosen in the list, or none when the mode does not list it
                    buildPage();
                }
            }
            return 0;
        case WM_MEASUREITEM:  // 2.6: the list's entries
            if (wp == kSidebar) {
                reinterpret_cast<MEASUREITEMSTRUCT*>(lp)->itemHeight = UINT(px(32, dpi_));
                return TRUE;
            }
            break;
        case WM_DRAWITEM:
            if (wp == kSidebar) {
                drawListItem(*reinterpret_cast<const DRAWITEMSTRUCT*>(lp));
                return TRUE;
            }
            break;
        case WM_CTLCOLORLISTBOX:
            if (reinterpret_cast<HWND>(lp) == sidebar_) return reinterpret_cast<LRESULT>(listBrush_);
            break;
        case WM_PAINT:
            paint();
            return 0;
        case kRebuild:
            if (rebuilds_.arrived()) buildPage();
            return 0;
        case kNotice:  // 3.0.10-beta.3: the notification or its icon clicked - that conversation
            if (LOWORD(lp) == NIN_BALLOONUSERCLICK || LOWORD(lp) == WM_LBUTTONUP) {
                if (IsIconic(hwnd_)) ShowWindow(hwnd_, SW_RESTORE);
                SetForegroundWindow(hwnd_);
                if (!noticeCode_.empty() && !reportsOpen_) {
                    reportStart_ = ReportStart{};
                    reportStart_.code = noticeCode_;
                    startReport_ = true;
                    PostMessageW(hwnd_, kOpenReports, 0, 0);
                }
            }
            return 0;
        case kOpenReports:  // 2.13: --report; a box over the window: the timer opens it after
            if (startReport_ && !reportsOpen_ && IsWindowEnabled(hwnd_)) openReports(reportStart_.code.empty());
            return 0;
        case WM_COPYDATA: {  // 2.13: a second app's --report
            const COPYDATASTRUCT* cd = reinterpret_cast<const COPYDATASTRUCT*>(lp);
            if (cd && cd->dwData == kAnswerData && !reportsOpen_) {  // 3.0.9-beta.4: its --answer
                const std::string code(static_cast<const char*>(cd->lpData), cd->cbData);
                if (!answers::plainCode(code)) return FALSE;
                reportStart_ = ReportStart{};
                reportStart_.code = code;
                startReport_ = true;
                PostMessageW(hwnd_, kOpenReports, 0, 0);
                return TRUE;
            }
            if (!cd || cd->dwData != kReportData || reportsOpen_) return FALSE;
            const std::string text(static_cast<const char*>(cd->lpData), cd->cbData);
            const size_t nl = text.find('\n');
            reportStart_ = ReportStart{};
            reportStart_.fresh = true;
            reportStart_.shot = wide(text.substr(0, nl));
            reportStart_.map = nl == std::string::npos ? "" : text.substr(nl + 1);
            startReport_ = true;
            PostMessageW(hwnd_, kOpenReports, 0, 0);
            return TRUE;
        }
        case kChecked:  // 3.0.1-beta.8: a start check's answer - the strip and the page now, not at the next timer
            updateStrip();
            if (current_) current_->tick();
            takeChecked();  // 3.0.10-beta.3: the number, the strip, a new answer's notification
            refreshLauncher();  // 3.0.18-beta.193: the server, the news, the update
            return 0;
        case kAskMachine: {  // 2.12: the settings picked again for the new card or screen, if the player wants
            const settings::Machine x = model_->machine();
            const std::string screen = std::to_string(x.screenWidth) + "x" + std::to_string(x.screenHeight);
            if (box(wtrf(lang_, Text::MachineChanged, {x.adapter, screen}), MB_YESNO | MB_ICONQUESTION) == IDYES) {
                bool uiChanged = false;
                model_->pendAutoSetup(uiChanged);
                const std::wstring err = model_->apply(lang_);
                if (!err.empty()) message(err, true);
            }
            model_->recordMachine(lang_);
            reload();
            return 0;
        }
        case kAskStats: {  // 2.2.1: asked once; then the day's statistics go in the background (not while it plays)
            // 3.0.11-beta.60 (the autopilot): nothing asked before the first game - a new player plays first
            const bool played = model_->playedHere();
            if (played && !model_->statsAsked()) {
                const bool yes = box(wtr(lang_, Text::StatsAsk), MB_YESNO | MB_ICONQUESTION) == IDYES;
                const std::wstring err = model_->setStats(yes, lang_);
                if (!err.empty()) message(err, true);
                rebuild();
            }
            // 3.0.0-beta.1 (decision 5): the report by itself when a game ends badly - asked once, «Так» preselected
            // (the box's first button); one who turned it on already is not asked
            if (played && !model_->reportAsked()) {
                const bool yes = model_->now().config.reportAuto ||
                                 box(wtr(lang_, Text::ReportAutoAsk), MB_YESNO | MB_ICONQUESTION) == IDYES;
                const std::wstring err = model_->setReportAuto(yes, lang_);
                if (!err.empty()) message(err, true);
                rebuild();
            }
            // 2.6: a new version's notes, once (not on a new install); 3.0.18-beta.193: the launcher's card
            // «Оновлено до» tells it - no window over the launcher at the start
            if (model_->seenVersion() != kVersion) model_->saveSeenVersion(kVersion);
            if (model_->now().config.statsSend && !model_->now().gameRunning && !statsThread_) {
                auto* dir = new std::wstring(model_->paths().dir);
                statsThread_ = win::startThread("statistics", &sendStats, dir);
                if (!statsThread_) delete dir;
            }
            return 0;
        }
        case WM_ACTIVATE:  // 3.0.28-beta.35: back in front - the online count, the news and an update asked again
            if (LOWORD(wp) != WA_INACTIVE) askAgain(recheck::Why::Front);
            break;
        case WM_TIMER:
            if (wp == kSearchTimer) {  // 2.6: the typing stopped - the search's page, or the view back
                KillTimer(hwnd_, kSearchTimer);
                const std::wstring text = searchText();
                if (text != query_) {
                    query_ = text;
                    scroll_ = 0;
                    buildPage();
                }
                return 0;
            }
            if (wp == kTimer) {
                if (model_->refreshRunning()) rebuild();  // the game started or closed
                updateStrip();  // the update's check, the pack's builder
                refreshLauncher();  // 3.0.18-beta.193: the game, the site's answer, the update's
                takeChecked();  // 2.13: the start's check came back; 3.0.10-beta.3: or one of every 5 minutes
                if (startReport_ && !reportsOpen_ && IsWindowEnabled(hwnd_))  // 2.13: --report; 3.0.9-beta.4: --answer
                    openReports(reportStart_.code.empty());
            }
            if (wp == kTickTimer && current_) current_->tick();
            if (wp == kAnswersTimer && !reportsOpen_) recheckReports();  // 3.0.10-beta.3
            if (wp == kAnswersTimer) askAgain(recheck::Why::Timer);  // 3.0.28-beta.35
            if (wp == kUndoTimer) {  // 3.0.18-beta.194: the pick stays
                KillTimer(hwnd_, kUndoTimer);
                lookUndo_.clear();
                refreshLauncher();
            }
            if (wp == kMoreGames) {  // 3.0.4-beta.4
                const std::wstring e = moreGames_ > 0 ? model_->launchGame(lang_) : L"";
                if (--moreGames_ <= 0 || !e.empty()) KillTimer(hwnd_, kMoreGames);
                if (!e.empty()) message(e, true);
            }
            return 0;
        case WM_DPICHANGED: {
            dpi_ = HIWORD(wp);
            makeFonts();
            const RECT* r = reinterpret_cast<const RECT*>(lp);
            SetWindowPos(hwnd_, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            SendMessageW(tooltip_, TTM_SETMAXTIPWIDTH, 0, px(380, dpi_));
            layout();
            rebuild();  // posted: a page's message box may be open
            return 0;
        }
        case WM_NEXTDLGCTL: {
            // How IsDialogMessage moves the focus for Alt+a label's letter - a dialog's own work, which this window
            // does itself (0.6.1 review): lp set, wp is the control; else the next (wp 0) or the previous tab stop.
            HWND to = LOWORD(lp) ? reinterpret_cast<HWND>(wp) : GetNextDlgTabItem(hwnd_, GetFocus(), wp != 0);
            if (to) {
                SetFocus(to);
                if (SendMessageW(to, WM_GETDLGCODE, 0, 0) & DLGC_HASSETSEL) SendMessageW(to, EM_SETSEL, 0, -1);
            }
            return 0;
        }
        case WM_SETFOCUS:  // 3.0.18-beta.193: the window's focus the launcher's while it is in front (Enter plays)
            if (launcherOn_ && launcher_.hwnd()) {
                SetFocus(launcher_.hwnd());
                return 0;
            }
            break;
        case WM_GETMINMAXINFO: {  // 2.6: 880 x 600 at the least
            auto* mm = reinterpret_cast<MINMAXINFO*>(lp);
            RECT r{0, 0, px(kWidth, dpi_), px(kHeight, dpi_)};
            AdjustWindowRectEx(&r, DWORD(GetWindowLongPtrW(hwnd_, GWL_STYLE)), FALSE, 0);
            mm->ptMinTrackSize = POINT{r.right - r.left, r.bottom - r.top};
            return 0;
        }
        case WM_SIZE:  // 2.6: the window grows - its parts moved, the page made again at the new width
            if (view_ && wp != SIZE_MINIMIZED) {
                layout();
                updateScrollBar();
                scrollTo(scroll_);
                // maximized, restored; not before the first page (create() makes it at the window's size)
                if (!sizing_ && current_ && viewWidth() != builtWidth_) rebuild();
            }
            return 0;
        case WM_ENTERSIZEMOVE:
            sizing_ = true;
            return 0;
        case WM_EXITSIZEMOVE:  // once the frame is let go: the controls are made at most once a drag
            sizing_ = false;
            if (view_ && viewWidth() != builtWidth_) rebuild();
            return 0;
        case WM_CLOSE:
            if (confirmClose()) {
                savePlace();
                DestroyWindow(hwnd_);
            }
            return 0;
        case mcpwatch::kCall:  // 3.0.24-beta.35: the watchdog's call that needs the model
            mcpwatch::run(lp, *model_, lang_);
            return 0;
        case WM_DESTROY:
            mcpwatch::stop();  // 3.0.24-beta.35
            KillTimer(hwnd_, kTimer);
            KillTimer(hwnd_, kTickTimer);
            KillTimer(hwnd_, kAnswersTimer);  // 3.0.10-beta.3
            hideNotice();
            if (statsThread_) {  // 2.2.2: a send under way finishes (its files whole), at most 3 s more
                WaitForSingleObject(statsThread_, 3000);
                CloseHandle(statsThread_);
                statsThread_ = nullptr;
            }
            current_.reset();
            panel_.reset();
            for (HBRUSH b : {listBrush_, lineBrush_, chosenBrush_, accentBrush_, stripBrush_})
                if (b) DeleteObject(b);
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

// --- 3.0.18-beta.193: the launcher (app/launcher_view, docs/superpowers/specs/2026-11-12-launcher-design.md) ---

// 3.0.21-beta.6 (variant 4, step 4): no modes to choose - one for every player; the developer's button alone, while
// it is the mode or after Ctrl+Shift+D
bool MainWindow::modeShown(int i) const {
    return Mode(i) == Mode::Developer && (mode_ == Mode::Developer || developerShown_);
}

// The settings' own controls shown or hidden as a whole: the launcher covers the client while it is in front
void MainWindow::showSettingsControls() {
    const bool on = !launcherOn_;
    for (HWND w : {sidebar_, langBox_, status_, apply_, play_, undo_, close_, report_, search_, stripLeft_,
                   stripRight_, view_, back_})
        if (w) ShowWindow(w, on ? SW_SHOW : SW_HIDE);
    for (int i = 0; i < kModeCount; ++i) ShowWindow(modes_[i], on && modeShown(i) ? SW_SHOW : SW_HIDE);
    ShowWindow(banner_, on && model_->system().elevated ? SW_SHOW : SW_HIDE);
    ShowWindow(answerText_, on && answerShown() ? SW_SHOW : SW_HIDE);
    ShowWindow(answerOpen_, on && answerShown() ? SW_SHOW : SW_HIDE);
    const UpdateState u = updateState();
    ShowWindow(stripUpdate_, on && u.kind == UpdateState::Done && !u.offer.empty() ? SW_SHOW : SW_HIDE);
    launcher_.show(launcherOn_);
}

void MainWindow::showLauncher(bool on) {
    if (on == launcherOn_) return;
    launcherOn_ = on;
    showSettingsControls();
    if (on) {
        refreshLauncher();
    } else {
        SetFocus(sidebar_);
        updateStatus();
    }
    InvalidateRect(hwnd_, nullptr, TRUE);
}

// 3.0.28-beta.35 (the owner's review): the launcher left open - the site's answer, an update and the client's new files
// asked again, quietly (core/recheck). Not in the middle of an update's or a patch's own window (this one disabled)
void MainWindow::askAgain(recheck::Why why) {
    if (!model_ || !siteAsked_ || !IsWindowEnabled(hwnd_)) return;
    const ULONGLONG now = GetTickCount64();
    if (recheck::siteDue(why, (long long)(now - siteAsked_), IsIconic(hwnd_) != 0)) {
        siteAsked_ = now;
        startLauncherCheck(lang_, true);
    }
    const bool failed = updateState().kind == UpdateState::Failed;
    if (recheck::updateDue(why, (long long)(now - updateAsked_), failed, model_->now().gameRunning)) {
        updateAsked_ = now;
        startUpdateCheck(true);
        startClientPatchCheck(model_->paths().dir, true);
    }
}

void MainWindow::setLanguage(Lang l) {
    if (l == lang_) return;
    lang_ = l;
    model_->saveLanguage(lang_);
    SendMessageW(langBox_, CB_SETCURSEL, WPARAM(lang_), 0);
    startLauncherCheck(lang_);  // 2.11: the site's news in that language
    reload();
}

// The changelog of the player's language (English where it is missing) for the channel: the betas on «Бета», the
// releases with their betas' points on «Реліз»; read again when the language or the channel changes
void MainWindow::readChangelog() {
    const bool beta = model_->channel() == update::Channel::Beta;
    if (changelogRead_ && changelogLang_ == lang_ && changelogBeta_ == beta) return;
    const std::wstring dir = model_->paths().dir;
    std::string md;
    if (!readFile(ourPlace(dir, layout::notes(settings::langToken(lang_))), md))
        readFile(ourPlace(dir, layout::notes("en")), md);
    changelog_ = settings::changelog::forChannel(settings::changelog::parse(md), beta);
    changelogLang_ = lang_;
    changelogBeta_ = beta;
    changelogRead_ = true;
}

void MainWindow::markSeen() {
    // its folder first: a fresh unpacking has none until the game or the install makes it
    CreateDirectoryW((model_->paths().dir + L"\\" + wide(layout::kCache)).c_str(), nullptr);
    writeFileAtomic(model_->paths().dir + L"\\" + wide(layout::kSeenVersion), std::string(kVersion));
    seen_ = kVersion;
    refreshLauncher();
}

// What the launcher shows, gathered: the site's answer, the update's, the game, the look, the version, a plate, what
// changed since the player's last look; nothing painted again when it is all as shown
void MainWindow::refreshLauncher() {
    if (!launcher_.hwnd() || !model_) return;
    Model& m = *model_;
    readChangelog();
    LauncherData d;
    d.lang = lang_;
    const LauncherState site = launcherState();
    d.info = site.info;
    d.siteAsking = site.kind == LauncherState::Idle || site.kind == LauncherState::Asking;
    d.siteFailed = site.kind == LauncherState::Failed;
    d.update = channelUpdate(m);
    d.gameRunning = m.now().gameRunning;
    d.windows = m.now().windows;  // 3.0.18-beta.206
    // the look: the three choices' names, «авто для <card>» while the picture and the textures are the card's
    const Config c = m.pendingConfig();
    namespace presets = settings::presets;
    for (int k = 0; k < presets::kChoices; ++k) {  // .194: each choice's variant and its hand changes, for the picker
        const auto choice = presets::Choice(k);
        const presets::Match now = presets::match(choice, c);
        d.looks[k].variant = now.variant;
        d.looks[k].changed = now.changed;
        // 3.0.29-beta.17: «Стиль світу» in the line only when it is the anime's - the line is long as it is
        if (choice == presets::Choice::Style && now.variant == int(presets::Style::Usual)) continue;
        if (!d.look.empty()) d.look += L" \x00B7 ";
        // 3.0.28-beta.35: without what is in brackets - «Авто (по скорости видеокарты)…» hid the other two choices
        const std::wstring name = wtr(lang_, presets::nameOf(choice, now.variant));
        d.look += name.substr(0, name.find(L" ("));
    }
    const settings::Machine machine = m.machine();
    const presets::Suggestion card = presets::suggest(m.cardLevel(), machine.vramMb, machine.integrated);
    const bool fits = d.looks[int(presets::Choice::Picture)].variant == card.picture &&
                      d.looks[int(presets::Choice::Textures)].variant == card.textures;
    if (fits && !machine.adapter.empty()) d.lookNote = wtrf(lang_, Text::LauncherAuto, {machine.adapter});
    d.card = card;
    d.cardName = wide(machine.adapter);
    d.fitsCard = fits && !machine.adapter.empty();
    d.styleHeavy = m.cardLevel() < 2;  // 3.0.29-beta.17
    d.undoable = !lookUndo_.empty();
    d.seen = seen_;  // 3.0.18-beta.195: «Журнал змін»'s «нове»
    d.cardCheck = cardCheck_;  // 3.0.18-beta.198
    // 3.0.18-beta.196: the first start - no version seen, no game played here: the players' cards, each with its looks
    d.firstRun = seen_.empty() && !m.playedHere();
    if (d.firstRun) {
        d.suggestedKind = int(presets::suggestedKind(m.cardLevel(), machine.vramMb, machine.integrated));
        for (int k = 0; k < presets::kKinds && k < launcherview::kKindCards; ++k) {
            const presets::Persona per = presets::persona(presets::Kind(k), card);
            d.kindLooks[k] = wtr(lang_, presets::nameOf(presets::Choice::Picture, per.picture)) + L" \x00B7 " +
                             wtr(lang_, presets::nameOf(presets::Choice::Interface, per.ui)) + L" \x00B7 " +
                             wtr(lang_, presets::nameOf(presets::Choice::Textures, per.textures));
            if (machine.battery && presets::Kind(k) == presets::Kind::WeakPc)  // 3.0.22-beta.5: «Для ноутбука»
                d.kindLooks[k] += L" \x00B7 " + wtr(lang_, Text::LookBattery);
        }
        // 3.0.18-beta.199: what was put in for the card at the start, «Пропустити» keeps it
        if (!machine.adapter.empty())
            d.firstFound = wtrf(lang_, Text::LauncherFirstFound,
                                {machine.adapter,
                                 utf8(wtr(lang_, presets::nameOf(presets::Choice::Picture,
                                                                 d.looks[int(presets::Choice::Picture)].variant))),
                                 utf8(wtr(lang_, presets::nameOf(presets::Choice::Textures,
                                                                 d.looks[int(presets::Choice::Textures)].variant)))});
    }
    // the version and the update's word; 3.0.18-beta.202: the channel its own switch beside it
    d.beta = m.channel() == update::Channel::Beta;
    d.lightUi = m.token(*settings::findSetting("interface.theme")) == "light";  // 3.0.24-beta.19
    d.winterSnow = m.token(*settings::findSetting("effects.seasons")) == "1" &&  // 3.0.25-beta.7
                   m.token(*settings::findSetting("effects.season_login")) == "1";
    std::string state;
    if (d.update.kind == UpdateState::Done)
        state = utf8(d.update.offer.empty() ? wtr(lang_, Text::MainUpdateNone)
                                            : wtrf(lang_, d.update.back ? Text::MainUpdateBack : Text::MainUpdateNew,
                                                   {d.update.offer}));
    else if (d.update.kind == UpdateState::Checking)  // 3.0.18-beta.201
        state = utf8(wtr(lang_, Text::LauncherChecking));
    else if (d.update.kind == UpdateState::Failed)
        state = utf8(wtr(lang_, Text::LauncherCheckFailed));
    d.version = state.empty() ? wide(kVersion) : wtrf(lang_, Text::LauncherVersionLine, {kVersion, state});
    // a plate: two failed starts of this version (the way back), the safe mode, uaRO Graphics off
    plate_ = Plate::None;
    rollBack_.clear();
    const std::wstring dir = m.paths().dir;
    if (installer::canRollBack(dir)) {
        rollBack_ = installer::previousVersion(dir);
    } else if (d.update.kind == UpdateState::Done) {
        const auto older = update::rollbackChoices(d.update.branch, m.channel(), kVersion);
        if (!older.empty()) rollBack_ = older.front().version;
    }
    std::string failures;
    readFile(dir + L"\\" + wide(layout::kStartFailures), failures);
    const std::string installed = installedVersion(dir);
    if (!rollBack_.empty() && startfail::offerRollback(failures, installed)) {
        plate_ = Plate::Rollback;
        d.plateText = wtrf(lang_, Text::RollbackFailedStarts, {installed, rollBack_});
        d.plateButton = wtrf(lang_, Text::RollbackShort, {rollBack_});
    } else if (m.safeModeNoted() || m.now().config.safeMode) {
        plate_ = Plate::Safe;
        d.plateText = wtr(lang_, m.safeModeNoted() ? Text::LauncherPlateSafeAuto : Text::LauncherPlateSafe);
        d.plateButton = wtr(lang_, Text::SafeModeOff);
    } else if (m.now().config.api == Api::System) {
        plate_ = Plate::Off;
        d.plateText = wtr(lang_, Text::SwitchedOff);
        d.plateButton = wtr(lang_, Text::LauncherPlateOn);
    } else if (machine.battery) {  // 3.0.22-beta.5 (idea 4): «Для ноутбука» offered by the frames, then what it gave
        laptopset::Record r;
        std::string text;
        if (readFile(dir + L"\\" + wide(layout::kLaptopFrames), text)) laptopset::parse(text, r);
        laptopTry_ = laptopset::Try{};
        text.clear();
        if (readFile(dir + L"\\" + wide(layout::kLaptopTry), text)) laptopset::parse(text, laptopTry_);
        laptopFps_ = r.other.fps;
        const auto fps = [](double v) { return std::to_string(int(std::lround(v))); };
        switch (laptopset::plate(true, laptopset::on(m.now().config), r, laptopTry_)) {
            case laptopset::Plate::Offer:
                plate_ = Plate::LaptopOffer;
                d.plateText = wtrf(lang_, Text::LaptopOffer, {fps(r.other.fps)});
                d.plateButton = wtr(lang_, Text::LaptopTry);
                break;
            case laptopset::Plate::Better:
                plate_ = Plate::LaptopBetter;
                d.plateText = wtrf(lang_, Text::LaptopBetter, {fps(r.laptop.fps), fps(laptopTry_.before)});
                d.plateButton = wtr(lang_, Text::LaptopOk);
                break;
            case laptopset::Plate::NoBetter:
                plate_ = Plate::LaptopNoBetter;
                d.plateText = wtrf(lang_, Text::LaptopNoBetter, {fps(r.laptop.fps), fps(laptopTry_.before)});
                d.plateButton = wtr(lang_, Text::LaptopUndo);
                break;
            case laptopset::Plate::None: break;
        }
        d.plateClose = plate_ != Plate::None;
    }
    d.laptop = machine.battery;
    // what changed: the newest versions, how many since the player's last look
    d.newFor = int(settings::changelog::newerThan(changelog_, seen_));
    d.news.assign(changelog_.begin(), changelog_.begin() + std::ptrdiff_t(std::min<size_t>(changelog_.size(), 3)));
    d.unread = std::max(0, unread_);
    std::wstring sig = std::to_wstring(int(lang_)) + L"|" + std::to_wstring(int(site.kind)) + L"|" +
                       std::to_wstring(d.info.online) + L"|" + std::to_wstring(d.info.news.size()) + L"|" +
                       std::to_wstring(int(d.update.kind)) + L"|" + wide(d.update.offer) + L"|" +
                       std::to_wstring(int(d.gameRunning)) + L"|" + d.look + L"|" + d.lookNote + L"|" + d.version +
                       L"|" + d.plateText + L"|" + std::to_wstring(d.newFor) + L"|" + std::to_wstring(d.unread) +
                       L"|" + std::to_wstring(changelog_.size()) + L"|" + d.cardName + L"|" +
                       std::to_wstring(int(d.fitsCard)) + L"|" + std::to_wstring(int(d.undoable)) + L"|" +
                       wide(d.seen) + L"|" + std::to_wstring(int(d.firstRun)) + L"." +
                       std::to_wstring(d.suggestedKind) + L"|" + d.cardCheck + L"|" + d.firstFound + L"|" +
                       std::to_wstring(int(d.beta)) + std::to_wstring(int(d.lightUi)) + L"|" +
                       std::to_wstring(d.windows) + L"|" +
                       std::to_wstring(int(d.laptop)) + std::to_wstring(int(d.plateClose));
    for (const LauncherData::Look& l : d.looks)
        sig += L"|" + std::to_wstring(l.variant) + L"." + std::to_wstring(l.changed);
    for (const launcher::News& n : d.info.news) sig += L"|" + wide(n.title);
    if (sig == launcherShownSig_) return;
    launcherShownSig_ = sig;
    launcher_.setData(d);
}

int MainWindow::menuAt(const std::vector<MenuItem>& items, const RECT& at, bool up) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return 0;
    for (const MenuItem& it : items) {
        if (it.id == 0) {
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            continue;
        }
        AppendMenuW(menu, MF_STRING | (it.checked ? MF_CHECKED : 0u) | (it.enabled ? 0u : MF_GRAYED), UINT_PTR(it.id),
                    it.text.c_str());
    }
    const UINT flags = TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON | TPM_RIGHTALIGN |
                       (up ? TPM_BOTTOMALIGN : TPM_TOPALIGN);
    rebuilds_.boxOpened();  // its own message loop runs like a message box's
    const int id = int(TrackPopupMenu(menu, flags, at.right, up ? at.top : at.bottom, 0, hwnd_, nullptr));
    if (rebuilds_.boxClosed()) PostMessageW(hwnd_, kRebuild, 0, 0);
    DestroyMenu(menu);
    return id;
}

void MainWindow::launcherAction(launcherview::Part part, int index) {
    using launcherview::Part;
    Model& m = *model_;
    const bool running = m.now().gameRunning;
    switch (part) {
        case Part::Play: {  // the game running: another window of it (never an update over it)
            const UpdateState u = channelUpdate(m);
            if (running) {
                const std::wstring err = m.launchGame(lang_);
                if (!err.empty()) message(err, true);
                refreshLauncher();
            } else if (u.kind == UpdateState::Done && !u.offer.empty()) {
                // 3.0.18-beta.200 (the owner: «когда нажимаю обновить то сразу запускается игра»): «ОНОВИТИ» updates
                // and opens the launcher again - no game; «Грати без оновлення» plays as it is
                const std::wstring err = m.apply(lang_);  // the settings' changes kept, no question at the close
                if (!err.empty()) message(err, true);
                updateAndReopen(*this, false);
            } else {
                play();
            }
            return;
        }
        case Part::PlayMore: {  // ▾: another window, the safe start (.199: «Грати без оновлення» in sight, not here)
            enum { kAnother = 1, kSafe };
            std::vector<MenuItem> items{{kAnother, wtr(lang_, Text::LauncherAnother)},
                                        {kSafe, wtr(lang_, Text::LauncherSafe), false, !running}};
            const int pick = menuAt(items, launcher_.screenRect(Part::PlayMore), true);
            if (pick == kAnother) {
                const std::wstring err = m.launchGame(lang_);
                if (!err.empty()) message(err, true);
            } else if (pick == kSafe) {  // the safe mode on (its plate turns it off), then the game
                const std::wstring err = m.setSafeMode(true, lang_);
                if (!err.empty())
                    message(err, true);
                else
                    doApply(true);
            }
            refreshLauncher();
            return;
        }
        case Part::NoUpdate:  // 3.0.18-beta.199: the game as it is, the update left for later
            doApply(true, false, true);
            refreshLauncher();
            return;
        case Part::Check:  // 3.0.18-beta.201/.202 (the owner): the check beside «ГРАТИ»
            if (updateState().kind != UpdateState::Checking) startUpdateCheck();
            startLauncherCheck(lang_);  // 3.0.28-beta.35: the server and the news too
            startClientPatchCheck(model_->paths().dir, true);
            siteAsked_ = updateAsked_ = GetTickCount64();
            refreshLauncher();
            return;
        case Part::Account: {  // 3.0.18-beta.205 (the owner: «в лаунчере сделать кнопку создать аккаунт»): the game
            // with its registration open - the driver opens it at the login screen (UAGFX_START, inherited by the game)
            SetEnvironmentVariableW(L"UAGFX_START", L"register");
            if (running) {  // another window of it
                const std::wstring err = m.launchGame(lang_);
                if (!err.empty()) message(err, true);
            } else {
                doApply(true, false, true);  // the game as it is: an update waits for later
            }
            SetEnvironmentVariableW(L"UAGFX_START", nullptr);
            refreshLauncher();
            return;
        }
        case Part::Channel: {  // 3.0.18-beta.202 (the owner: «кнопку выбора канала обновлений»): «Реліз» or «Бета»
            const update::Channel want = index == 1 ? update::Channel::Beta : update::Channel::Release;
            if (want != m.channel()) {
                const std::wstring err = m.setChannel(want, lang_);
                if (!err.empty()) message(err, true);
                startUpdateCheck();
            }
            refreshLauncher();
            return;
        }
        case Part::Theme: {  // 3.0.24-beta.19: the game interface's theme, written at once (Alt+O and the app read it)
            const settings::IniSetting* s = settings::findSetting("interface.theme");
            const std::string want = index == 1 ? "light" : "dark";
            if (s && m.token(*s) != want) {
                const std::wstring err = m.writeNow(*s, want, lang_);
                if (!err.empty()) message(err, true);
            }
            refreshLauncher();
            return;
        }
        case Part::Settings:
            showLauncher(false);
            return;
        case Part::Reports:
            openReports(false);
            return;
        case Part::Site:
            openInShell(L"https://uaro.kiev.ua/" + wide(launcher::langToken(lang_)) + L"/");
            return;
        case Part::Forum:
            openInShell(L"https://uaro.kiev.ua/forum/");
            return;
        case Part::Language: {
            std::vector<MenuItem> items;
            for (int i = 0; i < kLangCount; ++i) items.push_back({i + 1, wide(langName(Lang(i))), Lang(i) == lang_});
            const int pick = menuAt(items, launcher_.screenRect(Part::Language), false);
            if (pick > 0) setLanguage(Lang(pick - 1));
            return;
        }
        case Part::Version: {  // the channel, a check, another version (the settings' «Сервіс»)
            enum { kRelease = 1, kBeta, kCheck, kOther };
            const bool beta = m.channel() == update::Channel::Beta;
            const bool checking = updateState().kind == UpdateState::Checking;
            const std::vector<MenuItem> items{{kRelease, wtr(lang_, Text::UpdateChannelRelease), !beta},
                                              {kBeta, wtr(lang_, Text::UpdateChannelBeta), beta},
                                              {},
                                              {kCheck, wtr(lang_, Text::UpdateCheck), false, !checking},
                                              {kOther, wtr(lang_, Text::RollbackOtherHead) + L"\x2026"}};
            const int pick = menuAt(items, launcher_.screenRect(Part::Version), true);
            if ((pick == kRelease && beta) || (pick == kBeta && !beta)) {
                const std::wstring err = m.setChannel(beta ? update::Channel::Release : update::Channel::Beta, lang_);
                if (!err.empty()) message(err, true);
                startUpdateCheck();
            } else if (pick == kCheck) {
                startUpdateCheck();
            } else if (pick == kOther) {
                showLauncher(false);
                showView(settings::View::Service, 0);
            }
            refreshLauncher();
            return;
        }
        case Part::Plate: {
            if (plate_ == Plate::LaptopOffer || plate_ == Plate::LaptopBetter || plate_ == Plate::LaptopNoBetter) {
                laptopPlate(index == 1);  // 3.0.22-beta.5
                return;
            }
            std::wstring err;
            if (plate_ == Plate::Rollback && !rollBack_.empty()) {
                rollBackTo(*this, rollBack_);
                return;
            }
            if (plate_ == Plate::Safe) err = m.setSafeMode(false, lang_);
            if (plate_ == Plate::Off) err = m.setSwitchedOff(false, lang_);
            if (!err.empty()) message(err, true);
            reload();
            return;
        }
        case Part::News:
            if (index >= 0 && size_t(index) < launcherState().info.news.size()) {
                const std::string url = launcherState().info.news[size_t(index)].url;
                if (!url.empty()) openInShell(wide(url));  // the site's pages only (core/launcher)
            }
            return;
        case Part::Changelog:  // 3.0.18-beta.195: the view opened «Журнал змін» - the news seen now
            markSeen();
            return;
        case Part::Look:  // 3.0.18-beta.194: the view opens its picker itself (lookAction); «Головне» if it asks
            showLauncher(false);
            showView(settings::View::Main, 0);
            return;
        case Part::None:
            break;
    }
}

// 3.0.18-beta.194: the look picker's - a pick written at once (its keys' tokens before it kept 5 s for «Скасувати»),
// the card's set («Картинка» and «Текстури» as suggest gives them), undo, the graphics test, all the settings
void MainWindow::lookAction(launcherpick::PickPart part, settings::presets::Choice choice, int variant) {
    using launcherpick::PickPart;
    namespace presets = settings::presets;
    Model& m = *model_;
    std::vector<std::pair<std::string, std::string>> keys;
    switch (part) {
        case PickPart::Option:
            keys = presets::keysOf(choice, variant);
            break;
        case PickPart::Auto: {
            const settings::Machine machine = m.machine();
            const presets::Suggestion card = presets::suggest(m.cardLevel(), machine.vramMb, machine.integrated);
            keys = presets::keysOf(presets::Choice::Picture, card.picture);
            for (const auto& k : presets::keysOf(presets::Choice::Textures, card.textures)) keys.push_back(k);
            break;
        }
        case PickPart::Undo: {
            if (lookUndo_.empty()) return;
            const auto back = lookUndo_;
            lookUndo_.clear();
            KillTimer(hwnd_, kUndoTimer);
            for (const auto& [key, token] : back)
                if (const settings::IniSetting* s = settings::findSetting(key)) m.setToken(*s, token);
            doApply(false);
            return;
        }
        case PickPart::Test:  // 3.0.18-beta.198 (the owner: «проверку карты надо делать без запуска игры»)
            keys = cardSet(true);
            if (keys.empty()) {
                refreshLauncher();
                return;
            }
            break;
        case PickPart::All:
            showLauncher(false);
            showView(settings::View::Main, 0);
            return;
        default:
            return;
    }
    std::vector<std::pair<std::string, std::string>> before;
    bool changes = false;
    for (const auto& [key, token] : keys)
        if (const settings::IniSetting* s = settings::findSetting(key)) {
            const std::string now = m.token(*s);
            before.emplace_back(key, now);
            if (now != token) {
                m.setToken(*s, token);
                changes = true;
            }
        }
    if (!changes) {
        refreshLauncher();  // 3.0.18-beta.198: the check's finding shows even when the set was the card's already
        return;
    }
    lookUndo_ = before;
    SetTimer(hwnd_, kUndoTimer, kUndoMs, nullptr);
    doApply(false);  // written now; the game running takes it live
}

// 3.0.18-beta.195: «Журнал змін» - the channel's changelog; a point's setting to try: a «…» name in it that is a
// settings row's title in the player's language (core/settings/changelog quotedNames); trying it: the settings searched
const std::vector<settings::changelog::Version>& MainWindow::launcherLog() {
    readChangelog();
    return changelog_;
}

std::string MainWindow::tryName(const std::string& point) {
    for (const std::string& name : settings::changelog::quotedNames(point)) {
        const std::wstring words = wide(name);
        for (const settings::IniSetting& s : settings::iniSettings())
            if (wtr(lang_, s.label) == words) return name;
    }
    return "";
}

void MainWindow::tryPoint(const std::string& name) {
    showLauncher(false);
    search(wide(name));
}

// 3.0.18-beta.196 (the concept «простой старт», 3.0.17-beta.10's cards as pictures): a card sets the three choices at
// once (presets::persona with the card's suggestion) and writes them; either way the version is seen - the cards go
void MainWindow::firstRunAction(int kind) {
    namespace presets = settings::presets;
    Model& m = *model_;
    markSeen();
    if (kind < 0 || kind >= presets::kKinds) return;
    const settings::Machine machine = m.machine();
    const presets::Suggestion card = presets::suggest(m.cardLevel(), machine.vramMb, machine.integrated);
    const presets::Persona per = presets::persona(presets::Kind(kind), card);
    const std::pair<presets::Choice, int> picks[] = {{presets::Choice::Picture, per.picture},
                                                     {presets::Choice::Interface, per.ui},
                                                     {presets::Choice::Textures, per.textures}};
    for (const auto& [choice, variant] : picks)
        for (const auto& [key, token] : presets::keysOf(choice, variant))
            if (const settings::IniSetting* s = settings::findSetting(key)) m.setToken(*s, token);
    if (machine.battery && presets::Kind(kind) == presets::Kind::WeakPc)  // 3.0.22-beta.5: «Для ноутбука»
        if (const settings::IniSetting* s = settings::findSetting("frames.battery_saver")) m.setToken(*s, "1");
    doApply(false);
}

// 3.0.22-beta.5 (idea 4, core/laptop_set): «Спробувати» - the set put in, the frames before it and the tokens it
// changed kept; «Добре» - told; «Повернути як було» - the tokens back; «✕» - the offer declined, or told
void MainWindow::laptopPlate(bool closed) {
    Model& m = *model_;
    laptopset::Try& t = laptopTry_;
    bool apply = false;
    if (plate_ == Plate::LaptopOffer) {
        if (closed) {
            t.declined = true;
        } else {
            t.before = laptopFps_;
            t.undo.clear();
            for (const auto& [key, token] : laptopset::keys())
                if (const settings::IniSetting* s = settings::findSetting(key)) {
                    t.undo.emplace_back(key, m.token(*s));
                    m.setToken(*s, token);
                }
            apply = true;
        }
    } else {
        t.told = true;
        if (!closed && plate_ == Plate::LaptopNoBetter) {
            for (const auto& [key, token] : t.undo)
                if (const settings::IniSetting* s = settings::findSetting(key)) m.setToken(*s, token);
            apply = true;
        }
    }
    CreateDirectoryW((m.paths().dir + L"\\" + wide(layout::kCache)).c_str(), nullptr);
    writeFileAtomic(m.paths().dir + L"\\" + wide(layout::kLaptopTry), laptopset::format(t));
    if (apply) {
        doApply(false);
    } else {
        refreshLauncher();
    }
}

std::vector<std::pair<std::string, std::string>> MainWindow::cardSet(bool probe) {
    namespace presets = settings::presets;
    Model& m = *model_;
    if (probe) {
        const HCURSOR was = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
        m.probeAgain();
        SetCursor(was);
    }
    const settings::Machine machine = m.machine();
    if (machine.adapter.empty()) {
        cardCheck_ = wtr(lang_, Text::LauncherPickNoCard);
        return {};
    }
    const std::string gb = std::to_string((machine.vramMb + 512) / 1024);
    const std::string memory =
        machine.integrated ? utf8(wtr(lang_, Text::CardIntegrated)) : utf8(wtrf(lang_, Text::CardMemory, {gb}));
    const Text by = m.cardJudgedByGame() ? Text::LauncherByGame : Text::LauncherByMemory;
    cardCheck_ = wtrf(lang_, Text::LauncherPickChecked, {machine.adapter, memory, utf8(wtr(lang_, by))});
    const presets::Suggestion card = presets::suggest(m.cardLevel(), machine.vramMb, machine.integrated);
    std::vector<std::pair<std::string, std::string>> keys = presets::keysOf(presets::Choice::Picture, card.picture);
    for (const auto& k : presets::keysOf(presets::Choice::Textures, card.textures)) keys.push_back(k);
    return keys;
}

}  // namespace uagfx::app
