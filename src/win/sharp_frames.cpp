#include "win/sharp_frames.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <unordered_map>

#include "core/d3d7.hpp"
#include "core/hash64.hpp"
#include "core/number_styles.hpp"
#include "core/sharp_frames.hpp"
#include "core/sprite_exe.hpp"
#include "win/context.hpp"
#include "win/gpu/renderer.hpp"
#include "win/log.hpp"

namespace uagfx::win::sharpframes {
namespace {

namespace sf = ::uagfx::sharpframes;
namespace ns = ::uagfx::numberstyle;

constexpr size_t kMostPictures = 256;  // the three files hold 22 frames; a bound against the unforeseen

struct Entry {
    int w = 0, h = 0;
    // the frame as the game wrote it - kept (3.0.25-beta.25): the edged copy is made at its first draw in that look,
    // which may come long after the sharp one (22 frames of 13 x 13 at most: nothing to save)
    std::vector<uint32_t> argb;
    ns::Frame kind = ns::Frame::Other;  // 3.0.25-beta.25: a digit, a critical hit's star, the rest
    uint32_t texture = 0;
    int levels = 0, copyW = 0, copyH = 0;  // 3.0.18-beta.185: the copy's size (16 or 4 times the frame's)
    bool failed = false;  // no copy or no texture: drawn as the game's
    // 3.0.25-beta.25: [display] number_style - a digit's copy with a dark edge round it, `pad` texels each side
    uint32_t edged = 0;
    int edgedLevels = 0, edgedW = 0, edgedH = 0, pad = 0;
    bool edgedFailed = false;
};

// The game's thread alone: it writes its sprites and draws them itself (sprite_hook.hpp)
std::unordered_map<uint64_t, Entry, Hash64> g_entries;
unsigned g_noted = 0, g_drawn = 0, g_missed = 0;  // since the last stats line
bool g_toldNote = false, g_toldDraw = false, g_toldMiss = false;
// 3.0.25-beta.25: the styled digits - the critical hits' stars of late, the counts, the proof lines
ns::Stars g_stars;
unsigned g_styled = 0, g_crits = 0;
bool g_toldStyled = false, g_toldCrit = false;
uint32_t g_coloursSeen[8] = {};  // the first distinct colours the game gave the digits (RGB), told once each
size_t g_coloursTold = 0;

// A copy's texture on the card, its levels sent; 0 when the card gives none
uint32_t upload(Context& c, const sf::Copy& copy, const char* what) {
    const uint32_t texture = c.renderer->createTexture(copy.width, copy.height, int(copy.levels.size()));
    if (!texture) {
        LOG_INFO("sharp numbers: no texture for a %dx%d %s - that frame drawn as the game's", copy.width, copy.height,
                 what);
        return 0;
    }
    int lw = copy.width, lh = copy.height;
    for (size_t level = 0; level < copy.levels.size(); ++level) {
        // level 0 tells the renderer it is a sprite's frame, as the game's cell did (its light, no leaves' sway)
        std::vector<SpriteCell> slots;
        if (level == 0) slots.push_back(SpriteCell{Rect{0, 0, lw, lh}, uint8_t(sprite_exe::Source::Effect)});
        c.record.uploadOwn(texture, uint32_t(level), Rect{0, 0, lw, lh}, copy.levels[level].data(), slots);
        lw = std::max(1, lw / 2);
        lh = std::max(1, lh / 2);
    }
    return texture;
}

// The copy made and sent to the card (once): false when it cannot be
bool send(Context& c, Entry& e) {
    const sf::Copy copy = sf::makeCopy(e.argb.data(), e.w, e.h);
    if (copy.levels.empty()) return false;
    e.texture = upload(c, copy, "copy");
    if (!e.texture) return false;
    e.levels = int(copy.levels.size());
    e.copyW = copy.width, e.copyH = copy.height;
    return true;
}

// 3.0.25-beta.25: a digit's edged copy made and sent (once): false when it cannot be
bool sendEdged(Context& c, Entry& e) {
    int pad = 0;
    const sf::Copy copy = ns::edgedCopy(e.argb.data(), e.w, e.h, pad);
    if (copy.levels.empty() || pad <= 0 || copy.width <= 2 * pad || copy.height <= 2 * pad) return false;
    e.edged = upload(c, copy, "edged copy");
    if (!e.edged) return false;
    e.edgedLevels = int(copy.levels.size());
    e.edgedW = copy.width, e.edgedH = copy.height, e.pad = pad;
    return true;
}

// 3.0.25-beta.25: a styled digit's quad (its coordinates already in its copy) - grown by the edge's room about its
// centre, then for gold: a critical hit's larger about its star, painted by whose number it is
void style(Entry& e, NumberStyle look, uint8_t* v, uint32_t count, uint32_t stride, uint64_t now) {
    ns::grow(v, count, stride, float(e.edgedW) / float(e.edgedW - 2 * e.pad),
             float(e.edgedH) / float(e.edgedH - 2 * e.pad));
    if (look != NumberStyle::Gold) return;
    const ns::Box b = ns::boxOf(v, count, stride);
    ns::Box star;
    const bool crit = g_stars.find((b.x0 + b.x1) * 0.5f, (b.y0 + b.y1) * 0.5f, now, star);
    if (crit) {
        ns::scaleAbout(v, count, stride, (star.x0 + star.x1) * 0.5f, (star.y0 + star.y1) * 0.5f, ns::kCritScale);
        ++g_crits;
        if (!g_toldCrit) {  // the proof: where the star was and where its digit
            g_toldCrit = true;
            LOG_INFO("number style: the first critical hit's digit - its star %.0f,%.0f-%.0f,%.0f, the digit at "
                     "%.0f,%.0f, %.1f times larger about the star",
                     star.x0, star.y0, star.x1, star.y1, (b.x0 + b.x1) * 0.5f, (b.y0 + b.y1) * 0.5f,
                     double(ns::kCritScale));
        }
    }
    uint32_t diffuse = 0;
    std::memcpy(&diffuse, v + 16, sizeof diffuse);
    const ns::Kind kind = ns::kindOf(diffuse);
    const uint32_t rgb = diffuse & 0x00FFFFFFu;
    if (g_coloursTold < std::size(g_coloursSeen) &&
        std::find(g_coloursSeen, g_coloursSeen + g_coloursTold, rgb) == g_coloursSeen + g_coloursTold) {
        g_coloursSeen[g_coloursTold++] = rgb;  // the proof: which colours the game gives its numbers, and our kind
        static const char* const kKinds[] = {"the character's hit", "a hit it took", "a heal", "other"};
        LOG_INFO("number style: the game draws digits in %06X - %s%s", unsigned(rgb), kKinds[int(kind)],
                 kind == ns::Kind::Other ? " (kept)" : "");
    }
    ns::Pair p;
    if (ns::goldOf(kind, crit, p)) ns::paint(v, count, stride, p);
}

}  // namespace

uint64_t note(const uint32_t* argb, int w, int h) {
    if (!argb || w <= 0 || h <= 0 || w > sf::kMostSide || h > sf::kMostSide) return 0;
    const uint64_t key = sf::keyOf(argb, w, h);
    ++g_noted;
    if (g_entries.count(key)) return key;
    if (g_entries.size() >= kMostPictures) return 0;
    Entry& e = g_entries[key];
    e.w = w;
    e.h = h;
    e.kind = ns::frameOf(w, h);
    e.argb.assign(argb, argb + size_t(w) * size_t(h));
    if (!g_toldNote) {
        g_toldNote = true;
        LOG_INFO("sharp numbers: the first number's frame the game wrote into its sprite cache - %dx%d", w, h);
    }
    return key;
}

bool swap(const sprite_cells::Cell& cell, int texW, int texH, DrawCmd& cmd, DrawSetup& setup, const void*& vertices,
          uint32_t count, uint32_t fvf, std::vector<uint8_t>& scratch) {
    Context& c = Context::get();
    const NumberStyle look = c.config.numberStyle;  // 3.0.25-beta.25
    if (!cell.sharp || (!c.config.crispNumbers && look == NumberStyle::Game) || !c.enhanced() || !c.renderer ||
        !vertices || !count)
        return false;
    if ((fvf != d3d7::FVF_TL1 && fvf != d3d7::FVF_TL2) || setup.stage[0].texCoord != 0) return false;
    const auto it = g_entries.find(cell.sharp);
    if (it == g_entries.end()) return false;
    Entry& e = it->second;
    const uint32_t stride = uint32_t(FrameRecord::stride(fvf));
    const auto* bytes = static_cast<const uint8_t*>(vertices);
    const uint64_t now = GetTickCount64();
    // 3.0.25-beta.25: a critical hit's star noted for the gold look, however it is drawn (its digits come next)
    if (e.kind == ns::Frame::Star && look == NumberStyle::Gold) g_stars.add(ns::boxOf(bytes, count, stride), now);
    bool styled = look != NumberStyle::Game && e.kind == ns::Frame::Digit && !e.edgedFailed;
    if (!styled && (!c.config.crispNumbers || e.failed)) return false;
    const Rect frame{cell.rect.left, cell.rect.top, cell.rect.left + cell.frameW, cell.rect.top + cell.frameH};
    scratch.assign(bytes, bytes + size_t(count) * stride);
    if (!sf::remap(scratch.data(), count, stride, texW, texH, frame)) {
        ++g_missed;
        if (!g_toldMiss)
            LOG_INFO("sharp numbers: a draw at a number's cell reaches past its %dx%d frame - drawn as the game's",
                     int(cell.frameW), int(cell.frameH));
        g_toldMiss = true;
        return false;
    }
    if (styled && !e.edged && !sendEdged(c, e)) {
        e.edgedFailed = true;
        styled = false;
        LOG_INFO("number style: no edged copy of a %dx%d digit - drawn sharp or as the game's", e.w, e.h);
        if (!c.config.crispNumbers || e.failed) return false;
    }
    if (styled) {
        style(e, look, scratch.data(), count, stride, now);
        cmd.texture[0] = e.edged;
        ++g_styled;
        if (!g_toldStyled) {
            g_toldStyled = true;
            LOG_INFO("number style: the first digit drawn %s - its %dx%d frame from a %dx%d edged copy in %d levels",
                     look == NumberStyle::Gold ? "gold" : "outlined", e.w, e.h, e.edgedW, e.edgedH, e.edgedLevels);
        }
    } else {
        if (!e.texture && !send(c, e)) {
            e.failed = true;
            return false;
        }
        cmd.texture[0] = e.texture;
    }
    cmd.sharpCopy = true;
    StageSetup& st = setup.stage[0];  // smooth through the copy's levels, its edges not wrapped round
    st.magFilter = d3d7::TFG_LINEAR;
    st.minFilter = d3d7::TFN_LINEAR;
    st.mipFilter = d3d7::TFP_LINEAR;
    st.addressU = st.addressV = d3d7::TADDRESS_CLAMP;
    vertices = scratch.data();
    ++g_drawn;
    if (!g_toldDraw) {  // the proof: the game's quad, how large it shows, and in what part of the frame
        g_toldDraw = true;
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (uint32_t i = 0; i < count; ++i) {
            float xy[2];
            std::memcpy(xy, scratch.data() + size_t(i) * stride, sizeof xy);
            x0 = std::min(x0, xy[0]), x1 = std::max(x1, xy[0]), y0 = std::min(y0, xy[1]), y1 = std::max(y1, xy[1]);
        }
        LOG_INFO("sharp numbers: the first drawn from its copy - the game's %dx%d frame, its copy %dx%d in %d "
                 "levels, the quad %.0fx%.0f of the game's pixels (%s)",
                 e.w, e.h, e.copyW, e.copyH, e.levels, x1 - x0, y1 - y0,
                 setup.ui ? "with the interface" : "with the world");
    }
    return true;
}

std::string stats() {
    if (g_entries.empty()) return "";
    char line[160];
    std::snprintf(line, sizeof line, "; sharp numbers: %u pictures, %u draws from their copies, %u frames written",
                  unsigned(g_entries.size()), g_drawn, g_noted);
    std::string s = line;
    if (g_missed) {
        std::snprintf(line, sizeof line, ", %u past a frame", g_missed);
        s += line;
    }
    if (g_styled) {  // 3.0.25-beta.25
        std::snprintf(line, sizeof line, ", %u digits styled (%u of critical hits)", g_styled, g_crits);
        s += line;
    }
    g_noted = g_drawn = g_missed = g_styled = g_crits = 0;
    return s;
}

}  // namespace uagfx::win::sharpframes
