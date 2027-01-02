#pragma once
#include <string>

#include "core/uaui_mesh.hpp"

namespace Rml {
class Element;
class Geometry;
class RenderManager;
}  // namespace Rml

namespace uagfx::uikit {

// 3.0.29-beta.76: triangles a part makes anew each frame (core/uaui_mesh), in a document - <ua-mesh id="stars"/>, from
// the element's corner on, its box no bound to them. `source`: the picture their uv are in (win/uaui::live), empty for
// colours alone. `mesh` is taken and another's emptied room given back; the same as before costs nothing
void showTriangles(Rml::Element* element, const std::string& source, uaui::Triangles& mesh);
void registerTriangles();  // <ua-mesh> known to the markup; once, after Rml::Initialise

// ... as the library's geometry, its element's opacity in the colours (<ua-map> the same way)
void geometryOf(Rml::Geometry& to, Rml::RenderManager& rm, const uaui::Triangles& mesh, float opacity);

}  // namespace uagfx::uikit
