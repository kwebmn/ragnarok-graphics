#pragma once
#include <functional>
#include <set>
#include <string>
#include <vector>

#include <RmlUi/Core.h>

#include "core/ui_theme.hpp"

// 3.0.18-beta.94: RmlUi on the host for the live windows' tests - a stand-in font (each letter 0.55 of its size wide,
// bold 0.6; lines 1.2), no drawing, the built-in theme (core/ui_theme_css) at «uaui:theme.rcss». One context of the
// target's size; a document made from markup with its model bound as win/uaui's Doc does (its name on the body).
namespace rmlhost {

Rml::Context* context(int w = 1920, int h = 1080);
// Loaded and shown at (x, y); its layout done. Null (and the log's error in `error`) when RmlUi refused it
Rml::ElementDocument* load(const std::string& rml, const std::function<void(Rml::DataModelConstructor&)>& bind,
                           float x = 0, float y = 0, std::string* error = nullptr);
void update();  // the models' changes into the layout (every model dirtied whole)
// 3.0.21-beta.8 (R-SPPSF3: «Налаштування» open - the card's fan loud): a frame as the game's - Update and Render,
// no model dirtied - and what it cost: geometries compiled, words made into letters, and geometries drawn at
// another place or cut than the frame before (what win/uaui meshes anew)
struct Work {
    int compiled = 0, words = 0, moved = 0, drawn = 0;
    int measured = 0;  // 3.0.21-beta.9: words measured - a layout of the document measures them again
};
Work frame();
// 3.0.29-beta.45: a window in which nothing changed keeps its picture in the game (core/uaui_pictures) - here each is
// drawn in every frame and one claimed still must come out as it was, else the test fails. How many were compared so
// since the start; the ones that came out another since the last call (`meant`: from now on not a failure)
int stillPictures();
int unseenChanges(bool meant = false);
// 3.0.27-beta.57: what the last frame() drew in plain boxes, in their order - four vertices of one colour each, where
// they came on the target; the colour as drawn, premultiplied, #rrggbbaa
struct Quad {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    unsigned rgba = 0, foot = 0;  // its first corner's colour, its lowest one's
    bool operator==(const Quad& o) const {
        return x0 == o.x0 && y0 == o.y0 && x1 == o.x1 && y1 == o.y1 && rgba == o.rgba;
    }
};
const std::vector<Quad>& quads();
// 3.0.27-beta.84: the words drawn anew since the last call, as they were given to the font (one cut by its box: with
// its «…», after itself whole)
std::vector<std::string> takeWords();
// 3.0.21-beta.14: the textures' loads asked by RmlUi, by source; the sources whose loads fail (none by default)
void failTextures(const std::set<std::string>& sources);
int textureLoads(const std::string& source);
// 3.0.27-beta.66 (the reference's labels, empty ovals on every page): closing a document fails the test when a word of
// it on the screen lies bare in a flex box - RmlUi lays such a word at no width, it is not drawn (`bare`: meant so)
void close(Rml::ElementDocument* doc, bool bare = false);
std::string bareWords(Rml::Element* root);  // those words, each «its box's classes: the word», a line each
// 3.0.29-beta.56: the interface's own face (tests/plex_face) in the stand-in's place for the documents loaded after
// it - whether words have room; false: the stand-in's even letters again
void plex(bool on);
// 3.0.24-beta.33 (R-8BCJAH «белый интерфейс не читабелен»): the built-in theme served through a theme (core/ui_theme
// themedCss) for the documents loaded after it; nullptr: as built (dark)
void theme(const uagfx::uitheme::Theme* t);
int themeReads();  // 3.0.27-beta.57: how often the library asked for the theme's text
const std::string& log();  // RmlUi's warnings and errors since the start

}  // namespace rmlhost
