#pragma once
#include <windows.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "app/launcher.hpp"
#include "app/update.hpp"
#include "core/launcher_art.hpp"
#include "core/launcher_layout.hpp"
#include "core/launcher_log.hpp"
#include "core/launcher_picker.hpp"
#include "core/settings/changelog.hpp"
#include "core/settings/choice_presets.hpp"
#include "core/settings/strings.hpp"
#include "core/window_panel.hpp"

namespace uagfx::app {

// 3.0.18-beta.193 (the owner: «первый экран... очень сложный, новый пользователь может испугаться... учти, что это
// игра, а не приложение»; docs/superpowers/specs/2026-11-12-launcher-design.md): the launcher - the first screen of
// uaro-graphics.exe. One child window over the main window's client, painted by itself: the art of uaRO HD (the
// fountain at dawn, by day, at sunset, in winter - one fading into the next every 20 s while the window is in front and
// the game does not run), «Що нового» (the update's card, the site's news), four icons, the look line, the big button
// and the version. What it shows comes in LauncherData (MainWindow gathers it); what is pressed goes to LauncherHost.

struct LauncherData {
    settings::Lang lang = settings::Lang::En;
    launcher::Info info;
    bool siteAsking = false, siteFailed = false;  // the site's answer still coming / not got
    UpdateState update;
    bool gameRunning = false;
    int windows = 0;  // 3.0.18-beta.206: the game's windows running («Гра вже запущена · вікон: N»)
    std::wstring look, lookNote, version, plateText, plateButton;  // plateText "": no plate
    std::vector<settings::changelog::Version> news;  // the changelog's versions, the newest first
    int newFor = 0;  // how many of them the player has not seen (newer than cache\seen-version.txt)
    int unread = 0;  // answers to the player's reports not read
    // 3.0.18-beta.194: the look picker - each choice's variant now and its keys changed by hand, what fits the card
    struct Look {
        int variant = 0, changed = 0;
    };
    Look looks[settings::presets::kChoices];
    settings::presets::Suggestion card;
    std::wstring cardName;  // the adapter, "" not known
    bool styleHeavy = false;  // 3.0.29-beta.17: the anime world is much for this card - said on its picture
    bool fitsCard = false;  // «Картинка» and «Текстури» are the card's
    bool undoable = false;  // a pick of the last 5 s: «Змінено · Скасувати»
    std::string seen;       // 3.0.18-beta.195: the version the player last saw the news of ("" none)
    std::wstring cardCheck;  // 3.0.18-beta.198: «Перевірити відеокарту»'s finding, "" not checked yet
    std::wstring firstFound;  // 3.0.18-beta.199: the first start's set chosen for the card at once, "" none
    bool beta = false;        // 3.0.18-beta.202: the update channel - «Бета» lit, else «Реліз»
    bool lightUi = false;     // 3.0.24-beta.19: [interface] theme light - «Світлий» lit, else «Темний»
    // 3.0.25-beta.7 (the seasons page's 27): [effects] seasons and season_login - snow over the winter picture
    bool winterSnow = false;
    // 3.0.18-beta.196: the first start (no version seen, no game here) - the players' cards over the launcher: the
    // one for the card, each card's three looks in words
    bool firstRun = false;
    int suggestedKind = 0;
    std::wstring kindLooks[launcherview::kKindCards];
    // 3.0.22-beta.5 (idea 4, core/laptop_set): a laptop - the weak computer's card is «Для ноутбука»; the plate with a
    // «✕» of its own (the laptop's plates: index 1 of Part::Plate)
    bool laptop = false, plateClose = false;
};

class LauncherHost {
public:
    virtual ~LauncherHost() = default;
    // A part clicked (or Enter on it): index - a news card's
    virtual void launcherAction(launcherview::Part part, int index) = 0;
    // 3.0.18-beta.194: the look picker's - an option (its choice and variant), the card's set, the test, undo, all
    virtual void lookAction(launcherpick::PickPart part, settings::presets::Choice choice, int variant) = 0;
    // 3.0.18-beta.195: «Журнал змін» - the changelog for the channel, a point's setting to try (its «…» name that is
    // a settings row's title, "" none), the try itself (the settings searched for it)
    virtual const std::vector<settings::changelog::Version>& launcherLog() = 0;
    virtual std::string tryName(const std::string& point) = 0;
    virtual void tryPoint(const std::string& name) = 0;
    // 3.0.18-beta.196: the first start's card picked (presets::Kind), -1 «Пропустити»
    virtual void firstRunAction(int kind) = 0;
};

class LauncherView {
public:
    LauncherView() = default;
    LauncherView(const LauncherView&) = delete;
    LauncherView& operator=(const LauncherView&) = delete;
    ~LauncherView();
    // artDir: the folder of the art (<the game>\uaro-graphics\launcher)
    bool create(HWND parent, LauncherHost& host, const std::wstring& artDir);
    HWND hwnd() const { return hwnd_; }
    void show(bool on);
    bool shown() const { return shown_; }
    bool snowing() const;  // 3.0.25-beta.7: the snow over the winter picture
    void setData(const LauncherData& d);
    void setProgress(bool downloading, float share, double bytesPerSecond);
    // A part's box on the screen (a menu under or over it)
    RECT screenRect(launcherview::Part part, int index = -1) const;

private:
    // The launcher's faces: Exo 2 (its words) and Cinzel (the wordmark) from the app's resources, Segoe MDL2 Assets
    // (the icons), Segoe UI (what Exo 2 has no glyph for: arrows, triangles, stars)
    enum class Face : uint8_t { Medium, SemiBold, Bold, ExtraBold, Logo, Icons, Other, Count };
    struct Style {
        Face face = Face::Medium;
        float px = 13;  // at scale 1
        uint32_t rgb = 0xEEF2F8;
        float spacing = 0;  // between the letters, at scale 1
    };
    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp);
    void relayout();
    void paint(HDC target);
    bool ensureFrame(int w, int h);
    void compose();      // the art, its shade, the cards and the button into pic_ (no words)
    void words(HDC dc);  // the words over it
    void shade(std::vector<uint32_t>& px) const;
    void coverArt();
    void tick();  // the art's timer
    void finishFade();
    void updateTimer();
    bool inFront() const;
    launcherview::Hit hitAt(int x, int y) const;
    void press(launcherview::Hit hit);
    std::vector<launcherview::Hit> focusOrder() const;
    launcherview::Box boxOf(launcherview::Hit hit) const;
    launcherview::PlayState playState() const;
    // 3.0.18-beta.194: the look picker over the launcher (the look line opens it; Esc, ✕ or a click outside close it)
    void openPicker();
    void closePicker();
    void composePicker();
    void wordsPicker(HDC dc);
    void pickerPress(launcherpick::PickHit hit);
    std::vector<launcherpick::PickHit> pickerOrder() const;
    launcherview::Box pickerBox(launcherpick::PickHit hit) const;
    // 3.0.18-beta.195: «Журнал змін» over the darkened art (the update's card opens it; Esc and «← До гри» close it)
    struct LogHit {
        enum Kind : uint8_t { None, Back, Filter, Row, Try } kind = None;
        int index = -1;
    };
    struct PagePoint {
        std::vector<std::wstring> lines;
        bool section = false;
        float y = 0;  // its first line's baseline from the page's top, unscrolled
        launcherview::Box tryBox;  // «Спробувати», w 0 none (from the page's top, unscrolled)
        std::string name;          // the setting it tries
    };
    void openLog();
    void closeLog();
    void relayoutLog();
    void layoutPage(HDC dc);
    void composeLog();
    void wordsLog(HDC dc);
    LogHit logHitAt(float x, float y) const;
    void logPress(LogHit hit);
    void chooseRow(int row);  // its place in logScreen_.rows, scrolled into sight
    float pageTop() const;    // where the page's content starts, scrolled
    int logFresh() const;     // how many lead the log newer than the one seen
    // 3.0.18-beta.196: the first start's cards over the launcher, the art darker at its edges
    void veil(std::vector<uint32_t>& px) const;
    void composeFirst();
    void wordsFirst(HDC dc);
    void firstPress(int card);  // 0..3 a card, kKindCards «Пропустити»
    bool hovered(launcherview::Part p, int index = -1) const;
    // 3.0.22-beta.5: the first start's badge - «для вашого ноутбука» on a laptop's «Для ноутбука», else the card's
    settings::Text fitsWord(int kind) const;
    bool pressedOn(launcherview::Part p) const;
    std::wstring t(settings::Text x) const;
    std::wstring tf(settings::Text x, const std::vector<std::string>& args) const;
    // the words: GDI's fonts at the client's scale, a line's width and drawing (the runs Exo 2 lacks in Segoe UI),
    // lines wrapped to a width (the last one cut with «…»)
    HFONT font(Face f, float px);
    bool hasIcons();
    void dropFonts();
    int widthOf(HDC dc, const Style& st, const std::wstring& s);
    std::wstring fit(HDC dc, const Style& st, const std::wstring& s, int width);
    Style shrunk(HDC dc, Style st, const std::wstring& s, int width);  // .202: smaller until it fits (to 3/4)
    std::vector<std::wstring> wrap(HDC dc, const Style& st, const std::wstring& s, int width, int most);
    void line(HDC dc, const Style& st, const std::wstring& s, float x, float baseline, int align = 0);  // -1 0 1
    float ascentOf(HDC dc, const Style& st);

    HWND hwnd_ = nullptr;
    LauncherHost* host_ = nullptr;
    std::wstring artDir_;
    LauncherData data_;
    bool shown_ = false;
    bool downloading_ = false;
    float share_ = 0;
    double speed_ = 0;
    int dpi_ = 96;
    launcherview::Layout layout_;
    launcherview::Box pill_, plateButton_;  // the server's pill, the plate's button (composed, then written on)
    launcherview::Box plateClose_;          // 3.0.22-beta.5: the plate's «✕» (data_.plateClose)
    launcherview::Box accountPill_;         // 3.0.18-beta.205: «Створити акаунт» as drawn (w 0: not shown)
    launcherview::Hit hover_, pressed_;
    int focus_ = -1;  // in focusOrder(); -1: no ring (until Tab)
    bool tracking_ = false;
    std::map<int, HFONT> fonts_;
    int icons_ = -1;  // Segoe MDL2 Assets there (1) or not (0, Windows 7 and 8: letters), -1 not looked
    // the frame: composed in pic_, copied into the DIB, the words drawn by GDI over it
    panel::Picture pic_;
    HBITMAP dib_ = nullptr;
    HGDIOBJ firstBitmap_ = nullptr;
    HDC memDc_ = nullptr;
    void* bits_ = nullptr;
    int frameW_ = 0, frameH_ = 0;
    // the art: the one shown and the one fading in, as read and at the client's size; base_: the frame's art shaded
    launcherart::Image art_[2];
    launcherart::Image logo_;          // 3.0.18-beta.203: logo.webp (straight alpha), empty: the words instead
    std::vector<uint32_t> logoPx_;     // made the logo box's size, premultiplied
    int logoW_ = 0, logoH_ = 0;
    std::vector<uint32_t> artPx_, nextPx_, base_;
    int artIndex_ = 0, nextIndex_ = 0;
    bool baseValid_ = false, fading_ = false;
    int heldMs_ = 0, fadeMs_ = 0, timerMs_ = 0;
    unsigned long long lastTick_ = 0;
    // the look picker: shown, its places, the mouse's and the keys' part; the three pictures of «Картинка» as read and
    // at their boxes' size
    bool picking_ = false;
    launcherpick::Picker picker_;
    launcherpick::PickHit pickHover_, pickPressed_;
    int pickFocus_ = -1;
    bool looksRead_ = false;
    static constexpr int kLookPictures = 5;  // «Картинка»'s three, 3.0.29-beta.17: «Стиль світу»'s two
    launcherart::Image looks_[kLookPictures];
    std::vector<uint32_t> lookPx_[kLookPictures];
    int lookW_[kLookPictures] = {}, lookH_[kLookPictures] = {};
    // «Журнал змін»: shown, its versions (the host's, as opened), the filter, the scrolls, the chosen version, its
    // points laid out at the page's width
    bool logging_ = false;
    std::vector<settings::changelog::Version> log_;
    std::string logSeen_, today_;
    launcherlog::Filter logFilter_ = launcherlog::Filter::All;
    launcherlog::Screen logScreen_;
    float logScroll_ = 0, pageScroll_ = 0, pageContentH_ = 0;
    int logChosen_ = -1;  // a version's index in log_
    LogHit logHover_, logPressed_;
    std::vector<PagePoint> page_;
    int pageFor_ = -2;
    float pageWidth_ = 0;
    // the first start: its places, the mouse's and the keys' card, the cards' pictures as read and at their size
    launcherview::FirstRun first_;
    int firstHover_ = -1, firstPressed_ = -1, firstFocus_ = -1;
    bool kindArtRead_ = false;
    launcherart::Image kindArt_[launcherview::kKindCards];
    std::vector<uint32_t> kindPx_[launcherview::kKindCards];
    int kindW_ = 0, kindH_ = 0;
    bool firstShown_ = false;  // firstRun as the base was made (the veil in it)
};

}  // namespace uagfx::app
