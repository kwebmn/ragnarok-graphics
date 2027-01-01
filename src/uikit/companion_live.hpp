#pragma once
#include <string>
#include <vector>

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include "core/companion_card.hpp"
#include "uikit/window_bits.hpp"

namespace Rml {
class ElementDocument;
}

namespace uagfx::uikit::companion {

// 3.0.18-beta.98: the homunculus' and the mercenary's windows laid out by RmlUi, one markup for the two - the name and
// the level, the bars (HP, SP; a homunculus' experience and fullness), the facts (its closeness; a mercenary's
// contract, loyalty, summons, kills), the eight stats two a line, a homunculus' «Нагодувати», the skills (a name,
// ‹ its use level ›, a homunculus' «+»), «Видалити» / «Звільнити» - the controller's buttons in that one's place while
// it drives the window
struct GaugeV {
    Rml::String label, value, cls;
    float fill = 0;  // %
};
struct FactV {
    Rml::String label, value, cls;
};
struct StatV {
    Rml::String name, value;
};
struct SkillV {
    Rml::String name, level, over;  // over: which small part of its is pointed at
    bool hot = false, lit = false;  // pointed at; the controller's place
    bool steps = false, rises = false, below = false;
};
struct Model {
    float base = 12;  // the window's scale in pixels as 12 of its own: its sizes are in rem
    Rml::String ground = "#00000000", title, name, level, feed, skillsHead, remove, over;
    bool feedLit = false, raise = false, pad = false;
    std::vector<GaugeV> bars;
    std::vector<FactV> facts;
    std::vector<StatV> stats;
    std::vector<SkillV> skills;
    std::vector<ButtonV> buttons;
};

const char* rml();
void bind(Rml::DataModelConstructor& c, Model& m);
void fill(Model& m, const uagfx::companion::Info& i, const uagfx::companion::Show& sh,
          const uagfx::companion::Texts& t, float scale, const Sources& from);
bool refit(Rml::ElementDocument* doc, uagfx::companion::Layout& L);

}  // namespace uagfx::uikit::companion
