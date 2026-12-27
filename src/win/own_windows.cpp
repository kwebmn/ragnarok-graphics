#include "win/own_windows.hpp"

#include <string>

#include "core/layout.hpp"
#include "win/console.hpp"
#include "win/log.hpp"
#include "win/options_card.hpp"
#include "win/paths.hpp"
#include "win/recap_window.hpp"
#include "win/collection_window.hpp"
#include "win/next_step.hpp"
#include "win/quests_window.hpp"
#include "win/reference_window.hpp"
#include "win/tracker.hpp"
#include "win/view3d.hpp"

namespace uagfx::win::ownwin {
namespace {

closedwin::Set& set() {
    static closedwin::Set s;
    static bool read = false;
    if (!read) {
        read = true;
        std::string text;
        if (readTextFile(layout::join(gameDir(), layout::kClosedWindows), text)) s = closedwin::read(text);
        if (s.any()) LOG_INFO("windows: closed by ✕ before - %s", closedwin::write(s).c_str());
    }
    return s;
}

closedwin::Switches& switches() {
    static closedwin::Switches on;
    return on;
}

closedwin::Keys& keys() {  // 3.0.18-beta.125: [interface] key_* (each frame from the config)
    static closedwin::Keys k = closedwin::kDefaultKeys;
    return k;
}

unsigned& skipChar() {
    static unsigned c = 0;
    return c;
}

}  // namespace

bool closed(closedwin::Window w) { return closedwin::has(set(), w); }

void setClosed(closedwin::Window w, bool closed, const char* why) {
    closedwin::Set& s = set();
    if (closedwin::has(s, w) == closed) return;
    closedwin::set(s, w, closed);
    LOG_INFO("windows: %s %s (%s)", closedwin::keyOf(w), closed ? "closed" : "opened", why);
    const std::string path = layout::join(gameDir(), layout::kClosedWindows);
    if (!writeFileAtomic(path, closedwin::write(s))) LOG_INFO("windows: %s cannot be written", path.c_str());
}

void setSwitches(const closedwin::Switches& on) { switches() = on; }
void setKeys(const closedwin::Keys& k) { keys() = k; }
std::string keyOf(closedwin::Own o) { return closedwin::keyName(o, keys()); }

std::vector<closedwin::Own> row() { return closedwin::row(switches()); }

bool lit(closedwin::Own o) {
    using closedwin::Own;
    switch (o) {
        case Own::Reference: return referencewin::isOpen();
        case Own::Hunt: return !closed(closedwin::Window::Hunt);
        case Own::Mvp: return !closed(closedwin::Window::Mvp);
        case Own::Tracker: return !trackerwin::hiddenNow();
        case Own::Party: return !closed(closedwin::Window::Party);
        case Own::Recap: return recapwin::isOpen();
        case Own::NextStep: return nextstepwin::cardShown();  // 3.0.27-beta.89
        case Own::Collection: return collectionwin::isOpen();  // 3.0.25-beta.22
        case Own::Quests: return questswin::isOpen();  // 3.0.27-beta.92
        // 3.0.21-beta.12: the 3D view's looks - lit while theirs is the view
        case Own::Behind: return view3dwin::wanted() == view3d::Mode::Behind;
        case Own::Eyes: return view3dwin::wanted() == view3d::Mode::First;
        default: return false;
    }
}

void press(closedwin::Own o, const char* why) {
    using closedwin::Own;
    switch (o) {
        case Own::Reference: referencewin::toggleFromPad(); break;
        case Own::Hunt: toggle(closedwin::Window::Hunt, why); break;
        case Own::Mvp: toggle(closedwin::Window::Mvp, why); break;
        case Own::Tracker: trackerwin::toggleHidden(why); break;
        case Own::Party: toggle(closedwin::Window::Party, why); break;
        case Own::Recap: recapwin::toggle(why); break;
        case Own::Collection: collectionwin::toggle(why); break;  // 3.0.25-beta.22
        case Own::Quests: questswin::toggle(why); break;  // 3.0.27-beta.92
        case Own::Settings:  // 3.0.18-beta.122: «Налаштування» (the console while the new options' look is off)
            if (!optionscardwin::toggleOpen(why)) Console::askOpen();
            break;
        // 3.0.21-beta.12: a view's own button - that view, or the game's own back when it is the view already
        case Own::Behind:
            view3dwin::ask(view3d::pressed(view3dwin::wanted(), view3d::Mode::Behind), why);
            break;
        case Own::Eyes:
            view3dwin::ask(view3d::pressed(view3dwin::wanted(), view3d::Mode::First), why);
            break;
        default: break;
    }
}

bool key(UINT m, WPARAM wp, LPARAM) {
    if ((m == WM_CHAR || m == WM_SYSCHAR) && skipChar() && wp == skipChar()) {
        skipChar() = 0;
        return true;
    }
    if (m != WM_KEYDOWN || GetKeyState(VK_CONTROL) >= 0 || GetKeyState(VK_MENU) < 0 || GetKeyState(VK_SHIFT) < 0)
        return false;
    closedwin::Own o{};
    if (!closedwin::ownOfKey(unsigned(wp), keys(), o)) return false;
    const std::vector<closedwin::Own> shown = row();
    bool on = false;
    for (const closedwin::Own x : shown) on = on || x == o;
    if (!on) return false;  // its switch off: the key stays the game's
    const std::string name = closedwin::keyName(o, keys());
    press(o, name.c_str());
    skipChar() = unsigned(wp) - 'A' + 1;  // Ctrl+letter's own character
    return true;
}

}  // namespace uagfx::win::ownwin
