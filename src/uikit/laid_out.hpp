#pragma once
#include <RmlUi/Core.h>

namespace uagfx::uikit {

// 3.0.27-beta.81 (F195: «Please wait» stood 64 px too high for one picture at every change of map, a Kafra's menu lay
// over her words for one): a part places its window by the window's own size, and RmlUi knew that size only at the end
// of the frame that showed it - the frame's own place was a guess. RmlUi lays a document out as it is shown, but with
// the words of the frame before: here its model's changed values reach the elements first.
void showLaid(Rml::ElementDocument& doc, Rml::DataModelHandle model);  // shown, laid out with the words it has now
void layAgain(Rml::ElementDocument& doc, Rml::DataModelHandle model);  // shown already, its words changed

}  // namespace uagfx::uikit
