#pragma once
// 3.0.27-beta.19 (the owner 17.12: «по поводу склееных карт, похоже там какаято проблема с высотами и склейкой. проверь
// еще раз, и посмотри склейку по мсп, там проблемы»; from gef_fild07 in 3D Geffen's west gate a cliff over the field):
// a town by a field in the near ring placed onto the field's painted copy of it. The makers drew the town's edge into
// the field (gef_fild07: 46 of Geffen's walls, towers and houses; the census /root/uagfx-tools/work/ring-census REG:
// Geffen's three fields, glast_01's, Morocc's, Prontera's, Alberta's) - each copy's model a twin of the town's of its
// file, all at one offset and one height. The landing rule (core/world_place) put Geffen 10 cells short of its copy
// and the dry medians (nearring::liftOf) 48 over it: its walls stood in the field, its floor a cliff over the copy's.
// No Windows here.
#include <cstddef>
#include <string>
#include <vector>

namespace uagfx::twinfit {

struct Model {
    std::string key;            // its file's, as nearring::fileKey makes it
    float x = 0, y = 0, z = 0;  // its place in its own map's world (the .rsw's; up is -y)
};

constexpr float kReach = 400.0f;      // the copy looked for this far round the town's place now (units, each way)
constexpr float kBin = 5.0f;          // the offsets' votes by such squares (one game cell), a 3x3 of them together
constexpr float kNear = 7.5f;         // a twin within this of the best offset (each way)
constexpr size_t kTwins = 12;         // the field's models with a twin there, at the least
constexpr float kLevel = 2.0f;        // a twin's height within this of their median
constexpr float kLevelShare = 0.75f;  // so many of them, at the least
// of kFiles files and more the copy within kMost of the town's place now (units, each way); of fewer - a wall of one or
// two pieces again and again (Prontera's: its copies 18.5 and 36.7 cells along prt_fild05's and prt_fild08's walls, a
// piece's length or two off) - of kFewFiles at the least, within kMostFew
constexpr size_t kFiles = 4, kFewFiles = 2;
constexpr float kMost = 150.0f, kMostFew = 60.0f;

struct Fit {
    bool found = false;
    float dx = 0, dz = 0;  // the copy's offset from the town where it is now (units): the town moved by it onto it
    float dy = 0;          // the copy's height over the town's twins' (+y down): the town's lift onto it
    size_t twins = 0;      // the field's models with a twin at the offset
    size_t files = 0;      // their files
    size_t level = 0;      // of them within kLevel of the height
};

// The field's copy of the town: `field`'s models, `town`'s, each in its own world; the town's middle from the field's
// where it is placed now (townX, townZ - units, +x east, +z north as the .rsw's). The offset with the most twins (the
// same file, their places apart by it - within kNear), the medians of their offsets and heights; found when there are
// kTwins, kLevelShare of them at one height, and of kFiles within kMost (of kFewFiles within kMostFew)
Fit fit(const std::vector<Model>& field, const std::vector<Model>& town, float townX, float townZ);

}  // namespace uagfx::twinfit
