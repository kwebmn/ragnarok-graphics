#include "core/holiday_tree.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <string>

namespace uagfx::holiday {
namespace {

// xmas.rsw's objects round its tree (its trunk at -11.97, -16, -178.36; Lutie's banner left out - its own words): the
// file after "크리스마스마을\xmas_" (cp949), the node's name, the place from the trunk's foot, the turn, the scale
struct TreeModel {
    const char* file;
    const char* node;
    float at[3], turn[3], size[3];
};
const TreeModel kModels[kTreeModels] = {
    {"\xB9\xDA\xBD\xBA" "4", "Box03", {8.93f, 2.5f, -26.01f}, {12.0f, 30.0f, 0.0f}, {0.86f, 0.86f, 0.86f}},
    {"\xB9\xDA\xBD\xBA" "5", "Object02", {14.49f, 1.0f, 20.53f}, {349.0f, 59.0f, 3.0f}, {0.82f, 0.82f, 0.82f}},
    {"\xB9\xDA\xBD\xBA" "6", "Object01", {21.43f, 1.8f, -1.0f}, {0.0f, 74.0f, 0.0f}, {0.86f, 0.86f, 0.86f}},
    {"\xB4\xAB\xB5\xA4\xC8\xF9\xC6\xAE\xB8\xAE" "3", "Object15", {0.0f, -74.0f, 0.0f}, {0.0f, 270.0f, 0.0f},
     {1.0f, 1.0f, 1.0f}},
    {"\xB4\xAB\xB5\xA4\xC8\xF9\xC6\xAE\xB8\xAE" "2", "Object03", {0.0f, -42.0f, 0.0f}, {0.0f, 270.0f, 0.0f},
     {1.0f, 1.0f, 1.0f}},
    {"\xB4\xAB\xB5\xA4\xC8\xF9\xC6\xAE\xB8\xAE" "1", "Object02", {0.0f, 0.0f, 0.0f}, {0.0f, 270.0f, 0.0f},
     {1.0f, 1.0f, 1.0f}},
    {"\xC6\xAE\xB8\xAE\xC1\xD9", "Object04", {0.0f, -10.0f, 0.0f}, {0.0f, 270.0f, 0.0f}, {1.0f, 1.0f, 1.0f}},
    {"\xB5\xA5\xC4\xDA" "1", "Mesh01", {22.73f, -76.94f, 0.65f}, {0.0f, 90.0f, -305.0f}, {-1.0f, 1.0f, 1.0f}},
    {"\xB5\xA5\xC4\xDA" "1", "Mesh01", {14.15f, -88.94f, 0.65f}, {0.0f, 90.0f, -305.0f}, {-1.0f, 1.0f, 1.0f}},
    {"\xB5\xA5\xC4\xDA" "1", "Mesh01", {5.4f, -100.94f, 0.65f}, {0.0f, 90.0f, -305.0f}, {-1.0f, 1.0f, 1.0f}},
    {"\xB5\xA5\xC4\xDA" "1", "Mesh01", {-4.26f, -100.94f, 0.65f}, {0.0f, 90.0f, 305.0f}, {-1.0f, 1.0f, 1.0f}},
    {"\xB5\xA5\xC4\xDA" "1", "Mesh01", {-12.46f, -88.94f, 0.65f}, {0.0f, 90.0f, 305.0f}, {-1.0f, 1.0f, 1.0f}},
    {"\xB5\xA5\xC4\xDA" "1", "Mesh01", {-20.63f, -76.94f, 0.65f}, {0.0f, 90.0f, 305.0f}, {-1.0f, 1.0f, 1.0f}},
    {"\xB5\xA5\xC4\xDA" "1", "Mesh01", {-28.77f, -64.94f, 0.65f}, {0.0f, 90.0f, 305.0f}, {-1.0f, 1.0f, 1.0f}},
    {"\xB5\xA5\xC4\xDA" "3", "Plane01", {4.76f, -100.52f, 6.44f}, {338.0f, -45.0f, -333.0f}, {1.0f, 1.0f, -1.0f}},
    {"\xB5\xA5\xC4\xDA" "3", "Plane01", {15.73f, -88.52f, 20.56f}, {338.0f, -45.0f, -333.0f}, {1.0f, 1.0f, -1.0f}},
    {"\xB5\xA5\xC4\xDA" "3", "Plane01", {-17.05f, -88.52f, 20.56f}, {338.0f, 45.0f, 333.0f}, {1.0f, 1.0f, 1.0f}},
    {"\xB5\xA5\xC4\xDA" "3", "Plane01", {-6.06f, -100.52f, 6.44f}, {338.0f, 45.0f, 333.0f}, {1.0f, 1.0f, 1.0f}},
    {"\xB9\xDA\xBD\xBA" "4", "Box03", {-24.3f, 1.5f, 6.57f}, {3.0f, 30.0f, 348.0f}, {0.88f, 0.88f, 0.88f}},
    {"\xB9\xDA\xBD\xBA" "4", "Box03", {3.22f, 1.5f, -18.74f}, {5.0f, 349.0f, 3.0f}, {1.08f, 1.08f, 1.08f}},
    {"\xB9\xDA\xBD\xBA" "5", "Object02", {-19.38f, 2.0f, -20.54f}, {6.0f, 338.0f, 349.0f}, {0.68f, 0.68f, 0.68f}},
    {"\xB9\xDA\xBD\xBA" "5", "Object02", {21.17f, 1.0f, -14.11f}, {359.0f, 34.0f, 6.0f}, {0.78f, 0.78f, 0.78f}},
    {"\xB9\xDA\xBD\xBA" "5", "Object02", {-17.32f, 1.0f, 16.3f}, {0.0f, 201.0f, 353.0f}, {0.68f, 0.68f, 0.68f}},
    {"\xB9\xDA\xBD\xBA" "5", "Object02", {21.12f, 1.0f, 14.85f}, {358.0f, 304.0f, 5.0f}, {0.64f, 0.64f, 0.64f}},
    {"\xB9\xDA\xBD\xBA" "6", "Object01", {-7.1f, 2.8f, -27.24f}, {5.0f, 34.0f, 356.0f}, {0.78f, 0.78f, 0.78f}},
    {"\xB9\xDA\xBD\xBA" "6", "Object01", {0.17f, 1.8f, 18.96f}, {0.0f, 2.0f, 0.0f}, {0.84f, 0.84f, 0.84f}},
    {"\xB9\xDA\xBD\xBA" "6", "Object01", {-23.29f, 1.8f, -6.3f}, {2.0f, 78.0f, 348.0f}, {0.86f, 0.86f, 0.86f}},
    {"\xB5\xA5\xC4\xDA" "7", "Plane01", {-10.18f, -79.28f, -15.63f}, {37.0f, -53.0f, -22.0f}, {1.0f, 1.0f, -1.0f}},
    {"\xB5\xA5\xC4\xDA" "7", "Plane01", {11.42f, -79.28f, -15.63f}, {37.0f, 53.0f, 22.0f}, {1.0f, 1.0f, 1.0f}},
};
// its twinkles (effect 165: delay 126, parameters 1, 0, 0, 0), from the trunk's foot
const float kTwinkles[kTreeTwinkles][3] = {
    {-24.8f, -51.0f, -9.31f},
    {-15.63f, -60.0f, -17.6f},
    {3.4f, -76.0f, -14.36f},
    {16.03f, -72.0f, 7.61f},
    {-10.75f, -37.0f, -28.36f},
    {17.72f, -43.0f, -20.54f},
    {28.95f, -23.0f, 22.79f},
    {4.88f, -50.0f, 26.78f},
    {-6.58f, -75.0f, 15.43f},
    {-26.03f, -38.0f, 22.12f},
    {-33.42f, -30.0f, 1.07f},
    {20.54f, -38.0f, 18.43f},
    {18.17f, -64.0f, -10.36f},
};

// the snowmen round it (3.0.25-beta.21): their places on Prontera's three other flowerbeds (each a quarter ring round
// 10, 50 / -10, 30 / 10, 30 - the fountain's 0, 40 between them; flowers 25-43 out from it, 1.8-2.4 up): along its
// middle, 32.5 out - the snowman in the middle, the gifts 17 degrees to either side, a Santa poring or a third gift at
// 31; their turns and sizes as Lutie's
struct Placed {
    const char* file;
    const char* node;
    float at[3], turn, size;
};
const Placed kSnowmen[kSnowmenModels] = {
    {"\xB4\xAB\xBB\xE7\xB6\xF7" "1", "GeoSphere2", {32.98f, -1.9f, 72.98f}, 15.0f, 0.64f},  // north-east
    {"\xB9\xDA\xBD\xBA" "4", "Box03", {25.26f, -1.9f, 78.7f}, 20.0f, 0.9f},
    {"\xB9\xDA\xBD\xBA" "6", "Object01", {38.7f, -1.9f, 65.26f}, 340.0f, 0.84f},
    {"\xB9\xDA\xBD\xBA" "5", "Object02", {17.86f, -1.9f, 81.53f}, 59.0f, 0.78f},
    {"\xB4\xAB\xBB\xE7\xB6\xF7" "2", "GeoSphere2", {-32.98f, -1.9f, 7.02f}, 345.0f, 0.72f},  // south-west
    {"\xB9\xDA\xBD\xBA" "5", "Object02", {-25.26f, -1.9f, 1.3f}, 17.0f, 0.76f},
    {"\xB9\xDA\xBD\xBA" "4", "Box03", {-38.7f, -1.9f, 14.74f}, 30.0f, 0.86f},
    {"\xBB\xEA\xC5\xB8\xC6\xF7\xB8\xB5" "2", "Sphere01", {-41.53f, -1.9f, 22.14f}, 4.0f, 2.6f},
    {"\xB4\xAB\xBB\xE7\xB6\xF7" "4", "Cylinder03", {32.98f, -1.9f, 7.02f}, 15.0f, 1.0f},  // south-east
    {"\xB9\xDA\xBD\xBA" "6", "Object01", {38.7f, -1.9f, 14.74f}, 74.0f, 0.86f},
    {"\xB9\xDA\xBD\xBA" "5", "Object02", {25.26f, -1.9f, 1.3f}, 304.0f, 0.7f},
    {"\xBB\xEA\xC5\xB8\xC6\xF7\xB8\xB5" "2", "Sphere01", {41.53f, -1.9f, 22.14f}, 335.0f, 2.4f},
};
// the quadtree's boxes over each flowerbed's middle raised to the tallest snowman's top (snowman 4: 18.5 high)
const float kBeds[3][2] = {{32.98f, 72.98f}, {-32.98f, 7.02f}, {32.98f, 7.02f}};
constexpr float kSnowReach = 22.0f, kSnowTop = -24.0f;

const char kFolder[] = "\xC5\xA9\xB8\xAE\xBD\xBA\xB8\xB6\xBD\xBA\xB8\xB6\xC0\xBB\\xmas_";  // 크리스마스마을\xmas_
const char kTwinkleName[] = "\xC0\xCC\xC6\xE5\xC5\xCD";                                   // 이펙터, as Lutie names them

const char kLampPost[] = "\xBF\xDC\xBA\xCE\xBC\xD2\xC7\xB0\\\xB0\xA1\xB7\xCE\xB5\xEE" "01.rsm";  // 외부소품\가로등01
const char kAldebaranTree[] =  // 나무잡초꽃\알데바란나무
    "\xB3\xAA\xB9\xAB\xC0\xE2\xC3\xCA\xB2\xC9\\\xBE\xCB\xB5\xA5\xB9\xD9\xB6\xF5\xB3\xAA\xB9\xAB.rsm";

// where the tree stands (3.0.25-beta.46: the five towns' too): the map, its trunk's foot in the file's frame, its size
// (Lutie's 1), the town's own model in its place (its file, its place along the ground; none: nullptr). Its top some
// 130 of its units over the foot, its branches 55 out at most
struct Spot {
    const char* map;
    float at[3];
    float size;
    const char* instead;
    float insteadAt[2];
};
const Spot kSpots[] = {
    // the north-west flowerbed (its middle -30, 70; the lamp post at -20, 60 left at the branches' tips), on its top
    // (3 up along -y); 0.4 of Lutie's size; its top 50 units over the ground, half the branches 20 across
    {"prontera", {-33.0f, -3.0f, 73.0f}, 0.4f, nullptr, {0.0f, 0.0f}},
    // the same flowerbeds round the fountain (0, -360): north-west, as Prontera's; its lamp post at the bed's middle,
    // 4 from the trunk
    {"geffen", {-33.0f, -3.0f, -327.0f}, 0.4f, kLampPost, {-30.0f, -330.0f}},
    // the square's north-west flowerbed (the Kafra 113,60 south-east of it); its lamp post 10 out from the trunk
    {"alberta", {-153.0f, -3.0f, -377.0f}, 0.4f, kLampPost, {-160.0f, -370.0f}},
    // the stand south-east of the clock tower's door (the town's arrival 140,131, the Kafra 143,119), its tree's place
    {"aldebaran", {26.01f, -21.36f, -75.38f}, 0.4f, kAldebaranTree, {26.01f, -75.38f}},
    // the lawn west of the palace's path (flat, 74 up), the Kafra 175,226 across the path
    {"payon", {-30.0f, -74.0f, 215.0f}, 0.55f, nullptr, {0.0f, 0.0f}},
    // the middle of the square's emblem (6 down), the Kafra 152,187 north of it
    {"yuno", {-212.5f, 6.0f, -157.5f}, 0.6f, nullptr, {0.0f, 0.0f}},
};
constexpr float kReachShare = 55.0f, kTopShare = 130.0f, kFootDown = 4.0f;

const Spot* spotOf(const std::string& map) {
    for (const Spot& s : kSpots)
        if (map == s.map) return &s;
    return nullptr;
}

constexpr size_t kModelBytes = 4 + 40 + 12 + 80 + 80 + 36, kTwinkleBytes = 4 + 80 + 12 + 4 + 4 + 16;
constexpr size_t kNodes = 1365, kNodeBytes = 48;

void put(std::vector<uint8_t>& b, const void* p, size_t n) {
    const uint8_t* s = static_cast<const uint8_t*>(p);
    b.insert(b.end(), s, s + n);
}
template <typename T>
void put(std::vector<uint8_t>& b, T v) {
    put(b, &v, sizeof v);
}
void name(std::vector<uint8_t>& b, const std::string& s, size_t width) {  // zero-filled, cut to its field
    std::vector<uint8_t> f(width, 0);
    std::memcpy(f.data(), s.data(), std::min(s.size(), width - 1));
    put(b, f.data(), width);
}

// an object's bytes by its type in the layout of version `v`; 0: not one known
size_t objectBytes(int32_t type, int v) {
    return type == 1   ? kModelBytes
           : type == 2 ? 4 + 80 + 28
           : type == 3 ? 4 + 80 + 80 + 28 + (v >= 0x200 ? 4 : 0)
           : type == 4 ? kTwinkleBytes
                       : 0;
}

// where the objects end (and their count is), by the layout of version 2.1 and under; 0: not such a file
size_t objectsEnd(const uint8_t* d, size_t n, size_t& countAt) {
    if (!d || n < 6 || std::memcmp(d, "GRSW", 4) != 0) return 0;
    const int v = d[4] * 256 + d[5];
    if (v < 0x103 || v > 0x201) return 0;  // 2.2 on put a build's number in the header
    size_t p = 6 + 40 * 3 + (v >= 0x104 ? 40 : 0) + 4 + (v >= 0x108 ? 16 : 0) + (v >= 0x109 ? 4 : 0);
    p += (v >= 0x105 ? 4 + 4 + 12 + 12 : 0) + (v >= 0x107 ? 4 : 0) + (v >= 0x106 ? 16 : 0);
    if (n < p + 4) return 0;
    countAt = p;
    int32_t count = 0;
    std::memcpy(&count, d + p, 4);
    if (count < 0 || count > 1000000) return 0;
    p += 4;
    for (int32_t i = 0; i < count; ++i) {
        if (n < p + 4) return 0;
        int32_t type = 0;
        std::memcpy(&type, d + p, 4);
        const size_t size = objectBytes(type, v);
        if (!size || n < p + size) return 0;
        p += size;
    }
    return p;
}

}  // namespace

std::string treeTown(const char* fileName) {
    if (!fileName) return {};
    std::string s(fileName);
    for (char& c : s) c = c == '/' ? '\\' : char(std::tolower(static_cast<unsigned char>(c)));
    const size_t cut = s.rfind('\\');
    std::string file = cut == std::string::npos ? s : s.substr(cut + 1);
    static const char kRsw[] = ".rsw";
    if (file.size() <= 4 || file.compare(file.size() - 4, 4, kRsw) != 0) return {};
    file.resize(file.size() - 4);
    return spotOf(file) ? file : std::string();
}

bool treeShown(const std::string& map, bool pronteraTree, bool townTrees) {
    if (!spotOf(map)) return false;
    return map == "prontera" ? pronteraTree : townTrees;
}

namespace {

void model(std::vector<uint8_t>& out, const std::string& file, int index, const char* node, const float (&at)[3],
           const float (&turn)[3], const float (&size)[3]) {
    put<int32_t>(out, 1);
    name(out, file + std::to_string(index), 40);
    put<int32_t>(out, 2);  // as Lutie's: its animation's kind, speed, no blocking
    put(out, 1.0f);
    put<int32_t>(out, 0);
    name(out, file + ".rsm", 80);
    name(out, node, 80);
    for (int a = 0; a < 3; ++a) put(out, at[a]);
    for (int a = 0; a < 3; ++a) put(out, turn[a]);
    for (int a = 0; a < 3; ++a) put(out, size[a]);
}

struct Zone {  // a place the quadtree's boxes are raised over: its middle, how far, the top and foot (up along -y)
    float x, z, reach, top, foot;
};

// the town's own model in the tree's place: a model (type 1) of that file (any case) within a unit of that place
bool inTreesPlace(const uint8_t* object, const Spot& spot) {
    if (!spot.instead) return false;
    int32_t type = 0;
    std::memcpy(&type, object, 4);
    if (type != 1) return false;
    char file[81] = {};
    std::memcpy(file, object + 4 + 40 + 12, 80);
    const size_t n = std::strlen(spot.instead);
    if (std::strlen(file) != n) return false;
    const auto low = [](char c) { return std::tolower(static_cast<unsigned char>(c)); };
    for (size_t i = 0; i < n; ++i)
        if (low(file[i]) != low(spot.instead[i])) return false;
    float at[3];
    std::memcpy(at, object + 4 + 40 + 12 + 80 + 80, sizeof at);
    return std::hypot(at[0] - spot.insteadAt[0], at[2] - spot.insteadAt[1]) < 1.0f;
}

}  // namespace

Tree treeOn(const std::string& map, bool shown) {
    if (map == "xmas") return Tree{-11.97f, -16.0f, -178.36f, 1.0f};  // the trunk, as kModels' places are from it
    const Spot* spot = shown ? spotOf(map) : nullptr;
    return spot ? Tree{spot->at[0], spot->at[1], spot->at[2], spot->size} : Tree{};
}

float crownAt(const Tree& t, float x, float y, float z) {
    if (t.size <= 0.0f) return 0.0f;
    const auto smooth = [](float a, float b, float v) {
        const float k = std::clamp((v - a) / (b - a), 0.0f, 1.0f);
        return k * k * (3.0f - 2.0f * k);
    };
    const float h = (t.y - y) / t.size, r = std::hypot(x - t.x, z - t.z) / t.size;
    const float reach = std::max(57.0f - 44.0f * (h - 10.0f) / 110.0f, 12.0f);
    return smooth(6.0f, 10.0f, h) * (1.0f - smooth(122.0f, 126.0f, h)) * (1.0f - smooth(reach, reach + 4.0f, r));
}

bool treeInWorld(const Tree& t, const map::Axes& axes, float out[4]) {
    if (t.size <= 0.0f || !axes.known()) return false;
    const map::Point p = map::toWorld(axes, map::Point{t.x, t.y, t.z});
    out[0] = p.x;
    out[1] = p.z;
    out[2] = p.y;
    out[3] = t.size;
    return true;
}

std::vector<uint8_t> withTree(const uint8_t* rsw, size_t size, Decor decor, const std::string& town) {
    const Spot* spot = spotOf(town);
    if (!spot) return {};
    const bool prontera = town == "prontera";
    const bool tree = prontera ? decor.tree : decor.towns;  // 3.0.25-beta.46: the five towns' by their own box
    const bool snowmen = prontera && decor.snowmen;
    if (!tree && !snowmen) return {};
    size_t countAt = 0;
    const size_t end = objectsEnd(rsw, size, countAt);
    if (!end) return {};
    const int v = rsw[4] * 256 + rsw[5];
    std::vector<uint8_t> out(rsw, rsw + countAt + 4);
    int32_t count = 0;
    std::memcpy(&count, out.data() + countAt, 4);
    for (size_t p = countAt + 4; p < end;) {  // the town's own objects, but its model in the tree's place
        int32_t type = 0;
        std::memcpy(&type, rsw + p, 4);
        const size_t bytes = objectBytes(type, v);
        if (tree && inTreesPlace(rsw + p, *spot))
            --count;
        else
            out.insert(out.end(), rsw + p, rsw + p + bytes);
        p += bytes;
    }
    count += (tree ? kTreeModels + kTreeTwinkles : 0) + (snowmen ? kSnowmenModels : 0);
    std::memcpy(out.data() + countAt, &count, 4);
    std::vector<Zone> zones;
    if (tree) {
        const float k = spot->size;
        for (int i = 0; i < kTreeModels; ++i) {
            const TreeModel& m = kModels[i];
            float at[3];
            for (int a = 0; a < 3; ++a) at[a] = spot->at[a] + k * m.at[a];
            float size3[3];
            for (int a = 0; a < 3; ++a) size3[a] = k * m.size[a];
            model(out, std::string(kFolder) + m.file, i + 1, m.node, at, m.turn, size3);
        }
        for (int i = 0; i < kTreeTwinkles; ++i) {
            put<int32_t>(out, 4);
            name(out, std::string(kTwinkleName) + std::to_string(i + 1), 80);
            for (int a = 0; a < 3; ++a) put(out, spot->at[a] + k * kTwinkles[i][a]);
            put<int32_t>(out, 165);
            put(out, 126.0f);
            for (float f : {1.0f, 0.0f, 0.0f, 0.0f}) put(out, f);
        }
        zones.push_back(Zone{spot->at[0], spot->at[2], kReachShare * k, spot->at[1] - kTopShare * k,
                             spot->at[1] + kFootDown});
    }
    if (snowmen) {
        for (int i = 0; i < kSnowmenModels; ++i) {
            const Placed& m = kSnowmen[i];
            const float turn[3] = {0.0f, m.turn, 0.0f}, size3[3] = {m.size, m.size, m.size};
            model(out, std::string(kFolder) + m.file, kTreeModels + i + 1, m.node, m.at, turn, size3);
        }
        for (const auto& b : kBeds) zones.push_back(Zone{b[0], b[1], kSnowReach, kSnowTop, 1.0f});
    }
    const size_t rest = size - end;
    const size_t added = out.size();
    out.insert(out.end(), rsw + end, rsw + size);
    if (rest != kNodes * kNodeBytes) return out;  // no quadtree (before 2.1), or not one known
    for (size_t k = 0; k < kNodes; ++k) {  // the boxes over the things' ground: their tops up to the things'
        uint8_t* node = out.data() + added + k * kNodeBytes;
        float b[12];
        std::memcpy(b, node, sizeof b);  // max xyz, min xyz, half, middle
        bool raised = false;
        for (const Zone& z : zones) {
            if (b[3] > z.x + z.reach || b[0] < z.x - z.reach || b[5] > z.z + z.reach || b[2] < z.z - z.reach)
                continue;
            b[4] = std::min(b[4], z.top);
            b[1] = std::max(b[1], z.foot);
            raised = true;
        }
        if (!raised) continue;
        b[7] = (b[1] - b[4]) * 0.5f;
        b[10] = (b[1] + b[4]) * 0.5f;
        std::memcpy(node, b, sizeof b);
    }
    return out;
}

std::string lutieTune(const char* streamName) {
    if (!streamName) return {};
    const std::string s(streamName);
    const auto lower = [](std::string t) {
        for (char& c : t) c = char(std::tolower(static_cast<unsigned char>(c)));
        return t;
    };
    const auto slash = [](char c) { return c == '\\' || c == '/'; };
    const size_t cut = s.find_last_of("\\/");
    if (cut == std::string::npos || lower(s.substr(cut + 1)) != "08.mp3") return {};
    size_t end = cut;  // its folder: the slashes before the file (the table's doubled one too) passed over
    while (end > 0 && slash(s[end - 1])) --end;
    size_t from = end;
    while (from > 0 && !slash(s[from - 1])) --from;
    if (lower(s.substr(from, end - from)) != "bgm") return {};
    return s.substr(0, cut + 1) + "59.mp3";
}

}  // namespace uagfx::holiday
