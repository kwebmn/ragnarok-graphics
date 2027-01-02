#include "uikit/map_square.hpp"

#include <RmlUi/Core.h>

#include "core/minimap_draw.hpp"
#include "uikit/triangles.hpp"

namespace uagfx::uikit {
namespace {

class ElementMap final : public Rml::Element {
public:
    explicit ElementMap(const Rml::String& tag) : Rml::Element(tag) {}

    void show(const std::string& source, const minimap::Drawn& drawn) {
        if (source != source_) {
            source_ = source;
            texture_ = {};
            MarkChanged();
        }
        take(still_, drawn.still, drawn.made);
        take(turning_, drawn.turning, drawn.turned);
    }

protected:
    void OnRender() override {
        Rml::RenderManager* rm = GetRenderManager();
        if (!rm || !still_.made) return;  // nothing given yet
        if (!texture_) texture_ = rm->LoadTexture(source_);
        const float opacity = GetComputedValues().opacity();
        const Rml::Vector2f at = GetAbsoluteOffset(Rml::BoxArea::Border).Round();  // its pixels on the screen's
        for (Layer* l : {&still_, &turning_}) {
            if (l->dirty || l->opacity != opacity) {
                l->dirty = false, l->opacity = opacity;
                geometryOf(l->geometry, *rm, l->mesh, opacity);
            }
            if (l->geometry) l->geometry.Render(at, texture_);
        }
    }

private:
    struct Layer {
        minimap::Mesh mesh;
        unsigned made = 0;  // which one of the drawing's
        Rml::Geometry geometry;
        bool dirty = false;
        float opacity = -1;
    };
    void take(Layer& l, const minimap::Mesh& mesh, unsigned made) {
        if (l.made == made) return;
        l.mesh = mesh;
        l.made = made;
        l.dirty = true;
        MarkChanged();
    }

    std::string source_;
    Rml::Texture texture_;
    Layer still_, turning_;
};
Rml::ElementInstancerGeneric<ElementMap> g_map;

}  // namespace

void showMap(Rml::Element* map, const std::string& source, const minimap::Drawn& drawn) {
    if (map && map->GetTagName() == "ua-map") static_cast<ElementMap*>(map)->show(source, drawn);
}

void registerMap() { Rml::Factory::RegisterElementInstancer("ua-map", &g_map); }

}  // namespace uagfx::uikit
