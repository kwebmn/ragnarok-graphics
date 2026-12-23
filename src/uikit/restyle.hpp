#pragma once
#include <vector>

namespace Rml { class ElementDocument; }

namespace uagfx::uikit {

// 3.0.27-beta.57 (R-YEHSBF: the game still for 1.5-1.8 s when the winter's frost came on the windows and went): the
// documents' style sheets made again after a change of the theme - its text read and parsed once a group of windows,
// not once a document (ElementDocument::ReloadStyleSheet let the library's kept sheets go for each of some seventy)
void restyle(const std::vector<Rml::ElementDocument*>& docs);

}  // namespace uagfx::uikit
