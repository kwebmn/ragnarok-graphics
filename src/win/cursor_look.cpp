#include <climits>
#include "win/uaui.hpp"
#include "win/cursor_look.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "core/cursor_art.hpp"
#include "core/ui_style.hpp"
#include "core/window_panel.hpp"
#include "pad/win/runtime.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"
#include "win/picture_draw.hpp"
#include "win/view3d.hpp"

namespace uagfx::win::cursorlook {
namespace {

namespace ca = uagfx::cursorart;

// uaRO.exe's: the mode now (CModeMgr's), its cursor action (cursors.act's; FUN_004f5a50 sets it)
constexpr uint32_t kModeNow = 0x74B57C, kCursorAction = 0x38;
constexpr float kSize = 34;      // the shapes' 24-unit box at the interface's size 1: the arrow as tall as the game's
constexpr int kLookBack = 24;    // the cursor's faces among the frame's last draws
constexpr float kMostSide = 96;  // a face of it no bigger
constexpr float kNear = 110;     // nor farther off its point (cursors.act's gem falls from 80 over it)

struct Slot {
    ca::Art art;
    uint32_t texture = 0;
    int texW = 0, texH = 0;
    bool upload = false;
    bool made = false;
};

// 3.0.24-beta.116 (the 3D combat concept): the 3D view's crosshair of a style and a state, made at a size
struct Cross {
    ca::Art art;
    int px = 0;  // the size it was made at
};

struct State {
    Cross cross[2][3];  // 3.0.24-beta.116: [style][state]
    CursorLook look = CursorLook::Game;
    float k = 0, size = 0;
    // 3.0.18-beta.69 (the big six, B): drawn by uaUI (its cursor layer, the last of all)
    uaui::Doc doc;
    bool docShown = false;
    Rml::String src, srcPrev;
    float w = 0, h = 0;
    Slot slots[int(ca::Shape::kCount)];
    int told = 0;
    bool now = true;  // 3.0.28-beta.23: [interface] cursor_now
    int placedX = 0, placedY = 0;
    float hotX = 0, hotY = 0;
    // the log's minute: the frames drawn nearer the mouse, by how much, how old the game's reading was
    double since = 0, moved = 0, most = 0, age = 0;
    int frames = 0;
};

State& state() {
    static State s;
    return s;
}

// The game's cursor's faces near its point (x, y): small interface faces all of its colour, the last ones first
std::vector<size_t> cursorFaces(const FrameRecord& r, float x, float y, int lookBack = kLookBack) {
    std::vector<size_t> out;
    int seen = 0;
    for (size_t c = r.commands().size(); c-- > 0 && seen < lookBack;) {
        if (r.commands()[c].type != Cmd::Draw) continue;
        ++seen;
        const DrawCmd& d = r.draws()[r.commands()[c].index];
        const uint32_t stride = FrameRecord::stride(d.fvf);
        if (!stride || d.vertexCount < 3 || d.vertexCount > 6 || d.state >= r.states().size() ||
            !r.states()[d.state].ui || d.vertexOffset + size_t(d.vertexCount) * stride > r.vertexBytes().size())
            continue;
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        bool coloured = true;
        for (uint32_t v = 0; v < d.vertexCount && coloured; ++v) {
            const uint8_t* at = r.vertexBytes().data() + d.vertexOffset + size_t(v) * stride;
            float p[2];
            uint32_t colour = 0;
            std::memcpy(p, at, sizeof p);
            std::memcpy(&colour, at + 16, 4);  // FVF_TL1 and TL2: x y z rhw, then the diffuse colour
            coloured = colour == panel::kCursorColour;
            x0 = std::min(x0, p[0]), y0 = std::min(y0, p[1]), x1 = std::max(x1, p[0]), y1 = std::max(y1, p[1]);
        }
        if (coloured && x1 - x0 <= kMostSide && y1 - y0 <= kMostSide && x >= x0 - kNear && x <= x1 + kNear &&
            y >= y0 - kNear && y <= y1 + kNear)
            out.push_back(c);
    }
    return out;  // the last first: dropped from the end
}

}  // namespace

// 3.0.19-beta.6 (win/view3d): the 3D view's mouse turning it - a crosshair at the game's cursor (held at the middle),
// the interface's light one when the game's own is chosen
static CursorLook lookNow(CursorLook look) {
    return view3dwin::looking() && look == CursorLook::Game ? CursorLook::Light : look;
}

// 3.0.19-beta.10: the crosshair by the game's own action at it - red over a monster, an NPC's talk, a warp...
static ca::Shape shapeNow(int action) {
    return view3dwin::looking() ? ca::lookShapeOf(action) : ca::shapeOf(action);
}

// 3.0.28-beta.23: the log's line, once a minute in which the mouse moved
static void noteMoved(State& s, float x, float y, double ms) {
    const double at = double(GetTickCount64()) / 1000.0, by = std::hypot(double(x), double(y));
    if (s.since == 0) s.since = at;
    if (by > 0) ++s.frames, s.moved += by, s.most = std::max(s.most, by), s.age += ms;
    if (at - s.since < 60.0) return;
    if (s.frames)
        LOG_INFO("cursor: %s, %d frames with the mouse on its way: drawn %.1f pixels nearer it (at most %.0f), the "
                 "game's own reading %.1f ms old", cursorLookToken(s.look), s.frames, s.moved / s.frames, s.most,
                 s.age / s.frames);
    s.since = at, s.moved = s.most = s.age = 0, s.frames = 0;
}

void frame(CursorLook look, double k, bool now) {
    State& s = state();
    s.now = now;
    look = lookNow(look);
    const float size = float(std::lround(kSize * uistyle::partScale(k)));
    if (look != s.look || size != s.size) {
        if (look != s.look) LOG_INFO("cursor: [interface] cursor = %s", cursorLookToken(look));
        s.look = look;
        s.size = size;
        for (Slot& slot : s.slots) slot.made = false;  // made again at their next showing
    }
    s.k = float(k);
    s.docShown = false;
    if (s.look == CursorLook::Game || !uaui::readyAnywhere() || s.size <= 0) {
        s.doc.show(false);
        return;
    }
    int cx = 0, cy = 0;
    if (!readGameCursor(cx, cy)) {
        s.doc.show(false);
        return;
    }
    // 3.0.24-beta.115 (the 3D combat concept): the crosshair stays in the middle while the game's cursor point goes
    // onto the aimed monster (win/view3d's catch zone) - drawn there, the game's own cursor's faces still dropped
    view3dwin::crosshairPoint(cx, cy);
    const uint32_t mode = read32(kModeNow);
    const ca::Shape shape = shapeNow(mode ? int(read32(mode + kCursorAction)) : 0);
    // 3.0.24-beta.116 (the 3D combat concept, the owner: «прицел ... стилизовать под игру», «уголки или кольцо»);
    // 3.0.24-beta.119 («огромный и корявый»): while the mouse turns the 3D view, the crosshair drawn smooth as the
    // interface's cursors, as big as they are ([view3d] crosshair, its state by the aimed and the locked one)
    const ca::Art* art = nullptr;
    int key = 0;
    if (view3dwin::looking()) {
        const CrosshairStyle style = view3dwin::crosshairStyle();
        const int hold = std::clamp(view3dwin::crosshairHold(), 0, 2);
        const int size = int(s.size);
        Cross& c = s.cross[style == CrosshairStyle::Ring ? 1 : 0][hold];
        if (c.px != size) {
            c.art = ca::crosshair(style, ca::Hold(hold), float(size));
            c.px = size;
        }
        art = &c.art;
        key = 700000 + (style == CrosshairStyle::Ring ? 100000 : 0) + hold * 10000 + size;
    } else {
        Slot& slot = s.slots[int(shape)];
        if (!slot.made) {
            slot.art = ca::make(shape, s.look, s.size);
            slot.made = slot.upload = true;
        }
        art = &slot.art;
        key = int(shape) * 1000 + int(s.size);
    }
    if (art->picture.width <= 0) return;
    if (!s.doc.made()) {
        s.doc.passive = true;
        s.doc.cursor = true;
        s.doc.anywhere = true;
        s.doc.make("cursor", R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body style="position: absolute;" data-style-width="w + 'px'" data-style-height="h + 'px'">
<img data-attr-src="src" style="position: absolute; left: 0; top: 0;" data-style-width="w + 'px'"
 data-style-height="h + 'px'"/></body></rml>)RML",
                   [&](Rml::DataModelConstructor& m) {
                       m.Bind("src", &s.src);
                       m.Bind("w", &s.w);
                       m.Bind("h", &s.h);
                   });
    }
    if (!s.doc.made()) return;
    const Rml::String src = uaui::picture(&art->picture, key, s.srcPrev);
    const float w = float(art->picture.width), h = float(art->picture.height);
    if (src != s.src || w != s.w || h != s.h) s.src = src, s.w = w, s.h = h, s.doc.dirtyAll();
    s.hotX = float(art->hotX), s.hotY = float(art->hotY);
    s.placedX = int(std::lround(float(cx) * s.k - s.hotX));
    s.placedY = int(std::lround(float(cy) * s.k - s.hotY));
    s.doc.place(s.placedX, s.placedY);
    s.doc.show(true);
    s.docShown = true;
}

void draw(FrameRecord& record, gpu::Renderer& renderer) {
    State& s = state();
    int cx = 0, cy = 0;
    int dx = 0, dy = 0;  // 3.0.28-beta.23: the mouse's way since the game read it
    double age = 0;
    const bool fresh = s.now && uapad::runtime::pointerSince(dx, dy, age);
    // 3.0.22-beta.45 (R-BWBAPV «в меню мышка под диалогом»: «Вибір персонажа», uaUI's window drawn after the game's
    // frame): the game's own cursor moved over all of ours
    if (s.look == CursorLook::Game) {
        if (!record.cursorAside() && readGameCursor(cx, cy)) {
            const std::vector<size_t> own = cursorFaces(record, float(cx), float(cy), INT_MAX);
            if (fresh && !own.empty()) {
                for (const size_t c : own) record.moveDraw(c, float(dx), float(dy));
                noteMoved(s, float(dx), float(dy), age);
            }
            record.moveToEnd(own);
        }
        return;
    }
    if (s.k <= 0 || s.size <= 0) return;
    if (!readGameCursor(cx, cy)) return;
    const std::vector<size_t> faces = cursorFaces(record, float(cx), float(cy));
    if (faces.empty()) return;  // the game drew none: none of ours either
    for (const size_t c : faces) record.dropCommand(c);
    if (s.docShown) {  // 3.0.18-beta.69: uaUI's cursor layer in their place
        float mx = 0, my = 0;
        if (s.now && !view3dwin::looking()) {  // .24: known or not where the mouse is, the game's place of this frame
            mx = float(std::lround(float(cx + dx) * s.k - s.hotX) - s.placedX);
            my = float(std::lround(float(cy + dy) * s.k - s.hotY) - s.placedY);
            if (fresh) noteMoved(s, mx, my, age);
        }
        uaui::draw(record, renderer, uaui::Layer::Cursor, mx, my);
        return;
    }
    const uint32_t mode = read32(kModeNow);
    const int action = mode ? int(read32(mode + kCursorAction)) : 0;
    const ca::Shape shape = shapeNow(action);
    Slot& slot = s.slots[int(shape)];
    if (!slot.made) {
        slot.art = ca::make(shape, s.look, s.size);
        slot.made = slot.upload = true;
    }
    if (slot.art.picture.width <= 0) return;
    drawPart(record, renderer, slot.art.picture, slot.texture, slot.texW, slot.texH, slot.upload,
             int(std::lround(float(cx) * s.k - slot.art.hotX)), int(std::lround(float(cy) * s.k - slot.art.hotY)),
             s.k);
    if (s.told < 3) {
        ++s.told;
        LOG_INFO("cursor: the game's cursor (%zu face(s), its action %d) drawn as the interface's %s", faces.size(),
                 action, cursorLookToken(s.look));
    }
}

}  // namespace uagfx::win::cursorlook
