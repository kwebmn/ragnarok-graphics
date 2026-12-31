#include "plex_face.hpp"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <map>
#include <vector>

#include "test.hpp"

namespace plexface {
namespace {

struct Face {
    std::map<uint32_t, float> steps;  // a letter's, of an em
    float none = 0.5f;                // ... of one it has not
};

Face read(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    const std::vector<char> data((std::istreambuf_iterator<char>(file)), {});
    const auto byte = [&](size_t at) { return at < data.size() ? uint32_t(uint8_t(data[at])) : 0u; };
    const auto n16 = [&](size_t at) { return byte(at) << 8 | byte(at + 1); };
    const auto n32 = [&](size_t at) { return n16(at) << 16 | n16(at + 2); };
    const auto table = [&](const char* name) -> size_t {
        for (size_t i = 0; i < n16(4); ++i)
            if (std::string(data.data() + 12 + 16 * i, 4) == name) return n32(12 + 16 * i + 8);
        return 0;
    };
    Face face;
    if (data.size() < 12) return face;
    const float em = float(n16(table("head") + 18));
    const uint32_t steps = n16(table("hhea") + 34);
    const size_t hmtx = table("hmtx"), cmap = table("cmap");
    const auto step = [&](uint32_t glyph) { return float(n16(hmtx + 4 * (glyph < steps ? glyph : steps - 1))) / em; };
    face.none = step(0);
    for (size_t i = 0; i < n16(cmap + 2); ++i) {
        const size_t at = cmap + n32(cmap + 4 + 8 * i + 4);
        if (n16(at) != 4) continue;  // the plane of all the interface's letters: ranges of codes
        const size_t twice = n16(at + 6), ends = at + 14, starts = ends + twice + 2, shifts = starts + twice;
        for (size_t s = 0; s < twice; s += 2) {
            const size_t offsets = shifts + twice + s;
            for (uint32_t c = n16(starts + s); c <= n16(ends + s) && c != 0xFFFF; ++c) {
                uint32_t glyph = n16(offsets) ? n16(offsets + n16(offsets) + 2 * (c - n16(starts + s))) : c;
                if (glyph) glyph = (glyph + n16(shifts + s)) & 0xFFFF;
                if (glyph) face.steps[c] = step(glyph);
            }
        }
    }
    return face;
}

}  // namespace

float width(const std::string& utf8, float px, bool bold) {
    static const std::string at = std::string(UAGFX_SOURCE_DIR) + "/third_party/plex/IBMPlexSans-";
    static const Face regular = read(at + "Regular.ttf"), semi = read(at + "SemiBold.ttf");
    const Face& face = bold ? semi : regular;
    float ems = 0;
    for (size_t i = 0; i < utf8.size();) {
        const uint8_t b = uint8_t(utf8[i++]);
        uint32_t c = b < 0x80 ? b : b < 0xE0 ? b & 0x1F : b < 0xF0 ? b & 0x0F : b & 0x07;
        for (; i < utf8.size() && (uint8_t(utf8[i]) & 0xC0) == 0x80; ++i) c = c << 6 | (uint8_t(utf8[i]) & 0x3F);
        const auto found = face.steps.find(c);
        ems += found == face.steps.end() ? face.none : found->second;
    }
    return ems * px;
}

}  // namespace plexface

TEST(plex_face_sets_words_as_wide_as_it_does) {
    CHECK(std::abs(plexface::width("Вільних очок: 12", 12, true) - 97.3f) < 0.5f);  // by FreeType
    CHECK(std::abs(plexface::width("Drag onto the skill bar · right click — description", 11.5f, false) - 245) < 1);
    CHECK_EQ(plexface::width("", 12, false), 0.0f);
}
