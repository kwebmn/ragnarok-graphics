#pragma once
#include <windows.h>

#include <memory>
#include <string>
#include <vector>

#include "app/launcher_view.hpp"
#include "app/model.hpp"
#include "app/page.hpp"
#include "app/rebuilds.hpp"
#include "app/reports_window.hpp"
#include "app/ui.hpp"
#include "core/laptop_set.hpp"
#include "core/recheck.hpp"
#include "core/settings/changelog.hpp"

namespace uagfx::app {

// The settings app's window (stage 2 spec §6): the list of pages on the left, the page, the language at the top
// right, the status line and the buttons at the bottom. 3.0.18-beta.193: the launcher over it first (LauncherView,
// docs/superpowers/specs/2026-11-12-launcher-design.md) - the settings behind its gear, «← До гри» back.
class MainWindow : public PageHost, public LauncherHost {
public:
    int run(HINSTANCE inst, int show);

    Model& model() override { return *model_; }
    settings::Lang lang() const override { return lang_; }
    HWND window() const override { return view_; }  // the page view: the page's controls are its children
    void changed() override;
    void rebuild() override;
    void reload() override;
    void message(const std::wstring& text, bool error) override;
    bool ask(const std::wstring& text) override;
    std::wstring pickFile(bool save) override;
    std::wstring pickPath(bool save, const std::wstring& filterName, const std::wstring& pattern,
                          const std::wstring& offered) override;
    std::wstring pickFolder(const std::wstring& title) override;
    void showPage(settings::Page which) override;
    void showView(settings::View view, int tab) override;
    void search(const std::wstring& text) override;  // 3.0.17-beta.6
    settings::Mode mode() const override;
    void switchMode(settings::Mode m) override { setMode(m); }
    void showNotes(const std::wstring& text) override;
    void play() override { doApply(true); }
    void playTest() override { doApply(true, true); }  // 3.0.5-beta.7
    void openReports(bool fresh) override;
    void launcherAction(launcherview::Part part, int index) override;  // 3.0.18-beta.193
    void lookAction(launcherpick::PickPart part, settings::presets::Choice choice, int variant) override;  // .194
    const std::vector<settings::changelog::Version>& launcherLog() override;  // 3.0.18-beta.195: «Журнал змін»
    std::string tryName(const std::string& point) override;
    void tryPoint(const std::string& name) override;
    void firstRunAction(int kind) override;  // 3.0.18-beta.196: the first start's card
    // 3.0.18-beta.198/.199: the card looked at (Windows asked again when `probe`) without the game - its finding kept
    // for the picker, the keys of its picture and textures returned (none when no card is known)
    std::vector<std::pair<std::string, std::string>> cardSet(bool probe);
    // 2.13: uaro-graphics.exe --report (the game's Ctrl+Shift+F10): «Нове звернення» with its shot, the window up
    void reportAtStart(const ReportStart& s) {
        reportStart_ = s;
        startReport_ = true;
    }

private:
    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp);
    // 0.22.1, the page view: the page in a child window that scrolls it when it is taller than the window.
    static LRESULT CALLBACK viewProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleView(UINT msg, WPARAM wp, LPARAM lp);
    void scrollTo(int y);  // the view's top at y of the page
    void updateScrollBar();
    void showFocused();             // after Tab or Alt+letter: the focused control of the page in view
    bool wheelToPage(const MSG& m);  // a wheel turned over the page scrolls the page, not the slider under it
    void create();
    void makeFonts();
    void layout();
    void retext();
    void buildPage();
    void updateStatus();
    int box(const std::wstring& text, UINT type);
    bool confirmClose();
    void savePlace();       // 2.6
    int viewWidth() const;  // the page view's, in pixels
    // 2.6: the list of the mode's views (the "Developer only" heading before the Debug view), the mode switched
    void fillList();
    void setMode(settings::Mode m);
    bool listed(settings::View v) const;  // in the mode's list
    int contentTop() const;               // under the header (and the administrator's banner)
    void drawListItem(const DRAWITEMSTRUCT& d);
    void paint();
    int rowTop() const;  // the buttons' row
    std::unique_ptr<Page> makeView();  // the shown view's page (its tab's)
    void clearSearch();
    void updateStrip();  // 2.6: the status bar
    void resetView();
    std::wstring searchText() const;
    std::wstring windowLetters() const;  // Alt+letter of the window's own buttons
    void syncLibraries();  // 3.0.1-beta.5
    void doApply(bool play, bool test = false, bool noUpdate = false);  // noUpdate: the game as it is (.193)
    RECT pageArea() const;
    // 3.0.18-beta.193: the launcher - in front at the start; the settings' own controls hidden while it is
    struct MenuItem {
        int id = 0;  // 0: a line between
        std::wstring text;
        bool checked = false, enabled = true;
    };
    void showLauncher(bool on);
    void showSettingsControls();
    bool modeShown(int i) const;  // the Developer mode's button only while it is the mode, or after Ctrl+Shift+D
    void refreshLauncher();
    void readChangelog();
    void markSeen();
    void setLanguage(settings::Lang l);
    int menuAt(const std::vector<MenuItem>& items, const RECT& at, bool up);  // the item's id, 0 none
    LauncherView launcher_;
    bool launcherOn_ = true;
    HWND back_ = nullptr;  // «← До гри» in the settings' header
    std::vector<settings::changelog::Version> changelog_;  // uaro-graphics\notes\TEST.<lang>.md for the channel
    settings::Lang changelogLang_ = settings::Lang::En;
    bool changelogBeta_ = false, changelogRead_ = false;
    std::string seen_;  // cache\seen-version.txt: the version the player last saw the news of
    // 3.0.22-beta.5 (idea 4, core/laptop_set): «Для ноутбука» offered, what it gave (more frames, none more)
    enum class Plate : uint8_t { None, Rollback, Safe, Off, LaptopOffer, LaptopBetter, LaptopNoBetter };
    Plate plate_ = Plate::None;
    laptopset::Try laptopTry_;  // the try as laptop-try.txt has it
    double laptopFps_ = 0;      // the frames without the set the offer told
    void laptopPlate(bool closed);  // the plate's button (closed: its «✕»)
    std::string rollBack_;           // the plate's version back to
    std::wstring launcherShownSig_;  // what the launcher shows: nothing painted again when it is the same
    // 3.0.18-beta.194: the look picker's last pick - its keys' tokens before it, kept 5 s for «Скасувати»
    std::vector<std::pair<std::string, std::string>> lookUndo_;
    ULONGLONG siteAsked_ = 0, updateAsked_ = 0;  // 3.0.28-beta.35: when the last questions went (askAgain)
    void askAgain(recheck::Why why);
    std::wstring cardCheck_;  // 3.0.18-beta.198: «Перевірити відеокарту»'s finding for the picker

    std::unique_ptr<Model> model_;
    HWND hwnd_ = nullptr;
    settings::Lang lang_ = settings::Lang::En;
    int dpi_ = 96;
    HFONT font_ = nullptr;
    HFONT heading_ = nullptr;
    HFONT pageFont_ = nullptr;  // the fonts the page was made with, after a DPI change: they go when it is made again
    HFONT pageHeading_ = nullptr;
    HWND view_ = nullptr;  // the page view (0.22.1)
    int scroll_ = 0;        // its top, in pixels of the page; kept while the page is made again
    int pageHeight_ = 0;
    HWND sidebar_ = nullptr;
    HWND langBox_ = nullptr;
    HWND banner_ = nullptr;
    HWND status_ = nullptr;
    HWND tooltip_ = nullptr;
    HWND apply_ = nullptr;
    HWND play_ = nullptr;
    HWND undo_ = nullptr;
    HWND close_ = nullptr;
    // 2.6: what is shown - the mode, its view (or one off its list) and the view's tab
    settings::Mode mode_ = settings::Mode::Detailed;
    settings::View shown_ = settings::View::Graphics;
    int tab_ = 0;
    std::vector<int> listItems_;  // the list's entries: a View, or -1 for the "Developer only" heading
    HWND modes_[settings::kModeCount] = {};
    bool developerShown_ = false;  // 2.15: Ctrl+Shift+D showed the Developer mode's button
    HWND report_ = nullptr;     // 2.13: «Звернення» and the number of new answers
    HWND search_ = nullptr;     // the search's field; its text, once taken, shows the search's page
    std::wstring query_;
    int unread_ = -1;               // 2.13: the developers' answers not read yet (-1 unknown)
    // 3.0.10-beta.3 (the owner: «сделай» - the app learns of answers every 5 minutes, minimised too): the checks'
    // answers taken (reportsRound), the newest answer known (-1: none yet), Windows' notification of a new one
    int roundTaken_ = 0;
    long long knownAnswer_ = -1;
    bool noticeIcon_ = false;  // our icon in the notification area while its answer waits
    std::string noticeCode_;   // the report its click opens
    void takeChecked();
    void showNotice(const reports::Answer& a);
    void hideNotice();
    int moreGames_ = 0;              // 3.0.4-beta.4: game windows of the set still to start
    bool startReport_ = false;  // «Нове звернення» to open once the window is free (no box over it)
    bool reportsOpen_ = false;
    bool closingForUpdate_ = false;  // 3.0.24-beta.45: the update asked this app to close
    ReportStart reportStart_;
    void retextReports();
    // 3.0.9-beta.4: «Є відповідь на звернення» - an orange strip under the header while an answer is not read
    std::vector<reports::Answer> answers_;
    HWND answerText_ = nullptr, answerOpen_ = nullptr;
    HBRUSH answerBrush_ = nullptr;
    bool answerShown() const { return !answers_.empty(); }
    int answerTop() const;
    void updateAnswers(const std::vector<reports::Answer>& list);
    HFONT bold_ = nullptr;      // the list's chosen entry
    int listSel_ = -1;          // the list's entry chosen before (past the heading the way the arrow went)
    HBRUSH listBrush_ = nullptr;
    HBRUSH lineBrush_ = nullptr;
    HBRUSH chosenBrush_ = nullptr;
    HBRUSH accentBrush_ = nullptr;
    HWND stripLeft_ = nullptr;  // 2.6: the status bar's two sides
    HWND stripRight_ = nullptr;
    HWND stripUpdate_ = nullptr;  // 2.10: "Update" in the status bar while a newer version is offered
    HBRUSH stripBrush_ = nullptr;
    std::unique_ptr<Panel> panel_;
    std::unique_ptr<Page> current_;
    Rebuilds rebuilds_;
    bool typing_ = false;  // a number field holds text it has not taken yet: Apply takes it first (0.6.0 review M5)
    std::wstring flash_;          // the last result in the status line, until the next change
    HANDLE statsThread_ = nullptr;  // 2.2.2: the day's statistics going - waited for (a while) at the end
    bool sizing_ = false;           // 2.6: the frame is being dragged
    int builtWidth_ = 0;            // the page view's width the page was made at
};

}  // namespace uagfx::app
