#pragma once
#include <functional>
#include <string>
#include <vector>

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include "core/skill_window.hpp"

namespace Rml {
class ElementDocument;
}

namespace uagfx::uikit::skills {

// 3.0.18-beta.97: «Навички» laid out by RmlUi - its head («План», «Список» | «Дерево»), the jobs' tabs, why skills are
// closed, the next job's choice; under them the list, a row a skill, or the tree in its view and beside it what is
// known of the skill pointed at; the free points and what to do. refit() takes its boxes into the core's layout.
struct NamedV {  // a tab, a job to choose
    Rml::String name;
    bool on = false, hot = false;
};
struct SkillV {  // a row of the list, a node of the tree
    int index = -1;  // in its tab; -1: an empty row
    Rml::String icon, name, level;
    bool learned = false, closed = false, planned = false, focus = false, hot = false, plus = false, minus = false;
    Rml::String over;  // the small part of it the pointer is on: «plus», «minus», «less», «more»
    // a row's
    Rml::String info, use;  // the level it is used at; "" not to choose
    bool less = false, more = false;
    bool shut = false, last = false;  // the first of the closed ones; the last row
    // a node's
    float x = 0, y = 0;
    bool chain = false;  // the skill the facts are of, or one it needs
};
struct LinkV {
    float x = 0, y = 0, w = 0, h = 0;
    bool on = false, met = false;
};
struct NeedV {
    Rml::String name, have;
    bool met = false;
};
struct SpV {
    Rml::String words;
    bool now = false, planned = false;
};
struct FactsV {
    Rml::String name, level, info, opens, path;
    bool learned = false, planned = false, dear = false;  // `dear`: the path costs more than the free points
    std::vector<NeedV> needs;
    std::vector<SpV> sp;
    std::vector<Rml::String> desc;
};
struct BarV {  // a scroll bar's thumb, per cent of its track; size 0: none
    float at = 0, size = 0;
};
struct PadV {
    Rml::String glyph, words;
    float w = 0, h = 0;
};
struct Model {
    float base = 12, side = 32;  // the window's scale in pixels as 12 of its own (its sizes in rem); an icon's pixels
    Rml::String ground = "#00000000", title, hotkey, planWord, listWord, treeWord, notice, points, planned, drag;
    Rml::String applyWord, resetWord, needsHead, spHead, opensHead, sideHint;
    Rml::String over;  // the button the pointer is on, as the markup calls it
    bool tree = false, plan = false, pad = false, free = false, applyOn = false, about = false;
    std::vector<NamedV> tabs, choices;
    std::vector<SkillV> rows, nodes;
    std::vector<LinkV> links;
    float sheetX = 0, sheetY = 0;  // the tree's sheet, moved in its view
    FactsV facts;
    BarV up, level;
    std::vector<PadV> padItems;
};
struct Sources {  // the pictures as RmlUi's sources
    std::function<std::string(const panel::Picture*)> icon;
    std::function<std::string(int button, float h, float& w)> badge;  // the controller's button `h` high, its width
};

const char* rml();
void bind(Rml::DataModelConstructor& c, Model& m);
void fill(Model& m, const skillwin::Layout& L, const skillwin::Data& d, const skillwin::Show& sh,
          const skillwin::Texts& t, const Sources& from);
bool refit(Rml::ElementDocument* doc, skillwin::Layout& L);

}  // namespace uagfx::uikit::skills
