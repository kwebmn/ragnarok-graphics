#pragma once
#include <cstdint>

// 3.0.28-beta.21 (the owner: the game's functions that ask for each point - rewritten; measured 28.12 in the 3D view:
// FUN_004E5E20 7 % of the game's thread, its corners' projection 3.7 % more): a cell of the game's ground worked out
// by ours - its four corners projected in a row, a cell off the screen left there, its colours, all as the game's own
// makes them to the bit (checked against uaRO.exe's own code run beside it)
namespace uagfx::groundcell {

// A corner of the game's cell: 32 bytes - x y z, its colour (b g r a), its texture's u v, its light's u v
constexpr uint32_t kCorner = 0x20, kTexture = 0x84, kLight = 0x88, kRawColour = 0x94, kFaceBytes = 0x98;
// uaRO.exe's own numbers: the ground's light (r g b), 1 where the colours go by it whatever the cell says, whether
// the light goes in one draw with the texture, whether there is any, the renderer
constexpr uint32_t kFactors = 0x7710E4, kAlways = 0x748878, kOneDraw = 0x6B73BC, kLights = 0x6E4BE8;
constexpr uint32_t kRenderer = 0x6EE3D8, kWidth = 0x24, kHeight = 0x28;
// its faces' lists: a face of 32-byte vertices, one of 40-byte ones, each put into its list
constexpr uint32_t kNewFace = 0x4127D0, kNewPair = 0x4128A0, kAddFace = 0x412020, kAddPair = 0x4124B0;

struct View {
    float f0 = 1.0f, f1 = 1.0f;
    int cx = 0, cy = 0;
    float nearZ = 1.0f, k = 1.0f;  // exehot::depthScale
    int width = 0, height = 0;
    float light[3] = {1.0f, 1.0f, 1.0f};  // r g b
    bool always = false;                  // kAlways
};

enum class Seen { Off, Drawn, Odd };  // off the screen; to be drawn; not numbers ours answers for: the game's own

// `out`: four vertices as the game draws them - x y z rhw, the colour, the specular (black, no fog), u v. `cull`: the
// game's third argument
Seen workOut(const View& view, const uint8_t* face, const float matrix[12], bool cull, uint32_t out[32]);

// The vertices with their light's u v in the texture's place (the light a draw of its own), or after it (40 bytes)
void withLight(const uint32_t in[32], const uint8_t* face, uint32_t out[32]);
void withBoth(const uint32_t in[32], const uint8_t* face, uint32_t out[40]);

}  // namespace uagfx::groundcell
