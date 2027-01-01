#pragma once
#include <functional>
#include <string>
#include <vector>

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include "core/menu_window.hpp"

namespace uagfx::uikit::menu {

// 3.0.29-beta.58 (the audit 31.12, task 16): the game's menu, its two death screens and the menu's «Клавіші» as one
// live document - each button placed by RmlUi, where the window's core counted its boxes and its words' by itself
struct Shown {
    menuwin::Kind kind = menuwin::Kind::Alive;
    bool keys = false;  // «Клавіші» in the card, its one button «Назад»
    int focus = 0;      // the button the keys' and the controller's arrows stand on
    std::string enter, esc;  // what presses it and what goes back: the keyboard's, or the controller's buttons
    std::string hitsTitle;   // the death's last hits, the last first
    std::vector<std::string> hits;
    std::vector<menuwin::KeyLine> lines;  // «Клавіші»'s
};

struct ButtonV {
    Rml::String words, key;
    bool first = false, apart = false;  // the death's way on, in gold; a group's start (menuwin::groupStart)
    bool operator==(const ButtonV& o) const {
        return words == o.words && key == o.key && first == o.first && apart == o.apart;
    }
};
struct KeyV {
    Rml::String keys, what;
    bool operator==(const KeyV& o) const { return keys == o.keys && what == o.what; }
};
struct Model {
    Rml::String title, hitsTitle, room = "1000px";  // room: the keys' list's height at most, then it scrolls
    bool dead = false, keys = false;
    int focus = -1;
    std::vector<Rml::String> hits;
    std::vector<KeyV> lines;
    std::vector<ButtonV> buttons;
    bool operator==(const Model& o) const {
        return title == o.title && hitsTitle == o.hitsTitle && room == o.room && dead == o.dead && keys == o.keys &&
               focus == o.focus && hits == o.hits && lines == o.lines && buttons == o.buttons;
    }
};

constexpr float kAroundKeys = 124;  // «Клавіші» without its list and a little air, at scale 1

const char* rml();  // its event «menu_press» has the button's number, its list of keys the id «keys»
void bind(Rml::DataModelConstructor& c, Model& m);
// `say` a text in the interface's language, `screen` the picture's height
Model modelOf(const Shown& s, const std::function<std::string(settings::Text)>& say, float scale, int screen);

}  // namespace uagfx::uikit::menu
