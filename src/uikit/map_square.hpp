#pragma once
#include <string>

namespace Rml {
class Element;
}
namespace uagfx::minimap {
struct Drawn;
}

namespace uagfx::uikit {

// 3.0.29-beta.45 (the code audit's task 7): a map's square (core/minimap_draw) in a document - <ua-map id="map"/>, its
// place the element's box. Two meshes over one picture (`source`, win/uaui::live): what lies still, and over it what
// turns with the camera; asked for in every frame, it takes the one made anew since. One element shows one `drawn`
void showMap(Rml::Element* map, const std::string& source, const minimap::Drawn& drawn);
void registerMap();  // <ua-map> known to the markup; once, after Rml::Initialise

}  // namespace uagfx::uikit
