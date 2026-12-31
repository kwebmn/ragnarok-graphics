#pragma once
#include <functional>
#include <vector>

#include "core/live_picture.hpp"
#include "core/minimap_proto.hpp"
#include "core/uaui_mesh.hpp"

// 3.0.29-beta.45 (the code audit's task 7): the maps drawn by the card. The square used to be painted pixel by pixel -
// its map copied out, its marks, the way, the camera's fan - and sent whole at every step and every turn of the camera,
// 0.8-2.0 ms of the game's thread each at 4K. Now it is triangles over one picture that stays: the map's pixels round
// the view, a step painting only the strips that came into sight, and beside them the marks' signs, each painted once.
// The minimap's square, the big map and the reference's map the same way (uikit/map_square shows them)
namespace uagfx::minimap {

struct Mesh {  // in the square's pixels: the colours premultiplied, uv in the sheet
    std::vector<uaui::Point> points;
    std::vector<int> indices;
    void clear() { points.clear(), indices.clear(); }
};

// The picture the triangles are drawn from
class Sheet {
public:
    // The map's w x h pixels from (x, y) on, whole ones from its north-west corner at `cellPx` to a cell: those that
    // were there already stay where they are - the square goes round itself -, the others are made. `whole`: all of
    // them made, no joint in the square (it is not shown pixel to pixel: its two sides would mix at a joint)
    void view(const Scene& sc, float cellPx, int x, int y, int w, int h, bool whole = false);
    // Where the square's pixels lie in the sheet: from one up to four boxes of it, each moved by so much
    struct Part {
        float x0, y0, x1, y1, du, dv;
    };
    std::vector<Part> parts() const;

    // A sign's place in the sheet and its middle within it
    struct Sign {
        int x = 0, y = 0, w = 0, h = 0;
        float cx = 0, cy = 0;
    };
    struct Key {  // what it looks like
        int kind = 0;
        uint32_t rgb = 0, face = 0;  // its colour, its picture's sum
        float r = 0, s = 0, corner = 0;
        bool operator==(const Key& o) const {
            return kind == o.kind && rgb == o.rgb && face == o.face && r == o.r && s == o.s && corner == o.corner;
        }
    };
    // The sign of this look, painted when there is none yet; false: no room for it (room() then, and all again)
    bool sign(const Key& key, int w, int h, float cx, float cy, const std::function<void(panel::Picture&)>& paint,
              Sign& out);
    // A drawing begins: the signs used from now on are its, about `high` pixels of them in rows
    void begin(int high) { ++round_, wanted_ = std::max(16, high); }
    void room();  // the signs of another zoom or map let go, else more room for them - the map's pixels stay

    float u(float x) const { return x / float(picture_.width); }
    float v(float y) const { return y / float(picture_.height); }
    uaui::Point white(float x, float y, uint32_t argb) const;  // a corner of a plain colour
    const LivePicture& picture() const { return picture_; }
    LivePicture& picture() { return picture_; }
    int wholes() const { return wholes_; }  // how many times the whole square was made (the log, the tests)

private:
    void lay(int w, int h);
    void clearSigns();
    void make(const Scene& sc, int x, int y, int w, int h);

    LivePicture picture_;
    int w_ = 0, h_ = 0, signsH_ = 0, wanted_ = 64;
    struct Of {  // what the map's pixels are of
        uint64_t serial = 0;
        float cellPx = 0;
        int mapW = 0, mapH = 0;
        uint32_t ground = 0;
        bool operator==(const Of& o) const {
            return serial == o.serial && cellPx == o.cellPx && mapW == o.mapW && mapH == o.mapH && ground == o.ground;
        }
    } of_;
    int x_ = 0, y_ = 0;              // the view's corner
    int atX_ = 0, atY_ = 0;          // the map's pixel at the sheet's corner
    bool made_ = false;
    int wholes_ = 0;
    struct Kept {
        Key key;
        Sign sign;
        unsigned round = 0;
    };
    std::vector<Kept> signs_;
    unsigned round_ = 0;
    int shelfX_ = 0, shelfY_ = 0, shelfH_ = 0;
};

struct Drawn {
    bool stretched = false;  // given: shown at another size than its pixels' (Sheet::view's `whole`)
    Sheet sheet;
    Mesh still, turning;  // the map, its marks, the way; over them the camera's fan, the arrow, the labels' grounds
    int w = 0, h = 0;     // the square
    float corner = 0;     // its corners' radius
    bool player = false;  // the player in it, where and how big
    float px = 0, py = 0, size = 0;
    std::vector<panel::Box> labels;  // the words' grounds, over all of it
    float labelCorner = 0;
    unsigned made = 0, turned = 0;   // how many times each mesh was made: what shows them takes a new one alone
};

// A mark's letter painted into its sign by the window's font (the Kafras' «K» where there is no face); none: left out
using Letters = std::function<void(panel::Picture&, const Words&)>;

void drawSquare(Drawn& d, const Layout& L, const Scene& sc, const Letters& letters = {});  // the minimap's
void drawBig(Drawn& d, const Big& b, const Scene& sc);       // the big map's (the letters and the words its window's)
void drawView(Drawn& d, const MapView& m, const Scene& sc);  // the reference's, its monster zones with it
// The camera or the character turned and nothing else changed: `sc`'s look, head, fan alone
void turn(Drawn& d, const Scene& sc);

}  // namespace uagfx::minimap
