#pragma once
#include <functional>
#include <string>
#include <vector>

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include "core/party_setup.hpp"
#include "core/settings/strings.hpp"

namespace uagfx::uikit::partysetup {

// 3.0.29-beta.58 (the audit 31.12, task 16): the party's settings as a live document - a row's name over its two
// choices, the chosen one in gold; the line why some are not to be changed; OK and cancel
struct RowV {
    Rml::String name, first, second;
    int row = 0, value = 0;  // the game's row (core/party_setup kRows), its choice
    bool can = true, lit = false;  // to be changed; the controller's place
    bool operator==(const RowV& o) const {
        return name == o.name && first == o.first && second == o.second && row == o.row && value == o.value &&
               can == o.can && lit == o.lit;
    }
};
struct Model {
    Rml::String title, note, ok, cancel, okKey, cancelKey;
    std::vector<RowV> rows;
    bool operator==(const Model& o) const {
        return title == o.title && note == o.note && ok == o.ok && cancel == o.cancel && okKey == o.okKey &&
               cancelKey == o.cancelKey && rows == o.rows;
    }
};

const char* rml();  // its events: «party_choose» (a row, a choice), «party_ok», «party_cancel»
void bind(Rml::DataModelConstructor& c, Model& m);
// `say` a text in the interface's language; `ok`, `cancel`: what presses them besides the mouse ("" nothing)
Model modelOf(const uagfx::partysetup::Show& sh, const std::function<std::string(settings::Text)>& say,
              const std::string& ok, const std::string& cancel);

}  // namespace uagfx::uikit::partysetup
