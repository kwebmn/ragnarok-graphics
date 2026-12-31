// 3.0.27-beta.86 (F211): what lies over the interface's panels. A press held on a panel drags it (3.0.11-beta.77); the
// windows over the panels were told by a list of six that ~40 later windows were never put into, so a whisper's window
// pulled by its corner over the chat moved the chat.
#include "pad/core/logic/blockers.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "test.hpp"

using uapad::Blocked;
using uapad::Blocker;

namespace {

const std::vector<Blocker> kPanels = {
    Blocker::Minimap, Blocker::Buffs,  Blocker::BuffsLines, Blocker::Character, Blocker::Target,
    Blocker::Party,   Blocker::Hotbar, Blocker::Hotbar2,    Blocker::Hotbar3,   Blocker::HotbarOwn,
    Blocker::Chat,    Blocker::Tracker, Blocker::Hunt,      Blocker::Mvp,       Blocker::NextStep};

Blocked box(int left, int top, int right, int bottom) { return Blocked{true, false, left, top, right, bottom}; }

struct Parts {
    std::vector<Blocked> at = std::vector<Blocked>(size_t(uapad::kBlockerCount));
    Blocked& operator[](Blocker b) { return at[size_t(b)]; }
    bool over(int x, int y) const { return uapad::overPanels(at.data(), uapad::kBlockerCount, x, y); }
};

std::string sourceOf(const char* name) {
    std::ifstream in(std::string(UAGFX_SOURCE_DIR) + name, std::ios::binary);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

}  // namespace

// Those and no other: «Вікна» in the picture, the big map, the answer's card, a party member's own frame (it has a
// drag of its own), the recap and the collection lie over the panels as every window does
TEST(blockers_the_panels_are_the_parts_one_arranges) {
    for (int i = 0; i < uapad::kBlockerCount; ++i)
        CHECK_EQ(uapad::isPanel(Blocker(i)), std::count(kPanels.begin(), kPanels.end(), Blocker(i)) == 1);
}

// Every window of the windows' stack lies over the panels: read from the windows' own table, a new one with it. A row
// names its blocker, or the window whose name the blocker has (its macros WINDOW, OWN, CARD and PLACED)
TEST(blockers_every_window_of_the_stack_is_over_a_panel) {
    const std::string source = sourceOf("/src/win/windows_table.cpp");
    const std::string names = sourceOf("/src/pad/core/logic/blockers.hpp");
    const size_t from = source.find("kRows = {");
    CHECK(from != std::string::npos);
    if (from == std::string::npos) return;
    const std::string table = source.substr(from, source.find("\n};\n", from) - from);
    // the enum's names in their order, without its remarks
    std::string body = names.substr(names.find("enum class Blocker {") + 20);
    body = body.substr(0, body.find("};"));
    std::vector<std::string> order;
    std::string word;
    for (size_t i = 0; i <= body.size(); ++i) {
        if (i + 1 < body.size() && body[i] == '/' && body[i + 1] == '/') i = std::min(body.find('\n', i), body.size());
        const char c = i < body.size() ? body[i] : ',';
        if (std::isalnum(static_cast<unsigned char>(c))) word += c;
        else if (!word.empty()) order.push_back(word), word.clear();
    }
    CHECK_EQ(int(order.size()), uapad::kBlockerCount);
    int windows = 0;
    const std::vector<std::string> ways = {"\n    WINDOW(", "\n    OWN(", "\n    CARD(", "\n    PLACED(", "Blocker::"};
    for (const std::string& before : ways)
        for (size_t at = table.find(before); at != std::string::npos; at = table.find(before, at + 1)) {
            const size_t a = at + before.size();
            size_t end = a;
            while (end < table.size() && std::isalnum(static_cast<unsigned char>(table[end]))) ++end;
            const auto it = std::find(order.begin(), order.end(), table.substr(a, end - a));
            CHECK(it != order.end());
            if (it == order.end()) continue;
            ++windows;
            const Blocker b = Blocker(int(it - order.begin()));
            CHECK(!uapad::isPanel(b));
            Parts p;
            p[Blocker::Chat] = box(0, 400, 600, 600);
            p[b] = box(100, 300, 500, 500);
            CHECK(p.over(499, 499));  // its corner over the chat
            CHECK(!p.over(550, 550));  // the chat beside it
        }
    CHECK_EQ(windows, 42);
}

TEST(blockers_a_press_on_a_window_over_a_panel_is_the_windows) {
    Parts p;
    p[Blocker::Chat] = box(0, 400, 600, 600);
    CHECK(!p.over(300, 450));  // the chat alone: its own drag
    p[Blocker::Whispers] = box(100, 300, 500, 500);
    CHECK(p.over(100, 300));
    CHECK(p.over(499, 499));
    CHECK(!p.over(500, 450));  // right and bottom outside
    CHECK(!p.over(300, 500));
    CHECK(!p.over(99, 450));
    CHECK(!p.over(300, 299));
    p[Blocker::Whispers].on = false;  // closed
    CHECK(!p.over(300, 450));
}

TEST(blockers_panels_over_each_other_are_no_window) {
    Parts p;
    for (const Blocker b : kPanels) p[b] = box(0, 0, 100, 100);
    p[Blocker::Uaui] = box(0, 0, 100, 100);  // the panel's own document under the pointer
    p[Blocker::HudEdit] = Blocked{true, true, 0, 0, 2000, 2000};  // a panel's drag let go in this very frame
    CHECK(!p.over(50, 50));
    p[Blocker::Panel] = Blocked{false, true, 0, 0, 0, 0};  // «Вікна» dragged or its menu open: all of it is its own
    CHECK(p.over(1500, 1500));
}
