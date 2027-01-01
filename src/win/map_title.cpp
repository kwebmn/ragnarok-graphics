#include "win/map_title.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "core/map_title.hpp"
#include "core/reference_index.hpp"
#include "core/ui_style.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/hud_edit.hpp"
#include "win/log.hpp"
#include "win/map_names.hpp"
#include "win/picture_draw.hpp"
#include "win/real_ddraw.hpp"
#include "win/reference_load.hpp"
#include "win/ui_font.hpp"
#include "win/ui_sheet.hpp"

namespace uagfx::win::maptitlewin {
namespace {

// A letter as GDI fills its outline: 65 steps of coverage, where it stands from the pen and the base line
struct Ink {
    int w = 0, h = 0, left = 0, up = 0;
    float advance = 0;
    std::vector<uint8_t> cover;
};

// A face at a size, for as long as its letters are asked for
class Pen {
public:
    Pen(const wchar_t* face, int weight, int px) : dc_(CreateCompatibleDC(nullptr)) {
        font_ = CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                            CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
        if (dc_ && font_) was_ = SelectObject(dc_, font_);
    }
    ~Pen() {
        if (was_) SelectObject(dc_, was_);
        if (font_) DeleteObject(font_);
        if (dc_) DeleteDC(dc_);
    }
    Pen(const Pen&) = delete;
    Pen& operator=(const Pen&) = delete;

    bool has(const std::wstring& text) const {
        std::vector<WORD> at(text.size());
        return !text.empty() && GetGlyphIndicesW(dc_, text.c_str(), int(text.size()), at.data(),
                                                 GGI_MARK_NONEXISTING_GLYPHS) != GDI_ERROR &&
               std::find(at.begin(), at.end(), WORD(0xFFFF)) == at.end();
    }
    Ink ink(wchar_t letter) const {
        Ink out;
        MAT2 as{};
        as.eM11.value = as.eM22.value = 1;
        GLYPHMETRICS m{};
        const DWORD size = GetGlyphOutlineW(dc_, letter, GGO_GRAY8_BITMAP, &m, 0, nullptr, &as);
        out.advance = float(m.gmCellIncX);
        if (size == GDI_ERROR || size == 0) return out;  // a space
        std::vector<uint8_t> rows(size);
        if (GetGlyphOutlineW(dc_, letter, GGO_GRAY8_BITMAP, &m, size, rows.data(), &as) == GDI_ERROR) return out;
        const size_t pitch = (size_t(m.gmBlackBoxX) + 3) & ~size_t(3);
        if (pitch * m.gmBlackBoxY > rows.size()) return out;
        out.w = int(m.gmBlackBoxX), out.h = int(m.gmBlackBoxY);
        out.left = int(m.gmptGlyphOrigin.x), out.up = int(m.gmptGlyphOrigin.y);
        out.cover.resize(size_t(out.w) * size_t(out.h));
        for (int y = 0; y < out.h; ++y)
            for (int x = 0; x < out.w; ++x)
                out.cover[size_t(y) * size_t(out.w) + size_t(x)] =
                    uint8_t(std::min(64, int(rows[size_t(y) * pitch + size_t(x)])) * 255 / 64);
        return out;
    }

private:
    HDC dc_ = nullptr;
    HFONT font_ = nullptr;
    HGDIOBJ was_ = nullptr;
};

constexpr float kAhead = 0.25f;  // seconds a place's first pictures have before its name comes

struct State {
    bool told = false;
    MapTitleLook look = MapTitleLook::Off;
    maptitle::Watch watch;
    std::string waits;      // a place whose name waits for the reference to be read, since when
    ULONGLONG waitsFrom = 0;
    bool on = false;
    std::string map, caption;
    maptitle::Title title;
    std::wstring letters;   // the name in capitals
    uifont::Face face{L"", FW_NORMAL};
    std::vector<Ink> inks;  // each letter at the size it is drawn
    float inksPx = 0;
    maptitle::Sizes sizes;
    float t = 0;            // seconds it is there: its own clock, a slow frame no more than a short step of it
    ULONGLONG last = 0;
    uisheet::Sheet sheet;
    int gen = 0, namesTold = 0;
    bool still = false;
};

State& state() {
    static State s;
    return s;
}

// A name begins: its words, its letters' widths
void begin(State& s, const std::string& map, const refindex::Index* ix) {
    s.on = false;
    if (maptitle::room(map, ix)) return s.watch.passed(map);
    s.watch.named(map);
    s.title = maptitle::of(map, mapNames(), ix);
    if (s.look == MapTitleLook::Off || s.title.name.empty()) return;
    s.on = true, s.still = false;
    s.map = map, s.t = -kAhead;
    s.caption = maptitle::caption(s.title, language());
    s.letters = utf8Wide(s.title.name);
    CharUpperBuffW(s.letters.data(), DWORD(s.letters.size()));
    s.face = uifont::faceFor(s.letters, true);
    if (const wchar_t* title = uifont::titleFace(); title && Pen(title, FW_BOLD, 40).has(s.letters))
        s.face = uifont::Face{title, FW_BOLD};
    constexpr int kMeasured = 256;
    const Pen pen(s.face.name, s.face.weight, kMeasured);
    s.sizes.ems.clear();
    for (const wchar_t c : s.letters) s.sizes.ems.push_back(pen.ink(c).advance / float(kMeasured));
    s.inksPx = 0;
    s.sizes.nameEm = measure(s.title.name, 100, true) / 100;
    s.sizes.captionEm = s.caption.empty() ? 0 : measure(s.caption, 100, false) / 100;
    if (s.namesTold < 10) {
        ++s.namesTold;
        LOG_INFO("map title: «%s» (%s), %s", s.title.name.c_str(), map.c_str(),
                 s.caption.empty() ? "no more known" : maptitle::caption(s.title, settings::Lang::En).c_str());
    }
}

// Its letters' pictures: the dark round each one under all of them, then their gold
void putLetters(State& s, uisheet::Content& c, const maptitle::Scene& a, float unit) {
    if (s.inksPx != a.px) {
        s.inksPx = a.px;
        const Pen pen(s.face.name, s.face.weight, std::max(8, int(std::lround(a.px))));
        s.inks.clear();
        for (const wchar_t letter : s.letters) s.inks.push_back(pen.ink(letter));
    }
    const bool bare = s.look == MapTitleLook::Letters;  // straight over the world: a thicker dark
    const int pad = std::max(3, int(std::lround((bare ? 9 : 4) * unit)));
    const std::string size = std::to_string(int(std::lround(a.px))) + (s.face.weight == FW_BOLD ? "c" : "p");
    for (const bool gold : {false, true})
        for (size_t i = 0; i < s.inks.size() && i < a.letters.size(); ++i) {
            const Ink& ink = s.inks[i];
            if (ink.w <= 0 || a.letters[i].alpha <= 0) continue;
            const int round = gold ? 0 : pad, w = ink.w + 2 * round, h = ink.h + 2 * round;
            const std::string key = size + (gold ? "g" : bare ? "d" : "s") + std::to_string(unsigned(s.letters[i]));
            const std::string source = s.sheet.made(key, w, h, [&](panel::Picture& to) {
                if (gold) maptitle::paintFace(ink.cover, float(ink.up), a.px, to);
                else maptitle::paintShade(ink.cover, ink.w, ink.h, pad, bare ? 3.2f : 1.2f, to);
            });
            c.icons.push_back(uisheet::Icon{std::round(a.letters[i].x) + float(ink.left - round),
                                            a.base - float(ink.up + round), float(w), float(h), a.letters[i].alpha,
                                            source});
        }
}

void fill(State& s, uisheet::Content& c, const maptitle::Scene& a) {
    const float unit = a.signSide;
    c.w = s.sizes.w, c.h = s.sizes.h, c.op = a.alpha;
    const auto picture = [&](const std::string& what, float side, auto paint) {  // in the sign's place
        const int px = std::max(4, int(std::ceil(side * unit)) | 1);  // odd: its middle is a pixel's
        const std::string key = what + std::to_string(int(s.title.kind)) + "x" + std::to_string(px);
        const std::string source = s.sheet.made(key, px, px, paint);
        c.icons.push_back(uisheet::Icon{std::round(a.signX - float(px) / 2), std::round(a.signY - float(px) / 2),
                                        float(px), float(px), 1, source});
    };
    std::string wordsClass = "word centre";
    uint32_t wordsColour = 0xE6D3A6;
    if (s.look == MapTitleLook::Plate) {
        c.rect(c.under, a.ribbon, 14 * unit / 1.7f, 0x10141B, 1, 0xE0B55A, 1, a.hair);
        picture("sign", 28, [&](panel::Picture& to) {
            maptitle::paintSign(s.title.kind, float(to.width) / 2, float(to.height) / 2, unit, to);
        });
        c.words.push_back(uisheet::Word{a.words.x, a.words.y, a.words.w, a.words.h, a.px, a.words.h, s.title.name,
                                        "#ffffff", "word bold"});
        wordsClass = "word", wordsColour = 0xA9B2C3;
    } else if (s.look == MapTitleLook::Ribbon) {
        const auto band = [&](const char* key, float y, float h, void (*paint)(panel::Picture&)) {
            c.icons.push_back(uisheet::Icon{a.ribbon.x, y, a.ribbon.w, h, 1, s.sheet.made(key, 256, 1, paint)});
        };
        band("ribbon", a.ribbon.y, a.ribbon.h, maptitle::paintRibbon);
        band("hair", a.ribbon.y, a.hair, maptitle::paintHair);
        band("hair", a.ribbon.y + a.ribbon.h - a.hair, a.hair, maptitle::paintHair);
        picture("badge", maptitle::kBadgeSide,
                [&](panel::Picture& to) { maptitle::paintBadge(s.title.kind, unit, to); });
        putLetters(s, c, a, unit);
    } else {
        putLetters(s, c, a, unit);
        c.icons.push_back(uisheet::Icon{a.line.x, a.line.y, a.line.w, a.line.h, 1,
                                        s.sheet.made("hair", 256, 1, maptitle::paintHair)});
        picture("diamond", maptitle::kDiamondSide, [&](panel::Picture& to) { maptitle::paintDiamond(unit, to); });
        wordsClass = "word bold outline2 centre", wordsColour = 0xFFFFFF;
    }
    if (a.captionPx <= 0) return;
    char colour[8];
    std::snprintf(colour, sizeof colour, "#%06x", unsigned(wordsColour));
    c.words.push_back(uisheet::Word{a.caption.x, a.caption.y, a.caption.w, a.caption.h, a.captionPx, a.caption.h,
                                    s.caption, colour, wordsClass});
}

}  // namespace

void frame(MapTitleLook look, bool moves, double k, int targetWidth, int targetHeight) {
    State& s = state();
    if (look != s.look || !s.told) {
        s.told = true;
        s.look = look;
        LOG_INFO("map title: [interface] map_title = %s", mapTitleToken(look));
        if (look == MapTitleLook::Off) s.on = false;
    }
    const ULONGLONG now = GetTickCount64();
    const bool world = inGameWorld();
    const std::string map = world ? readGameMap() : "";
    int x = 0, y = 0, cellsW = 0, cellsH = 0;
    if (s.watch.due(world, world && readPlayerCell(x, y, cellsW, cellsH), map)) {
        if (s.waits != map) s.waits = map, s.waitsFrom = now;
        const std::shared_ptr<const refindex::Index> ix = reference::index();  // read on a thread of its own
        if (ix || now - s.waitsFrom > 4000) begin(s, map, ix.get());
    }
    if (s.on) {
        s.t += float(std::min<ULONGLONG>(now - s.last, 50)) / 1000;
        s.on = world && map == s.map && s.t < maptitle::kSeconds && k > 0 && targetHeight > 0 && uaui::ready();
    }
    s.last = now;
    if (s.on && s.t < 0) {  // where the panels stand now: kept for all its time
        const int middle = targetWidth / 2, beside = targetWidth / 5;
        s.sizes.w = float(targetWidth), s.sizes.h = float(targetHeight);
        s.sizes.size = std::clamp(uistyle::partScale(k) / float(k), 0.7f, 1.4f);
        s.sizes.moves = moves;
        s.sizes.clear = float(hudedit::topEdge(middle - beside, middle + beside, targetHeight * 3 / 10));
    }
    const maptitle::Scene a = s.on ? maptitle::at(s.look, s.sizes, s.t) : maptitle::Scene{};
    const bool still = s.t > 1 && s.t < maptitle::kSeconds - 1;  // it opened, it has not begun to go
    if (!still || !s.still) ++s.gen;
    s.still = still;
    s.sheet.world = true;
    s.sheet.frame("map title", a.alpha > 0, false, 0, 0, s.gen, [&](uisheet::Content& c) { fill(s, c, a); });
}

}  // namespace uagfx::win::maptitlewin
