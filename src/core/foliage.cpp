#include "core/foliage.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace uagfx::foliage {

bool leafy(const uint32_t* argb, int width, int height) {
    if (!argb || width < 8 || height < 8) return false;
    uint64_t holes = 0, solid = 0, r = 0, g = 0, b = 0;
    const size_t n = size_t(width) * size_t(height);
    for (size_t i = 0; i < n; ++i) {
        const uint32_t p = argb[i];
        if ((p >> 24) < 128) {
            ++holes;
            continue;
        }
        ++solid;
        r += p >> 16 & 255;
        g += p >> 8 & 255;
        b += p & 255;
    }
    if (!solid) return false;
    const double hole = double(holes) / double(n);
    const double mr = double(r) / solid, mg = double(g) / solid, mb = double(b) / solid;
    // Leaves: holes between them (not a solid wall, not a lone small shape), green over red and blue.
    // 3.0.11-beta.300 (the players: «в пронтере лавочка вместе с травой движется»): and a leaf's green is a yellow one
    // - Prontera's wrought bench (외부소품\pron-bench1-3.bmp: R 20-28, B 32-44) is painted a blue green; the client's
    // 45 leaves' textures have blue at most 2 over red (867 of its trees' and props' textures looked at)
    return hole > 0.12 && hole < 0.85 && mg > mr * 1.08 && mg > mb * 1.15 && mg > 40.0 && mb <= mr + 8.0;
}

namespace {
// By 8 x 8 parts of the picture, a digit each (0-15) how full it is; the maps' trees' pictures (3.0.29-beta.19: the 871
// models' pictures with holes of 54 maps looked at; the nearest other one is 77 from any of these)
constexpr uint64_t kCrowns[][4] = {
    {0x00044000003bb300ull, 0x007cc70002cdcc30ull, 0x05bddb4003aeea30ull, 0x004cc40000064000ull},  // palm frond
    {0x00044000006cc600ull, 0x029cc92004beee91ull, 0x28beed914aeffdb0ull, 0x3befeb40136c9200ull},  // palm crown
    {0x05110000194c5340ull, 0x0779a580049ca710ull, 0x009a69a2068bba60ull, 0x1954851000000000ull},  // cherry
    {0x0242000003e99470ull, 0x07a9ee6106fcdec4ull, 0x5fcdfed81beffb40ull, 0x06bbcfa000026340ull},  // autumn oak
    {0x000100000394b559ull, 0x3bada8842aebff93ull, 0x588dfdc35abdc7a0ull, 0x029a991000011400ull},  // autumn maple
    {0x002600200469a690ull, 0x1bdfefc429bffeb2ull, 0xaecefd735ccddd50ull, 0x1c7daa2001153100ull},  // red maple
    {0x00011000001be6d4ull, 0x7c9feff539decee6ull, 0x06dbdef309effc10ull, 0x06bcd60000003500ull},  // grey maple
    {0x029650000ad969b1ull, 0x0bfeddd739dfffd8ull, 0x5eeffed08deeed80ull, 0x028db91000039700ull},  // dry bush
    {0x029650000ad76940ull, 0x0becda30056cde91ull, 0x7dceaaa027bda140ull, 0x006ca60000039500ull},  // dry bush, thin
    {0x00370040168cb9b4ull, 0x1cdfefc42acefeb2ull, 0xafcefd524dcddd60ull, 0x1c8dbc3001043100ull},  // mountain bush
    {0x005bc70002cfdfb2ull, 0x02dedfe303eedfe3ull, 0x07ffdfe41dfeefe3ull, 0x7ffdfff601245430ull},  // fern
    {0x00000000002bc600ull, 0x05ffff600dffefd1ull, 0x2beffec008fceb50ull, 0x0121310000000000ull},  // round bush
    {0x00129720006eeef5ull, 0x00ceeee5007edee3ull, 0x014dfeb23e655330ull, 0x9eb000b447200075ull},  // fir, snowed
    {0x00029710006eeee5ull, 0x00cdeee5007edde2ull, 0x014ddec32e656330ull, 0x9dc000b447200075ull},  // fir, snowed 2
    {0x0053100000dd5100ull, 0x4aeff6003bfffa00ull, 0x5effea0018e67100ull, 0x0050000000000000ull},  // fir's tip
    {0x00012100009ade20ull, 0x008ffb004efffec3ull, 0x1bffffa106cfff80ull, 0x003fae2000140300ull},  // fir's top
    {0x0330400008cca292ull, 0x05cfeee804dfffb3ull, 0x3aeefe504dbdfc80ull, 0x06169a9200041020ull},  // coral cherry
    {0x0006d400000bfc00ull, 0x009fe20000dfc000ull, 0x01dfe100004ff700ull, 0x0008ff1000008810ull},  // long frond
    {0x00054000006fe300ull, 0x03effd200bffff90ull, 0x0effffd00dffffd1ull, 0x0affff50019dd700ull},  // broad leaf
    {0x05a2a8000aeffdb2ull, 0x4dfeffb58fffffe9ull, 0x4efffff57effffd6ull, 0x59ceeba201147140ull},  // dark rosette
    {0x00790300029e8a40ull, 0x09bae9410ccece70ull, 0x15ffce4009ac7a10ull, 0x2e86ff5001017430ull},  // autumn rosette
    {0x00270030058ba7a4ull, 0x1cdfefc42aceeec2ull, 0x9ecefe635dcddd60ull, 0x1c9dcb4001054200ull},  // wine bush
    {0x0022510007adfc70ull, 0x1ceeeea14eeffec2ull, 0x3ebffff30aecdd71ull, 0x05bdb83000132000ull},  // brown rosette
    {0x222440524698b791ull, 0x29eeee605befffb4ull, 0x6eefeea58ebddf93ull, 0x2266cc6000122120ull},  // vine
    {0x0015430000085651ull, 0x1569ba81168ac7b5ull, 0x169dc97126897980ull, 0x0398870000125000ull},  // wine leaves
    {0x00124100059cec70ull, 0x1bdede913eeffec3ull, 0x3ebffff40aecdc81ull, 0x05bdb94000143100ull},  // frosted bush
    {0x000000001d9c2b70ull, 0x0effeea0088feb80ull, 0x0cefdc3008eeffb0ull, 0x04ddbdc000000000ull},  // yellow roses
};
constexpr int kCrownsOff = 34;  // the digits' differences together: another size of the same picture
}  // namespace

bool crownPicture(const uint32_t* argb, int width, int height) {
    if (!argb || width < 32 || height < 32) return false;
    int full[64] = {};
    for (int y = 0; y < 128; ++y) {
        const uint32_t* line = argb + size_t((y * 2 + 1) * height / 256) * size_t(width);
        for (int x = 0; x < 128; ++x) full[y / 16 * 8 + x / 16] += (line[(x * 2 + 1) * width / 256] >> 24) >= 128;
    }
    for (const auto& c : kCrowns) {
        int off = 0;
        for (int i = 0; i < 64 && off <= kCrownsOff; ++i)
            off += std::abs(std::min(15, (full[i] + 8) / 17) - int(c[i / 16] >> (60 - i % 16 * 4) & 15u));
        if (off <= kCrownsOff) return true;
    }
    return false;
}

float outlineOf(const uint32_t* argb, int width, int height) {
    if (!argb || width <= 0 || height <= 0) return 0.0f;
    constexpr int kSide = 64;
    uint8_t above[kSide] = {};
    int solid = 0, border = 0;
    for (int y = 0; y < kSide; ++y) {
        const uint32_t* line = argb + size_t((y * 2 + 1) * height / (kSide * 2)) * size_t(width);
        uint8_t left = 0;
        for (int x = 0; x < kSide; ++x) {
            const uint8_t here = (line[(x * 2 + 1) * width / (kSide * 2)] >> 24) >= 128;
            solid += here;
            border += (x && here != left) + (y && here != above[x]);
            left = above[x] = here;
        }
    }
    return solid ? float(border) / std::sqrt(float(solid)) : 0.0f;
}

bool animeLeaves(const uint32_t* argb, int width, int height, bool leafy, bool spriteCache) {
    if (spriteCache) return false;
    return leafy ? outlineOf(argb, width, height) >= kBigLeaf && holesPercent(argb, width, height) >= kCrownHoles
                 : crownPicture(argb, width, height);
}

int holesPercent(const uint32_t* argb, int width, int height) {
    if (!argb || width <= 0 || height <= 0) return 0;
    const size_t n = size_t(width) * size_t(height);
    size_t holes = 0;
    for (size_t i = 0; i < n; ++i) holes += (argb[i] >> 24) < 128;
    return int((holes * 100 + n / 2) / n);
}

bool leafyTexture(const uint32_t* argb, int width, int height, bool spriteCache) {
    return !spriteCache && leafy(argb, width, height);
}

float swingAt(float swing, float depth, float fov) {
    const float half = 3.14159265f / 360.0f;  // half a lens, radians a degree
    const float lens = std::tan(kUsualFov * half) / std::tan(std::clamp(fov, 1.0f, 170.0f) * half);
    const float k = depth > 1.0f ? kUsualDepth / depth * lens : kMostSwing;
    return swing * std::min(k, kMostSwing);
}

void crownTurn(int copy, float out[3]) {
    static const float kTurns[kCrownCopies][3] = {{0.5f, 0.8660254f, 0.94f}, {-0.5f, 0.8660254f, 0.88f}};  // 60, 120
    const int k = std::clamp(copy, 0, kCrownCopies - 1);
    for (int a = 0; a < 3; ++a) out[a] = kTurns[k][a];
}

void turnedAbout(const float middle[3], const float turn[3], float p[3]) {
    if (!(turn[2] > 0.0f)) return;
    const float d[3] = {(p[0] - middle[0]) * turn[2], (p[1] - middle[1]) * turn[2], (p[2] - middle[2]) * turn[2]};
    p[0] = middle[0] + d[0] * turn[0] - d[2] * turn[1];
    p[1] = middle[1] + d[1];
    p[2] = middle[2] + d[0] * turn[1] + d[2] * turn[0];
}

bool crownRaised(float leavesBottomY, float nodeBottomY) {
    return nodeBottomY - leavesBottomY >= kStoodLeastLift;
}

void crownStood(int, float out[3]) {
    out[0] = 0.0f;  // the way by the face's own number (stoodWay)
    out[1] = 0.0f;
    out[2] = -kStoodSize;
}

float stoodWay(uint32_t face) { return (face & 1u) != 0u ? -1.0f : 1.0f; }

bool stoodAbout(const float middle[3], const float turn[3], float a[3], float b[3], float c[3], uint32_t face) {
    if (!(turn[2] < 0.0f)) return false;
    const float mid[3] = {(a[0] + b[0] + c[0]) / 3.0f, (a[1] + b[1] + c[1]) / 3.0f, (a[2] + b[2] + c[2]) / 3.0f};
    const float ox = mid[0] - middle[0], oz = mid[2] - middle[2];
    const float len = std::sqrt(ox * ox + oz * oz);
    if (len < 1e-3f) return false;
    // its plane: flat enough?
    const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
    const float nl = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (!(nl > 1e-9f) || std::fabs(n[1]) < kStoodFlat * nl) return false;
    const float axis[3] = {ox / len, 0.0f, oz / len};
    const float size = -turn[2], way = turn[0] != 0.0f ? turn[0] : stoodWay(face);
    for (float* p : {a, b, c}) {
        const float d[3] = {(p[0] - mid[0]) * size, (p[1] - mid[1]) * size, (p[2] - mid[2]) * size};
        const float along = axis[0] * d[0] + axis[1] * d[1] + axis[2] * d[2];
        const float cross[3] = {axis[1] * d[2] - axis[2] * d[1], axis[2] * d[0] - axis[0] * d[2],
                                axis[0] * d[1] - axis[1] * d[0]};
        for (int i = 0; i < 3; ++i) p[i] = mid[i] + axis[i] * along + cross[i] * way;
    }
    return true;
}

}  // namespace uagfx::foliage
