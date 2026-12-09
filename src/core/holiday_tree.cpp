#include "core/holiday_tree.hpp"

#include <algorithm>
#include <cctype>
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

const char kFolder[] = "\xC5\xA9\xB8\xAE\xBD\xBA\xB8\xB6\xBD\xBA\xB8\xB6\xC0\xBB\\xmas_";  // 크리스마스마을\xmas_
const char kTwinkleName[] = "\xC0\xCC\xC6\xE5\xC5\xCD";                                   // 이펙터, as Lutie names them

// Prontera: the north-west flowerbed (its middle -30, 70; the lamp post at -20, 60 left at the branches' tips), on its
// top (3 up along -y); 0.4 of Lutie's size; its top 50 units over the ground, half the branches 20 across
constexpr float kAt[3] = {-33.0f, -3.0f, 73.0f}, kSize = 0.4f;
constexpr float kReach = 22.0f, kTop = -55.0f, kFoot = 1.0f;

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
        const size_t size = type == 1   ? kModelBytes
                            : type == 2 ? 4 + 80 + 28
                            : type == 3 ? 4 + 80 + 80 + 28 + (v >= 0x200 ? 4 : 0)
                            : type == 4 ? kTwinkleBytes
                                        : 0;
        if (!size || n < p + size) return 0;
        p += size;
    }
    return p;
}

}  // namespace

bool treeMap(const char* fileName) {
    if (!fileName) return false;
    std::string s(fileName);
    for (char& c : s) c = c == '/' ? '\\' : char(std::tolower(static_cast<unsigned char>(c)));
    const size_t cut = s.rfind('\\');
    return (cut == std::string::npos ? s : s.substr(cut + 1)) == "prontera.rsw";
}

std::vector<uint8_t> withTree(const uint8_t* rsw, size_t size) {
    size_t countAt = 0;
    const size_t end = objectsEnd(rsw, size, countAt);
    if (!end) return {};
    std::vector<uint8_t> out(rsw, rsw + end);
    int32_t count = 0;
    std::memcpy(&count, out.data() + countAt, 4);
    count += kTreeModels + kTreeTwinkles;
    std::memcpy(out.data() + countAt, &count, 4);
    for (int i = 0; i < kTreeModels; ++i) {
        const TreeModel& m = kModels[i];
        const std::string file = std::string(kFolder) + m.file;
        put<int32_t>(out, 1);
        name(out, file + std::to_string(i + 1), 40);
        put<int32_t>(out, 2);  // as Lutie's: its animation's kind, speed, no blocking
        put(out, 1.0f);
        put<int32_t>(out, 0);
        name(out, file + ".rsm", 80);
        name(out, m.node, 80);
        for (int a = 0; a < 3; ++a) put(out, kAt[a] + kSize * m.at[a]);
        for (int a = 0; a < 3; ++a) put(out, m.turn[a]);
        for (int a = 0; a < 3; ++a) put(out, kSize * m.size[a]);
    }
    for (int i = 0; i < kTreeTwinkles; ++i) {
        put<int32_t>(out, 4);
        name(out, std::string(kTwinkleName) + std::to_string(i + 1), 80);
        for (int a = 0; a < 3; ++a) put(out, kAt[a] + kSize * kTwinkles[i][a]);
        put<int32_t>(out, 165);
        put(out, 126.0f);
        for (float f : {1.0f, 0.0f, 0.0f, 0.0f}) put(out, f);
    }
    const size_t rest = size - end;
    const size_t tree = out.size();
    out.insert(out.end(), rsw + end, rsw + size);
    if (rest != kNodes * kNodeBytes) return out;  // no quadtree (before 2.1), or not one known
    for (size_t k = 0; k < kNodes; ++k) {  // a box over the tree's ground: its top up to the tree's
        uint8_t* node = out.data() + tree + k * kNodeBytes;
        float b[12];
        std::memcpy(b, node, sizeof b);  // max xyz, min xyz, half, middle
        if (b[3] > kAt[0] + kReach || b[0] < kAt[0] - kReach || b[5] > kAt[2] + kReach || b[2] < kAt[2] - kReach)
            continue;
        b[4] = std::min(b[4], kTop);
        b[1] = std::max(b[1], kFoot);
        b[7] = (b[1] - b[4]) * 0.5f;
        b[10] = (b[1] + b[4]) * 0.5f;
        std::memcpy(node, b, sizeof b);
    }
    return out;
}

}  // namespace uagfx::holiday
