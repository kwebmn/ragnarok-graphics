#include "win/gpu/shaders.hpp"

namespace uagfx::gpu {

const char* shaderSource() {
    return R"HLSL(
cbuffer Params : register(b0) {
    float2 targetSize;
    uint2 stage0;
    uint2 stage1;
    uint alphaTest;
    uint fogEnable;
    float4 fogColor;
    uint colorKey;
    uint uiMode;
    float scale;
    float footprint;
    float4 sourceRect;
    float4 uiPixels;
    float4 sourceClamp;
    float sharpen;
    float twinX;  // uiMode 3 (stage 6): the twin texel origin O and the twin texture's size
    float twinY;
    float twinW;
    float twinH;
    float jitterX;  // part 3 (DLSS): how far the world's geometry moves this frame, in target pixels
    float jitterY;
    float r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11;  // motion only: this view -> the previous one, 4 x 3
    float f0, f1, cx, cy, nearZ, farZ;  // motion only: the game's projection (core/game_camera.hpp)
    // 3.0.13-beta.26: the character's place (core/model_fade.hpp holeOf) - its feet and body's height in game
    // pixels, its depth, its distance from the camera along the ground, the world's up in the view (y, z), the
    // projection's f; holeZ 0: none (.30: set only on the silhouette's draws)
    float holeX, holeY, holeH, holeZ, holeG, holeUy, holeUz, holeF;
};
#ifdef UAGFX_FIXED
// 2.5.16: the draw shader made for one state of the game's draws (core/shader_variants.hpp): its Direct3D 7 stages,
// tests, fog and interface mode as constants - the compiler folds the branches that choose among them away (an old
// Radeon's VLIW cores spend on each branch, and the one shader for every state has many). The buffer stays as it is.
static const uint2 fixedStage0 = uint2(UAGFX_S0X, UAGFX_S0Y);
static const uint2 fixedStage1 = uint2(UAGFX_S1X, UAGFX_S1Y);
static const uint fixedAlphaTest = UAGFX_ALPHA;
static const uint fixedFog = UAGFX_FOG;
static const uint fixedColorKey = UAGFX_KEY;
static const uint fixedUiMode = UAGFX_UI;
#define stage0 fixedStage0
#define stage1 fixedStage1
#define alphaTest fixedAlphaTest
#define fogEnable fixedFog
#define colorKey fixedColorKey
#define uiMode fixedUiMode
#endif
Texture2D tex0 : register(t0);
Texture2D tex1 : register(t1);
// 0.19, modern water: the picture and its depth as they were before the frame's first water (water_ps), and the
// depth with several samples it is copied from (depth_copy_ms_ps). One table of three (kRootScene).
Texture2D sceneColor : register(t2);
Texture2D<float> sceneDepth : register(t3);
Texture2DMS<float> depthMs : register(t4);
// 1.16: the world mirrored under the water (mirror.cpp), for water_ps - the table's fourth
Texture2D mirrorTex : register(t5);
SamplerState samp0 : register(s0);
SamplerState samp1 : register(s1);

// 3.0.29-beta.65 (the owner 1.01 «мне кажется что снег слишком белый»; of the page's three tones «В для аниме-мира и А
// для обычного вида»; [effects] season_snow_tone): the snow's tone in the passes that lay it (core seasons::snowTone) -
// 0 the white of before, 1 soft, 2 bluish, 3 in a warm light; + 4 as the anime world's light has to get them: it
// lifts all that is light (animeShown)
uint snowTone() { return uiMode >> 24; }
// its colour: `wave` 0 the even snow, to 1 the crests of the waves the wind laid in it, to -1 their hollows; `lit` 1
// in the map's light, 0 in its shade
float3 snowColour(uint tone, float wave, float lit) {
    static const float3 kEven[8] = {
        float3(0.930, 0.945, 0.958), float3(0.873, 0.898, 0.929), float3(0.826, 0.861, 0.913),
        float3(0.877, 0.882, 0.890), float3(0.930, 0.945, 0.958), float3(0.790, 0.809, 0.832),
        float3(0.740, 0.767, 0.805), float3(0.785, 0.792, 0.804)};
    static const float3 kHollow[8] = {
        float3(0.930, 0.945, 0.958), float3(0.820, 0.854, 0.911), float3(0.729, 0.781, 0.878),
        float3(0.761, 0.806, 0.899), float3(0.930, 0.945, 0.958), float3(0.732, 0.759, 0.802),
        float3(0.636, 0.678, 0.752), float3(0.670, 0.706, 0.776)};
    static const float3 kCrest[8] = {
        float3(0.930, 0.945, 0.958), float3(0.924, 0.945, 0.962), float3(0.931, 0.952, 0.968),
        float3(0.972, 0.962, 0.925), float3(0.930, 0.945, 0.958), float3(0.845, 0.863, 0.878),
        float3(0.854, 0.871, 0.886), float3(0.885, 0.885, 0.870)};
    static const float kShade[4] = {1.0, 0.96, 0.91, 0.94};
    float3 even = kEven[tone & 7u];
    float3 light = even + (kCrest[tone & 7u] - even) * saturate(wave) + (kHollow[tone & 7u] - even) * saturate(-wave);
    return lerp(float3(0.60, 0.62, 0.68) * kShade[tone & 3u], light, lit);
}

// The distance from the camera of a depth the game's projection gave (water, the effects).
float viewDepth(float d) { return farZ * nearZ / (farZ - d * (farZ - nearZ)); }
// 3.0.4-beta.20: a depth of the own world past the game's far plane as own_ground::depthOf squeezes it (the game's own
// up to farZ - kSqueeze, 10; the rest below 1) back into the view - the far water's bed (water()); the game's as above
float bedDepth(float d) {
    float split = farZ - 10.0;
    float at = (farZ - farZ * nearZ / split) / (farZ - nearZ);
    if (d <= at) return viewDepth(d);
    return split / max(1.0 - (d - at) / (1.0 - at), 0.0001);
}

struct VsIn {
    float4 pos : POSITION;       // x, y in D3D7 pixels, z in [0, 1], rhw
    float4 diffuse : COLOR0;
    float4 specular : COLOR1;    // alpha = vertex fog factor
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
};
struct PsIn {
    float4 pos : SV_Position;
    float4 diffuse : COLOR0;
    float4 specular : COLOR1;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
};

// D3D7 puts pixel centres on integer coordinates, D3D12 on half-integers, and the target is `scale` times the
// game's size: a game x lands at x * scale + 0.5 (stage 3 spec §4; at scale 1 that is calibration.md §3).
PsIn draw_vs(VsIn i) {
    PsIn o;
    // 3.0.19-beta.13 (R-R3DHTC, the 3D view: a model's corner behind the camera drew a slab across the screen): a
    // vertex behind the camera (its RHW below 0) taken as it is too - the card then cuts the triangle at the near plane
    float w = abs(i.pos.w) > 1e-7 ? 1.0 / i.pos.w : 1.0;
    float gx = i.pos.x;
    // 0.64: the leaves the wind sways (core/foliage.cpp's sway) - a world draw of leaves: twinX the swing (game
    // pixels), twinY the draw's bottom, twinW its height, twinH the time; the top swings, the trunk stays.
    if (uiMode == 0 && twinX > 0.0) {
        float up = saturate((twinY - i.pos.y) / max(twinW, 1.0));
        float wave = sin(twinH * 1.6 + i.pos.x * 0.013 + i.pos.y * 0.007) * 0.7 +
                     sin(twinH * 2.9 + i.pos.x * 0.031) * 0.3;
        gx += twinX * up * up * wave;
    }
    float gy = i.pos.y;
    float gz = i.pos.z;
    float x = (gx * scale + 0.5 + jitterX) * 2.0 / targetSize.x - 1.0;
    float y = 1.0 - (gy * scale + 0.5 + jitterY) * 2.0 / targetSize.y;
    o.pos = float4(x * w, y * w, gz * w, w);
    o.diffuse = i.diffuse;
    o.specular = i.specular;
    o.uv0 = i.uv0;
    o.uv1 = i.uv1;
    return o;
}

// 3.0.5-beta.13 (the user: «Швы на видеокарте»): a piece of a strip across the ground's seams, kept in the card's
// memory in the world's places (core/seams.hpp Store) - the camera put on it here as applySeams put it on the
// processor, a little towards the camera, then as draw_vs; its fog from its cell's four corners this frame by each
// one's share kept with the vertex. An instance a piece: its slot's first vertex and index, its indices (the
// instance's corners past them draw nothing) and the corners' fog. Direct3D 11's (its slots t6, t7 of the vertex
// shader's own).
Buffer<uint4> seamVertices : register(t6);  // three a vertex (core/seams.hpp CardVertex)
Buffer<uint> seamIndices : register(t7);
struct SeamIn {
    uint corner : SV_VertexID;
    uint4 piece : TEXCOORD0;
};
float4 colourOf(uint c) {  // a Direct3D 7 colour (A8R8G8B8) as a vertex's COLOR reads it
    return float4(float((c >> 16) & 255), float((c >> 8) & 255), float(c & 255), float(c >> 24)) / 255.0;
}
PsIn seam_vs(SeamIn i) {
    PsIn o = (PsIn)0;
    o.pos = float4(2.0, 2.0, 0.5, 1.0);  // past the target's right
    if (i.corner >= i.piece.z) return o;
    uint at = (i.piece.x + seamIndices.Load(int(i.piece.y + i.corner))) * 3;
    uint4 a = seamVertices.Load(int(at));
    uint4 b = seamVertices.Load(int(at + 1));
    uint4 c = seamVertices.Load(int(at + 2));
    // into the view: the world less the camera's place, through the inverse of its ways (r0-r8, the view's in the
    // world, its rows) - the inverse's columns the rows' crossings over the determinant
    float3 ra = float3(r0, r1, r2), rb = float3(r3, r4, r5), rc = float3(r6, r7, r8);
    float3 w = asfloat(a.xyz) - float3(r9, r10, r11);
    float3 v = float3(dot(w, cross(rb, rc)), dot(w, cross(rc, ra)), dot(w, cross(ra, rb))) / dot(ra, cross(rb, rc));
    float zv = max(v.z, nearZ + 0.01);
    float gx = v.x / zv * f0 + cx;
    float gy = v.y / zv * f1 + cy;
    float zd = max(zv - 0.15, nearZ + 0.005);  // on its cell's surface, not under it
    float gz = farZ * (1.0 - nearZ / zd) / (farZ - nearZ);
    float x = (gx * scale + 0.5 + jitterX) * 2.0 / targetSize.x - 1.0;
    float y = 1.0 - (gy * scale + 0.5 + jitterY) * 2.0 / targetSize.y;
    o.pos = float4(x * zv, y * zv, gz * zv, zv);
    o.diffuse = colourOf(a.w);
    o.specular = colourOf(c.x);
    float4 share = float4(float(c.y & 65535), float(c.y >> 16), float(c.z & 65535), float(c.z >> 16)) / 65535.0;
    uint f = i.piece.w;
    float4 corners = float4(float(f & 255), float((f >> 8) & 255), float((f >> 16) & 255), float(f >> 24));
    o.specular.a = floor(dot(share, corners) + 0.5) / 255.0;  // whole steps of 255, as the game's
    o.uv0 = asfloat(b.xy);
    o.uv1 = asfloat(b.zw);
    return o;
}

// 3.0.20-beta.10 (the owner's «делай все сразу»: «Моделі нашим рендером» in Direct3D 11, the card's way): the game's
// still models kept on the card in the world's places (game_models11.cpp) - an instance a face: its number in the
// faces' buffer (t6, five uint4 a face: each corner's x y z with its colour, the corners' texture coordinates, the
// face's flags - 1 two-sided, 2 its node mirrored). Put into the view and onto the screen as the processor's way
// (core/game_models_place: own_ground's toView over the camera's inverse, placeView, the game's depth); a corner
// behind the eye drops the face (3.0.20-beta.21: cut by the card - modelClip), the game's culling by its turn; then
// as draw_vs. The camera and the projection in r0-r11 and f0-farZ as seam_vs's; the fog's line in holeX, holeY (the
// specular's alpha by the view depth), its colour's bits in holeH (holeZ 0: no silhouette)
struct ModelIn {
    uint corner : SV_VertexID;
    uint face : TEXCOORD0;
};
float3 modelView(float3 w) {
    float3 ra = float3(r0, r1, r2), rb = float3(r3, r4, r5), rc = float3(r6, r7, r8);
    float3 d = w - float3(r9, r10, r11);
    return float3(dot(d, cross(rb, rc)), dot(d, cross(rc, ra)), dot(d, cross(ra, rb))) / dot(ra, cross(rb, rc));
}
// 3.0.20-beta.14 (stage 4): a moving node's corner (its own space) into the view by its matrix this frame - the game's
// own (FUN_00409720 of its keys' and its parent's), 4 x 3 as three uint4 in t6 from asuint(holeG) on
float3 modelMoved(float3 p, float4 a, float4 b, float4 c) {
    return p.x * a.xyz + p.y * float3(a.w, b.x, b.y) + p.z * float3(b.z, b.w, c.x) + float3(c.y, c.z, c.w);
}
float modelDepth(float zd) {  // own_ground depthFromInverse: the game's, past farZ - 10 squeezed below 1
    float a = farZ / (farZ - nearZ), b = farZ * nearZ / (farZ - nearZ), split = farZ - 10.0;
    if (zd <= split) return a - b / zd;
    float at = a - b / split;
    return min(at + (1.0 - at) * (1.0 - split / zd), 0.99999994);
}
// 3.0.20-beta.21 (R-AKKMN4 «отчет с пробелами в стенах»: in the 3D view, close to a wall, a face with a corner behind
// the eye was left out whole - as the game's own draw leaves it): a corner straight into the card's clip space - the
// screen's x and y and the depth times the view's z, w the view's z, none divided - so the card cuts a face at the near
// plane itself (z 0 there: a z - b at the near plane); the same place as the screen's for a corner in front
float4 modelClip(float3 v) {
    float kx = 2.0 * scale / targetSize.x, ky = 2.0 * scale / targetSize.y;
    float bx = (cx * scale + 0.5 + jitterX) * 2.0 / targetSize.x - 1.0;
    float by = 1.0 - (cy * scale + 0.5 + jitterY) * 2.0 / targetSize.y;
    float a = farZ / (farZ - nearZ), b = farZ * nearZ / (farZ - nearZ);
    float zw = v.z <= farZ - 10.0 ? a * v.z - b : modelDepth(v.z) * v.z;
    return float4(kx * f0 * v.x + bx * v.z, by * v.z - ky * f1 * v.y, zw, v.z);
}
// 3.0.20-beta.33 (the owner's «6,7,8,9», 8 - the leaves on the card too): a camera given (view -> world, 4 x 3 as
// three float4 in r0-r11's order) - the leaves' own in t6 (leaf_vs: their look's numbers in r0-r5, as the game's)
float3 viewBy(float3 w, float4 a, float4 b, float4 c) {
    float3 ra = a.xyz, rb = float3(a.w, b.x, b.y), rc = float3(b.z, b.w, c.x);
    float3 d = w - float3(c.y, c.z, c.w);
    return float3(dot(d, cross(rb, rc)), dot(d, cross(rc, ra)), dot(d, cross(ra, rb))) / dot(ra, cross(rb, rc));
}
// 3.0.20-beta.51 (the owner's «делай 1-9», 4 - denser crowns in the 3D view): a still tree's leaves drawn twice more,
// turned about the crown's middle's upright line (r6-r8 the middle) and a little smaller - the flat cards' edges and
// gaps, seen from the eyes' level, closed. 3.0.28-beta.27: the turn by the face's copy (core gamemodels::leafFaces,
// kCardLeafTurned, kCardLeafStood): all of a tree's copies are one draw
// a copy's turn: its cosine, its sine, its size - a size under 0 a stood one's (leafStood)
float3 leafTurn(uint slot) {
    if (slot == 4093u) return float3(0.5, 0.8660254, 0.94);  // a sixth of a turn
    return slot == 4094u ? float3(-0.5, 0.8660254, 0.88) : float3(0.0, 0.0, -0.85);
}
float3 leafTurned(float3 w, float3 turn) {
    if (turn.z <= 0.0) return w;
    float3 d = (w - float3(r6, r7, r8)) * turn.z;
    return float3(r6 + d.x * turn.x - d.z * turn.y, r7 + d.y, r8 + d.x * turn.y + d.z * turn.x);
}
// 3.0.20-beta.73 (the owner on the 3D view: «деревья очень примитивные ... это не деревья»; [view3d] crown_volume):
// a tree's leaves are flat plates in tiers, made for the view from above; from the eyes' level they are seen edge-on,
// the sky between them. A leaf face drawn again stood up - turned a right angle about the line from the crown's
// middle's upright line through the face's own middle, laid flat, `size` of its own about its middle: the tiers get a
// body. Tried on the game's own trees from the eyes' level and from above (across the line too: spikes - left out).
// 3.0.20-beta.79 (the owner's verdict on the trial: «доработать»): beta.73 drew two copies a face, one up and one
// down - both in the same plane, the second the first's mirror over it: every fin twice as thick, the crown a wall of
// leaves. Now one, up (1) or down (-1) by the face's own number (leafWay): the same body, half the leaves.
// False - no copy of this face: it lies on the trunk's own line, or it stands already (its plane's upright share
// under 0.6: a bush's upright leaf, a hanging frond)
float leafWay(uint face) { return (face & 1u) != 0u ? -1.0 : 1.0; }
bool leafStood(inout float3 a, inout float3 b, inout float3 c, float way, float size) {
    float3 mid = (a + b + c) / 3.0;
    float2 outward = mid.xz - float2(r6, r8);
    float len = length(outward);
    float3 n = cross(b - a, c - a);
    float nl = length(n);
    bool stands = len >= 1e-3 && nl > 1e-9 && abs(n.y) >= 0.6 * nl;
    if (stands) {
        float3 axis = float3(outward.x / len, 0.0, outward.y / len);
        float3 da = (a - mid) * size, db = (b - mid) * size, dc = (c - mid) * size;
        a = mid + axis * dot(axis, da) + cross(axis, da) * way;
        b = mid + axis * dot(axis, db) + cross(axis, db) * way;
        c = mid + axis * dot(axis, dc) + cross(axis, dc) * way;
    }
    return stands;
}
// model_vs's corner; `leaf` (leaf_vs): the camera from t6 at asuint(holeF), and the wind's sway as draw_vs's - the
// tree's bottom and height on the screen in twinY, twinW, its swing twinX, the time twinH
PsIn modelCorner(ModelIn i, bool leaf) {
    PsIn o = (PsIn)0;
    o.pos = float4(2.0, 2.0, 0.5, 1.0);  // past the target's right: the face left out
    uint at = (i.face & 0xFFFFFu) * 5;  // 3.0.20-beta.14: its moving node's place in the frame's list above (from 1)
    uint slot = i.face >> 20;
    float3 turn = float3(0.0, 0.0, 0.0);
    if (leaf && slot >= 4093u) {  // kCardLeafTurned, kCardLeafStood
        turn = leafTurn(slot);
        slot = 0u;
    }
    uint4 c0 = seamVertices.Load(int(at));
    uint4 c1 = seamVertices.Load(int(at + 1));
    uint4 c2 = seamVertices.Load(int(at + 2));
    uint4 t0 = seamVertices.Load(int(at + 3));
    uint4 t1 = seamVertices.Load(int(at + 4));
    float3 v0, v1, v2;
    if (slot == 0u && leaf) {
        uint k = asuint(holeF);
        float4 ca = asfloat(seamVertices.Load(int(k)));
        float4 cb = asfloat(seamVertices.Load(int(k + 1u)));
        float4 cc = asfloat(seamVertices.Load(int(k + 2u)));
        float3 w0 = asfloat(c0.xyz), w1 = asfloat(c1.xyz), w2 = asfloat(c2.xyz);
        if (turn.z < 0.0) {  // 3.0.20-beta.73: a stood copy - none of a face that stands already
            if (!leafStood(w0, w1, w2, leafWay(i.face), -turn.z)) return o;
        } else {
            w0 = leafTurned(w0, turn);
            w1 = leafTurned(w1, turn);
            w2 = leafTurned(w2, turn);
        }
        v0 = viewBy(w0, ca, cb, cc);
        v1 = viewBy(w1, ca, cb, cc);
        v2 = viewBy(w2, ca, cb, cc);
    } else if (slot == 0u) {
        v0 = modelView(asfloat(c0.xyz));
        v1 = modelView(asfloat(c1.xyz));
        v2 = modelView(asfloat(c2.xyz));
    } else {
        uint m = asuint(holeG) + (slot - 1u) * 3u;
        float4 ma = asfloat(seamVertices.Load(int(m)));
        float4 mb = asfloat(seamVertices.Load(int(m + 1u)));
        float4 mc = asfloat(seamVertices.Load(int(m + 2u)));
        v0 = modelMoved(asfloat(c0.xyz), ma, mb, mc);
        v1 = modelMoved(asfloat(c1.xyz), ma, mb, mc);
        v2 = modelMoved(asfloat(c2.xyz), ma, mb, mc);
    }
    // 3.0.20-beta.21: a face all behind the near plane left out; one across it cut by the card (modelClip); its turn
    // by the view's triple product (the eye at 0: core gamemodels::turnedInView) - the game's on the screen for corners
    // in front
    if (v0.z <= nearZ && v1.z <= nearZ && v2.z <= nearZ) return o;
    bool turned = -f0 * f1 * dot(v0, cross(v1, v2)) > 0.0;
    // (3.0.20-beta.73: a stood leaf copy is seen from both its sides - its other side is the crown's body too)
    if ((t1.z & 1u) == 0u && turned == ((t1.z & 2u) != 0u) && !(leaf && slot == 0u && turn.z < 0.0)) return o;
    float3 v = i.corner == 0 ? v0 : (i.corner == 1 ? v1 : v2);
    uint tint = i.corner == 0 ? c0.w : (i.corner == 1 ? c1.w : c2.w);
    o.pos = modelClip(v);
    o.diffuse = colourOf(tint);
    float haze = clamp(floor(holeX + holeY * v.z + 0.5), 0.0, 255.0);
    o.specular = colourOf((uint(haze) << 24) | (asuint(holeH) & 0xFFFFFFu));
    o.uv0 = i.corner == 0 ? asfloat(t0.xy) : (i.corner == 1 ? asfloat(t0.zw) : asfloat(t1.xy));
    o.uv1 = float2(0.0, 0.0);
    if (leaf && twinX > 0.0 && v.z > nearZ) {  // the wind's sway, draw_vs's: the crown's top swings, its trunk stays
        float gx = v.x / v.z * f0 + cx, gy = v.y / v.z * f1 + cy;  // its place on the game's screen
        float up = saturate((twinY - gy) / max(twinW, 1.0));
        float wave = sin(twinH * 1.6 + gx * 0.013 + gy * 0.007) * 0.7 + sin(twinH * 2.9 + gx * 0.031) * 0.3;
        o.pos.x += twinX * up * up * wave * (2.0 * scale / targetSize.x) * v.z;
    }
    return o;
}
PsIn model_vs(ModelIn i) { return modelCorner(i, false); }
PsIn leaf_vs(ModelIn i) { return modelCorner(i, true); }

// 3.0.20-beta.23 (the owner's «берем», item 1 - «Своя земля» on the card): a map's own ground kept on the card in its
// file's places (core/own_ground_card Layout in t6: two uint4 a vertex, then the colours and the strips' blends four a
// uint4), a vertex its number in the picture's indices - put as the processor puts it (own_ground_card putVertex,
// the same sums: into the view by the camera, the smooth ground eased onto the plain one, a strip's depth a
// little nearer, the fog by its line); the game's depth on the squeeze's near side, the squeezed one past it - the card
// cuts a triangle at the squeeze (SV_ClipDistance0.x) and at the near plane (.y), each piece one depth. The camera and
// the projection in r0-r11 and f0-farZ; the fog's line in holeX, holeY, its colour's bits in holeH (holeZ 0: no
// silhouette); holeG the vertices on the card, holeUy the smooth mesh's (as uint), eased from holeUz to holeF; sharpen
// the draw's bits (as uint - the hills' light alone reads it, never on the own ground; twin is the materials' sun):
// its layer, past the squeeze 4, the map's axes turned 8 x, 16 y, 32 z, 64 the near ring alone (3.0.24-beta.62), 256
// a room's shell
struct GroundOut {
    float4 pos : SV_Position;
    float4 diffuse : COLOR0;
    float4 specular : COLOR1;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    float4 cut : SV_ClipDistance0;
};
float3 groundView(float3 f, uint bits) {
    float3 turn = float3((bits & 8u) != 0u ? -1.0 : 1.0, (bits & 16u) != 0u ? -1.0 : 1.0,
                         (bits & 32u) != 0u ? -1.0 : 1.0);
    return modelView(f * turn);
}
// 3.0.29-beta.64 (own_ground_card beamDrawn): a beam drawn up into its ceiling - its corner's plain height - as the eye
// comes up to that: from over a room it hung across it as a dark bar
static const float kBeamGone = 4.0, kBeamWhole = 12.0;
float beamDrawn(float height, float to, float eye) {
    return to + (height - to) * smoothstep(kBeamGone, kBeamWhole, eye - to);
}
GroundOut ground_vs(uint id : SV_VertexID) {
    GroundOut o;
    uint bits = asuint(sharpen);
    uint layer = bits & 3u;
    uint total = asuint(holeG);
    uint4 a = seamVertices.Load(int(id * 2u));
    uint4 b = seamVertices.Load(int(id * 2u + 1u));
    uint4 colours = seamVertices.Load(int(total * 2u + id / 4u));
    uint4 blends = seamVertices.Load(int(total * 2u + (total + 3u) / 4u + id / 4u));
    uint k = id & 3u;
    uint colour = k == 0u ? colours.x : (k == 1u ? colours.y : (k == 2u ? colours.z : colours.w));
    uint blend = k == 0u ? blends.x : (k == 1u ? blends.y : (k == 2u ? blends.z : blends.w));
    float3 f = asfloat(a.xyz);
    float plain = asfloat(a.w);
    // 3.0.24-beta.78 (the owner: «дымка - ее надо убрать»; own_ground::bendDrop, card::putVertex): the far land bent
    // under the horizon - past sourceClamp.x down (+y in the file's places) by sourceClamp.y times the square of how
    // far past it lies from the eye (r9-r11 in the world: its file places by the axes' turn)
    if (sourceClamp.y > 0.0) {
        float ex = (bits & 8u) != 0u ? -r9 : r9, ez = (bits & 32u) != 0u ? -r11 : r11;
        float past = max(length(float2(f.x - ex, f.z - ez)) - sourceClamp.x, 0.0);
        float drop = sourceClamp.y * past * past;
        f.y += drop;
        plain += drop;
    }
    if ((bits & 256u) != 0u) f.y = beamDrawn(f.y, plain, (bits & 16u) != 0u ? -r10 : r10);
    float3 v = groundView(f, bits);
    if (id < asuint(holeUy) && v.z > holeUz) {  // the smooth ground eased onto the plain one as it nears the change
        float e = min((v.z - holeUz) / (holeF - holeUz), 1.0);
        float m = e * e * (3.0 - 2.0 * e);
        v = groundView(float3(f.x, f.y + (plain - f.y) * m, f.z), bits);
    }
    float zd = v.z;
    float lift = layer == 2u ? 0.05 : (layer == 1u ? 0.12 : 0.0);  // 3 (3.0.27-beta.46): card::kLift
    float zl = lift > 0.0 ? max(zd - lift, nearZ + 0.005) : zd;
    float da = farZ / (farZ - nearZ), db = farZ * nearZ / (farZ - nearZ), split = farZ - 10.0;
    bool beyond = (bits & 4u) != 0u;
    float zw = lift > 0.0 ? (da - db / zl) * zd : da * zd - db;
    if (beyond) {
        float at = da - db / split;
        zw = min(at + (1.0 - at) * (1.0 - split / zl), 0.99999994) * zd;
    }
    float kx = 2.0 * scale / targetSize.x, ky = 2.0 * scale / targetSize.y;
    float bx = (cx * scale + 0.5 + jitterX) * 2.0 / targetSize.x - 1.0;
    float by = 1.0 - (cy * scale + 0.5 + jitterY) * 2.0 / targetSize.y;
    o.pos = float4(kx * f0 * v.x + bx * zd, by * zd - ky * f1 * v.y, zw, zd);
    o.cut = float4(beyond ? zd - split : split - zd, zd - nearZ, 1.0, 1.0);
    // 3.0.24-beta.62 (the near ring alone, «Своя земля» off): the map's own ground (before the third mesh, holeZ's
    // first vertex in sourceClamp.z) cut nearer than the 3D view's sight (sourceClamp.w) - the game draws its own there
    if ((bits & 64u) != 0u && id < asuint(sourceClamp.z)) o.cut.z = zd - sourceClamp.w;
    o.diffuse = colourOf(colour);
    float haze = clamp(floor(holeX + holeY * zd + 0.5), 0.0, 255.0);
    uint tint = layer == 0u || layer == 3u ? (asuint(holeH) & 0xFFFFFFu) : (blend & 0xFFFFFFu);
    o.specular = colourOf((uint(haze) << 24) | tint);
    o.uv0 = asfloat(b.xy);
    o.uv1 = asfloat(b.zw);
    return o;
}

float4 arg(uint a, float4 diffuse, float4 current, float4 tex, float4 specular) {
    uint sel = a & 15;
    float4 v = float4(1, 1, 1, 1);  // TFACTOR: the client never sets it, D3D7's default is white
    if (sel == 0) v = diffuse;
    else if (sel == 1) v = current;
    else if (sel == 2) v = tex;
    else if (sel == 4) v = specular;
    if (a & 16) v = 1.0 - v;   // COMPLEMENT
    if (a & 32) v = v.aaaa;    // ALPHAREPLICATE
    return v;
}

float4 combine(uint op, float4 a1, float4 a2, float4 diffuse, float4 tex, float4 current) {
    switch (op) {
        case 2: return a1;                                  // SELECTARG1
        case 3: return a2;                                  // SELECTARG2
        case 4: return a1 * a2;                             // MODULATE
        case 5: return saturate(a1 * a2 * 2);               // MODULATE2X
        case 6: return saturate(a1 * a2 * 4);               // MODULATE4X
        case 7: return saturate(a1 + a2);                   // ADD
        case 8: return saturate(a1 + a2 - 0.5);             // ADDSIGNED
        case 9: return saturate((a1 + a2 - 0.5) * 2);       // ADDSIGNED2X
        case 10: return saturate(a1 - a2);                  // SUBTRACT
        case 11: return saturate(a1 + a2 - a1 * a2);        // ADDSMOOTH
        case 12: return lerp(a2, a1, diffuse.a);            // BLENDDIFFUSEALPHA
        case 13: return lerp(a2, a1, tex.a);                // BLENDTEXTUREALPHA
        case 14: return a1;                                 // BLENDFACTORALPHA, factor alpha 1
        case 15: return saturate(a1 + a2 * (1 - tex.a));    // BLENDTEXTUREALPHAPM
        case 16: return lerp(a2, a1, current.a);            // BLENDCURRENTALPHA
        case 18: return saturate(a1 + a1.aaaa * a2);        // MODULATEALPHA_ADDCOLOR
        case 19: return saturate(a1 * a2 + a1.aaaa);        // MODULATECOLOR_ADDALPHA
        case 20: return saturate((1 - a1.aaaa) * a2 + a1);  // MODULATEINVALPHA_ADDCOLOR
        case 21: return saturate((1 - a1) * a2 + a1.aaaa);  // MODULATEINVCOLOR_ADDALPHA
    }
    return current;
}

float4 stage(uint2 s, float4 diffuse, float4 specular, float4 current, float4 tex) {
    uint colorOp = s.x & 255, colorArg1 = (s.x >> 8) & 255, colorArg2 = (s.x >> 16) & 255, alphaOp = s.x >> 24;
    uint alphaArg1 = s.y & 255, alphaArg2 = (s.y >> 8) & 255;
    float3 rgb = combine(colorOp, arg(colorArg1, diffuse, current, tex, specular),
                         arg(colorArg2, diffuse, current, tex, specular), diffuse, tex, current).rgb;
    float a = current.a;  // ALPHAOP DISABLE with COLOROP on: the alpha so far passes through
    if (alphaOp != 1)
        a = combine(alphaOp, arg(alphaArg1, diffuse, current, tex, specular),
                    arg(alphaArg2, diffuse, current, tex, specular), diffuse, tex, current).a;
    return float4(rgb, a);
}

bool passes(uint func, float a, float ref) {
    switch (func) {
        case 1: return false;
        case 2: return a < ref;
        case 3: return a == ref;
        case 4: return a <= ref;
        case 5: return a > ref;
        case 6: return a != ref;
        case 7: return a >= ref;
    }
    return true;
}

// Interface draws at k > 1 (stage 3 spec §6, review C1): target pixel p belongs to game
// pixel floor(p / k) and shows the game pixels it overlaps, each sampled exactly where Direct3D 7 sampled it (target
// g * k + 0.5) - never past the quad. Returns the two game pixels and the weight of the second.
float3 uiTaps(float p, float first, float last) {
    if (uiMode == 1) {  // sharp: k x k blocks, a one-pixel area blend where a game pixel edge crosses the pixel
        float g = clamp(floor(p / scale + 1e-4), first, last);
        float next = min(g + 1.0, last);
        return float3(g, next, next > g ? saturate(p + 1.0 - (g + 1.0) * scale) : 0.0);
    }
    float a = (p + 0.5) / scale - 0.5;  // smooth: bilinear between game pixel centres
    float g = floor(a);
    return float3(clamp(g, first, last), clamp(g + 1.0, first, last), a - g);
}

// Game pixel (gx, gy) as Direct3D 7 sampled it, premultiplied so a transparent neighbour does not darken an edge.
float4 uiTexel(float2 uv, float2 du, float2 dv, float2 pos, float gx, float gy) {
    float2 at = uv + du * (gx * scale + 0.5 - pos.x) + dv * (gy * scale + 0.5 - pos.y);
    float4 t = tex0.SampleGrad(samp0, at, du * scale, dv * scale);
    return float4(t.rgb * t.a, t.a);
}

float4 uiSample(float2 uv, float2 du, float2 dv, float2 pos) {
    float2 p = floor(pos);
    float3 x = uiTaps(p.x, uiPixels.x, uiPixels.z);
    float3 y = uiTaps(p.y, uiPixels.y, uiPixels.w);
    float4 top = lerp(uiTexel(uv, du, dv, pos, x.x, y.x), uiTexel(uv, du, dv, pos, x.y, y.x), x.z);
    float4 bottom = lerp(uiTexel(uv, du, dv, pos, x.x, y.y), uiTexel(uv, du, dv, pos, x.y, y.y), x.z);
    float4 c = lerp(top, bottom, y.z);
    return c.a > 0.0 ? float4(c.rgb / c.a, c.a) : float4(0.0, 0.0, 0.0, 0.0);
}

// Stage 6 (crisp text spec §3, §6): a window tile drawn from its twin. Target pixel p shows texel p - O of the
// tile's twin texture - one texel per pixel; past the texture the last column and row repeat. The twin is
// premultiplied; the game's blending wants the plain colour.
float4 twinTexel(float2 pos) {
    float2 t = clamp(floor(pos) - float2(twinX, twinY), float2(0.0, 0.0), float2(twinW, twinH) - 1.0);
    float4 c = tex0.Load(int3(int2(t), 0));
    return c.a > 0.0 ? float4(c.rgb / c.a, c.a) : float4(0.0, 0.0, 0.0, 0.0);
}

// 0.22.6, the map's baked light (the ground's lightmap): 8x8 texel cells in 256x256 atlases, the tile showing the
// middle 6x6 and the border texels its neighbours' (0x4e32e5). RO bakes the torches' coloured light (RGB) as sparse
// dots and the cells are coarse: magnified they show as blotches with edges. Blurred within the cell - the colour
// much, the shadow (alpha) a little.
// 3.0.4-beta.26: any such atlas (the own ground's is 2048 wide): its size from the texture itself
float4 smoothLightmap(float2 uv, float4 sharp) {
    float2 size;
    tex1.GetDimensions(size.x, size.y);
    float2 t = uv * size;
    float2 lo = floor(t / 8.0) * 8.0 + 0.5;
    float2 hi = lo + 7.0;
    // 3.0.5-beta.24 (the light 1.1 ms of a Radeon 610M's 16.5 on «Середні»): four taps a step of 1.06 texels each way
    // diagonally - as wide a blur as the nine of the 1-2-1 tent 1.5 apart (each axis's spread 1.125 texels squared)
    float4 sum = float4(0.0, 0.0, 0.0, 0.0);
    [unroll] for (int tap = 0; tap < 4; ++tap) {
        float2 aside = float2((tap & 1) != 0 ? 1.06 : -1.06, (tap & 2) != 0 ? 1.06 : -1.06);
        sum += tex1.SampleLevel(samp1, clamp(t + aside, lo, hi) / size, 0);
    }
    float4 soft = sum * 0.25;
    return float4(soft.rgb, lerp(sharp.a, soft.a, 0.3));
}

// 0.71, the ground's relief: its picture's brightness as height (the dark cracks low), its slope across a texel
// turned into the screen's directions (du, dv: the texture's steps a pixel) and lit from up left - a factor about 1
// for the ground's colour; strength uiPixels.x (a world draw has no interface quad). 1.5.10: uiPixels.y the game
// texture's width - its slope taken across one of the game's texels, so that an AI picture (2 or 4 times as many,
// smooth between them) under it keeps the relief the game's texture gives (x4 had a quarter of it).
#ifndef UAGFX_SAFE  // 0.76: the newest features, left out when a compiler will not take them (pipeline.cpp)
float relief(float2 uv, float2 du, float2 dv, float seen) {
    float w, h;
    tex0.GetDimensions(w, h);
    float2 size = float2(w, h);
    const float k = uiPixels.y > 0.0 ? max(1.0, floor(w / uiPixels.y + 0.5)) : 1.0;  // AI texels a game texel
    float2 tx = du * size, ty = dv * size;  // texels a screen pixel
    float area = abs(tx.x * ty.y - tx.y * ty.x);
    // 2.6.6: not nearer than a screen pixel - the texture seen smaller than its texels (uaRO's are 1024 a side) is
    // sampled from a blurred mip, where a texel either way gave nearly the same height and no relief at all
    float2 o = max(k, sqrt(area)) / size;
    const float3 luma = float3(0.2126, 0.7152, 0.0722);
    // 3.0.5-beta.24 (the user: «делать» - the relief 1.6 ms of a Radeon 610M's 16.5 on «Середні»): three plain taps,
    // the place and a step right and down, filtered alike at the mip level the larger of the pixel's steps asks - the
    // four anisotropic taps either side cost the most of it; the slope taken forward (half a step aside), a little
    // softer where the ground is seen at a slant (and faded there by `seen`)
    float lod = 0.5 * log2(max(max(dot(tx, tx), dot(ty, ty)), 1e-8));
    float hc = dot(tex0.SampleLevel(samp0, uv, lod).rgb, luma);
    float hr = dot(tex0.SampleLevel(samp0, uv + float2(o.x, 0.0), lod).rgb, luma);
    float hd = dot(tex0.SampleLevel(samp0, uv + float2(0.0, o.y), lod).rgb, luma);
    // The height across a game texel (or a screen pixel) against the picture's texels a screen pixel (tx, ty) and
    // their area: the texels go out, the relief the game's texture gives.
    float2 g = float2(hr - hc, hd - hc);
    float2 gs = float2(dot(g, tx), dot(g, ty)) / sqrt(max(area, 1e-6));
    // 2.2.2: a face seen nearly edge-on or its texture stretched (a step's side: the texels a pixel nearly in one
    // line, their area near nothing) had its slope blown up - dark and light flickered there as the camera turned: the
    // relief fades out where the pixel sees it poorly (shade()'s measure; a slope clamp would not help: the light
    // below is at its limits from |gs| 0.05 on)
    gs *= seen;
    float3 n = normalize(float3(-gs * 3.5 * uiPixels.x, 1.0));
    const float3 light = float3(-0.4706, -0.5752, 0.6690);  // normalised (-0.45, -0.55, 0.64)
    // 0.83.1: mostly darker on the sides away from the light - lit sides brightened little: light ground (paved
    // squares) went white at 1.3
    return clamp(dot(n, light) / light.z, 0.7, 1.1);
}
#endif

// 3.0.16-beta.29 ([effects] sharp_sprites, Korangar's idea): a character's sprite close up - each of its texels a
// clean square, the edge between two blended over one screen pixel only (the texel's place moved towards its middle
// by how many screen pixels a texel spans; the bilinear filter does the rest). A texel smaller than a pixel: the
// place as it was - far off the same picture as before. The draw's bit 29 of stage0.y.
float2 sharpTexel(float2 uv, float2 du, float2 dv) {
    float w, h;
    tex0.GetDimensions(w, h);
    float2 size = float2(w, h);
    float2 t = uv * size;
    float2 span = max((abs(du) + abs(dv)) * size, float2(1e-4, 1e-4));  // texels a screen pixel (fwidth, no branch)
    float2 f = frac(t) - 0.5;
    return (floor(t) + 0.5 + clamp(f / span, -0.5, 0.5)) / size;
}

#ifndef UAGFX_SAFE
// 1.17, living characters (draw.cpp spriteConstants): a sprite of a character or a monster lit by the sun as a body.
// 2.6.4: its silhouette seen from a little way off - its alpha 3 and 6 of the game's texels around, eight ways - as a
// height, whose slope is a normal across the whole figure: the side towards the sun (twinX, twinY on the screen, twinW
// its height) lighter and warmer, the far side in a soft shade. (1.17 lit a rim two texels wide at the edge: unseen at
// 60 %, a white outline at 200 %.) uiPixels.x the strength, .y the sun's light here, .z the game texture's width.
float3 spriteLight(float2 uv, float2 du, float2 dv, float3 c) {
    float w, h;
    tex0.GetDimensions(w, h);
    float2 size = float2(w, h);
    float per = uiPixels.z > 0.0 ? max(1.0, floor(w / uiPixels.z + 0.5)) : 1.0;  // its texels a game texel
    float2 ex = du / max(length(du * size), 1e-4) * per;  // a game texel along the screen's x, then its y
    float2 ey = dv / max(length(dv * size), 1e-4) * per;
    float2 g = float2(0.0, 0.0);
    [unroll] for (int way = 0; way < 8; ++way) {
        float2 d = float2(cos(float(way) * 0.785398), sin(float(way) * 0.785398));
        float2 o = ex * d.x + ey * d.y;
        float out6 = tex0.SampleGrad(samp0, uv + o * 6.0, du, dv).a;  // 6 game texels away, then 3
        float out3 = tex0.SampleGrad(samp0, uv + o * 3.0, du, dv).a;
        g += d * (out6 + 0.5 * out3);
    }
    float3 n = normalize(float3(-g * 0.9, 1.0));  // the figure's height falls outwards: its normal leans out
    float2 ls = float2(twinX, twinY);
    float3 L = normalize(float3(ls * sqrt(saturate(1.0 - twinW * twinW)), 0.35 + twinW));
    float amb = lerp(0.85, 0.6, uiPixels.y);
    float k = (amb + (1.0 - amb) * saturate(dot(n, L))) / (amb + (1.0 - amb) * L.z);
    float s = uiPixels.x;
    float f = clamp(1.0 + (clamp(k, 0.72, 1.3) - 1.0) * s, 0.6, 1.45);
    float warm = saturate(k - 1.0) * s;
    return c * f * float3(1.0 + 0.06 * warm, 1.0, 1.0 - 0.08 * warm);
}

// 3.0.4-beta.31 (R-KZBBTN: a straight line across alberta's paving, warm on its one side and cold on the other): a
// lattice point's hash from its whole coordinates in integers (pcg2d, Jarzynski and Olano 2020) - the same however
// a compiler orders the sums. The sine's (frac(sin(dot(p, k)) * 43758)) had a point reached from the cell on its
// left and from the cell on its right as two sums rounded apart in their last bit: two values, the noise broken
// along the lattice's line.
float mhash(float2 p) {
    uint2 v = asuint(int2(p)) * 1664525u + 1013904223u;
    v.x += v.y * 1664525u;
    v.y += v.x * 1664525u;
    v ^= v >> 16u;
    v.x += v.y * 1664525u;
    v.y += v.x * 1664525u;
    v ^= v >> 16u;
    return float(v.x >> 8) * (1.0 / 16777216.0);
}
float mnoise(float2 p) {
    float2 i = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(mhash(i), mhash(i + float2(1, 0)), f.x), lerp(mhash(i + float2(0, 1)), mhash(i + 1.0), f.x), f.y);
}

// 1.7, the trees (draw_constants.hpp leafShading): a draw of leaves, its box sourceRect (game pixels). uiPixels.xy
// the way to the sun on the screen, .z the crown's roundness (tree_volume) - lit as a ball from the sun's side, darker
// in its middle; r4 the light through the leaves (leaf_light): a leaf with a hole a few pixels towards the sun is on
// the crown's edge and glows warm green; sourceClamp.rgb the tree's own shade, r0-r2 the autumn's colour and r3 how
// much (tree_tints), r5 rime on the crown's top.
// 1.24: a smooth noise over the crown's own box (q: -1 to 1 across it) - the same patches however near the camera.
// 3.0.4-beta.31: the ground's (mnoise), its hash in integers - the sine's broke it along its lattice here too
float leafNoise(float2 p) { return mnoise(p); }

// 3.0.29-beta.11 ([effects] anime_leaves; beta.10 evened them on the picture: a halo, no change inside):
// the leaves' own picture gathered into clean patches - its colours over a few leaves (the holes left out), then a
// dark, a middle and a light tone against the whole crown's; the draw's light kept. It lies on the leaves: no ripple
// 3.0.29-beta.15 (the owner 30.12: «берись сразу» - the firs, bushes and crowns looked photographed): drawn in tufts
// of leaves, as a painter lays them - each a scalloped shape over the one above it, lit on its top and dark under it,
// in four clean tones by the whole crown's light. leafTuft: the nearest tuft's own place (x across, y up the screen),
// z how far its edge is.
float3 leafTuft(float2 p, float2 up, float seed, out float id) {
    float2 b = floor(p), at = float2(0.0, 0.0);
    float best = 9.0, edge = 9.0;
    id = 0.0;
    [unroll] for (int k = 0; k < 9; ++k) {
        float2 cell = b + float2(float(k % 3) - 1.0, float(k / 3) - 1.0);
        float2 o = p - cell - 0.18 - 0.64 * float2(mhash(cell + seed), mhash(cell + seed + 17.0));
        float2 l = float2(dot(o, float2(up.y, -up.x)), dot(o, up));
        float lobes = abs(frac(atan2(l.x, l.y + 0.0001) * 1.4324 + mhash(cell + 5.0 + seed) * 3.0) - 0.5);
        float d = length(l * float2(0.88, 1.05)) * (1.0 + 0.52 * lobes) - l.y * 0.42;
        if (d < best) {
            edge = best;
            best = d;
            at = l;
            id = mhash(cell + seed + 41.0);
        } else {
            edge = min(edge, d);
        }
    }
    return float3(at, edge - best);
}

// q the place in the crown's box, sun the way to it, both on the screen; cover how full of leaves the place is
float3 leafPatches(float2 uv, float2 du, float2 dv, float3 c, float2 q, float2 sun, float seed, out float tone,
                   out float cover) {
    const float3 lw = float3(0.299, 0.587, 0.114);
    float3 raw = tex0.SampleGrad(samp0, uv, du, dv).rgb;
    float px = max(max(length(du), length(dv)), 1e-6), fine = max(1.0 / 110.0, px);
    float4 even = float4(raw, 1.0) * 0.15, whole = float4(0.0, 0.0, 0.0, 0.0);
    cover = 0.0;
    [unroll] for (int k = 0; k < 9; ++k) {
        float a = float(k) * 2.399963, off = sqrt((float(k) + 0.5) / 9.0) * 0.034;
        float4 s = tex0.SampleGrad(samp0, uv + float2(cos(a), sin(a)) * off, float2(fine, 0.0), float2(0.0, fine));
        even += float4(s.rgb, 1.0) * smoothstep(0.35, 0.9, s.a);
        cover += s.a / 9.0;
    }
    [unroll] for (int m = 0; m < 6; ++m) {
        float2 at = float2(0.25 + 0.25 * float(m % 3), 0.35 + 0.3 * float(m / 3));
        float4 s = tex0.SampleGrad(samp0, at, float2(0.1, 0.0), float2(0.0, 0.1));
        whole += float4(s.rgb, 1.0) * (smoothstep(0.2, 0.9, s.a) + 0.01);
    }
    even.rgb /= even.a;
    whole.rgb /= whole.a;
    float mid = max(dot(whole.rgb, lw), 0.04), own = max(dot(even.rgb, lw), 0.04);
    float2 up = dot(dv, dv) > 1e-12 ? -normalize(dv) : float2(0.0, -1.0);
    const float many = 6.0;  // tufts across the picture
    float cell = 1.0 / (many * px), close_ = smoothstep(5.0, 14.0, cell);  // a tuft's pixels
    float id = 0.5, leafy = 0.0;
    float3 t = float3(0.0, 0.0, 1.0);
    [branch] if (close_ > 0.0) {
        t = leafTuft(uv * many + (leafNoise(uv * many * 2.3) - 0.5) * 0.35, up, seed, id);
        float2 lp = float2(dot(uv, float2(up.y, -up.x)), dot(uv, up)) * many;  // the tones' borders in small leaves
        leafy = (leafNoise(lp * float2(6.5, 3.6) + seed) - 0.5) * 0.42 * smoothstep(12.0, 34.0, cell);
    }
    float ball = dot(normalize(float3(q, sqrt(saturate(1.0 - dot(q, q) * 0.85)) + 0.25)),
                     normalize(float3(sun, 0.75)));
    float light = 0.50 * ball + 0.34 * (0.12 - q.y * 0.5) + 0.22 * (own / mid - 1.0) +
                  close_ * (t.y * 0.62 + t.x * sun.x * 0.25 + (id - 0.5) * 0.22 + leafy);
    float w = lerp(0.16, clamp(1.6 / cell, 0.02, 0.16), close_);
    tone = lerp(0.56, 0.78, smoothstep(0.02 - w, 0.02 + w, light));
    tone = lerp(tone, 1.02, smoothstep(0.27 - w, 0.27 + w, light));
    tone = lerp(tone, 1.30, smoothstep(0.60 - w, 0.60 + w, light));
    float ink = (1.0 - smoothstep(0.0, 0.05 + 2.0 / cell, t.z)) * close_ * smoothstep(-0.05, -0.25, t.y);
    float3 hue = lerp(whole.rgb, even.rgb * mid / own, 0.45);
    float most = max(hue.r, max(hue.g, hue.b));
    float coloured = smoothstep(0.08, 0.35, (most - min(hue.r, min(hue.g, hue.b))) / max(most, 1e-3));
    float3 grey = lerp(float3(0.90, 0.97, 1.10), float3(1.0, 1.0, 1.0), smoothstep(0.55, 1.0, tone));
    float3 leaf = lerp(float3(0.80, 0.94, 1.20), float3(1.07, 1.03, 0.80), smoothstep(0.55, 1.2, tone));
    float3 made = hue * tone * lerp(grey, leaf, coloured) * (1.0 - 0.30 * ink);
    made = max(made + (raw - even.rgb) * 0.10, 0.0);
    return made * clamp((dot(c, lw) + 0.08) / (dot(raw, lw) + 0.08), 0.0, 2.0);
}

// leafLight's r5 (core trees::packRimeAndCaps): x the rime, y the steps of snow on the tiers, z its tone
float3 rimeAndCaps(float packed) {
    float tone = floor(packed / 128.0), rest = packed - tone * 128.0, steps = floor(rest * 0.5);
    return float3(rest - steps * 2.0, steps, tone);
}

// cover: how full of leaves the place is, the drawn crown's outline by it (none: under 0)
float3 leafLight(float2 pos, float2 uv, float2 du, float2 dv, float3 c, out float cover) {
    bool patches = sourceClamp.w > 0.5;
    float tone = 1.0;
    float2 lo = sourceRect.xy * scale + 0.5 + float2(jitterX, jitterY);
    float2 hi = sourceRect.zw * scale + 0.5 + float2(jitterX, jitterY);
    float2 q = clamp((pos - (lo + hi) * 0.5) / max((hi - lo) * 0.5, 1.0), -1.0, 1.0);
    float2 sun = uiPixels.xy;
    cover = -1.0;
    [branch] if (patches) c = leafPatches(uv, du, dv, c, q, sun, floor(sourceClamp.r * 370.0), tone, cover);
    float luma = dot(c, float3(0.299, 0.587, 0.114));
    c *= sourceClamp.rgb;
    // 1.24: clumps of the crown each a little their own - lighter and yellower, deeper and bluer - the tree's own
    // patches (its tint the seed): the same picture repeated on every layer of leaves shows less. 3.0.4-beta.19: on
    // the leaves (their texture's place), not over the box on the screen - the leaves turned under them with the
    // camera and the patches stood (R-E3A6C2 «когда кручу карту меняются цвет деревьев»)
    float2 seed = sourceClamp.rg * 37.0;
    float2 onLeaf = uv * 2.0 - 1.0;
    float clump = leafNoise(onLeaf * 3.2 + seed) * 0.65 + leafNoise(onLeaf * 7.5 + seed * 1.7) * 0.35;
    c *= lerp(float3(0.86, 0.9, 0.98), float3(1.1, 1.08, 0.94), patches ? 0.5 : clump);  // .15: the tones clean
    // 1.8.2: golden, not brown; 1.24: in patches - some of the crown still green - and by the leaf's own light
    // (luma times the colour: the shade between the leaves stays, the crown is no flat orange)
    if (r3 > 0.0) {
        // 3.0.25-beta.7 (the seasons page's 10, 11; core trees packTurn): r3 over 1 - the whole crown turned (the
        // bright autumn's), over 2 - the blossom's, paler and lit; a little of the leaves' own left in its depths
        float way = r3 > 2.0 ? 2.0 : (r3 > 1.0 ? 1.0 : 0.0);
        float share = r3 - way;
        float n = leafNoise(onLeaf * 2.4 + seed * 0.7 + 5.3);
        float turned = way > 0.5 ? share * lerp(0.8, 1.0, n) : share * smoothstep(0.25, 0.65, n);
        float3 to = way > 1.5 ? (0.25 + luma * 1.4) * float3(r0, r1, r2) : luma * 1.75 * float3(r0, r1, r2);
        c = lerp(c, to, turned);
    }
    // 3.0.25-beta.4 (the owner 9.12 «делай все» - the seasons page's 7): r5 the rime (its fraction) and the snow on
    // the tiers, in the snow's tone (3.0.29-beta.65)
    float3 crowned = rimeAndCaps(r5);
    float rime = crowned.x, capSteps = crowned.y;
    uint capTone = uint(crowned.z);
    if (rime > 0.0) c = lerp(c, float3(0.86, 0.92, 1.0) * (0.55 + luma), rime * saturate(0.35 - q.y * 0.65));
    if (capSteps > 0.0) {
        // a leaf whose texel a few pixels up the screen is open lies on a tier's or a clump's top: snow on it, in
        // Lutie's colours by the leaf's own light (grey in the crown's shade), in patches; more on the crown's top
        float2 up = -dv * 3.0 * scale;
        float open = (1.0 - tex0.SampleGrad(samp0, uv + up, du, dv).a) * 0.65 +
                     (1.0 - tex0.SampleGrad(samp0, uv + up * 2.0, du, dv).a) * 0.35;
        float lumps = smoothstep(0.3, 0.6, leafNoise(onLeaf * 6.0 + seed * 1.3 + 2.7) + 0.25);
        float lying = saturate(open * 1.4) * lumps * saturate(0.75 - q.y * 0.45) * (capSteps / 32.0);
        if (patches) {  // 3.0.29-beta.11: whole caps, not a speck a leaf
            float cap = leafNoise(onLeaf * 4.5 + seed * 1.3 + 2.7) * 0.7 + leafNoise(onLeaf * 10.0 + seed) * 0.3;
            lying = smoothstep(0.50, 0.57, cap + 0.04 - q.y * 0.32) * min(capSteps / 16.0, 1.0);
        }
        // 3.0.29-beta.65: in the snow's tone, what stands up to the light a little nearer its crests
        float3 capLight = snowColour(capTone, 0.3, 1.0);
        float3 capShade = snowColour(capTone, 0.0, 0.0) / float3(0.60, 0.62, 0.68);
        float3 snowLit = lerp(float3(0.62, 0.64, 0.67) * capShade, capLight, saturate(luma * 2.4));
        // 3.0.29-beta.12: the snow in the leaves' own three tones, its shade a clear blue
        if (patches)
            snowLit = lerp(float3(0.60, 0.68, 0.84) * capShade, capLight, smoothstep(0.7, 1.05, tone));
        c = lerp(c, snowLit, lying * 0.9);
    }
    if (uiPixels.z > 0.0) {
        // 1.9.8: and each leaf's own relief - the picture's brightness as height, lit from the sun's side
        float tw, th;
        tex0.GetDimensions(tw, th);
        float2 o = 1.5 / float2(tw, th);
        const float3 lw = float3(0.299, 0.587, 0.114);
        float2 grad = float2(dot(tex0.SampleGrad(samp0, uv + float2(o.x, 0.0), du, dv).rgb, lw) -
                                 dot(tex0.SampleGrad(samp0, uv - float2(o.x, 0.0), du, dv).rgb, lw),
                             dot(tex0.SampleGrad(samp0, uv + float2(0.0, o.y), du, dv).rgb, lw) -
                                 dot(tex0.SampleGrad(samp0, uv - float2(0.0, o.y), du, dv).rgb, lw));
        float2 gs = float2(dot(grad, du * float2(tw, th)), dot(grad, dv * float2(tw, th)));
        c *= clamp(1.0 + dot(gs, sun) * (patches ? 0.0 : 1.4) * uiPixels.z, 0.75, 1.25);
        float3 n = normalize(float3(q, sqrt(saturate(1.0 - dot(q, q) * 0.85)) + 0.3));
        float lit = dot(n, normalize(float3(sun, 0.8)));
        float hollow = 1.0 - 0.16 * saturate(1.0 - length(q)) * saturate(0.6 + q.y);
        // 1.24: the crown's depth - its lower layers (the box's lower part on the screen) in the shade of the upper
        // ones, darker and cooler; the top in the sky's light
        float under = saturate(q.y * 0.5 + 0.5);
        float3 depth = lerp(float3(1.08, 1.06, 1.0), float3(0.68, 0.74, 0.82), under * under);
        c *= lerp(float3(1.0, 1.0, 1.0), (0.93 + 0.27 * lit) * hollow * depth,
                  patches ? uiPixels.z * 0.25 : uiPixels.z);  // .15: the tufts' own light has it
    }
    if (r4 > 0.0) {
        float2 o = (du * sun.x + dv * sun.y) * 4.0 * scale;
        float open = 1.0 - tex0.SampleGrad(samp0, uv + o, du, dv).a;
        float edge = open * saturate(dot(q, sun) * 0.8 + 0.45);
        c += float3(0.42, 0.55, 0.12) * (edge * r4 * (0.4 + luma));
    }
    return c;
}
#endif

// 3.0.29-beta.36: a marked town's wall (uiPixels.z how far the night has its windows lit): t5 red the glass, green its
// light beside it, blue the tone, alpha the brightest of the window's own picture; `across` the face's normal in the
// view, `drawn` the anime world's flatter light
float3 townWindows(float2 uv, float2 du, float2 dv, float3 wall, float3 own, float3 across, bool drawn) {
    float4 w = mirrorTex.SampleGrad(samp0, uv, du, dv);
    float up = abs(across.x * r1 + across.y * r4 + across.z * r7) / max(length(across), 1e-12);
    // a wall's, not a flat roof's that has the same picture. 3.0.29-beta.44: the leaning ones too - of Veins' domes and
    // Morroc's halls (the towns' models: up to 0.8 they are such walls, from 0.85 flat roofs and ledges)
    float lit = uiPixels.z * (1.0 - smoothstep(0.78, 0.86, up));
    float d = saturate((dot(own, float3(0.299, 0.587, 0.114)) / max(w.a, 0.1) - 0.3) / 0.6);
    d = lerp(0.5, d, smoothstep(0.12, 0.3, w.a));  // 3.0.29-beta.39: black glass burns evenly, not dark orange
    // 3.0.29-beta.37: along one line of warm colours, orange to pale yellow: by it night_ps (litGlass) knows
    // the glass and leaves it as bright; the picture's darks its orange end, the first of the two tones nearer to it
    float t = (drawn ? 0.42 + 0.38 * saturate((d - 0.3) * 4.0) : 0.06 + 0.84 * d) + 0.10 * w.b;
    float3 glass = lerp(float3(0.95, 0.62, 0.26), float3(1.0, 0.89, 0.58), saturate(t));
    // 3.0.29-beta.39: among the glass the bars stand against the light: pale ones shone brighter than the panes
    float near = w.g * (1.0 - 0.75 * smoothstep(0.35, 0.6, w.g));
    float3 beside = wall + float3(1.0, 0.77, 0.40) * near * 1.1 * (0.35 + 0.65 * saturate(wall * 1.7)) * lit;
    return lerp(beside, glass, w.r * lit);
}

#ifndef UAGFX_SAFE
// 1.8, the materials (materials.cpp, effects.materials). A draw of the ground or a model with bit 28: its texture's
// material in t2 (relief as a normal xy, height, gloss); the point and the surface from the game's projection
// (f0-farZ) and the draw's depth; twinX-twinW the way to the sun in the view and twinH the strength; uiPixels.x the
// sun's light here (0 indoors and at night), .y the gloss's. The game's light stays: what the relief adds is the
// sunlit side brighter and the far side darker against the flat surface's, the hollows darker and the smooth stone
// with a glint. Bit 29: the texture taken a little along the view by its height (parallax); bit 30, the ground: large
// patches of shade over the world (r0-r11 the view -> the world) so that one tile's repeats do not show (mnoise).

float3 materialLight(float3 c, float4 m, float3 P, float3 N, float3 T, float3 B, float seen) {
    float2 xy = m.xy * 2.0 - 1.0;
    float3 n = normalize(T * xy.x + B * xy.y + N * sqrt(saturate(1.0 - dot(xy, xy))));
    float3 L = normalize(float3(twinX, twinY, twinW));
    float sunLight = uiPixels.x;
    float amb = lerp(0.85, 0.5, sunLight);
    float k = (amb + (1.0 - amb) * saturate(dot(n, L))) / (amb + (1.0 - amb) * saturate(dot(N, L)));
    float hollow = lerp(0.8, 1.0, saturate(m.z * 1.8));
    float3 V = normalize(-P);
    // 2.2.2: a face turned from the light (a step's side in a dark gap) was lit up to 1.6 times by its relief alone,
    // and one seen nearly edge-on took its relief from a few garbled texels - white glints flashing as the camera
    // turned: at most 1.3 times now, and the relief and the glint fade where the pixel sees the relief poorly
    // (shade()'s measure: edge-on, stretched, its texels along a line)
    float s = twinH * seen;
    c *= lerp(1.0, clamp(k, 0.55, 1.3) * hollow, s);
    float3 H = normalize(L + V);
    float spec = pow(saturate(dot(n, H)), 10.0 + 70.0 * m.w) * m.w * uiPixels.y * (0.3 + 0.7 * sunLight);
    // 2.1.7: a glint only as bright as the place - white over a dark gap, it flashed as the camera turned
    spec *= saturate(dot(c, float3(0.3, 0.59, 0.11)) * 2.5);
    // 3.0.25-beta.3 (the Remaster rule - stylised, not realistic: players on Reddit 9.12 found a remake's materials
    // «too realistic»; the owner «бери все»): the glint in the surface's own colour - a roof's red, a wall's ochre -
    // not white laid over it; grey stone keeps a grey one
    float3 own = c / max(max(c.r, max(c.g, c.b)), 1e-3);
    return c + spec * 0.45 * s * lerp(float3(1.0, 1.0, 1.0), own, 0.7);
}

// 1.15, smooth hills (core/hills.hpp): the ground's normal between the corners of its cells, each corner's packed in
// t3 (a float: 4096 * (1 + x's 11 bits) + z's 12 bits, y upwards the rest; 0 none) - sourceRect.xy the world's place
// of corner (0, 0), .z one over the cells' side, .w the corners across + 1024 * down; sourceClamp.xyz the way to the
// sun in the world, footprint the strength, sharpen the light all around. The light of that normal against a flat
// ground's: the sunny slopes brighter, the far ones in a soft shade, no steps from cell to cell.
float hillLight(float3 P) {
    float3 w = P.x * float3(r0, r1, r2) + P.y * float3(r3, r4, r5) + P.z * float3(r6, r7, r8) + float3(r9, r10, r11);
    int across = int(fmod(sourceRect.w, 1024.0) + 0.5), down = int(sourceRect.w / 1024.0);
    float2 g = (w.xz - sourceRect.xy) * sourceRect.z;
    float2 b = floor(g), f = g - b;
    float3 n = float3(0.0, 0.0, 0.0);
    float weight = 0.0;
    [unroll] for (int corner = 0; corner < 4; ++corner) {  // 1.25.1: not k - FXC keeps a loop's name to the end
        int2 o = int2(corner & 1, corner >> 1);
        int2 q = int2(b) + o;
        if (q.x < 0 || q.y < 0 || q.x >= across || q.y >= down) continue;
        float v = sceneDepth.Load(int3(q, 0));
        if (v < 4096.0) continue;
        float hi = floor(v / 4096.0), lo = v - hi * 4096.0;
        float nx = (hi - 1.0) / 1023.0 - 1.0, nz = lo / 2047.5 - 1.0;
        float bw = (o.x == 1 ? f.x : 1.0 - f.x) * (o.y == 1 ? f.y : 1.0 - f.y);
        n += float3(nx, -sqrt(saturate(1.0 - nx * nx - nz * nz)), nz) * bw;
        weight += bw;
    }
    if (weight < 0.01) return 1.0;
    n = normalize(n);
    float3 L = normalize(sourceClamp.xyz);
    float amb = sharpen;
    float k = (amb + (1.0 - amb) * saturate(dot(n, L))) / max(amb + (1.0 - amb) * saturate(-L.y), 1e-3);
    return lerp(1.0, clamp(k, 0.6, 1.4), footprint * saturate(weight * 2.0 - 0.5));
}
#endif

// 3.0.15-beta.2 (the skills redraw after nostalRE's recipes, the casting first - core/cast_look.hpp): alphaTest bit 24,
// the casting's ring walls as crisp flame tongues going round (u round the wall, v 1 at its foot; twinH the time);
// bit 25, its magic circle on the ground (a quad, uv 0..1): two rings, marks between them, a six-pointed star turning
// slowly. The element's colour from the vertices, a little whiter where it is brightest; quiet, as the casting was
// made in 2.7.39.
// .3 (R-JET379: Lord of Vermilion's yellow came out white): the element's colour is the game's texture's (one a
// colour, the vertices white) - eight texels along its bright foot, made as bright as their brightest channel
float3 castTint() {
    float3 sum = float3(0.0, 0.0, 0.0);
    for (int k = 0; k < 8; ++k) {
        float4 t = tex0.SampleLevel(samp0, float2((float(k) + 0.5) / 8.0, 0.85), 0.0);
        sum += t.rgb * t.a;
    }
    float3 t = sum / max(max(sum.r, max(sum.g, sum.b)), 1e-3);
    return saturate(1.0 - (1.0 - t) * 3.0);  // the textures are near white (57: 1, 0.97, 0.8): their hue three times
}
float4 castRing(float2 uv, float4 d) {
    d.rgb *= castTint();
    float base = saturate(uv.y);
    float tongue = pow(saturate(0.5 + 0.5 * sin(6.2832 * uv.x * 10.0 + twinH * 2.6 + uv.y * 5.0)), 5.0);
    float flicker = 0.85 + 0.15 * sin(twinH * 7.0 + uv.x * 31.0);
    float a = d.a * base * (0.22 * base + 0.9 * tongue * flicker);
    return float4(lerp(d.rgb, float3(1.0, 1.0, 1.0), 0.4 * tongue * base), saturate(a * 1.4));
}
float castLine(float dist, float half_, float aa) { return 1.0 - smoothstep(half_ - aa, half_ + aa, dist); }
float4 castCircle(float2 uv, float2 du, float2 dv, float4 d) {
    d.rgb *= castTint();  // the casting's texture is bound for its circle too
    float2 p = uv * 2.0 - 1.0;
    float r = length(p);
    float aa = 2.0 * (length(du) + length(dv)) + 1e-4;
    float lines = castLine(abs(r - 0.95), 0.012, aa) + castLine(abs(r - 0.80), 0.008, aa) +
                  0.6 * castLine(abs(r - 0.56), 0.006, aa);
    float turn = atan2(p.y, p.x) + twinH * 0.35;
    float mark = castLine(abs(frac(turn * 18.0 / 6.2832) - 0.5), 0.07, aa * 9.0) *
                 step(0.83, r) * step(r, 0.92);
    float star = 0.0;
    for (int k = 0; k < 6; ++k) {
        float t = -twinH * 0.25 + float(k) * 1.0472;
        star += castLine(abs(dot(p, float2(cos(t), sin(t))) - 0.28), 0.006, aa);
    }
    star *= step(r, 0.57);
    float glow = 0.1 * (1.0 - smoothstep(0.0, 0.95, r));
    float light = saturate(saturate(lines) + 0.8 * mark + 0.7 * saturate(star));
    // .3 (R-JET379: yellow lines lost on Prontera's white stones): a thin dark rim round each line, a third as strong
    float rim = saturate(castLine(abs(r - 0.95), 0.03, aa) + castLine(abs(r - 0.80), 0.024, aa) +
                         castLine(abs(r - 0.56), 0.02, aa));
    float inside = 1.0 - step(1.0, r);
    float a = saturate(max(light * 0.85, rim * 0.3) + glow) * inside;
    float3 lit = lerp(d.rgb, float3(1.0, 1.0, 1.0), 0.45);
    return float4(lerp(d.rgb * 0.25, lit, saturate(light * 1.5 + glow * 4.0)), a);
}

// 3.0.15-beta.8 (Storm Gust), .11 (every mage's skill - core/mage_looks.hpp): a skill's parts in the element's
// colours (r3-r5 the core, r6-r8 the edge, r9-r11 the deep). alphaTest bit 26, a layer the game added on, laid over
// now: what it would have added (its brightest channel times its alpha) its cover, crisp at the edge, the core where
// densest and the edge round it; a coloured texel (lightning, fire's own) keeps its hue. Bit 28, a wide one: soft, no
// edge. Bit 27, a solid's face: lit by its own slope (its normal from the view's depth on the screen) - facets, a
// glint, the core towards its tip.
float4 mageLayer(float4 c, bool haze) {
    float3 core = float3(r3, r4, r5), edge = float3(r6, r7, r8);
    float most = max(c.r, max(c.g, c.b));
    float amount = most * c.a;
    float a;
    float3 rgb;
    if (haze) {
        a = saturate(amount * 1.1) * 0.7;
        rgb = lerp(edge, core, 0.4);
    } else {
        a = smoothstep(0.05, 0.35, amount) * 0.92;
        rgb = lerp(edge, core, smoothstep(0.12, 0.5, amount));
    }
    float hue = (most - min(c.r, min(c.g, c.b))) / max(most, 1e-3);
    rgb = lerp(rgb, saturate(c.rgb / max(most, 1e-3)), saturate(hue * 1.5));
    return float4(rgb, a);
}
// 3.0.16-beta.27 ([effects] mage_soft - the owner: Safety Wall and the like «слишком уж жесткие ... приглушить»): a
// layer the game adds on, added on still (its soft shapes, see-through), half way to the element's colours by its own
// brightness (the core where it is densest), a coloured texel (fire's, lightning's) keeping its hue, a third brighter
float4 mageSoft(float4 c) {
    float3 core = float3(r3, r4, r5), edge = float3(r6, r7, r8);
    float most = max(c.r, max(c.g, c.b));
    float3 tint = lerp(edge, core, smoothstep(0.15, 0.7, most)) * most;
    float hue = (most - min(c.r, min(c.g, c.b))) / max(most, 1e-3);
    float3 rgb = lerp(lerp(c.rgb, tint, 0.5), c.rgb, saturate(hue * 1.5));
    return float4(saturate(rgb * 1.35), saturate(c.a * 1.3));
}

// 3.0.16-beta.24 (R-P4DFMN: the crisp layer made Fire Wall flat red slabs; .23 the game's own came out «слишком
// тусклый»): its soft flames still added on as the game adds them (the texture's shapes, their flicker), each layer
// about three times as much light - its alpha doubled, its colour half again and a little warmer towards the top
float4 fireWallFlame(float4 c) {
    float a = saturate(c.a * 2.0);
    float3 rgb = saturate(c.rgb * 1.5 + float3(0.08, 0.03, 0.0) * c.a);
    return float4(rgb, a);
}

// 3.0.16-beta.10 (the owner: «эффект крутящийся вокруг героя ... не серьезно выглядит и в графику не заходит»): the
// spirit spheres, added on as the game adds them (its alpha fading them in). The game's two passes by their colour:
// the big blue one a soft aura round the ball, the small yellow one the ball - lit from the top left, white at its
// heart, light blue to its rim, a blue rim light and a small shine, its edge smooth over a pixel.
// .11 (the owner: «сферы синие должны быть, как в оригинале», «голубые»): light blue, not .10's gold; .12 bigger, blue.
float4 spiritOrb(float2 uv, float4 d) {
    float2 p = (uv - 0.5) * 2.0;
    float r = length(p);
    float fade = saturate(d.a * 5.0);
    if (d.b <= d.r) {  // .12: the small yellow pass - only a white heart's glow over the ball
        float t = saturate(1.0 - r / 0.55);
        return float4(float3(0.85, 0.93, 1.0), t * t * 0.45 * fade);
    }
    // .12 (R-4D85CR, the owner: «чуть чуть больше и синие»): the ball in the big pass, about a fifth bigger, blue
    const float R = 0.5;
    float aa = max(fwidth(r), 1e-3);
    float inside = 1.0 - smoothstep(R - aa, R + aa, r);
    float2 q = p / R;
    float nz = sqrt(saturate(1.0 - dot(q, q)));
    float3 n = float3(q, nz);
    float3 l = normalize(float3(-0.45, -0.6, 0.66));
    float diffuse = saturate(dot(n, l));
    float m = pow(saturate(length(q)), 1.4);
    float3 rgb = lerp(float3(0.55, 0.78, 1.0), float3(0.08, 0.30, 1.0), m) * (0.6 + 0.5 * diffuse);
    rgb += pow(1.0 - nz, 2.5) * 0.5 * float3(0.25, 0.55, 1.0);  // the blue rim light
    float3 h = normalize(l + float3(0.0, 0.0, 1.0));
    rgb += pow(saturate(dot(n, h)), 40.0) * 0.8;  // the shine
    float t = saturate(1.0 - (r - R) / (1.0 - R));
    float aura = (1.0 - inside) * (t * t * 0.55 + t * t * t * t * 0.35);
    return float4(lerp(float3(0.15, 0.40, 1.0), saturate(rgb), inside), saturate(inside + aura) * fade);
}
float4 mageSolid(float4 pos, float2 uv, float4 c) {
    float3 core = float3(r3, r4, r5), edge = float3(r6, r7, r8), deep = float3(r9, r10, r11);
    float2 game = targetSize / scale;
    float2 g = (pos.xy - 0.5 - float2(jitterX, jitterY)) / scale;
    float f = game.y * 0.5 / 0.13165;  // the game's projection: tan(7.5 degrees)
    float3 p = float3((g - game * 0.5) * pos.w / f, pos.w);
    float3 n = normalize(cross(ddx(p), ddy(p)));
    if (n.z > 0.0) n = -n;  // the face towards the camera (the view looks along +z)
    float3 l = normalize(float3(-0.45, -0.75, -0.5));  // from above (the view's y goes down) and the left
    float lit = saturate(dot(n, l));
    float glint = pow(saturate(dot(reflect(-l, n), float3(0.0, 0.0, -1.0))), 24.0);
    float3 rgb = lerp(deep, lerp(edge, core, 0.6), lit);
    rgb = lerp(rgb, core, 0.35 * saturate(1.0 - uv.y));
    rgb += 0.12 * (max(c.r, max(c.g, c.b)) - 0.5) + glint * 0.8;
    return float4(saturate(rgb), 0.88 * saturate(c.a + 0.1));
}

// 3.0.13-beta.30 (the owner: «давай попробуем просто силует»; .26-.29's see-through models round the character
// gone in .31): holeZ > 0 - the character's sprite drawn again where something nearer hides it (draw_constants.hpp
// silhouetteSetup). 3.0.13-beta.32 (R-83PRCU «не красиво» - a flat blue blot): a ghost - a bright rim where the
// sprite's alpha ends (its texture a step and a half to each side), the sprite itself faint and cold inside
void seeThrough(float4 pos, float2 uv, float2 du, float2 dv, inout float4 c) {
    if (holeZ <= 0.0) return;
    float a = saturate(c.a);
    float2 x = du * 1.5, y = dv * 1.5;
    float around = min(min(tex0.SampleGrad(samp0, uv + x, du, dv).a, tex0.SampleGrad(samp0, uv - x, du, dv).a),
                       min(tex0.SampleGrad(samp0, uv + y, du, dv).a, tex0.SampleGrad(samp0, uv - y, du, dv).a));
    float rim = saturate((a - around) * 2.0);
    float grey = dot(c.rgb, float3(0.3, 0.59, 0.11));
    float3 inside = float3(0.42, 0.66, 1.0) * (0.45 + 0.7 * grey);
    c.rgb = lerp(inside, float3(0.72, 0.93, 1.0), rim);
    c.a = a * lerp(0.3, 0.95, rim);
}

// 3.0.20-beta.70 (the owner's pick 2 of the camera's options, «растворять то, что ближе 12 единиц»): in the 3D view
// a surface nearer the eye than kNearWhole dissolves by a 4 x 4 screen pattern down to the near plane (10, the
// game's own), where it was cut as by a knife (alphaTest bit 29)
static const float kNearGone = 10.0, kNearWhole = 12.0;
static const float kNearPattern[16] = {0.0, 8.0,  2.0, 10.0, 12.0, 4.0, 14.0, 6.0,
                                       3.0, 11.0, 1.0, 9.0,  15.0, 7.0, 13.0, 5.0};
void nearFade(float4 pos) {
    float whole = (pos.w - kNearGone) / (kNearWhole - kNearGone);
    uint2 at = uint2(pos.xy) & 3u;
    float bar = (kNearPattern[at.y * 4u + at.x] + 0.5) / 16.0;
    if (whole < 1.0 && whole <= bar) discard;
}
// 3.0.29-beta.64: a room's wall or ceiling of ours goes dark there instead (bit 31) - nothing but the dark is behind it
static const float kNearLit = 16.0;
float nearDark(float depth) { return smoothstep(kNearGone, kNearLit, depth); }

#if !defined(UAGFX_SAFE) && !defined(UAGFX_LEAN)
// 3.0.29-beta.21 (a player's GeForce GTX 1060: the anime world's ground 67-89 ms of a 4K picture, 4-5 as the game's):
// the hand's own noise in floats, a square's four corners at once - mhash's whole numbers are dear to an older card
float hhash(float2 p) {
    float3 a = frac(p.xyx * 0.1031);
    a += dot(a, a.yzx + 33.33);
    return frac((a.x + a.y) * a.z);
}
float hnoise(float2 p) {
    float2 i = floor(p), f = p - i;
    f = f * f * (3.0 - 2.0 * f);
    float4 a = frac(float4(i.x, i.x + 1.0, i.x, i.x + 1.0) * 0.1031);
    float4 b = frac(float4(i.y, i.y, i.y + 1.0, i.y + 1.0) * 0.1031);
    float4 d = a * (b + 33.33) + b * (a + 33.33) + a * (a + 33.33);
    float4 h = frac((a + b + 2.0 * d) * (a + d));
    float2 v = lerp(h.xz, h.yw, f.x);
    return lerp(v.x, v.y, f.y);
}
// 3.0.29-beta.13 ([effects] anime_hand): the world as if drawn by hand. t0 a picture's clean colours, t2 how far from
// a line of the drawing (drawn_ps, footprint 6; 1 = eight of its texels): small lines, main ones, light strokes. A line
// is as wide on the screen near and far, breathes and breaks; the colour and the line are bent apart; small lines only
// here and there. at: the place on the wall (ten texels a unit); per: texels a screen pixel; big: the screen's
// height / 900.
float2 handBend(float2 p, float k) {
    return float2(hnoise(p), hnoise(p + 37.0)) - 0.5 +
           k * (float2(hnoise(p * 3.1 + 5.0), hnoise(p * 3.1 + 71.0)) - 0.5);
}
float handFbm(float2 p) { return hnoise(p) * 0.55 + hnoise(p * 2.1 + 3.0) * 0.3 + hnoise(p * 4.3 + 9.0) * 0.15; }
float handPen(float d, float per, float wide, float2 at, float gap) {
    float n = hnoise(at * 0.16), m = hnoise(at * 0.55 + 11.0);
    float w = wide * (0.62 + 0.8 * n);
    return (1.0 - smoothstep(w - 0.5, w + 0.5, d * 8.0 / max(per, 1e-3))) *
           smoothstep(gap - 0.06, gap + 0.06, m * 0.6 + n * 0.4);
}
float3 handDrawn(float2 uv, float2 du, float2 dv, float3 raw, float ground, float soft, float2 place) {
    float tw, th;
    tex0.GetDimensions(tw, th);
    // .26: a weak card's parts are half the size their distances are told in (handFar's .a): counted as the others'
    float2 size = float2(tw, th) / max(sceneColor.Load(int3(0, 0, 0)).a, 0.25), gx = du * size, gy = dv * size;
    // the ground by its place in the world: a picture lies in pieces there, a cell another one than the next
    float2 at = ground > 0.5 ? place : uv * size * 0.1;
    float per = max(sqrt(abs(gx.x * gy.y - gx.y * gy.x)), 0.35 * max(length(gx), length(gy)));
    float big = max(targetSize.y / 900.0, 0.8);
    float away = per * big;  // as the trial pictures' 900 lines
    float2 bend = float2(0.0, 0.0), slip = float2(0.0, 0.0);
    [branch] if (ground < 0.5) {  // the ground: the pieces' edges would show
        bend = handBend(at * 0.10, 0.35) * 2.5;
        slip = handBend(at * 0.055 + 90.0, 0.2) * 4.5;
    }
    float4 c4 = tex0.SampleGrad(samp0, uv + slip / size, du, dv);
    float3 c = c4.a > 0.5 ? c4.rgb : raw;
    float3 k = sceneColor.SampleGrad(samp0, uv + bend / size, du, dv).rgb;
    float some = smoothstep(0.40, 0.60, handFbm(at * 0.030 + 13.0));
    float thin = lerp(1.0, 0.62, smoothstep(1.2, 4.0, away)) * big;
    float mains = handPen(k.g, per, 1.55 * thin, at, 0.16) * lerp(0.45, 1.0, smoothstep(7.0, 2.5, away));
    float fine = smoothstep(3.6, 1.5, away);
    // 3.0.29-beta.19 (the survey 30.12, 17 and 18: walls and roofs all in scraps of lines): where a picture is crowded
    // with small lines few of them are drawn, and a line that is drawn goes on for longer
    float crowd = smoothstep(0.46, 0.24, sceneColor.SampleLevel(samp0, uv, max(log2(max(tw, th)) - 4.0, 0.0)).r);
    float small_ = handPen(k.r, per, 1.0 * thin, at * 0.6 + 50.0, lerp(0.60, 0.34, some)) * 0.66 * fine;
    small_ *= 1.0 - 0.72 * crowd;
    float ink = max(mains, small_) * (1.0 - 0.45 * soft);
    if (ground > 0.5) {  // grass: its blades are no lines of a drawing (rows of the same strokes on a field)
        float3 low = tex0.SampleLevel(samp0, uv, max(log2(max(tw, th)) - 4.0, 0.0)).rgb;
        float2 edge = min(frac(uv), 1.0 - frac(uv)) * size;  // where the picture meets itself: no line of its own
        ink *= smoothstep(1.0, 5.0, min(edge.x, edge.y));
        ink *= smoothstep(0.050, 0.020, low.g - max(low.r, low.b)) *
               smoothstep(0.30, 0.12, low.g - low.b + 0.5 * (low.g - low.r));
    }
    float shine = 0.0;
    [branch] if (ground < 0.5) shine = handPen(k.b, per, 1.3 * big, at + 90.0, 0.42) * fine;
    // the paint: wide stains of a brush, darker where one dried
    float stain = handFbm(at * 0.035 + 4.0), fibre = handFbm(at * float2(0.16, 0.05) + 20.0);
    c *= 1.0 + (smoothstep(0.35, 0.65, stain) - 0.5) * 0.13 + (fibre - 0.5) * 0.09;
    c = lerp(c, c * float3(1.05, 0.98, 0.90), smoothstep(0.5, 0.7, fibre) * 0.6 * (1.0 - ground));
    c *= 1.0 - 0.07 * (1.0 - smoothstep(0.0, 0.018, abs(stain - 0.52)));
    c = lerp(c, min(c * 1.22 + float3(0.06, 0.05, 0.02), 1.0), shine * 0.5);
    return saturate(lerp(c, c * float3(0.30, 0.20, 0.24) + float3(0.035, 0.018, 0.03), ink * 0.88));
}
// The paving laid anew by the place in the world ([effects] anime_paving): round stones where the picture is pale, long
// slabs where it is darker, drawn stone by stone only here and there - its colour the picture's, its pattern never
// repeating. .a how much it is a paving at all: a pale quiet colour, joints close together.
float4 handStones(float2 p) {
    float2 c = floor(p), id = c;
    float a = 9.0, b = 9.0;
    [unroll] for (int k = 0; k < 9; ++k) {
        float2 cell = c + float2(float(k % 3), float(k / 3)) - 1.0;
        float2 o = 0.5 + (float2(hhash(cell + 101.0), hhash(cell + 907.0)) - 0.5) * 0.85;
        float d = length(p - cell - o);
        if (d < a) {
            b = a;
            a = d;
            id = cell;
        } else {
            b = min(b, d);
        }
    }
    return float4(b - a, hhash(id + 303.0), hhash(id + 808.0), a);
}
// 3.0.29-beta.19 (the survey 30.12, 11: every town's paving the same large slabs, empty in the 3D view): a town's own
// laying (core/anime_paving kindOf): 0 round stones and slabs, 1 small setts in rows, 2 square flags, 3 bricks,
// 4 small round stones
float4 handPaving(float2 uv, float2 w, float px, uint kind) {
    float tw, th;
    tex0.GetDimensions(tw, th);
    float level = max(log2(max(tw, th)) - 3.0, 0.0);
    float3 low = tex0.SampleLevel(samp0, uv, level).rgb;
    float2 k = sceneColor.SampleLevel(samp0, uv, level + 2.0).rg;  // the whole picture's, not a stone's
    float lum = dot(low, float3(0.3, 0.59, 0.11));
    float hue = max(low.r, max(low.g, low.b)) - min(low.r, min(low.g, low.b));
    float sandy = kind == 5u ? 1.0 : 0.0;  // Morroc's bricks are the sand's colour (12: its paving in scraps)
    float laid = smoothstep(lerp(0.20, 0.56, sandy), lerp(0.165, 0.48, sandy), hue) *
                 smoothstep(lerp(0.54, 0.40, sandy), lerp(0.62, 0.48, sandy), lum) *
                 // .24: Morroc's picture has few clear lines and was taken for sand, its own scraps left
                 smoothstep(lerp(0.78, 0.93, sandy), lerp(0.70, 0.85, sandy), min(k.r, k.g)) *
                 smoothstep(0.045, 0.030, low.g - max(low.r, low.b)) *
                 lerp(1.0, smoothstep(0.02, -0.02, low.g - low.r), sandy);  // sand, no lawn
    kind = kind == 5u ? 3u : kind;
    [branch] if (laid < 0.01) return float4(low, 0.0);
    float2 q = w + (float2(handFbm(w * 0.05), handFbm(w * 0.05 + 20.0)) - 0.5) * (kind == 0u || kind == 4u ? 7.0 : 1.6);
    float pale = smoothstep(-0.05, 0.05, lum - 0.765 + (handFbm(w * 0.11) - 0.5) * 0.05);
    float wash = handFbm(w * 0.013) * 0.8 + handFbm(w * 0.045 + 7.0) * 0.2;
    float many = kind == 4u ? 0.27 : 0.19;  // stones a unit
    bool round_ = kind == 4u || (kind == 0u && pale > 0.5);
    float4 stone = float4(0.0, 0.0, 0.0, 0.0);
    [branch] if (round_) stone = handStones(q * many);
    float2 per = kind == 1u ? float2(0.24, 0.32) : kind == 2u ? float2(0.13, 0.13) : kind == 3u ? float2(0.13, 0.30)
                                                                                                : float2(0.115, 0.23);
    float2 slab = kind == 0u ? float2(q.x * 0.9239 - q.y * 0.3827, q.x * 0.3827 + q.y * 0.9239) * per : q * per;
    slab.x += kind == 2u ? 0.0 : kind == 3u ? 0.5 * floor(slab.y) : hhash(float2(floor(slab.y), 4.0));
    float2 id = floor(slab), f = slab - id;
    float edge = min(min(f.x, 1.0 - f.x) * (per.y / per.x), min(f.y, 1.0 - f.y));
    many = round_ ? many : per.y;
    float4 s = round_ ? stone : float4(edge * 1.3, hhash(id + 303.0), hhash(id + 808.0), 0.0);
    float3 even = lerp(low, float3(lum, lum, lum), 0.25);
    float3 c = lerp(even * float3(0.90, 0.89, 0.93), even * float3(1.0, 0.965, 0.90),
                    smoothstep(0.30, 0.62, wash) * 0.6 + 0.4);
    float some = lerp(0.35, 1.0, smoothstep(0.40, 0.56, handFbm(w * 0.034 + 31.0)));
    c *= 1.0 + (floor(s.y * 3.0) / 2.0 - 0.5) * 0.085 * lerp(0.35, 1.0, some);
    c = lerp(c, c * float3(1.05, 1.0, 0.93), step(0.80, s.z) * 0.8 * some);
    float aa = 0.012 + px * many, close_ = smoothstep(0.21, 0.056, px * many);
    float breaks = lerp(kind == 3u ? 0.6 : 0.0, 1.0, smoothstep(0.30, 0.52, hnoise(q * 0.23 + s.y * 3.0)));
    float ink = (1.0 - smoothstep(0.050, 0.050 + aa, s.x)) * lerp(0.16, 0.85, some) * breaks * close_;
    c = lerp(c, c * float3(0.62, 0.545, 0.55), ink);
    c += 0.030 * (1.0 - smoothstep(0.05, 0.10 + aa, abs(s.x - 0.12))) * some * breaks * close_;
    // the brush, two ways by the place
    float2 u = float2(q.x * 0.8 - q.y * 0.6, q.x * 0.6 + q.y * 0.8);
    float2 v = float2(q.x * 0.35 + q.y * 0.94, q.y * 0.35 - q.x * 0.94);
    float way = smoothstep(0.44, 0.54, handFbm(w * 0.028 + 60.0)), one = 0.0, two = 0.0;
    [branch] if (way < 1.0) one = hnoise(u * float2(0.09, 0.36)) * 0.6 + hnoise(u * float2(0.2, 0.95) + 5.0) * 0.4;
    [branch] if (way > 0.0)
        two = hnoise(v * float2(0.09, 0.36) + 40.0) * 0.6 + hnoise(v * float2(0.2, 0.95) + 15.0) * 0.4;
    float brush = lerp(one, two, way);
    c *= 1.0 + (smoothstep(0.3, 0.7, brush) - 0.5) * 0.085;
    return float4(saturate(c), smoothstep(0.30, 0.62, laid));  // the two layings do not mix
}
// 3.0.29-beta.15 (the owner 30.12: «земля, трава какая-то не очень»): grass, earth and sand drawn by the place in the
// world, no tile of the picture's in it - its colour from the whole picture (a part of it where two meet), grass in
// three tones whose borders are blades, tufts of a few strokes standing to the map's north (up),
// earth in long strokes with a pebble here and there. .a how much it is such ground: green, or a picture without lines.
float handTufts(float2 w, float2 up, float size, float many, float px, out float tip) {
    float2 side = float2(up.y, -up.x);
    float2 q = float2(dot(w, side), dot(w, up)) / size;
    float2 c = floor(q);
    float got = 0.0;
    tip = 0.0;
    [unroll] for (int k = 0; k < 6; ++k) {  // its own cell and those beside and below: a tuft reaches up and sideways
        float2 cell = c + float2(float(k % 3) - 1.0, -float(k / 3));
        float2 at = q - cell - float2(0.25 + 0.5 * hhash(cell + 11.0), 0.05 + 0.4 * hhash(cell + 57.0));
        float here = step(hhash(cell + 203.0), many * smoothstep(0.46, 0.66, hnoise(cell * 0.31 + 60.0)));
        [branch] if (here > 0.0) {
            float tall = 0.42 + 0.33 * hhash(cell + 91.0);
            float h = at.y / tall;
            float turn = hhash(cell + 77.0) - 0.5;
            [unroll] for (int b = 0; b < 4; ++b) {
                float lean = (float(b) - 1.5) * 0.20 + turn * 0.16;
                float reach = 1.0 - 0.22 * abs(float(b) - 1.5 - turn);
                float x = at.x - (float(b) - 1.5) * 0.045 - lean * h * h;
                float wide = 0.040 * (1.0 - h / reach) + 0.004;
                float in_ = 1.0 - smoothstep(wide - 0.4 * px / size, wide + 0.6 * px / size, abs(x));
                in_ *= smoothstep(0.0, 0.30, h) * step(h, reach);  // it grows out of the grass, no foot of its own
                tip = in_ > got ? h : tip;
                got = max(got, in_);
            }
        }
    }
    return got;
}
float4 handSoil(float2 uv, float2 w, float2 up, float px, float stand) {
    float tw, th;
    tex0.GetDimensions(tw, th);
    float top = log2(max(tw, th));
    float2 k = sceneColor.SampleLevel(samp0, uv, max(top - 3.0, 0.0)).rg;
    // 3.0.29-beta.22 (the survey, 19: square borders between the grass and the earth, each cell its own colour):
    // the colour round the place, never over the picture's edge - the next picture goes on from there
    float paint = 0.0;  // a clear blue is a painting on the ground (the arms on Moscovia's square), no earth nor grass
    float3 low = float3(0.0, 0.0, 0.0);
    [unroll] for (int t_ = 0; t_ < 9; ++t_) {
        float turn = float(t_) * 0.7853982;
        float2 o = t_ == 8 ? float2(0.0, 0.0) : float2(cos(turn), sin(turn)) * (t_ % 2 == 0 ? 0.16 : 0.09);
        float3 one = tex0.SampleLevel(samp0, clamp(uv + o, 0.032, 0.968), max(top - 4.0, 0.0)).rgb;
        low += one / 9.0;
        paint = max(paint, smoothstep(0.16, 0.28, one.b - one.r));
    }
    float green = smoothstep(0.015, 0.055, low.g - max(low.r, low.b)) +
                  smoothstep(0.02, 0.08, low.g - low.b) * smoothstep(-0.062, -0.022, low.g - low.r);
    green = saturate(green);
    float hue = max(low.r, max(low.g, low.b)) - min(low.r, min(low.g, low.b));
    // 3.0.29-beta.19 (the survey 30.12, 15 and 20): stones with moss - a picture of lines whose green is faint - are no
    // grass: prt_fild05's banks, the blots on Prontera's side streets
    green *= lerp(1.0, smoothstep(0.10, 0.18, hue), smoothstep(0.74, 0.64, min(k.r, k.g)));
    float soil = max(green, smoothstep(0.70, 0.80, min(k.r, k.g) + 0.5 * (hue - 0.25)));  // not Morroc's brick
    soil *= 1.0 - paint;
    [branch] if (soil < 0.01) return float4(low, 0.0);
    float close_ = smoothstep(0.55, 0.16, px) * stand;  // stand: 0 where the ground is seen along it
    float2 side = float2(up.y, -up.x);
    float2 s = float2(dot(w, side), dot(w, up));
    float lum = dot(low, float3(0.3, 0.59, 0.11));
    float soft = 0.010 + 0.05 * px;
    float some = smoothstep(0.42, 0.60, handFbm(w * 0.045 + 60.0));
    float3 g = low, e = low;
    [branch] if (green > 0.004) {
        // grass
        float3 mid = lerp(float3(lum, lum, lum), low, 1.05);
        mid = lerp(mid, float3(lum * 0.92, lum * 1.12, lum * 0.50), 0.35);
        float blades = (hnoise(float2(s.x * 1.9, s.y * 0.45)) - 0.5) * 0.10 +
                       (hnoise(float2(s.x * 0.8 + 9.0, s.y * 0.3)) - 0.5) * 0.08;
        float wide = handFbm(w * 0.048 + 3.0) + blades * (0.35 + 0.65 * close_);
        float deep = 1.0 - smoothstep(0.42 - soft, 0.42 + soft, wide);
        float lit = smoothstep(0.575 - soft, 0.575 + soft, wide);
        g = mid;
        g = lerp(g, mid * float3(0.85, 0.93, 0.91), deep);
        g = lerp(g, mid * float3(1.10, 1.07, 0.97) + float3(0.02, 0.02, 0.0), lit);
        g *= 1.0 + (hnoise(float2(s.x * 0.10, s.y * 0.28) + 31.0) - 0.5) * 0.09;  // the brush
        [branch] if (close_ > 0.01) {
            float tip, tip2;
            float tuft = handTufts(w, up, 6.4, 0.85, px, tip) * close_;
            float fine = handTufts(w + 40.0, up, 3.7, 0.60, px, tip2) * close_;
            g = lerp(g, lerp(mid * float3(0.60, 0.74, 0.72), mid * float3(0.96, 1.02, 0.80), tip2), fine * 0.55);
            float3 blade = lerp(mid * float3(0.58, 0.72, 0.68), mid * float3(1.24, 1.18, 0.86),
                                smoothstep(0.05, 0.75, tip));
            g = lerp(g, blade, tuft * 0.85);
        }
    }
    [branch] if (green < 0.996) {
        // earth and sand
        float2 b = s + (float2(handFbm(s * 0.06), handFbm(s * 0.06 + 20.0)) - 0.5) * 9.0;
        float drift = handFbm(float2(b.x * 0.028, b.y * 0.075) + 5.0);
        float strokes = hnoise(float2(b.x * 0.10, b.y * 0.55) + 40.0) * 0.6 +
                        hnoise(float2(b.x * 0.22, b.y * 1.2) + 8.0) * 0.4;
        drift += (strokes - 0.5) * 0.16;
        e = low;
        e = lerp(e, low * float3(0.93, 0.90, 0.90), 1.0 - smoothstep(0.42 - soft, 0.42 + soft * 2.0, drift));
        e = lerp(e, min(low * float3(1.06, 1.06, 1.03) + 0.015, 1.0),
                 smoothstep(0.57 - soft, 0.57 + soft * 2.0, drift));
        float rim = (1.0 - smoothstep(0.0, 0.012 + 0.03 * px, abs(drift - 0.42))) *
                    smoothstep(0.45, 0.6, hnoise(b * 0.12 + 70.0));
        e = lerp(e, low * float3(0.74, 0.66, 0.66), rim * 0.55 * close_);
        [branch] if (close_ > 0.01) {
            float2 pc = floor(w / 4.6), pq = w / 4.6 - pc - 0.2 - 0.6 * float2(hhash(pc + 7.0), hhash(pc + 19.0));
            float r = length(pq * float2(1.0, 1.35)) + (hnoise(pq * 9.0 + pc) - 0.5) * 0.03;
            float big = 0.045 + 0.075 * hhash(pc + 33.0);
            float there = step(hhash(pc + 5.0), 0.05 + 0.22 * some) * close_;
            float a = 0.012 + 0.3 * px / 4.6;
            e = lerp(e, low * float3(0.52, 0.45, 0.48), (1.0 - smoothstep(big, big + a, r)) * there);
            e = lerp(e, lerp(low * 0.94, min(low * 1.14 + 0.03, 1.0), smoothstep(-0.02, 0.03, dot(pq, up))),
                     (1.0 - smoothstep(big - 0.026, big - 0.026 + a, r)) * there);
        }
    }
    return float4(saturate(lerp(e, g, green)), soil);
}
// 3.0.29-beta.15: a cliff's rock by its place in the world: stones cut in facets, each lit by
// its own lean in clean tones, dark cracks between them, their upper edges light; the colour from the picture there.
// .a how much of it is rock
float4 handRock(float2 uv, float3 w, float3 n, float px) {
    float tw, th;
    tex0.GetDimensions(tw, th);
    float top = log2(max(tw, th));
    float3 part = tex0.SampleLevel(samp0, uv, max(top - 3.0, 0.0)).rgb;
    float3 near_ = tex0.SampleLevel(samp0, uv, max(top - 5.0, 0.0)).rgb;
    float slope = 1.0 - smoothstep(0.84, 0.93, abs(n.y));
    float2 k_ = sceneColor.SampleLevel(samp0, uv, max(top - 3.0, 0.0)).rg;
    float most = max(part.r, max(part.g, part.b)), hue = most - min(part.r, min(part.g, part.b));
    float sat = hue / max(most, 0.05);  // grass is green and clear of colour, the green stone of Prontera's hills grey
    float green = smoothstep(0.34, 0.46, sat) * smoothstep(-0.06, -0.01, part.g - max(part.r, part.b));
    float plain = smoothstep(0.70, 0.80, min(k_.r, k_.g) + 0.5 * (hue - 0.25));  // sand, snow: no lines in it
    float edge = (hnoise(float2(w.x + w.z, w.y) * 0.22) - 0.5) * 0.7;
    edge *= step(0.01, slope) * step(slope, 0.99);
    float rock = smoothstep(0.42, 0.58, (1.0 - max(plain, green)) * slope + edge);
    [branch] if (rock < 0.01) return float4(part, 0.0);
    float close_ = smoothstep(1.1, 0.35, px);
    float3 p = w * float3(0.088, 0.062, 0.088);
    p += (float3(hnoise(w.yz * 0.09), hnoise(w.zx * 0.09 + 7.0), hnoise(w.xy * 0.09 + 13.0)) - 0.5) * 1.3;
    float3 b = floor(p - 0.5);
    float best = 9.0, second = 9.0;
    float3 at = float3(0.0, 0.0, 0.0);
    float2 id = float2(0.0, 0.0);
    [unroll] for (int k = 0; k < 8; ++k) {
        float3 cell = b + float3(float(k % 2), float((k / 2) % 2), float(k / 4));
        float2 h = float2(cell.x + cell.y * 37.0, cell.z + cell.y * 59.0);
        float3 o = p - cell - 0.5 - 0.62 * (float3(hhash(h + 3.0), hhash(h + 21.0), hhash(h + 47.0)) - 0.5);
        float d = abs(o.x) * 0.55 + abs(o.y) * 0.62 + abs(o.z) * 0.55 + length(o) * 0.55;
        if (d < best) {
            second = best;
            best = d;
            at = o;
            id = float2(hhash(h + 71.0), hhash(h + 97.0));
        } else {
            second = min(second, d);
        }
    }
    float gap = second - best;
    float3 lean = normalize(n + float3(id.x - 0.5, (id.y - 0.4) * 0.7, frac(id.x * 7.0) - 0.5) * 1.5 + at * 0.45);
    float light = dot(lean, normalize(float3(-0.45, 0.75, -0.35)));
    // strokes of the brush down the stone, and the ragged borders of the tones
    float along = hnoise(float2((w.x + w.z) * 0.55, w.y * 0.16) + id * 30.0) - 0.5;
    light += along * 0.34 + (hnoise(float2(w.x - w.z, w.y) * 0.8) - 0.5) * 0.14 * close_;
    // smaller chips on the stone: slanting planes
    float2 chip = float2((w.x + w.z) * 0.20 + w.y * 0.07, w.y * 0.13 - (w.x - w.z) * 0.05) + id * 9.0;
    float2 cc = floor(chip), cf = chip - cc;
    light += (hhash(cc + step(cf.y, cf.x) * 31.0) - 0.5) * 0.10;
    float s = 0.02 + 0.10 * saturate(px);
    // 3.0.29-beta.19 (the survey 30.12, 16: mjolnir_01's rocks a camouflage): the tones closer, the colour evener
    float tone = lerp(0.82, 0.92, smoothstep(0.22 - s, 0.22 + s, light));
    tone = lerp(tone, 1.02, smoothstep(0.50 - s, 0.50 + s, light));
    tone = lerp(tone, 1.09, smoothstep(0.76 - s, 0.76 + s, light));
    float3 low = lerp(part, near_, 0.10);
    float lum = dot(low, float3(0.3, 0.59, 0.11));
    float3 c = lerp(float3(lum, lum, lum), low, 0.85) * lerp(1.16, 0.88, smoothstep(0.25, 0.7, lum)) + 0.02;
    c = c * tone * lerp(float3(0.93, 0.96, 1.06), float3(1.03, 1.01, 0.95), smoothstep(0.7, 1.08, tone));
    // here a crack, there none
    float some = smoothstep(0.38, 0.66, hnoise(float2(w.x + w.z * 0.7, w.y * 0.6) * 0.17 + 3.0));
    float wide = 0.02 + 0.10 * some;
    float crack = 1.0 - smoothstep(wide * 0.45, wide * 0.45 + 0.02 + 0.09 * px, gap);
    float rim = (1.0 - smoothstep(wide + 0.05, wide + 0.08 + 0.09 * px, gap)) * (1.0 - crack) * step(0.02, at.y);
    c = lerp(c, min(c * 1.16 + 0.03, 1.0), rim * close_ * 0.8 * (0.3 + 0.7 * some));
    c = lerp(c, lum * float3(0.34, 0.29, 0.33), crack * lerp(0.35, 0.85, close_) * (0.12 + 0.88 * some));
    return float4(saturate(c), rock);
}
#endif

// 3.0.26-beta.19 ([effects] season_halo): an actor's frame added as light - Assumptio's glow - where the winter's snow
// lies, laid over in colour (source alpha over its inverse): gold (3.0.26-beta.22 alone light blue), as much of it as
// the light the game would add is bright - added to the snow's white it was lost
float4 haloOnSnow(float3 light) {
    return float4(1.0, 0.82, 0.38, saturate(dot(light, float3(0.2126, 0.7152, 0.0722)) * 0.95));
}

float4 shade(PsIn i) {
    float2 uv0 = ((stage0.y >> 16) & 7) == 1 ? i.uv1 : i.uv0;
    if (((alphaTest >> 29) & 1) != 0) {
#if !defined(UAGFX_SAFE) && !defined(UAGFX_LEAN)
        // 3.0.29-beta.19 (the survey 30.12, 6): a crown's leaves right by the eye go tuft by tuft, no screen's dots
        if (((stage1.y >> 27) & 1) != 0) {
            if ((i.pos.w - 16.0) / 34.0 <= mnoise(uv0 * 14.0) * 0.65 + mnoise(uv0 * 43.0 + 7.0) * 0.35) discard;
        } else
#endif
            nearFade(i.pos);
    }
    float2 du = ddx(uv0);  // outside any branch; the interface path only uses explicit gradients
    float2 dv = ddy(uv0);
#if !defined(UAGFX_SAFE) && !defined(UAGFX_LEAN)
    // 1.8: the point in the view and its surface's slopes, also outside any branch (garbage where unused)
    float pz = i.pos.w;
    float2 pg = (i.pos.xy - 0.5 - float2(jitterX, jitterY)) / max(scale, 1e-3);
    float3 P = float3((pg.x - cx) * pz / max(f0, 1e-3), (pg.y - cy) * pz / max(f1, 1e-3), pz);
    float3 dp1 = ddx(P), dp2 = ddy(P);
    // 1.9, a strip across a seam of the ground (seams.cpp): the other cell's texture where the noise over the world
    // says: one wandering line between the two textures. 1.9.5: diffuse alpha how much the place is the other's
    // (bilinear between the cells' middles: corners round off), the noise up on one side and down on the other - one
    // line both sides agree on. 3.0.5-beta.15 (R-R9XBKP: the strips 7.0 ms of a Radeon 610M's 42 on «Високі», the
    // dearest part): worked out first - a neighbour's strip's pixel the noise leaves the cell's own texture shows
    // nothing (its alpha), and is left before its textures, materials and hills (the most of a strip)
    // 3.0.5-beta.22 (the user: «сделай» - the strips 9.7 ms of a Radeon 610M's 37 on «Високі» where the field's
    // seams are many): far off they fade out - full while a cell (ten units) is 24 pixels of the picture or more,
    // none under 12, where the wandering line was hardly to be seen and cost the same: the game's own edge there
    float seamOther = 1.0, seamNear = 1.0;
    if (((stage1.y >> 31) & 1) != 0) {
        float3 w = P.x * float3(r0, r1, r2) + P.y * float3(r3, r4, r5) + P.z * float3(r6, r7, r8) +
                   float3(r9, r10, r11);
        float n = mnoise(w.xz * 0.22) * 0.65 + mnoise(w.xz * 0.7 + 5.1) * 0.35;
        float side = i.specular.g > 0.5 ? 1.0 : -1.0;
        seamNear = smoothstep(12.0, 24.0, 10.0 * f0 * scale / max(pz, 1.0));
        seamOther = smoothstep(-0.05, 0.05, i.diffuse.a - 0.5 + side * (n - 0.5) * 0.9) * seamNear;
        if ((i.specular.r <= 0.5 ? seamOther : seamNear) < 0.001) discard;  // under half a step of 255
    }
    bool material = ((stage1.y >> 28) & 1) != 0;
    float4 m = float4(0.5, 0.5, 0.5, 0.0);
    float pane = 0.0, paneNumber = 0.0;
    float3 N = float3(0.0, 0.0, -1.0), T = float3(1.0, 0.0, 0.0), B = float3(0.0, 1.0, 0.0);
    float seen = 1.0;
    if (material || ((stage1.y >> 26) & 1) != 0) {  // the materials or the ground's relief (a draw's own, uniform)
        // the surface's normal towards the camera and its texture's way along it (T with u, B with v, the longer 1)
        N = normalize(cross(dp1, dp2));
        if (dot(N, P) > 0.0) N = -N;
        float3 dp2perp = cross(dp2, N), dp1perp = cross(N, dp1);
        T = dp2perp * du.x + dp1perp * dv.x;
        B = dp2perp * du.y + dp1perp * dv.y;
        float im = rsqrt(max(max(dot(T, T), dot(B, B)), 1e-12));
        T *= im;
        B *= im;
        // 2.2.2: how clearly a pixel sees its texture's relief - one measure for the relief, the materials and their
        // glint, each now faded by all three causes the glints of 2.1.5-2.2.1 came from (each had one of its own and
        // passed the others): the texture stretched along the face (a step's side: stripes, 2.1.7), the face seen
        // nearly edge-on, the pixel's texels along one line (the two at once)
        float tw, th;
        tex0.GetDimensions(tw, th);
        float2 tx = du * float2(tw, th), ty = dv * float2(tw, th);  // the texels a screen pixel spans
        float spread = abs(tx.x * ty.y - tx.y * ty.x) / max(max(dot(tx, tx), dot(ty, ty)), 1e-6);
        seen = min(min(saturate(min(length(T), length(B)) * 4.0 - 0.4),
                       saturate(abs(dot(normalize(-P), N)) * 4.0 - 0.1)),
                   saturate(spread * 6.0 - 0.2));
    }
    if (material) {
        m = sceneColor.SampleGrad(samp0, uv0, du, dv);
        m = lerp(float4(0.5, 0.5, 0.5, 0.0), m, seen);  // garbled relief and gloss: none (c_tower2's gaps)
        if (seen > 0.99 && ((stage1.y >> 29) & 1) != 0) {  // parallax: one step along the view by the height
            float3 V = normalize(-P);
            float3 vt = float3(dot(V, T), dot(V, B), dot(V, N));
            // 2.1.5: at most a pixel and a half on the screen - farther, the step left a tile's part of its
            // texture for the next one's (smears and torn edges on c_tower2's floor)
            float2 shift = (m.z - 0.5) * 0.035 * vt.xy / (vt.z + 0.42);
            float reach = 1.5 * max(length(du), length(dv));
            uv0 += clamp(shift, -reach, reach);
            m = sceneColor.SampleGrad(samp0, uv0, du, dv);
        }
        paneNumber = floor((sceneColor.SampleGrad(samp0, uv0, du, dv).w - 0.84) * 50.0 + 0.5);
        pane = saturate((m.w - 0.74) * 9.0);  // 1.21: a window's pane (material_ps): glass's gloss
        if (m.w > 0.72) m.w = 0.35 * pane;
    }
    // 3.0.16-beta.29: [effects] sharp_sprites (bit 29)
    float2 uvSharp = ((stage0.y >> 29) & 1) != 0 ? sharpTexel(uv0, du, dv) : uv0;
    float4 t0 = tex0.SampleGrad(samp0, uvSharp, du, dv);
    if (((stage1.y >> 26) & 1) != 0) t0.rgb *= relief(uv0, du, dv, seen);  // 0.71: the ground
    if (((stage0.y >> 31) & 1) != 0) {  // 3.0.29-beta.13: [effects] anime_hand, anime_paving (stage1's bit 29)
        float3 across = cross(dp1, dp2);
        float up = across.x * r1 + across.y * r4 + across.z * r7;
        float floor_ = ((stage1.y >> 30) & 1) != 0 ? 1.0 : 0.0;
        float3 w = P.x * float3(r0, r1, r2) + P.y * float3(r3, r4, r5) + P.z * float3(r6, r7, r8) +
                   float3(r9, r10, r11);
        float4 laid = float4(0.0, 0.0, 0.0, 0.0);
        float steep = abs(up) / max(length(across), 1e-12);  // 1 flat, 0 upright
        [branch] if (((stage1.y >> 29) & 1) != 0 && steep > 0.05) {
            float px = sqrt(length(across)) * 0.9 * max(targetSize.y / 900.0, 0.8);
            [branch] if (steep > 0.6) laid = handPaving(uv0, w.xz, px, (stage1.y >> 19) & 7u);
            [branch] if (laid.a < 0.996) {
                // 3.0.29-beta.17 (the owner 30.12: «кручу камеру, текстуры двигаются с камерой»): the map's north, not
                // up the screen - by the view the whole drawing swung round the map's corner as the camera turned
                const float2 ahead = float2(0.0, 1.0);
                float stand = smoothstep(0.22, 0.45, abs(dot(across, normalize(P))) / max(length(across), 1e-12));
                float4 soil = float4(0.0, 0.0, 0.0, 0.0);
                // 3.0.29-beta.15: up a slope the place goes on by its height; the rock over the grass
                [branch] if (steep > 0.12) soil = handSoil(uv0, w.xz + w.y * 0.7, ahead, px, stand);
                [branch] if (steep < 0.93) {
                    float3 n = across / max(length(across), 1e-12);
                    n = float3(n.x * r0 + n.y * r3 + n.z * r6, n.x * r1 + n.y * r4 + n.z * r7,
                               n.x * r2 + n.y * r5 + n.z * r8);
                    float4 rock = handRock(uv0, w, n.y < 0.0 ? -n : n, px);
                    float both = 1.0 - (1.0 - rock.a) * (1.0 - soil.a);
                    soil = float4(lerp(soil.rgb, rock.rgb, rock.a / max(both, 1e-3)), both);
                }
                float all = 1.0 - (1.0 - laid.a) * (1.0 - soil.a);
                laid = float4(lerp(soil.rgb, laid.rgb, laid.a / max(all, 1e-3)), all);
            }
        }
        float flat_ = floor_ * smoothstep(0.35, 0.6, steep);  // a cliff: whole lines
        [branch] if (laid.a < 0.996) {  // the paving over all of it: the picture's own is not drawn
            // 3.0.29-beta.15: a pale step's top (Geffen's stairs): a scrap of a wall's picture, its lines cut short
            if (floor_ < 0.5) flat_ = 1.6 * smoothstep(0.88, 0.95, steep) *
                                      smoothstep(0.66, 0.74, dot(t0.rgb, float3(0.3, 0.59, 0.11)));
            laid.rgb = lerp(handDrawn(uv0, du, dv, t0.rgb, floor_, flat_, (w.xz + w.y * 0.7) * 0.64),
                            laid.rgb, laid.a);
        }
        t0.rgb = laid.rgb;
    }
#else
    float4 t0 = ((stage0.y >> 29) & 1) != 0 ? tex0.SampleGrad(samp0, sharpTexel(uv0, du, dv), du, dv)
                                             : tex0.Sample(samp0, uv0);  // 3.0.16-beta.29: sharp_sprites
#endif
    if (uiMode == 3)
        t0 = twinTexel(i.pos.xy);
    else if (uiMode != 0)
        t0 = uiSample(uv0, du, dv, i.pos.xy);
    float2 uv1 = ((stage1.y >> 16) & 7) == 0 ? i.uv0 : i.uv1;
    float4 t1 = tex1.Sample(samp1, uv1);
    if (((stage1.y >> 25) & 1) != 0) t1 = smoothLightmap(uv1, t1);  // 0.22.6: the ground's lightmap (2.5.2: lean too)
    if (colorKey != 0) {  // colour-keyed textures carry the key as alpha 0 (TextureLevels, Task 10)
        if (((stage0.y >> 24) & 1) != 0 && t0.a == 0) discard;
        if (((stage1.y >> 24) & 1) != 0 && t1.a == 0) discard;
    }
    float4 c = i.diffuse;  // stage 0 off: diffuse
    if ((stage0.x & 255) != 1) {
        c = stage(stage0, i.diffuse, i.specular, i.diffuse, t0);
        if ((stage1.x & 255) != 1) c = stage(stage1, i.diffuse, i.specular, c, t1);
    }
#if !defined(UAGFX_SAFE) && !defined(UAGFX_LEAN)
    if (((stage1.y >> 27) & 1) != 0) {  // 1.7: the trees
        float cover;
        c.rgb = leafLight(i.pos.xy, uv0, du, dv, c.rgb, cover);
        // 3.0.29-beta.15: a drawn crown's edge is one shape, its pinholes closed
        if (cover >= 0.0) c.a = saturate((lerp(t0.a, cover, 0.65) - 0.44) * 6.0 + 0.5) * i.diffuse.a;
        // 3.0.29-beta.19 (the survey 30.12, 6: prt_fild05, a crown by the camera all long smears; .18's measure was by
        // the texture's size - none with the HD pack's): a leaf face close by and seen nearly along itself thins out
        float3 leafFace = cross(dp1, dp2);
        float facing = abs(dot(leafFace, normalize(P))) / max(length(leafFace), 1e-12);
        c.a *= lerp(1.0, smoothstep(0.10, 0.32, facing), smoothstep(420.0, 180.0, pz));
    }
    if (((stage0.y >> 28) & 1) != 0) c.rgb = spriteLight(uv0, du, dv, c.rgb);  // 1.17: the characters
    if (material) {
        c.rgb = materialLight(c.rgb, m, P, N, T, B, seen);  // 1.8: the materials
        // 1.14, cliffs: a steep face whose texture the game stretches along it (one of its coordinates moves far
        // slower over the world than the other: T or B short) gets a rock's own detail over the world, in the
        // face's own two axes, breaking the streaks - its picture is not taken apart (an atlas's quarters stay)
        float stretch = 1.0 - saturate(min(length(T), length(B)) * 2.5);
        float3 nw = N.x * float3(r0, r1, r2) + N.y * float3(r3, r4, r5) + N.z * float3(r6, r7, r8);
        float k = stretch * (1.0 - smoothstep(0.5, 0.8, abs(nw.y))) * twinH;
        // 1.21, windows at night (uiPixels.z how much): a pane on a wall glows warm, one window in three left dark
        if (uiPixels.z > 0.0 && pane > 0.0 && uiPixels.w < 0.5) {  // .36: not on a marked town's walls
            float wall = 1.0 - smoothstep(0.35, 0.6, abs(nw.y));
            // 3.0.29-beta.35: by the window's number (paneAt): the lowest three dark - its blurred rim reads so too
            float on = step(3.5, paneNumber);
            float3 warm = float3(1.0, 0.84, 0.52) * (0.85 + 0.03 * saturate(paneNumber - 3.0) * (paneNumber - 3.0));
            c.rgb = lerp(c.rgb, warm, saturate(pane * 1.3) * wall * on * uiPixels.z);
        }
        if (k > 0.01) {
            float3 w = P.x * float3(r0, r1, r2) + P.y * float3(r3, r4, r5) + P.z * float3(r6, r7, r8) +
                       float3(r9, r10, r11);
            float2 a = abs(nw.x) > abs(nw.z) ? float2(w.z, w.y) : float2(w.x, w.y);
            float detail = mnoise(a * 0.9) * 0.5 + mnoise(a * 2.3 + 7.1) * 0.3 + mnoise(a * 5.7 + 3.3) * 0.2;
            float crack = smoothstep(0.06, 0.0, abs(mnoise(a * 1.4 + 9.2) - 0.5));
            c.rgb *= lerp(1.0, (0.78 + 0.42 * detail) * (1.0 - 0.35 * crack), saturate(k));
        }
    }
    // 3.0.29-beta.36 (core/town_windows): a marked town's windows - the glass lit from inside with its bars, curtains
    // and folds left readable, a weak light of it on the wall beside
    [branch] if ((material || ((stage0.y >> 31) & 1) != 0) && uiPixels.z > 0.0 && abs(uiPixels.w - 1.0) < 0.5)
        c.rgb = townWindows(uv0, du, dv, c.rgb, t0.rgb, cross(dp1, dp2), !material);
    if (((stage0.y >> 26) & 1) != 0) c.rgb *= hillLight(P);  // 1.15: smooth hills
    if (((stage1.y >> 30) & 1) != 0 && ((stage0.y >> 31) & 1) == 0) {  // 1.8: the ground's large patches
        float3 w = P.x * float3(r0, r1, r2) + P.y * float3(r3, r4, r5) + P.z * float3(r6, r7, r8) +
                   float3(r9, r10, r11);
        float warm = (mnoise(w.xz * 0.03 + 17.0) - 0.5) * 0.35;
        // 3.0.4-beta.31 (R-KZBBTN: «непонятный оттенок» - alberta's white paving in bluish and yellowish patches):
        // warmer and colder as much as the ground has a colour of its own - grass, earth and sand as before, white
        // and grey stone only lighter and darker
        float most = max(c.r, max(c.g, c.b));
        warm *= smoothstep(0.06, 0.25, (most - min(c.r, min(c.g, c.b))) / max(most, 1e-3));
        c.rgb *= (0.88 + 0.24 * mnoise(w.xz * 0.012)) * float3(1.0 + warm * 0.6, 1.0 + warm * 0.15, 1.0 - warm * 0.5);
    }
    // 1.9: a strip across a seam - its alpha (seamOther, worked out above)
    if (((stage1.y >> 31) & 1) != 0) {
        bool own = i.specular.r > 0.5;  // 1.9.2: the cell's own band at the edge, its rim covered
        // 1.25: the own band whole at the edge (drawn first, applySeams) - partly see-through, the texture's dark rim
        // under it showed through the neighbour's strip as a line along the cells (the desert's "cracks")
        // 2.0.2: whole over the rim only, then fading out - whole over all of it, its mirror's axis showed
        c.a = own ? (1.0 - smoothstep(0.3, 0.9, i.specular.b)) * seamNear : seamOther;
    }
#endif
    if (((alphaTest >> 24) & 1) != 0) c = castRing(i.uv0, i.diffuse);  // 3.0.15-beta.2: [effects] new_casting
    else if (((alphaTest >> 25) & 1) != 0) c = castCircle(i.uv0, du, dv, i.diffuse);
    else if (((alphaTest >> 26) & 1) != 0 && ((alphaTest >> 28) & 1) != 0) c = spiritOrb(i.uv0, i.diffuse);  // .10
    else if (((alphaTest >> 27) & 1) != 0 && ((alphaTest >> 28) & 1) != 0) c = fireWallFlame(c);  // 3.0.16-beta.24
    else if (((alphaTest >> 26) & 1) != 0 && ((alphaTest >> 27) & 1) != 0) c = mageSoft(c);  // 3.0.16-beta.27
    else if (((alphaTest >> 26) & 1) != 0) c = mageLayer(c, false);  // 3.0.15-beta.8, .11: [effects] mage_effects
    else if (((alphaTest >> 28) & 1) != 0) c = mageLayer(c, true);
    else if (((alphaTest >> 27) & 1) != 0) c = mageSolid(i.pos, i.uv0, c);
    if (fogEnable == 2) c.rgb = lerp(c.rgb, fogColor.rgb, fogColor.a);  // 2.3: uaRO Studio's X-ray, the state's colour
    // 3.0.29-beta.18: fogColor.a how much of the game's fog (core outdoors gameFogShare)
    else if (fogEnable != 0) c.rgb = lerp(c.rgb, fogColor.rgb, (1.0 - i.specular.a) * fogColor.a);
    if (((alphaTest >> 31) & 1) != 0) c.rgb *= nearDark(i.pos.w);
    float alphaStep = fwidth(c.a);  // outside any branch
    if (((alphaTest >> 17) & 1) != 0) {
        // Stage 4, alpha to coverage: the test's edge (alpha >= ref) as coverage over about one pixel, so the edge
        // stays where the test put it and is smooth.
        float ref = float((alphaTest >> 8) & 255) / 255.0;
        c.a = saturate((c.a - ref) / max(alphaStep, 1e-4) + 0.5);
    } else if (((alphaTest >> 16) & 1) != 0 && !passes(alphaTest & 255, round(c.a * 255.0), (alphaTest >> 8) & 255)) {
        discard;
    }
    // Part 3 (DLSS): an opaque interface draw covers the world wholly in the layer, whatever alpha it carries.
    if (((alphaTest >> 18) & 1) != 0) c.a = 1.0;
    // 0.67, soft particles: an effect fades over the last few units before what is behind it (the frame's depth so
    // far, sceneDepth) - no hard line where it goes into the ground; its colour too when it adds light (bit 21).
#if !defined(UAGFX_SAFE) && !defined(UAGFX_LEAN)
    if (((alphaTest >> 20) & 1) != 0) {
        float behind = viewDepth(sceneDepth.Load(int3(int2(i.pos.xy), 0))) - viewDepth(i.pos.z);
        float fade = smoothstep(0.0, 1.0, saturate(behind / 7.0));
        c.a *= fade;
        if (((alphaTest >> 21) & 1) != 0) c.rgb *= fade;
    }
#endif
    // 2.7.38: a skill's light laid over softly (draw.cpp: the target's colour its factor, not its alpha) - as much
    // of it as its alpha lets through
    if (((alphaTest >> 23) & 1) != 0) c.rgb *= c.a;
    if (((alphaTest >> 30) & 1) != 0) c = haloOnSnow(c.rgb * c.a);
    seeThrough(i.pos, uv0, du, dv, c);  // 3.0.13-beta.30: the silhouette - last
    return c;
}

float4 draw_ps(PsIn i) : SV_Target { return shade(i); }

// 2.5: the same shader without the world's extras (UAGFX_LEAN, pipeline.cpp: the materials, the relief, the hills,
// the seams, the leaves, the sprites' light, the soft particles): a draw with none of their bits - the sprites, the
// effects, the interface, most of a frame - takes it: fewer registers and no explicit gradients, which the old cards
// pay for dearly. 2.5.2: the smooth lightmap stays in it - the ground of a weak card's set is lean with it.
float4 draw_lean_ps(PsIn i) : SV_Target { return shade(i); }

// 0.18, the glow of effects: world draws also write the light they add into a second target, blended the same way.
// A draw that adds light (alphaTest bit 19; also one that multiplies, which scales the light under it alike) writes
// its colour; any other writes no colour with its alpha, so whatever covers the light takes it away as it hides it.
struct GlowOut {
    float4 c : SV_Target0;
    float4 g : SV_Target1;
};

GlowOut draw_glow_ps(PsIn i) {
    GlowOut o;
    o.c = shade(i);
    o.g = ((alphaTest >> 19) & 1) != 0 ? o.c : float4(0.0, 0.0, 0.0, o.c.a);
    // 2.7.36 (the tester in Comodo at night: «скилы очень яркие»): a skill's light 40 % into the glow (bit 22) - a
    // Magnus' columns, their light piled up, and its halo and light on what is around laid a white blot over them
    if (((alphaTest >> 22) & 1) != 0) o.g.rgb *= 0.4;
    return o;
}

GlowOut draw_glow_lean_ps(PsIn i) { return draw_glow_ps(i); }  // 2.5: with UAGFX_LEAN

struct PresentOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

PresentOut present_vs(uint id : SV_VertexID) {
    PresentOut o;
    float2 t = float2((id << 1) & 2, id & 2);  // a triangle covering the viewport
    o.pos = float4(t * float2(2, -2) + float2(-1, 1), 0, 1);
    o.uv = lerp(sourceRect.xy, sourceRect.zw, t);
    return o;
}

// Copies part of a texture: one bilinear sample when it is not shrunk, else the average of n x n samples over the
// destination pixel's footprint (supersampling; the target read back at the game's size).
// One destination pixel of a copy: a bilinear sample when the source is not shrunk, else the average of n x n
// samples over the pixel's footprint (supersampling; the target read back at the game's size). Every tap stays
// inside the source rectangle (stage 3 review M6).
// 0.58: the world drawn smaller than the screen (render_scale under 100 %) made larger again with sharpening on: a
// Catmull-Rom spline (nine bilinear taps, after Jimenez's and Pettineo's) - sharper than bilinear, then CAS on it, as
// AMD's FSR 1 sharpens its upscale (our own filter, not AMD's EASU).
float3 crTap(float2 p) { return tex0.SampleLevel(samp0, clamp(p, sourceClamp.xy, sourceClamp.zw), 0).rgb; }
float3 catmullRom(float2 uv) {
    float w, h;
    tex0.GetDimensions(w, h);
    float2 size = float2(w, h);
    float2 at = uv * size;
    float2 t1 = floor(at - 0.5) + 0.5;
    float2 f = at - t1;
    float2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    float2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    float2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    float2 w3 = f * f * (-0.5 + 0.5 * f);
    float2 w12 = w1 + w2;
    float2 p0 = (t1 - 1.0) / size, p3 = (t1 + 2.0) / size, p12 = (t1 + w2 / w12) / size;
    float3 r = crTap(float2(p0.x, p0.y)) * w0.x * w0.y + crTap(float2(p12.x, p0.y)) * w12.x * w0.y +
               crTap(float2(p3.x, p0.y)) * w3.x * w0.y + crTap(float2(p0.x, p12.y)) * w0.x * w12.y +
               crTap(float2(p12.x, p12.y)) * w12.x * w12.y + crTap(float2(p3.x, p12.y)) * w3.x * w12.y +
               crTap(float2(p0.x, p3.y)) * w0.x * w3.y + crTap(float2(p12.x, p3.y)) * w12.x * w3.y +
               crTap(float2(p3.x, p3.y)) * w3.x * w3.y;
    return max(r, 0.0);
}

float3 fetch(float2 uv, float2 dx, float2 dy) {
    if (footprint < 0.999 && sharpen >= 0.0) return catmullRom(uv);
    if (footprint <= 1.0001) return tex0.SampleGrad(samp0, clamp(uv, sourceClamp.xy, sourceClamp.zw), dx, dy).rgb;
    int n = min((int)ceil(footprint), 4);
    float3 sum = 0;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            float2 o = (float2(x, y) + 0.5) / n - 0.5;
            sum += tex0.SampleGrad(samp0, clamp(uv + o.x * dx + o.y * dy, sourceClamp.xy, sourceClamp.zw), dx, dy).rgb;
        }
    return sum / (n * n);
}

// Contrast adaptive sharpening (after AMD FidelityFX CAS, the 5-tap cross; core casSharpen does the same): more local
// contrast where there is detail, flat and linear areas as they are, never beyond the neighbours - no halos.
float3 cas(float3 c, float3 n, float3 s, float3 w, float3 e) {
    float3 mn = min(c, min(min(n, s), min(w, e)));
    float3 mx = max(c, max(max(n, s), max(w, e)));
    float3 amp = sqrt(saturate(min(mn, 1.0 - mx) / max(mx, 1e-5)));
    float3 wgt = amp * (-1.0 / lerp(8.0, 5.0, sharpen));
    return clamp((c + wgt * (n + s + w + e)) / (1.0 + 4.0 * wgt), mn, mx);
}

// Part 3 (DLSS): where each world pixel was in the previous frame, from the game's camera alone (core/game_camera:
// its depth turned back into a point of this frame's view, then shown with the previous view). In target pixels, the
// jitter taken out: the pixel shows the game point x with x * scale + 0.5 + jitter = pixel centre.
float2 motion_ps(PresentOut i) : SV_Target {
    int2 p = int2(i.pos.xy);
    float sz = tex0.Load(int3(p, 0)).r;
    float gx = (float(p.x) - jitterX) / scale;
    float gy = (float(p.y) - jitterY) / scale;
    float zc = farZ * nearZ / (farZ - sz * (farZ - nearZ));
    // 3.0.24-beta.127 (the owner: with DLAA the grass blinks more): where a blade of the 3D grass is nearer (the
    // nearest blade's depth, meadow_near_ps; holeZ 1) - its motion, not the ground's or the far land's behind it: DLAA
    // took the blades' history from where the rock behind them had been and the quick turns showed them blinking
    if (holeZ > 0.5) zc = min(zc, tex1.Load(int3(p, 0)).r);
    float xc = (gx - cx) * zc / f0;
    float yc = (gy - cy) * zc / f1;
    float vx = xc * r0 + yc * r3 + zc * r6 + r9;
    float vy = xc * r1 + yc * r4 + zc * r7 + r10;
    float vz = xc * r2 + yc * r5 + zc * r8 + r11;
    if (vz < 1e-4) return float2(0, 0);  // behind the previous camera
    return float2(vx / vz * f0 + cx - gx, vy / vz * f1 + cy - gy) * scale;
}

// Part 3: a copy that keeps alpha - the premultiplied interface layer over the picture (present_ps writes alpha 1,
// which would black the world out under the layer), and the layer for frame generation.
float4 copy_ps(PresentOut i) : SV_Target {
    float2 dx = ddx(i.uv);
    float2 dy = ddy(i.uv);
    return tex0.SampleGrad(samp0, clamp(i.uv, sourceClamp.xy, sourceClamp.zw), dx, dy);
}

// 0.65: [display] hdr - the picture (sRGB) to HDR10 (PQ, the BT.2020 colours): white at twinX nits, what is near
// white a little brighter (the fires, the sparks, the lamps) - up to twice it. 3.0.26-beta.20 (R-WCCPRM): by
// twinY ([display] hdr_highlights, 0..1) - 1 as before, 0 none over white
float3 toPq(float3 srgb, float paper, float highlights) {
    float3 lin = lerp(pow((srgb + 0.055) / 1.055, 2.4), srgb / 12.92, step(srgb, 0.04045));
    float top = max(lin.r, max(lin.g, lin.b));
    lin *= 1.0 + highlights * smoothstep(0.75, 1.0, top);
    float3 c;
    c.r = dot(lin, float3(0.6274, 0.3293, 0.0433));
    c.g = dot(lin, float3(0.0691, 0.9195, 0.0114));
    c.b = dot(lin, float3(0.0164, 0.0880, 0.8956));
    c *= paper / 10000.0;
    float3 p = pow(max(c, 0.0), 0.1593017578125);
    return pow((0.8359375 + 18.8515625 * p) / (1.0 + 18.6875 * p), 78.84375);
}

// 3.0.28-beta.32: present_ps where neither sharpening, shrinking nor HDR10 is asked for - one bilinear tap and nothing
// to decide a pixel (a machine with no card, 29.12: 7.4 ms of a frame's 21 went to one tap through present_ps, more
// than the half-size world it made larger)
float4 plain_ps(PresentOut i) : SV_Target {
    return float4(tex0.SampleLevel(samp0, clamp(i.uv, sourceClamp.xy, sourceClamp.zw), 0).rgb, 1.0);
}

float4 present_ps(PresentOut i) : SV_Target {
    float2 dx = ddx(i.uv);  // one destination pixel in the source; outside any branch
    float2 dy = ddy(i.uv);
    float3 c = fetch(i.uv, dx, dy);
    if (sharpen >= 0.0)
        c = cas(c, fetch(i.uv - dy, dx, dy), fetch(i.uv + dy, dx, dy), fetch(i.uv - dx, dx, dy), fetch(i.uv + dx, dx, dy));
    if (twinX > 0.0) c = toPq(saturate(c), twinX, twinY);  // 0.65: onto an HDR10 back buffer
    return float4(c, 1);
}

// 0.18, the glow: the light of the world's additive draws shrunk level by level, blurred on the way back up and
// added to the picture (Jimenez, "Next generation post processing in Call of Duty: Advanced Warfare", 2014). For
// these passes sourceClamp.xy is a texel of the source, footprint the glow's strength, sharpen 1 for the first level.
float3 glowTap(float2 uv) { return min(tex0.SampleLevel(samp0, uv, 0).rgb, 16.0); }

float glowWeight(float3 c) { return 1.0 / (1.0 + max(c.r, max(c.g, c.b))); }

// Thirteen taps over a 4 x 4 texel area; the first level weighs its five boxes by brightness (Karis), so that a lone
// spark does not flicker as it moves across the pixels.
float4 glow_down_ps(PresentOut i) : SV_Target {
    float2 t = sourceClamp.xy;
    float2 uv = i.uv;
    float3 a = glowTap(uv + t * float2(-2, -2)), b = glowTap(uv + t * float2(0, -2));
    float3 c = glowTap(uv + t * float2(2, -2));
    float3 d = glowTap(uv + t * float2(-1, -1)), e = glowTap(uv + t * float2(1, -1));
    float3 f = glowTap(uv + t * float2(-2, 0)), g = glowTap(uv), h = glowTap(uv + t * float2(2, 0));
    float3 j = glowTap(uv + t * float2(-1, 1)), k = glowTap(uv + t * float2(1, 1));
    float3 l = glowTap(uv + t * float2(-2, 2)), m = glowTap(uv + t * float2(0, 2)), n = glowTap(uv + t * float2(2, 2));
    float3 inner = (d + e + j + k) * 0.25;
    float3 b1 = (a + b + f + g) * 0.25, b2 = (b + c + g + h) * 0.25, b3 = (f + g + l + m) * 0.25;
    float3 b4 = (g + h + m + n) * 0.25;
    if (sharpen > 0.5) {
        float w0 = glowWeight(inner) * 0.5, w1 = glowWeight(b1) * 0.125, w2 = glowWeight(b2) * 0.125;
        float w3 = glowWeight(b3) * 0.125, w4 = glowWeight(b4) * 0.125;
        float3 c = (inner * w0 + b1 * w1 + b2 * w2 + b3 * w3 + b4 * w4) / (w0 + w1 + w2 + w3 + w4);
        // 0.26: only the bright glows - a soft knee from 0.2 to 0.8 (the level 99 aura's even light, a skill's broad
        // haze hardly), the cores of fire and the flashes fully.
        float top = max(c.r, max(c.g, c.b));
        float soft = clamp(top - 0.2, 0.0, 0.6);
        soft = soft * soft / 1.2;
        return float4(c * (max(soft, top - 0.5) / max(top, 1e-4)), 1.0);
    }
    return float4(inner * 0.5 + (b1 + b2 + b3 + b4) * 0.125, 1.0);
}

// A 3 x 3 tent over the smaller level, one of its texels apart.
float3 glowTent(float2 uv) {
    float2 t = sourceClamp.xy;
    float3 s = glowTap(uv + t * float2(-1, -1)) + glowTap(uv + t * float2(1, -1)) + glowTap(uv + t * float2(-1, 1)) +
               glowTap(uv + t * float2(1, 1));
    s += 2.0 * (glowTap(uv + t * float2(0, -1)) + glowTap(uv + t * float2(-1, 0)) + glowTap(uv + t * float2(1, 0)) +
                glowTap(uv + t * float2(0, 1)));
    s += 4.0 * glowTap(uv);
    return s / 16.0;
}

// Into the larger level, blended with what it holds by the blend factor: how far the glow spreads.
float4 glow_up_ps(PresentOut i) : SV_Target { return float4(glowTent(i.uv), 1.0); }

// Onto the picture, added.
float4 glow_add_ps(PresentOut i) : SV_Target { return float4(glowTent(i.uv) * footprint, 1.0); }

// 0.19, the depth the frame has so far, one sample per pixel, for the water: from a target of one sample (t3) or of
// several (t4, the first sample).
float depth_copy_ps(PresentOut i) : SV_Target { return sceneDepth.Load(int3(int2(i.pos.xy), 0)); }

float depth_copy_ms_ps(PresentOut i) : SV_Target { return depthMs.Load(int2(i.pos.xy), 0); }

// 3.0.27-beta.72 ([quality] world_scale, core/small_world.hpp): the map's ground and houses, drawn
// smaller, into the whole picture with their depth. tex0 the small picture, tex1 its depth (1: nothing drawn),
// sourceClamp its size, footprint its share of the whole one's.
// The whole picture's pixel p shows what stands at p x share among the small one's (Direct3D 7 counts from the pixels'
// middles: draw_vs): the texel there and the next, a b / c d, and how far past the first it lies. What it takes of the
// four: its depth - over one surface as the surface goes (a depth buffer is even across the picture, so a shadow on
// level ground is not striped), over an edge the nearest texel's: no pixel hangs between a roof and the street behind
// it; its colour - by their bilinear weights, of texels with something drawn alone, so that no line of the empty
// picture's colour goes round a tree before the sky; where the nearest has nothing, that one's own.
// 1 - z goes as one over the distance: within a tenth of each other the four are taken for one surface - level ground
// seen along it goes on by more than a roof's edge stands over the street
struct SmallLift {
    float4 colour : SV_Target;
    float depth : SV_Depth;
};
SmallLift small_lift_ps(PresentOut i) {
    SmallLift o;
    float2 at = (i.pos.xy - 0.5) * footprint;
    float2 first = floor(at);
    float2 f = at - first;
    float4 z = tex1.GatherRed(samp0, (first + 1.0) / sourceClamp.xy).wzxy;  // the texel there and the next: a b / c d
    bool right = f.x >= 0.5, down = f.y >= 0.5;
    float2 row = down ? z.zw : z.xy;
    o.depth = right ? row.y : row.x;
    float lo = min(min(z.x, z.y), min(z.z, z.w)), hi = max(max(z.x, z.y), max(z.z, z.w));
    float4 w = float4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y);
    [branch] if (hi < 1.0) {
        o.colour = float4(tex0.SampleLevel(samp0, (at + 0.5) / sourceClamp.xy, 0).rgb, 1.0);
        if (1.0 - lo <= 1.1 * (1.0 - hi)) o.depth = dot(w, z);  // one surface
    } else {
        float2 n = float2(right ? 1.0 : 0.0, down ? 1.0 : 0.0);  // nothing drawn at the nearest: its own colour
        w = o.depth < 1.0 ? w * (1.0 - step(1.0, z))
                          : float4((1.0 - n.x) * (1.0 - n.y), n.x * (1.0 - n.y), (1.0 - n.x) * n.y, n.x * n.y);
        int2 a = int2(first), last = int2(sourceClamp.xy) - 1;
        float3 c = tex0.Load(int3(a, 0)).rgb * w.x + tex0.Load(int3(min(a + int2(1, 0), last), 0)).rgb * w.y +
                   tex0.Load(int3(min(a + int2(0, 1), last), 0)).rgb * w.z +
                   tex0.Load(int3(min(a + int2(1, 1), last), 0)).rgb * w.w;
        o.colour = float4(c / dot(w, 1.0), 1.0);
    }
    return o;
}

// 0.19, modern water (core/water.hpp: the cells of a map's water). Its draws carry the game's camera: r0-r11 its
// matrix from view to world (the rows: the view's x, y and z axes in the world, then its place), f0-farZ its
// projection; sharpen is the time in seconds, footprint the waves, twinX the reflections, twinY the clarity (0-1).
// uaRO's world has its up along -y; a cell is ten units.
struct WaterIn {
    float4 pos : SV_Position;
    float4 diffuse : COLOR0;
    float2 uv : TEXCOORD0;
    float3 world : TEXCOORD1;
    float3 view : TEXCOORD2;
};

// The game's projection backwards (ProjectVertex: x / z * f0 + cx, 1 / z its RHW), then into the world.
WaterIn water_vs(VsIn i) {
    WaterIn o;
    PsIn d = draw_vs(i);
    o.pos = d.pos;
    o.diffuse = i.diffuse;
    o.uv = i.uv0;
    float z = abs(i.pos.w) > 1e-7 ? 1.0 / i.pos.w : nearZ;  // 3.0.19-beta.13: behind the camera too (draw_vs)
    o.view = float3((i.pos.x - cx) * z / f0, (i.pos.y - cy) * z / f1, z);
    o.world = o.view.x * float3(r0, r1, r2) + o.view.y * float3(r3, r4, r5) + o.view.z * float3(r6, r7, r8) +
              float3(r9, r10, r11);
    return o;
}


// 3.0.24-beta.129: a wave's share by how many pixels its length spans there - whole from 6, none under 2: far off the
// short ones fell between the pixels and made a band of stripes under the horizon
float waveKeep(float span, float pixel) { return saturate((span / max(pixel, 1e-4) - 2.0) * 0.25); }

// The slope of a few travelling waves at a point of the water (world units): long swells and short ripples, each
// its own way, so that the pattern never repeats on screen.
//
// 3.0.24-beta.129 (the owner: «можно ли воду как-то сделать чтобы она была быстрее ... и красивее?», «делай 1-5»): the
// waves band-limited - the five travelling waves and three short ones in place of the ripples' noise (three noises a
// pixel), each going down to nothing as its length falls under some 6 pixels of the picture there (`fw` the world
// units a pixel spans, the larger way) and gone under 2: far off the short ones made a band of stripes under the
// horizon as a pixel fell between their crests
float2 waveSlopeLimited(float2 p, float t, float fw) {
    const float2 dir[8] = {float2(0.96, 0.28), float2(-0.51, 0.86), float2(0.2, -0.98), float2(-0.93, -0.37),
                           float2(0.66, 0.75), float2(-0.29, -0.96), float2(0.88, -0.47), float2(-0.72, 0.69)};
    const float len[8] = {23.0, 13.0, 7.3, 4.1, 2.3, 1.55, 1.07, 0.74};
    const float speed[8] = {2.1, 1.6, 1.2, 0.9, 0.7, 0.58, 0.48, 0.4};
    const float amp[8] = {0.30, 0.18, 0.08, 0.04, 0.02, 0.011, 0.007, 0.0045};
    float2 g = float2(0.0, 0.0);
    [unroll] for (int k = 0; k < 8; ++k) {
        float keep = waveKeep(len[k], fw);
        float w = 6.2831853 / len[k];
        g += dir[k] * (amp[k] * w * keep * cos(w * (dot(dir[k], p) - speed[k] * t)));
    }
    return g;
}

// 0.21, light on the bed: where the moving surface focuses the sun. 3.0.27-beta.52 (the
// four waves of causticAt repeated every 35 - a lattice of dots): a net of bright lines - six waves a golden turn
// apart, the lines where they or their quarter turns cancel out; past two units a pixel its mean alone
float bedLight(float2 p, float t, float pixel) {
    const float2 dir[6] = {float2(0.8253, 0.5646), float2(-0.9900, 0.1412), float2(0.6346, -0.7728),
                           float2(0.0541, 0.9985), float2(-0.7144, -0.6998), float2(0.9994, 0.0334)};
    const float len[6] = {13.1, 10.7, 8.9, 7.3, 6.1, 5.3};
    const float speed[6] = {1.3, 1.15, 1.0, 0.95, 0.85, 0.8};
    p.x += 4.0 * sin(p.y / 25.0 + 0.3 * t);
    p.y += 4.0 * sin(p.x / 30.0 - 0.25 * t + 1.0);
    float2 sum = float2(0.0, 0.0);
    [unroll] for (int k = 0; k < 6; ++k) {
        float a = 6.2831853 / len[k] * (dot(dir[k], p) - speed[k] * t) + 1.7 * float(k);
        sum += float2(sin(a), cos(a));
    }
    float bright = max(1.0 - sqrt(abs(sum.x * sum.y)) / 2.6, 0.0);
    bright *= bright;
    return lerp(1.92 * bright * bright, 0.4, smoothstep(0.5, 2.0, pixel));
}

float hash12(float2 p) {
    float3 q = frac(float3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return frac((q.x + q.y) * q.z);
}

// 3.0.29-beta.18 (the survey 30.12, 7: the clouds cut along straight lines, Yuno, Rachel): a corner of the noise's grid
// as each of the four cells round it reads it - hash12's numbers, worked out alike: the compiler folded the "+ 1" into
// the product, its last bit differed, and now and then the hash's frac() went round to the other end
float cornerHash(precise float2 p) {
    precise float2 s = p * 0.1031;
    precise float3 q = float3(s.x - floor(s.x), s.y - floor(s.y), s.x - floor(s.x));
    precise float d = q.x * (q.y + 33.33) + q.y * (q.z + 33.33) + q.z * (q.x + 33.33);
    precise float r = (q.x + d + q.y + d) * (q.z + d);
    return r - floor(r);
}

float valueNoise(float2 p) {
    precise float2 i = floor(p);
    precise float2 j = i + 1.0;
    float2 f = frac(p);
    float2 u = f * f * (3.0 - 2.0 * f);
    float bottom = lerp(cornerHash(i), cornerHash(float2(j.x, i.y)), u.x);
    float top = lerp(cornerHash(float2(i.x, j.y)), cornerHash(j), u.x);
    return lerp(bottom, top, u.y);
}

// A pixel of a picture of this size for a point of the game's view space; false when it is off the picture or behind
// the camera. 0.86: the size given - the floor's reflections are drawn at half of the world's.
bool viewToPixelIn(float3 q, float2 size, out float2 tp) {
    tp = float2(0.0, 0.0);
    if (q.z <= nearZ) return false;
    tp = float2(q.x / q.z * f0 + cx, q.y / q.z * f1 + cy) * scale + 0.5 + float2(jitterX, jitterY);
    return all(tp >= 0.0) && all(tp < size);
}

// What the reflected ray meets first in the picture (size: its pixels) before the water (screen-space reflection),
// and how sure that is: 0 for the sky (the ray left the picture or met nothing).
// 3.0.24-beta.43: `steps` and `grow` its march's - 28 steps growing 1.22 times (as before), a weak card's water 10
// growing 1.6 times (about a third as far, a third of the reads)
float3 reflectionMarch(float3 p, float3 r, float2 size, int steps, float grow, out float weight) {
    weight = 0.0;
    float dist = 2.0, last = 0.0;
    float2 tp;
    [loop] for (int k = 0; k < steps; ++k) {
        float3 q = p + r * dist;
        if (!viewToPixelIn(q, size, tp)) break;
        float behind = q.z - viewDepth(sceneDepth.Load(int3(int2(tp), 0)));
        float thick = 3.0 + dist * 0.12;
        if (behind > 0.0 && behind < thick) {
            // 3.0.24-beta.105 (the owner 30.11: «когда двигаешься то трава мигает» - payon's river by its bridge: the
            // reflection under the bridge and of its banks in and out from frame to frame as the camera moved): where
            // the way went behind the picture's surface found between the last step and this one (four halvings),
            // not at the step - its place no longer jumps a step at a time; and the hit fading out by the window's far
            // end, not gone whole past it
            float lo = last, hi = dist;
            [unroll] for (int h2 = 0; h2 < 4; ++h2) {
                float mid = 0.5 * (lo + hi);
                float3 mq = p + r * mid;
                float2 mp;
                bool inside = viewToPixelIn(mq, size, mp);
                float mb = inside ? mq.z - viewDepth(sceneDepth.Load(int3(int2(mp), 0))) : 1.0;
                if (mb > 0.0) hi = mid;
                else lo = mid;
            }
            float2 hp = tp;
            if (!viewToPixelIn(p + r * hi, size, hp)) hp = tp;
            float2 edge = min(hp, size - hp) / (0.08 * size);
            float byEnd = 1.0 - smoothstep(thick * 0.6, thick, behind);
            weight = saturate(min(edge.x, edge.y)) * saturate(1.5 - hi / 400.0) * byEnd;
            return sceneColor.Load(int3(int2(hp), 0)).rgb;
        }
        last = dist;
        dist *= grow;
    }
    return float3(0.0, 0.0, 0.0);
}
float3 reflectionIn(float3 p, float3 r, float2 size, out float weight) {
    return reflectionMarch(p, r, size, 28, 1.22, weight);
}
float fbm4(float2 p) {
    float s = 0.0, a = 0.5;
    [unroll] for (int k = 0; k < 4; ++k) {
        s += a * valueNoise(p);
        p = p * 2.03 + float2(1.7, -0.9);
        a *= 0.5;
    }
    return s;
}

// 3.0.20-beta.32 (the owner's «6,7,8,9», 7 - water in the 3D view): the 3D view's open sky along a way (the world's,
// up -y) - sky3d_ps's and the water's reflection of it alike: the horizon's colour up to the zenith's by the night, the
// sun the map's light comes from, soft clouds drifting by the time t
// 3.0.20-beta.49 (the owner's «делай 1-9», 3 - the night sky and dawn; core view3d::skyParts): `parts` - 1 stars at
// night, small and twinkling, behind the clouds; 2 the moon where the map's light comes from at night, a pale disc
// and its glow; 4 a warm band along the horizon while the night comes and goes and while a day's sun stands low, the
// most on the sun's side. A thin high veil of cloud over the drifting ones, the clouds lit from the sun's side.
// Until now the night sky was the day's turned dark: no star, no moon, dawn and dusk as noon
// 3.0.20-beta.72 (the owner's check list, 5: «горизонт есть, но сделать бы его красивее», then «да, нужны
// подробности чтобы было красивее»; core view3d::Ranges): far ranges along the horizon - three layers of crests
// about the world's ways (the way's circle: a crest stays where it is as the eye turns), a nearer one darker, their
// feet paler into the haze. kind: 0 mountains, 1 a desert's dunes, 2 snowy peaks, 3 low islands past a sea. Their
// edge a pixel wide at 1080p (0.0012 of the rise: no gradients here - the haze and the water ask from branches).
// The look tried in /root/uagfx-tools/audit/horizon/ranges_sim.py, the same numbers.
float rangeCrest(float2 p) {  // three octaves of ridged noise, 0-1
    float crest = 0.0, share = 0.5;
    for (int k = 0; k < 3; ++k) {
        float v = 1.0 - abs(2.0 * valueNoise(p) - 1.0);
        crest += share * v * v;
        p = p * 2.07 + float2(3.1, -1.7);
        share *= 0.5;
    }
    return crest / 0.875;
}
float3 skyRanges(float3 sky, float3 dir, float3 horizon, float night, uint kind) {
    static const float kBase[3] = {0.018, 0.008, 0.0};
    static const float kAmp[3] = {0.075, 0.050, 0.032};
    static const float kFreq[3] = {3.0, 5.0, 9.0};
    static const float kSeed[3] = {11.3, 47.9, 83.1};
    static const float kStrength[3] = {0.32, 0.55, 0.80};
    float rise = -dir.y;
    float2 way = dir.xz / max(length(dir.xz), 1e-4);
    float tall = kind == 1u ? 0.7 : kind == 2u ? 1.15 : kind == 3u ? 0.55 : 1.0;
    float3 tint = kind == 1u ? float3(0.86, 0.72, 0.52)
                : kind == 2u ? float3(0.62, 0.70, 0.86)
                : kind == 3u ? float3(0.50, 0.60, 0.78) : float3(0.55, 0.62, 0.78);
    float3 dark = horizon * tint;
    for (int k = 0; k < 3; ++k) {
        if (!(kind == 3u && k == 2)) {  // islands: two layers
            float2 p = way * kFreq[k] + kSeed[k];
            float n = rangeCrest(p);
            if (kind == 1u) {  // dunes: smooth swells
                float2 q = way * (kFreq[k] * 0.7) + kSeed[k];
                n = valueNoise(q) * 0.7 + valueNoise(q * 2.3 + float2(1.9, 4.2)) * 0.3;
            }
            float top = (kBase[k] + kAmp[k] * n) * tall;
            if (kind == 3u) top *= smoothstep(0.35, 0.65, valueNoise(way * 2.2 + kSeed[k] * 0.37));  // here and there
            float edge = saturate((top - rise) / 0.0012 + 0.5);
            float within = saturate(rise / max(top, 1e-4));
            float3 c = lerp(horizon, lerp(horizon, dark, kStrength[k]), 0.45 + 0.55 * within);  // its foot in the haze
            if (kind == 2u) {  // snow on the higher peaks' upper part
                float snow = smoothstep(0.50, 0.80, within) * smoothstep(0.45, 0.70, n);
                float3 white = lerp(float3(0.93, 0.95, 1.0), horizon, 0.25 + 0.5 * night) * (1.0 - 0.6 * night);
                c = lerp(c, white, snow * (0.9 - 0.25 * float(k)));
            }
            sky = lerp(sky, c, edge);
        }
    }
    return sky;
}

// 3.0.22-beta.11 (the owner 19.11: «я хочу панорамы горизонта в клиенте красивые»; core/horizon): the 3D view's
// horizon panorama - a 360° strip, colour and coverage in t1, the normal (x and z), the shadow and the haze in t0, both
// premultiplied by the coverage; skyPanorama lays it over the sky each frame, lit by the night, the sun and the haze.
// 3.0.24-beta.58 (the owner 28.11: «горизонт немного слабый ... надо решение которое было бы быстрое и красивое»): the
// strip made on the CPU (win/gpu/horizon_baker: the map's real neighbours, core/real_horizon_*) - the card's bake
// (horizon_bake_ps, its ray-marched climate) gone with its 73 s compile
// the strip's rows (core horizon::rowOfRise): 3.0.27-beta.59 - a seventh of them under hzRiseLow, down to hzRiseEnd
static const float hzRiseHigh = 0.35, hzRiseLow = -0.05, hzRiseEnd = -0.16, hzRowsOver = 6.0 / 7.0;
float hzRowOfRise(float rise) {
    float over = (hzRiseHigh - rise) / (hzRiseHigh - hzRiseLow) * hzRowsOver;
    float under = hzRowsOver + (hzRiseLow - rise) / (hzRiseLow - hzRiseEnd) * (1.0 - hzRowsOver);
    return rise >= hzRiseLow ? over : under;
}
float hzSmooth(float a, float b, float x) {
    float t = saturate((x - a) / (b - a));
    return t * t * (3.0 - 2.0 * t);
}
// The strip's texel at u (wrapped) and v (clamped), bilinear by Load - no sampler's seam where u wraps
float4 hzFetch(Texture2D t, float u, float v) {
    uint w, h;
    t.GetDimensions(w, h);
    float x = u * float(w) - 0.5, y = v * float(h) - 0.5;
    float fx = floor(x), fy = floor(y);
    float ax = x - fx, ay = y - fy;
    int x0 = int(fx), x1;
    if (x0 < 0) x0 += int(w);
    x1 = x0 + 1 >= int(w) ? 0 : x0 + 1;
    int y0 = clamp(int(fy), 0, int(h) - 1), y1 = clamp(int(fy) + 1, 0, int(h) - 1);
    float4 a = t.Load(int3(x0, y0, 0)), b = t.Load(int3(x1, y0, 0));
    float4 c = t.Load(int3(x0, y1, 0)), d = t.Load(int3(x1, y1, 0));
    return lerp(lerp(a, b, ax), lerp(c, d, ax), ay);
}
void hzLightAt(float night, out float3 sun, out float3 ambient) {
    float n = saturate(night);
    float3 daySun = float3(1.90, 1.75, 1.50), dayAmb = float3(0.042, 0.126, 0.328);
    float3 duskSun = float3(1.70, 0.85, 0.36), duskAmb = float3(0.050, 0.070, 0.160);
    float3 nightSun = float3(0.10, 0.12, 0.18), nightAmb = float3(0.020, 0.030, 0.060);
    float t = n < 0.5 ? n / 0.5 : (n - 0.5) / 0.5;
    sun = n < 0.5 ? lerp(daySun, duskSun, t) : lerp(duskSun, nightSun, t);
    ambient = n < 0.5 ? lerp(dayAmb, duskAmb, t) : lerp(duskAmb, nightAmb, t);
}
// 3.0.22-beta.15: by the height of what gives it (`rise` its sine) - a low day's sun warmer, none of its own at the
// horizon and under
void hzLightFor(float night, float rise, out float3 sun, out float3 ambient) {
    hzLightAt(night, sun, ambient);
    float low = (1.0 - saturate(night)) * hzSmooth(0.30, 0.05, rise);
    float3 warmSun, warmAmbient;
    hzLightAt(0.5, warmSun, warmAmbient);
    sun = lerp(sun, warmSun, low);
    ambient = lerp(ambient, warmAmbient, 0.5 * low);
    sun *= hzSmooth(-0.02, 0.10, rise);
}
// 0.63, night, and the light of the time: a colour of the world as it is drawn by day, in it (night_ps the whole
// picture; 3.0.27-beta.52: and the land painted on the horizon, skyPanorama - one light on both sides of the drawn
// land's end). core night_look::Look: `tint` the time of day's (0.74) and the region's (0.79), `saturation` less one,
// `cool` and `winter` the winter's, `flash` a lightning's, `deep`, `moonlight`, the moon's `beam` there (0-1) and its
// `lift`, `amount` how much of the night (0-1)
float3 nightOf(float3 c, float3 tint, float saturation, float3 cool, float winter, float flash, float deep,
               float moonlight, float beam, float lift, float amount) {
    c *= tint;
    float grey = dot(c, float3(0.2126, 0.7152, 0.0722));
    c = max(lerp(float3(grey, grey, grey), c, 1.0 + saturation), 0.0);
    // 3.0.25-beta.16 (the desktop check 10.12: the white snow lilac-blue, Geffen's past Lutie's own): the winter's cool
    // look (`cool` its tint less one, core seasons::coolOf - was in the tint's for all alike) whole in the shade,
    // half on the light: the snow's white stays white
    float lumCool = dot(c, float3(0.2126, 0.7152, 0.0722));
    c *= 1.0 + cool * lerp(1.0, 0.5, smoothstep(0.55, 0.9, lumCool));
    // 3.0.25-beta.15 (the owner 10.12, the winter page's 6 «сразу»): the winter's light as Lutie's - the shades a
    // little lilac, the light a touch cooler and brighter, softer than Lutie's own (`winter` its strength 0-1: the
    // snow lying, core seasons::winterLightOf). The snow's own shade (0.6-0.8) on the lilac side, its light not
    if (winter > 0.0) {
        float lum = dot(c, float3(0.2126, 0.7152, 0.0722));
        float3 shadeTint = lerp(float3(1.0, 1.0, 1.0), float3(0.86, 0.85, 1.0), 0.6 * winter);
        float3 lightTint = lerp(float3(1.0, 1.0, 1.0), float3(1.02, 1.02, 1.03), 0.6 * winter);
        c *= lerp(shadeTint, lightTint, smoothstep(0.55, 0.9, lum));
    }
    c += (c * 1.3 + float3(0.10, 0.11, 0.15)) * flash;  // 0.80: a flash of lightning
    float l = dot(c, float3(0.2126, 0.7152, 0.0722));
    float hi = max(c.r, max(c.g, c.b)), lo = min(c.r, min(c.g, c.b));
    float sat = (hi - lo) / max(hi, 1e-3);
    // 2.7.57 (R-ZPEV4V, the guild emblems on the flags grey at night; the user: «днём всё хорошо ... надо как-то
    // продумать, чтобы не портились так сильно картинки»): a vivid colour - an emblem, a flag, a dress, a flower -
    // keeps its hue in the dark (85 % of its colour under a pale silver), darkened as all is; the dull ground, stone
    // and walls as before
    float vivid = smoothstep(0.35, 0.75, sat) * smoothstep(0.08, 0.2, hi);
    // 2.7.16: deeper past the whole night (`deep` 0-1, «Глибока ніч»): 45 % of the light down to 25 % (2.7.17, the
    // user's choice: 16 % was black)
    float3 night = lerp(float3(l, l, l), c, lerp(0.55, 0.85, vivid)) *
                   lerp(float3(0.55, 0.68, 1.0), float3(0.80, 0.85, 1.0), vivid) *
                   lerp(0.45, 0.25, saturate(deep));
    // 2.7.18, moonlight (`moonlight` its strength, 0-2). 2.7.19 (the user: «луна должна светить и карта должна быть
    // яркой от лунного света», 2.7.18's about 30 % of the day's light «не играбельно»): the night's main light - the
    // map bright under it, silver-blue and muted, about 60 % of the day's light (the deep night's about 53 %); never
    // darker than the night without it, nor brighter than the day
    // 2.7.47 (the user: «хотелось бы, чтобы ... в лунном луче цвета нормальными становились»): in a beam's middle the
    // colours come back - 60 % of them, not 35 %, and the silver less blue (as bright: its luminance kept)
    float3 silver = lerp(float3(0.62, 0.74, 1.0), float3(0.662, 0.740, 0.871), beam);
    float3 moon = lerp(float3(l, l, l), c, lerp(0.35 + 0.25 * beam, 0.85, vivid)) *
                  lerp(silver, float3(0.85, 0.90, 1.0), vivid) * lerp(0.82, 0.72, saturate(deep)) * moonlight * lift;
    night = min(max(night, moon), max(c, float3(l, l, l)));
    // 2.7.17: what stays bright is a light - a fire's, a lamp's, a spell's colour - not a white flower, pale hair or
    // stone: under «Глибока ніч» the meadow's flowers stood out of the dark as stars on the ground
    float keep = smoothstep(0.72, 0.97, l) * smoothstep(0.12, 0.35, sat);
    return lerp(c, lerp(night, c, keep), amount);
}

// The panorama over the sky along dir (the world's, y down), its land lit by the night and the map's sun, its feet
// into the horizon's colour by the baked haze, faded in by `fade` once its bake is done; 3.0.22-beta.15 `sunMoves`
// (view3d::kSunMovesPart): the sun under the horizon, the moon opposite it lights the land; 3.0.24-beta.82 (the desktop
// check 29.11, izlude from high up: the strip floated over a band of sky) `dip` - the bent land's horizon under the
// eye's level (core own_ground::bendDip): the strip that far down, its feet on that horizon
// the 3D sky's colour overhead: the day's, the winter's paler, the night's
float3 skyZenith(float night, float winter) {
    return lerp(lerp(float3(0.30, 0.52, 0.86), float3(0.50, 0.62, 0.78), winter * 0.7), float3(0.015, 0.025, 0.07),
                night);
}
// how much of the sky the water mirrors where one looks at it `facing` it (1 straight down on it, 0 along it), by the
// reflections set - the painted far sea's too (3.0.27-beta.59, F135)
float seaMirror(float facing, float reflections) {
    float straight = lerp(0.02, 0.3, reflections);
    return straight + (1.0 - straight) * pow(1.0 - facing, 5.0);
}

// the panorama's detail's third: the sea's mark in its upper half, how much of the sun lies there in its lower (core
// realhz::seaPart, litPart, the same halves)
float seaPart(float third) { return saturate(third * 2.0 - 1.0); }
float litPart(float third) { return saturate(third * 2.0); }

// the way the light comes from: the sun, or - moving by the clock and under the horizon - the moon opposite it (the
// world's, y down)
float3 skyLightWay(float3 toSun, bool sunMoves) { return sunMoves && toSun.y > 0.0 ? -toSun : toSun; }
// 3.0.27-beta.52 (ra_fild02's west, TestHD 22.12: a band of land paler than the drawn land before it, (231, 220, 181)
// over (207, 173, 97)): the panorama's texels are what the drawn level land shows - it goes through no curve of light:
// a slope by its share of the level land's light - `n` its way and `toward` the light's, both up +y, `lit` 0 in a
// painted shadow - 1.25 at most (the game's own light stops at a picture's own colours)
// 3.0.24-beta.59 (R-3G7PXB: the real horizon's walls in shade near black, navy): the shade's light the sky's blue and a
// share of the sun's thrown back, the walls lit as the ground - a wall in shade about a third of one in the sun, as the
// game's own
float3 hzRelief(float night, float3 n, float3 toward, float lit) {
    float3 sun, ambient;
    hzLightFor(night, toward.y, sun, ambient);  // toward up: its y the sine of the light's height
    float3 fill = ambient * (0.75 + 0.25 * n.y) + sun * 0.18;
    float3 level = max(ambient + sun * (0.18 + max(toward.y, 0.0)), 1e-4);
    return min((fill + sun * max(dot(n, toward), 0.0) * lit) / level, 1.25);
}
float3 hzShown(float3 albedo, float3 relief) { return pow(saturate(albedo * relief), 1.0 / 2.2); }
// the painted sea's texel (core realhz::waterBody: 0.16 of its water's picture) as half that picture, the drawn deep
// water's own
float3 hzSeaShown(float3 body) { return pow(max(body / 0.16, 0.0), 1.0 / 2.2) * 0.505; }
// 3.0.22-beta.16 (R-PTSZNW «горы в небе», R-VT7R3Q): the far land's air a shade darker and bluer than the sky at the
// horizon - hazed into the sky's own colour its feet were lost in it, its peaks hung in the sky
float3 hzAir(float3 sky) { return sky * float3(0.80, 0.86, 0.94); }

// 3.0.27-beta.59: `mirrored` the open sky the painted sea has over it along dir (skyOpen by the way back up; the
// haze's passes: its bare colours), `seaShare` [effects] water_reflections
float3 skyPanorama(float3 sky, float3 dir, float3 horizon, float night, float3 toSun, float fade, bool sunMoves,
                   float dip, float winter, float3 mirrored, float seaShare) {
    float rise = -dir.y + dip;
    float v = hzRowOfRise(rise);
    if (fade <= 0.0 || v < 0.0) return sky;
    // 3.0.24-beta.59 (the owner on beta.58: «какая-то дымка, туман всю картину портит»; R-3G7PXB): under the strip its
    // lowest row's land goes on - the far ground of the map hazes into the land beyond, not into the sky's white
    v = min(v, 1.0);  // (hzFetch keeps to its last row)
    float u = frac(atan2(dir.z, dir.x) / 6.2831853 + 1.0);
    float4 colour = hzFetch(tex1, u, v);
    if (colour.a <= 0.002) return sky;
    // 3.0.22-beta.13 (R-VDN9YH «очень размыто»): the land's edge a pixel wide however many pixels a texel covers (2-5
    // on a 4K screen); f1 and scale the sky passes' camera - only they draw the panorama (part 128)
    uint stripW, stripH;
    tex1.GetDimensions(stripW, stripH);
    float across = max(6.2831853 / float(stripW) * f1 * scale, 1.0);
    float cover = saturate((colour.a - 0.5) * across + 0.5);
    float4 detail = hzFetch(tex0, u, v) / colour.a;  // both premultiplied by the coverage
    float3 albedo = colour.rgb / colour.a;
    float3 n = float3(detail.r * 2.0 - 1.0, 0.0, detail.g * 2.0 - 1.0);
    n.y = sqrt(saturate(1.0 - n.x * n.x - n.z * n.z));
    // 3.0.27-beta.51 (from over Nameless Island, Alberta: a band of bright teal between the drawn sea and the sky): the
    // far sea (core realhz::kSea) - under no snow, over half the sky's colour above it in it, as the drawn one's has
    // it at such a look (water_ps), in the winter as grey. 3.0.27-beta.58 (yuno_fild01: dark dashes along every
    // painted coast): told by the shadow's part, a land's in the lower half of it
    float sea = seaPart(detail.b);
    float lit = litPart(detail.b);
    // 3.0.25-beta.5 (the seasons page's 17): the far land under the winter's snow - what faces up white as the drawn
    // land's own (3.0.27-beta.52: ground_life_ps's in the light, linear), the steep rock as it is: no green land past
    // a white map's edge. 3.0.29-beta.65: in the snow's tone - the anime world's light leaves the sky as it is
    albedo = lerp(albedo, pow(max(snowColour(snowTone() & 3u, 0.0, 1.0), 0.0), 2.2),
                  winter * smoothstep(0.55, 0.85, n.y) * (1.0 - sea));
    bool sunKnown = dot(toSun, toSun) > 0.25;
    float3 light = skyLightWay(toSun, sunMoves);
    float3 toward = sunKnown ? normalize(float3(light.x, -light.y, light.z)) : normalize(float3(0.5, 0.7, 0.5));
    // all in the light of the time as the drawn world is (nightOf - core night_look::Look in the places the open sky
    // leaves free: skyNightTo)
    float3 land = hzShown(albedo, hzRelief(night, n, toward, lit));
    // 3.0.27-beta.58 (moc_fild12, louyang from above: a paler band between the end of the drawn sea and the sky): the
    // steeper the look the less of the sky in it, as in the drawn one. 3.0.27-beta.59 (F135; lou_fild01, Alberta from
    // above: a dark band past the drawn sea's end, 8-25 of 255 darker): by the drawn one's own numbers (seaMirror, deep
    // water by a flat face) and the same sky, its clouds and the sun's halo in it - half the water's picture (its
    // texels core realhz::waterBody's) under the open sky along the way back up
    float mirror = seaMirror(saturate(dir.y), seaShare);
    float3 water = lerp(hzSeaShown(albedo), mirrored * 0.92, mirror);
    water = lerp(water, dot(water, float3(0.299, 0.587, 0.114)) * float3(0.92, 0.96, 1.0), 0.45 * winter);
    float3 own = nightOf(lerp(land, water, sea), float3(asfloat(stage0.x), asfloat(stage0.y), asfloat(stage1.x)),
                         uiPixels.w, float3(holeH, holeZ, holeG), holeUy, 0.0, footprint, twinH, 0.0, 1.0,
                         sourceClamp.w);
    float3 shown = lerp(own, hzAir(horizon), saturate(detail.a));
    return lerp(sky, shown, cover * fade);
}

// 3.0.29-beta.6 (the owner on beta.5: «качество уменьшилось, а вау эффекта не стало», then «делай» on the pictures of
// a new light and sky; core view3d::kAnimeSkyPart): the anime world's day sky - a deep blue down to a pale horizon,
// heaps of cumulus standing round it on flat feet in three clean tones, lit from the sun's side. Tried out in
// /root/uagfx-tools/audit/anime-doc/shader_sim.py, the same numbers. az about the horizon, el up, both in radians.
// One heap: .x how far it covers, .y how lit it is
float2 animeHeap(float az, float el, float cell, float stride, float seed, float foot, float wide, float tall,
                 float sunSide) {
    float high = tall * (0.55 + 0.75 * hash12(float2(cell + seed, 3.0 + seed * 0.37)));
    float base = foot * (1.0 + 0.8 * (hash12(float2(cell + seed, 4.0 + seed * 0.37)) - 0.5));
    float across = wide * (0.75 + 0.5 * hash12(float2(cell + seed, 2.0 + seed * 0.37)));
    float x = az - (cell + 0.5 + (hash12(float2(cell + seed, 1.0 + seed * 0.37)) - 0.5) * 0.5) * stride;
    float y = el - base;
    float2 made = float2(0.0, 0.0);
    [branch] if (y > -0.03 && y < high * 1.35 && abs(x) < across * 0.5 + high * 0.4 &&
                 hash12(float2(cell + seed, 5.0 + seed * 0.37)) > 0.22) {
        float2 at = float2(x + cell * 1.7, el);
        float wobble = (valueNoise(at * 26.0 + seed) - 0.5) * 0.045 + (valueNoise(at * 80.0 + 7.0) - 0.5) * 0.016;
        float cover = 0.0, light = 0.0, sum = 1e-6;
        [loop] for (int k = 0; k < 22; ++k) {
            float a = hash12(float2(cell * 7.3 + float(k) * 1.7, seed + 3.1));
            float b = hash12(float2(cell * 3.9 + float(k) * 2.3, seed + 9.7));
            float s = hash12(float2(cell * 5.1 + float(k) * 3.1, seed + 1.3));
            float u = (float(k) + a) / 11.0 - 1.0;
            float outline = max((1.0 - pow(abs(u), 1.7)) * (0.68 + 0.32 * sin(u * 5.0 + cell * 2.4)), 0.1);
            float ball = high * (0.31 - 0.16 * abs(u)) * (0.6 + 0.55 * s);
            float up = pow(b, 0.7) * outline * (high - ball * 0.6) + ball * 0.3;
            float2 d = float2(x - u * 0.5 * across + wobble, y - up + wobble * 0.6);
            float inside = smoothstep(0.0, 0.0022, ball - length(d));
            float face = sqrt(max(1.0 - dot(d, d) / (ball * ball), 0.0));
            float w = inside * exp((face * ball / high + b * 0.12) * 26.0);
            cover = max(cover, inside);
            light += w * (sunSide * d.x / ball * 0.42 + d.y / ball * 0.72 + face * 0.42);
            sum += w;
        }
        made = float2(cover * smoothstep(-0.004, 0.012, y + wobble * 0.4),
                      light / sum + clamp(y / high, 0.0, 1.2) * 0.5 - 0.22);
    }
    return made;
}
float3 animeHeaps(float3 sky, float az, float el, float sunAz, float count, float seed, float foot, float wide,
                  float tall, float pale, float3 tint) {
    float stride = 6.2831853 / count, on = az / stride, cell = floor(on);
    float aside = frac(on) > 0.5 ? 1.0 : -1.0;
    float sunSide = clamp(sin(sunAz) * 1.5, -1.0, 1.0);
    [unroll] for (int k = 0; k < 2; ++k) {  // the nearer neighbour behind its own
        float c = cell + (k == 0 ? aside : 0.0);
        float own = c - floor(c / count) * count;
        float2 heap = animeHeap(az - (c - own) * stride, el, own, stride, seed, foot, wide, tall, sunSide);
        float3 col = lerp(float3(0.66, 0.77, 0.915), float3(0.84, 0.90, 0.98), smoothstep(0.08, 0.13, heap.y));
        float white = smoothstep(0.45, 0.50, heap.y);
        col = lerp(col, float3(1.0, 0.995, 1.0), white) * tint;
        sky = lerp(sky, lerp(col, float3(0.80, 0.91, 0.98) * tint, pale * (1.0 - 0.5 * white)), heap.x);
    }
    return sky;
}
float3 animeSky(float3 dir, float3 horizon, float3 sunWay, float t, float winter, float glow, bool heaps) {
    float el = asin(clamp(-dir.y, 0.0, 1.0));
    float3 deep = lerp(float3(0.086, 0.384, 0.839), float3(0.22, 0.46, 0.80), winter);
    float3 mid = lerp(float3(0.290, 0.690, 0.965), float3(0.45, 0.72, 0.93), winter);
    float3 low = lerp(horizon, float3(0.77, 0.92, 0.98), smoothstep(0.0, 0.06, el));
    float3 sky = el > 0.26 ? lerp(mid, deep, pow(saturate((el - 0.26) / 0.55), 0.9)) : lerp(low, mid, el / 0.26);
    float3 warm = lerp(float3(1.0, 1.0, 1.0), float3(1.0, 0.80, 0.68), glow * 0.8);
    sky = lerp(sky, float3(1.0, 0.62, 0.38), glow * exp(-el * 4.0) * 0.7);
    [branch] if (heaps && el > 0.0 && el < 1.0) {
        float az = atan2(dir.z, dir.x) + 3.14159265 + t * (6.2831853 / 3600.0);  // once round in an hour
        float sunAz = atan2(sunWay.z, sunWay.x) - atan2(dir.z, dir.x);
        sky = animeHeaps(sky, az, el, sunAz, 14.0, 3.0, 0.035, 0.30, 0.17, 0.45, warm);
        sky = animeHeaps(sky, az, el, sunAz, 7.0, 11.0, 0.055, 0.66, 0.50, 0.0, warm);
    }
    return sky;
}

// 3.0.29-beta.18 (the survey 30.12, 1; view3d::overcastPart): how much of a rain's overcast sky, 0-1 - in the first
// star's bits, while it does not shine (no star through a rain's clouds)
float skyOvercast(uint has) { return (has & 8192u) == 0u ? float((has >> 14) & 255u) / 255.0 : 0.0; }
// The colours of an overcast sky by height: the horizon's grey (the CPU's, view3d::skyOf), darker overhead
float3 overcastTone(float3 horizon, float rise) { return horizon * lerp(1.0, 0.70, smoothstep(0.0, 0.6, rise)); }

// The open sky along dir: its colours, the glow, the clouds, the stars, the sun and the moon - without what stands
// along the horizon (skyOver)
float3 skyOpen(float3 dir, float3 horizon, float night, float3 toSun, float t, uint has) {
    float rise = -dir.y;  // the world's y points down
    // 3.0.25-beta.5 (the owner 9.12 «делай все» - the seasons page's 17; view3d::winterPart): the winter's sky - paler,
    // its clouds greyer and more, its dawn and dusk pink, the panorama's land under snow
    float winter = float((has >> 9) & 15u) / 15.0;
    float3 zenith = skyZenith(night, winter);
    float3 sky = lerp(horizon, zenith, smoothstep(-0.03, 0.55, rise));
    bool sunKnown = dot(toSun, toSun) > 0.25;
    float3 sunWay = sunKnown ? normalize(toSun) : float3(0.0, -1.0, 0.0);
    float sunUp = saturate(dot(dir, sunWay));
    // 3.0.22-beta.15 (256, view3d::kSunMovesPart): the sun moving by the clock, the moon stands opposite it - till
    // then (and with the sun still) both where the map's light comes from
    float3 moonWay = (has & 256u) != 0u ? -sunWay : sunWay;
    float moonUp = saturate(dot(dir, moonWay));
    // the glow of dawn and dusk: the night half come (4 n (1 - n)), or the day's sun low over the horizon
    float glow = 0.0;
    if ((has & 4u) != 0u) {
        float lowSun = sunKnown ? (1.0 - night) * smoothstep(0.30, 0.05, -sunWay.y) : 0.0;
        glow = saturate(max(4.0 * night * (1.0 - night), lowSun));
        float2 flatDir = dir.xz / max(length(dir.xz), 1e-4);
        float2 flatSun = sunWay.xz / max(length(sunWay.xz), 1e-4);
        float side = 0.35 + 0.65 * saturate(0.5 + 0.5 * dot(flatDir, flatSun));
        float up = max(rise, 0.0);
        float3 dusk = lerp(float3(1.0, 0.56, 0.27), float3(0.98, 0.60, 0.62), winter);  // 3.0.25-beta.5: pink
        sky = lerp(sky, dusk, glow * exp(-up * 5.0) * side * 0.55);
        sky += lerp(float3(0.35, 0.12, 0.10), float3(0.32, 0.14, 0.20), winter) *
               (glow * exp(-up * 2.0) * side * 0.25);  // a rose higher up
    }
    float lift = max(rise, 0.0) + 0.1;
    // 3.0.20-beta.62: the clouds and the veil worked out over the horizon alone (none under it: their share is 0
    // there) - the haze's pass asks the sky's colour for every far pixel of the ground too (sky3d_haze_ps)
    float puff = 0.0, cover = 0.0, veil = 0.0;
    bool drawn = (has & 4194304u) != 0u && night < 0.6;  // 3.0.29-beta.6: the anime world's, by day
    float grey = skyOvercast(has);
    [branch] if (rise > 0.0 && !(drawn && night <= 0.0 && grey <= 0.0)) {
        float2 flow = float2(t * 0.006, t * 0.003);
        float2 across = dir.xz / lift * 0.8 + flow;
        puff = fbm4(across) * 0.65 + fbm4(across * 2.7 + 5.1) * 0.35;
        cover = smoothstep(0.5 - 0.1 * winter, 0.74 - 0.06 * winter, puff) * smoothstep(0.0, 0.2, rise);
        veil = smoothstep(0.55, 0.9, fbm4(dir.xz / lift * 0.3 + float2(t * 0.002, -t * 0.0015) + 17.0)) *
               smoothstep(0.05, 0.3, rise);
    }
    // the stars: a grid over the dome (the direction folded flat, its cells about a degree), a star in a tenth of
    // them - each its own place, brightness and twinkle; none through a cloud
    if ((has & 1u) != 0u && night > 0.02 && rise > 0.0) {
        float2 dome = dir.xz / (abs(dir.x) + abs(dir.y) + abs(dir.z)) * 90.0;
        float2 cell = floor(dome);
        float pick = hash12(cell + 0.37);
        float bright = saturate((pick - 0.90) / 0.10);
        float2 place = cell + 0.5 + (float2(hash12(cell + 3.1), hash12(cell + 7.7)) - 0.5) * 0.6;
        float twinkle = 0.75 + 0.25 * sin(t * (1.5 + 3.0 * hash12(cell + 1.3)) + pick * 40.0);
        float star = smoothstep(0.10 + 0.08 * bright, 0.0, length(dome - place)) * (0.35 + 0.65 * bright) * twinkle;
        sky += float3(0.85, 0.90, 1.0) * (step(0.90, pick) * star * night * smoothstep(0.0, 0.2, rise) * (1.0 - cover));
    }
    // 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 5; view3d::kFirstStarPart): the first star
    // of the Holy Supper - at dusk before the others (whole from a fifth of the night), 14 degrees up over where the
    // sun sets, its place round the horizon in 256 steps from bit 14 (view3d::firstStarPart): a white-gold spot, its
    // glow and four thin rays; none through a cloud
    if ((has & 8192u) != 0u && night > 0.02 && rise > 0.0) {
        float turn = float((has >> 14) & 255u) * (6.2831853 / 256.0);
        float3 starWay = float3(cos(turn) * 0.9702957, -0.2419219, sin(turn) * 0.9702957);
        [branch] if (dot(dir, starWay) > 0.995) {  // within some 5.7 degrees of it
            float3 starSide = normalize(float3(-starWay.z, 0.0, starWay.x));  // along the horizon
            float3 starUp = cross(starWay, starSide);
            float2 off = float2(dot(dir, starSide), dot(dir, starUp)) * 57.29578;  // in degrees
            float r = length(off);
            float shine = smoothstep(0.02, 0.2, night) * (0.93 + 0.07 * sin(t * 2.1)) * (1.0 - cover);
            float spot = smoothstep(0.24, 0.06, r);
            float halo = exp(-r * 2.4) * 0.5 + exp(-r * 0.8) * 0.08;
            float rays = exp(-abs(off.y) * 10.0 - abs(off.x) * 1.1) + exp(-abs(off.x) * 10.0 - abs(off.y) * 1.1);
            sky += float3(1.0, 0.95, 0.80) * ((spot * 1.5 + halo + rays * 0.35) * shine);
        }
    }
    float3 sunLight = float3(0.0, 0.0, 0.0);
    if (sunKnown) {
        sunLight = lerp(float3(1.0, 0.92, 0.76), float3(1.0, 0.62, 0.36), glow * 0.7) * (1.0 - night);  // low: warm
        // 3.0.20-beta.62: parts' 8 - the sun's halo without its disc (the haze over a thing standing before it)
        float sunDisc = (has & 8u) != 0u ? 0.0 : pow(sunUp, 900.0) * 5.0;
        sky += sunLight * (sunDisc + pow(sunUp, 24.0) * 0.35 + pow(sunUp, 4.0) * 0.08);
        if ((has & 2u) != 0u && night > 0.02) {  // the moon: a disc some 2.6 degrees across, darker seas on it
            // 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 4 - the moonrise): low over the horizon a little larger
            // and warmer, as the air shows it
            float lowMoon = 1.0 - smoothstep(0.0, 0.35, -moonWay.y);
            float disc = smoothstep(lerp(0.99970, 0.99953, lowMoon), lerp(0.99978, 0.99965, lowMoon),
                                    dot(dir, moonWay));
            float3 aside = normalize(cross(moonWay, float3(0.3, 0.1, 0.9)));
            float2 on = float2(dot(dir, aside), dot(dir, cross(moonWay, aside))) * lerp(70.0, 56.0, lowMoon);
            float3 moon = lerp(float3(0.90, 0.93, 1.0), float3(1.0, 0.80, 0.56), lowMoon * 0.75) *
                          (0.78 + 0.22 * valueNoise(on + 4.3));
            sky = lerp(sky, moon, disc * night);
            sky += lerp(float3(0.55, 0.62, 0.80), float3(0.80, 0.60, 0.42), lowMoon * 0.6) *
                   ((pow(moonUp, 220.0) * 0.30 + pow(moonUp, 14.0) * 0.07) * night);
        }
    }
    // a thin veil high up, slower than the clouds under it
    sky = lerp(sky, lerp(float3(0.96, 0.97, 0.99), horizon * 0.6, night * 0.9), veil * 0.22);
    float3 cloud = lerp(float3(0.97, 0.97, 0.98), float3(0.62, 0.65, 0.72), saturate((puff - 0.6) * 3.0));
    cloud = lerp(cloud, cloud * float3(0.86, 0.88, 0.92), winter * 0.6);  // 3.0.25-beta.5: the winter's greyer
    cloud = lerp(cloud, cloud * lerp(float3(1.12, 0.86, 0.72), float3(1.08, 0.86, 0.90), winter),
                 glow * 0.5);  // at dawn and dusk warm (the winter's pink)
    cloud += sunLight * (pow(sunUp, 6.0) * 0.18);                       // lit from the sun's side
    cloud = lerp(cloud, horizon * 0.45, night * 0.85);
    // the moon's rim
    if ((has & 2u) != 0u && sunKnown) cloud += float3(0.16, 0.18, 0.26) * (pow(moonUp, 10.0) * night);
    float3 seen = lerp(sky, cloud, cover * 0.85);
    [branch] if (drawn) {
        float3 day = animeSky(dir, horizon, sunWay, t, winter, glow, (has & 8u) == 0u);
        day += sunLight * (((has & 8u) != 0u ? 0.0 : pow(sunUp, 900.0) * 5.0) + pow(sunUp, 40.0) * 0.30);
        seen = lerp(day, seen, smoothstep(0.0, 0.6, night));
    }
    // 3.0.29-beta.18: a rain's sky - one low cover of cloud, its heavy bellies darker, no sun, no moon through it; the
    // anime world's in three soft tones
    [branch] if (grey > 0.0) {
        float belly = smoothstep(0.30, 0.68, puff);
        if (drawn) belly = 0.5 * smoothstep(0.30, 0.36, belly) + 0.5 * smoothstep(0.66, 0.72, belly);
        float3 low = overcastTone(horizon, rise) * lerp(1.0, lerp(1.10, 0.80, belly), smoothstep(0.0, 0.25, rise));
        seen = lerp(seen, low, grey);
    }
    return seen;
}

// `whole`, the open sky along dir, behind the ranges or the land painted on the horizon; `mirrored`, `seaShare`:
// skyPanorama's
float3 skyOver(float3 whole, float3 dir, float3 horizon, float night, float3 toSun, uint has, float fade, float dip,
               float3 mirrored, float seaShare) {
    float rise = -dir.y;
    // 3.0.20-beta.72: the far ranges before it all, along the horizon alone (their highest crest 0.107 up)
    float3 shown = whole;
    [branch] if ((has & 16u) != 0u && rise > -0.01 && rise < 0.13)
        shown = skyRanges(whole, dir, horizon, night, (has >> 5) & 3u);
    // 3.0.22-beta.11: the region's land drawn by the card (128, view3d::kPanoramaPart) - the ranges fading out as it
    // fades in
    [branch] if ((has & 128u) != 0u)
        shown = skyPanorama(lerp(shown, whole, fade), dir, horizon, night, toSun, fade, (has & 256u) != 0u, dip,
                            float((has >> 9) & 15u) / 15.0, mirrored, seaShare);
    return shown;
}

// 3.0.27-beta.59: the bare sky over the horizon as high as dir goes under it - no clouds (what far things fade into)
float3 skyBare(float3 dir, float3 horizon, float night, uint has) {
    float3 clear = lerp(horizon, skyZenith(night, float((has >> 9) & 15u) / 15.0),
                        smoothstep(-0.03, 0.55, saturate(dir.y)));
    return lerp(clear, overcastTone(horizon, saturate(dir.y)), skyOvercast(has));
}

float3 skyAlong(float3 dir, float3 horizon, float night, float3 toSun, float t, float parts, float fade, float dip) {
    uint has = uint(parts + 0.5);
    return skyOver(skyOpen(dir, horizon, night, toSun, t, has), dir, horizon, night, toSun, has, fade, dip,
                   skyBare(dir, horizon, night, has), 0.5);
}

// 3.0.24-beta.43: `lean` a weak card's (water_ps's bit 64) - fewer, longer steps
// 3.0.24-beta.129 (the owner's «делай 1-5», 3): the sky the water reflects drawn once a frame into a small picture -
// kSkyMapW across its azimuth, kSkyMapH up its rise from a tenth under the horizon to the zenith by the square root
// (more rows by the horizon, where the water looks); the water reads it (t1 of its draws, stage0.y bit 30) in place of
// skyAlong's clouds, stars and ranges for each of its pixels (skyMapUv, skyMapWay)
static const float kSkyMapW = 256.0, kSkyMapH = 64.0;
float2 skyMapUv(float3 dir) {
    float rise = -dir.y;  // the world's y down
    float v = sqrt(saturate((rise + 0.1) / 1.1));
    float u = atan2(dir.z, dir.x) / 6.2831853 + 0.5;
    return float2(u, v);
}
float3 skyMapWay(float2 uv) {
    float rise = -0.1 + 1.1 * uv.y * uv.y;
    float az = (uv.x - 0.5) * 6.2831853;
    float across = sqrt(saturate(1.0 - rise * rise));
    return float3(across * cos(az), -rise, across * sin(az));
}
float4 water_sky_ps(PresentOut i) : SV_Target {
    float3 dir = skyMapWay(i.pos.xy / float2(kSkyMapW, kSkyMapH));
    // the water draw's own: the horizon (fogColor), the night (holeX), the parts (holeY - 1), the way to the sun
    return float4(skyAlong(dir, fogColor.rgb, holeX, float3(holeG, holeUy, holeUz), sharpen, max(holeY - 1.0, 0.0),
                           0.0, 0.0), 1.0);
}
float3 skyFromMap(float3 dir) {  // between its four texels round the way (no sampler: the azimuth wraps round)
    float2 at = skyMapUv(dir) * float2(kSkyMapW, kSkyMapH) - 0.5;
    float2 f = at - floor(at);
    int2 a = int2(floor(at));
    int x0 = (a.x % 256 + 256) % 256, x1 = (x0 + 1) % 256;
    int y0 = clamp(a.y, 0, 63), y1 = clamp(a.y + 1, 0, 63);
    float3 c00 = tex1.Load(int3(x0, y0, 0)).rgb, c10 = tex1.Load(int3(x1, y0, 0)).rgb;
    float3 c01 = tex1.Load(int3(x0, y1, 0)).rgb, c11 = tex1.Load(int3(x1, y1, 0)).rgb;
    return lerp(lerp(c00, c10, f.x), lerp(c01, c11, f.x), f.y);
}

// 2.7.17, the rain's puddles (floor_reflect_ps): what stands close by, in even steps of a unit, fading along the way.
// reflectionIn's ever longer steps (made for the open water) met a standing sprite again and again, ever higher up it:
// a column of its copies twice its height below it (the tester's shot at prt_fild08, 2.7.16).
float3 puddleReflection(float3 p, float3 r, float2 size, out float weight) {
    weight = 0.0;
    float2 tp;
    [loop] for (int k = 1; k <= 24; ++k) {
        float dist = float(k);
        float3 q = p + r * dist;
        if (!viewToPixelIn(q, size, tp)) break;
        float behind = q.z - viewDepth(sceneDepth.Load(int3(int2(tp), 0)));
        if (behind > 0.0 && behind < 1.5) {
            float2 edge = min(tp, size - tp) / (0.08 * size);
            float fade = 1.0 - dist / 24.0;
            weight = saturate(min(edge.x, edge.y)) * fade * fade;
            return sceneColor.Load(int3(int2(tp), 0)).rgb;
        }
    }
    return float3(0.0, 0.0, 0.0);
}

// 1.7, the water's life (water(): twinH's bits): a swamp's bubbles swelling and bursting into rings, its water
// murkier (2.7.2: the fish circling under the surface gone - too faint to be seen).
float3 waterLife(float3 c, uint life, float2 xz, float t, float light) {
    if ((life & 2) != 0) {
        float2 bid = floor(xz / 3.0);
        float seed = hash12(bid + 13.1);
        float2 at = (bid + 0.25 + 0.5 * float2(hash12(bid + 2.2), hash12(bid + 5.5))) * 3.0;
        float age = frac(t * (0.18 + 0.12 * seed) + seed * 9.0);
        float d = length(xz - at);
        c *= float3(0.9, 0.95, 0.82);
        if (age < 0.7) {  // swelling
            float r = 0.08 + age * 0.35;
            float rim = exp(-pow((d - r * 0.7) * 18.0, 2.0));
            c = lerp(c, c * 0.75, smoothstep(r, r * 0.6, d) * 0.5) + rim * 0.12 * light;
        } else {  // burst: a ring
            float k = (age - 0.7) / 0.3;
            float x = d - (0.2 + k * 0.9);
            c += exp(-x * x * 60.0) * (1.0 - k) * 0.18 * light;
        }
    }
    return c;
}

// 3.0.25-beta.5 (the seasons page's 12): the ice's cracks - thin lines where the cells of a Voronoi meet (0-1), blur
// a pixel's size in cells: wider and fainter far off, none where a cell is a few pixels
float iceCracks(float2 p, float blur) {
    float2 cell = floor(p);
    float first = 8.0, second = 8.0;
    [unroll] for (int y = -1; y <= 1; ++y)
        [unroll] for (int x = -1; x <= 1; ++x) {
            float2 k = cell + float2(x, y);
            float d = length(p - (k + float2(hash12(k + 1.7), hash12(k + 9.1))));
            second = d < first ? first : min(second, d);
            first = min(first, d);
        }
    return (1.0 - smoothstep(0.0, 0.04 + blur, second - first)) * (1.0 - smoothstep(0.12, 0.35, blur));
}

// 3.0.29-beta.6: a colour's L (0-1), a and b, and back
float3 animeLab(float3 c) {
    c = lerp(pow((max(c, 0.0) + 0.055) / 1.055, 2.4), c / 12.92, step(c, 0.04045));
    float3 q = float3(dot(c, float3(0.4124, 0.3576, 0.1805)) / 0.9505, dot(c, float3(0.2126, 0.7152, 0.0722)),
                      dot(c, float3(0.0193, 0.1192, 0.9505)) / 1.089);
    q = lerp(7.787 * q + 16.0 / 116.0, pow(max(q, 1e-6), 1.0 / 3.0), step(0.008856, q));
    return float3(1.16 * q.y - 0.16, 500.0 * (q.x - q.y), 200.0 * (q.y - q.z));  // L 0-1
}
float3 animeRgb(float3 lab) {
    float y = (lab.x + 0.16) / 1.16;
    float3 q = float3(y + lab.y / 500.0, y, y - lab.z / 200.0);
    q = lerp((q - 16.0 / 116.0) / 7.787, q * q * q, step(0.206893, q));
    q *= float3(0.9505, 1.0, 1.089);
    float3 c = float3(dot(q, float3(3.2406, -1.5372, -0.4986)), dot(q, float3(-0.9689, 1.8758, 0.0415)),
                      dot(q, float3(0.0557, -0.2040, 1.0570)));
    c = saturate(c);
    return lerp(1.055 * pow(max(c, 1e-6), 1.0 / 2.4) - 0.055, c * 12.92, step(c, 0.0031308));
}

// 3.0.29-beta.10 ([effects] anime_water; the owner on beta.9: «неплохо смотрится», then «давай» to a drawn water): the
// anime world's water - clear turquoise by the shore down to a clean blue where it is deep, by the depth under it; a
// net of light lines drifting over it, crisp glints, a white rim of foam with a second line coming in, foam round what
// stands in it. Water of another colour (a swamp's, a poison's) keeps its own, cleaned.
// The net: the borders of moving cells, `blur` a pixel's size in cells - fading out before a cell is a few pixels
float animeNet(float2 p, float t, float wide, float blur) {
    p += 0.32 * float2(sin(p.y * 1.7 + t * 0.6), cos(p.x * 1.5 - t * 0.5));
    float2 cell = floor(p);
    float first = 8.0, second = 8.0;
    [unroll] for (int y = -1; y <= 1; ++y)
        [unroll] for (int x = -1; x <= 1; ++x) {
            float2 k = cell + float2(x, y);
            float2 own = float2(hash12(k + 1.7), hash12(k + 9.1));
            float d = length(p - (k + 0.5 + 0.38 * sin(t * (0.5 + 0.5 * own.yx) + own * 6.2831853)));
            second = d < first ? first : min(second, d);
            first = min(first, d);
        }
    return (1.0 - smoothstep(wide, wide + 0.05 + 1.5 * blur, second - first)) * (1.0 - smoothstep(0.10, 0.30, blur));
}
// its colours, a shore's to the deep's: the sea's where the map's water is blue, else the water's own hue made clean
void animeWaterColours(float3 own, out float3 shallow, out float3 middle, out float3 deepest) {
    float3 lab = animeLab(saturate(own));
    float2 hue = lab.yz * (30.0 / max(length(lab.yz), 8.0));
    float blue = smoothstep(-0.02, 0.05, own.b - own.r) * smoothstep(-0.10, 0.0, own.b - own.g);
    shallow = lerp(animeRgb(float3(0.76, hue * 0.8)), float3(0.47, 0.88, 0.86), blue);
    middle = lerp(animeRgb(float3(0.56, hue * 1.1)), float3(0.13, 0.63, 0.80), blue);
    deepest = lerp(animeRgb(float3(0.36, hue)), float3(0.07, 0.38, 0.68), blue);
}
// The body and the foam: `down` how deep it is there straight down (units), `beside` 0-1 what stands in it by the
// pixel, `shoal` 1 by a shore, `light` the place's; .a how much of it is foam (no sky in that)
float4 animeWaterBody(float3 bed, float down, float beside, float shoal, float2 xz, float t, float fw,
                      float3 own, float light, float clarity, float waves, bool foam, float bank) {
    float3 shallow, middle, deepest;
    animeWaterColours(own, shallow, middle, deepest);
    float2 fp = float2(dot(xz, float2(0.8, 0.6)), dot(xz, float2(-0.6, 0.8)));
    float broad = valueNoise(fp * 0.022 + t * 0.02) - 0.5;  // wide patches: a deep sea is no single flat colour
    float3 c = lerp(shallow, middle, smoothstep(1.0, 11.0, down + broad * 3.0));
    c = lerp(c, deepest, smoothstep(8.0, 36.0, down + broad * 22.0));
    // the net in drifting patches, a line now wide, now gone: whole and even it was a swimming pool's (beta.10)
    float where = smoothstep(0.40, 0.66, valueNoise(fp * 0.028 - t * 0.03) * 0.72 +
                                             valueNoise(fp * 0.16 + t * 0.05) * 0.28);
    float net = max(animeNet(fp * 0.062, t * 0.55, 0.045 * where, fw * 0.062),
                    0.55 * animeNet(fp * 0.021 + 3.1, t * 0.35, 0.03 * where, fw * 0.021) * smoothstep(0.6, 2.4, fw));
    c += (0.35 * shallow + 0.06) * net * where * (0.25 + waves) *
         lerp(1.0, 0.45, smoothstep(6.0, 30.0, down));
    // far off in the 3D view, where the net is too fine to be seen: long strokes of a brush, as wide on the screen
    [branch] if (fw > 0.5) {
        float lod = log2(fw * 7.0), whole_ = floor(lod), between = lod - whole_;
        float s0 = exp2(-whole_), s1 = s0 * 0.5;
        float2 go = float2(t * 0.6, t * 0.35);
        float one = valueNoise((xz + go) * s0), two = valueNoise((xz + go) * s1 + 17.0);
        float strokes = lerp(one, two, between);
        float far_ = smoothstep(0.5, 1.6, fw);
        c += (0.30 * shallow + 0.05) * smoothstep(0.62, 0.70, strokes) * far_ * (0.35 + waves * 0.65);
        c *= 1.0 - 0.12 * smoothstep(0.36, 0.28, strokes) * far_;
    }
    c *= light;
    float seen = exp(-down * lerp(0.55, 0.10, clarity));
    c = lerp(c, bed * lerp(float3(1.0, 1.0, 1.0), shallow * 1.15, saturate(down * 0.5)), seen * 0.85);
    float white = 0.0;
    [branch] if (foam) {
        float ragged = (valueNoise(fp * 0.32 + t * 0.12) - 0.5) * 1.1 + (valueNoise(fp * 0.95 - t * 0.17) - 0.5) * 0.5;
        float breath = 0.35 * sin(t * 0.7 + valueNoise(fp * 0.03) * 9.0);
        float soft = 0.16 + 0.2 * fw;
        // 3.0.29-beta.22 (the survey 30.12, 23): a shallow canal is no shore (the sewers all in froth) - foam by a bank
        float at = down + ragged * 1.3 + (1.0 - bank) * 3.0;
        white = 1.0 - smoothstep(0.75 + breath, 0.75 + breath + soft, at);
        // the line coming in to the shore and gone as it comes
        float come = frac(t * 0.11 + valueNoise(fp * 0.02) * 2.0);
        float line2 = abs(at - lerp(4.2, 1.2, come));
        white = max(white, (1.0 - smoothstep(0.13, 0.13 + soft, line2)) * 0.75 * smoothstep(0.0, 0.25, come) *
                               smoothstep(1.0, 0.7, come));
        white = max(white, smoothstep(0.45, 0.7, beside + ragged * 0.55) * 0.9) * shoal;
        white *= lerp(0.45, 1.0, smoothstep(0.45, 0.95, light));  // a dark place's (Comodo): no bright rim
        c = lerp(c, float3(0.96, 0.99, 1.0) * light, white);
    }
    return float4(c, white);
}

// how much of the light a unit of water takes, thick to clear (`clarity` 0 to 1)
float waterTakes(float clarity) { return lerp(0.22, 0.012, clarity); }
// 3.0.24-beta.129: whether the bed shows through water so thick - a fiftieth of it at the least
bool bedShows(float thick, float takes) { return thick * takes < 4.2; }
// 3.0.24-beta.129: the share of the turned picture of the two at the world's p - wide soft patches, evened out far off.
// 3.0.24-beta.130: by the water's own distance `away` (still as the view turns), not its depth along the look
float tileMix(float2 p, float away) {
    float m = 0.5 +
              0.35 * sin(dot(p, float2(0.0131, 0.0089)) + 0.7) * sin(dot(p, float2(-0.0074, 0.0117)) + 2.1) +
              0.15 * sin(dot(p, float2(0.031, -0.024)));
    return saturate(lerp(m, 0.5, smoothstep(300.0, 900.0, away)));
}
// 3.0.24-beta.130: how much of what the water reflects by its march stays `away` from the eye - in the 3D view (`wide`)
// whole to 500, none past 700; the game's top view all of it
float reflectedFar(bool wide, float away) { return wide ? 1.0 - smoothstep(500.0, 700.0, away) : 1.0; }

float4 water(WaterIn i) {
    int2 px = int2(i.pos.xy);
    float t = sharpen;
    float waves = footprint;
    // 1.7: 2 a swamp's bubbles (water_life; 1 the fish and 4 the surf's swash gone in 2.7.2); 2.4: the water's own
    // parts, each a box of its own - 8 the foam along the shore, 16 the sun's glints, 32 the light on the bed
    uint life = uint(twinH + 0.5);
    // 3.0.25-beta.5 (the owner 9.12 «делай все» - the seasons page's 12, 14): life's bits 7-10 the ice on a lake or a
    // river, 11-14 the sea's winter (15 steps each)
    float ice = float((life >> 7) & 15u) / 15.0;
    float wintry = float((life >> 11) & 15u) / 15.0;
    // 0.22.2: the world's axes turned, for the noise: no rows along them.
    float2 fp = float2(dot(i.world.xz, float2(0.8, 0.6)), dot(i.world.xz, float2(-0.6, 0.8)));
    // 3.0.24-beta.129: the waves band-limited by the world units a pixel spans (the larger way: along the look at a
    // grazing angle) - waveSlopeLimited; the ripples' three noises gone
    float fw = max(length(ddx(i.world.xz)), length(ddy(i.world.xz)));
    float2 slope = waveSlopeLimited(i.world.xz, t, fw);
    slope *= 0.15 + 1.6 * waves;
    slope *= (1.0 - 0.9 * ice) * (1.0 - 0.5 * wintry);  // 3.0.25-beta.5: the ice still, the winter's sea calmer
    // 3.0.20-beta.32: in the 3D view the far water calmer - from the eyes its ripples a field of glitter, a lake far
    // off a mirror of the sky
    if (fogColor.a > 1.5) slope *= lerp(1.0, 0.3, smoothstep(150.0, 900.0, i.view.z));
    // 0.94: rings where the last steps went (twinW of them: x, z, age in uiPixels, sourceRect, sourceClamp) - a
    // wave packet running out from each, fading as it spreads. 3.0.24-beta.53 (item 12): none - none of their work (a
    // real branch: the same water without steps)
    [branch] if (twinW > 0.5) {
        [unroll] for (int s = 0; s < 3; ++s) {
            float4 at = s == 0 ? uiPixels : s == 1 ? sourceRect : sourceClamp;
            float on = step(float(s) + 0.5, twinW);
            float2 away = i.world.xz - at.xy;
            float d = length(away);
            float age = at.z;
            float radius = 0.4 + age * 5.0;
            float x = d - radius;
            float packet = exp(-x * x * 1.2) * saturate(1.0 - age / 1.6) * on;
            float wave = cos(x * 5.0) * packet * 0.35;
            slope += away / max(d, 0.05) * wave;
        }
    }
    float3 n = normalize(float3(-slope.x, -1.0, -slope.y));  // up is -y
    float3 eye = float3(r9, r10, r11);
    float3 toEye = normalize(eye - i.world);
    float ndv = saturate(dot(n, toEye));
    float3 nv = float3(dot(n, float3(r0, r1, r2)), dot(n, float3(r3, r4, r5)), dot(n, float3(r6, r7, r8)));
    float waterZ = i.view.z;
    float2 dz = float2(ddx(waterZ), ddy(waterZ));  // the water's depth from pixel to pixel (outside any branch)
    float thick = max(bedDepth(sceneDepth.Load(int3(px, 0))) - waterZ, 0.0);
    float kAbsorb = waterTakes(twinY);
    // 3.0.29-beta.34 (the check 31.12, Jawaii: a light line all across the sea): the ridge the makers ring a sea's map
    // with just under the water (core ground_heights::seaRidge; sourceClamp.w its width, uiPixels.w and sourceRect.w
    // half the map's sides; 0 none) seen as a bed 30 deep, eased in over two cells and out over six past the edge
    [branch] if (sourceClamp.w > 0.0) {
        float3 along = normalize(i.world - eye);
        float2 bedAt = i.world.xz + along.xz * (thick / max(dot(along, float3(r6, r7, r8)), 0.2));
        float2 off = float2(uiPixels.w, sourceRect.w) - abs(bedAt);
        float inside = min(off.x, off.y);
        float ridge = (1.0 - smoothstep(sourceClamp.w, sourceClamp.w + 20.0, inside)) *
                      smoothstep(-100.0, -40.0, inside);
        thick = max(thick, 30.0 * ridge / max(along.y, 0.05) * dot(along, float3(r6, r7, r8)));
    }
    // 3.0.29-beta.10: life's bit 15 the anime world's water, 16 outdoors - its colours by the depth, no dark sea
    bool drawn = (life & 32768) != 0;
    // 3.0.24-beta.129: where the bed comes through a fiftieth at most (deep water) none of its shifted reads and no
    // light on it - the open sea read the picture and its depth there for nothing
    float3 bed;
    float path;
    [branch] if (bedShows(thick, kAbsorb)) {
        // The bed through the waves - shifted by how far the waves tilt the water from flat (its up in the view:
        // -y of the world); where the shifted pixel is in front of the water, straight through.
        float2 tilt = nv.xy + float2(r1, r4);
        float2 shift = tilt * (36.0 * scale) * saturate(thick / 6.0) * (0.2 + waves);
        int2 rp = clamp(int2(i.pos.xy + shift), int2(0, 0), int2(targetSize) - 1);
        float bedZ = bedDepth(sceneDepth.Load(int3(rp, 0)));
        if (bedZ < waterZ) {
            rp = px;
            bedZ = waterZ + thick;
        }
        bed = sceneColor.Load(int3(rp, 0)).rgb;
        path = max(bedZ - waterZ, 0.0);
        if (sourceClamp.w > 0.0) path = max(path, thick);  // the ridge's depth as told above
        // 0.21: the sun's light focused by the waves on the bed, where it is shallow and light.
        float3 ray = normalize(i.world - eye);
        float2 bedXz = i.world.xz + ray.xz * (path / max(dot(ray, float3(r6, r7, r8)), 0.2));
        float shallow = exp(-path * lerp(0.3, 0.05, twinY));
        [branch] if ((life & 32) != 0 && shallow * waves > 0.004)
            bed *= 1.0 + bedLight(bedXz, t, fw) * shallow * waves;
    } else {
        bed = sceneColor.Load(int3(px, 0)).rgb;  // the place's light below
        path = thick;
    }
    // The game's own water picture gives the water its colour. 3.0.24-beta.129 (the owner: «вода как будто с одной
    // повторяющейся текстурой»): the picture twice - as it lies and turned, at 0.62 of its size, mixed by wide soft
    // patches over the world (tileMix) and evenly far off - the one picture every four cells made a grid over the open
    // sea
    float2 uvTurned = float2(dot(i.uv, float2(0.80, 0.60)), dot(i.uv, float2(-0.60, 0.80))) * 0.62 + float2(0.37, 0.11);
    float3 tintA = tex0.Sample(samp0, i.uv + slope * 0.04).rgb;
    float3 tintB = tex0.Sample(samp0, uvTurned + slope * 0.03).rgb;
    float3 tint = lerp(tintA, tintB, tileMix(i.world.xz, length(i.view))) * i.diffuse.rgb;
    float absorb = 1.0 - exp(-path * kAbsorb);
    float3 body = lerp(bed * lerp(float3(1.0, 1.0, 1.0), tint * 1.3, 0.3), tint * 0.45, absorb);
    body = lerp(body, tint, 0.1);
    // The place's light, from the bed's brightness: night, dungeons.
    float light = drawn ? ((life & 65536) != 0 ? 1.0 : 0.62)
                        : clamp(dot(bed, float3(0.299, 0.587, 0.114)) * 2.2, 0.25, 1.0);
    float3 sky = (fogEnable != 0 ? fogColor.rgb : float3(0.62, 0.74, 0.88)) * light;
    // 3.0.19-beta.41 (item 6 of the owner's «делаем все по порядку»): in the 3D view, no fog, the sky the 3D sky's
    // horizon (fogColor's alpha 2: sky3d_ps's, day, night, a vault) - from the eyes the water at a grazing angle
    // reflects the horizon over it, not a blue of its own under the haze
    if (fogEnable == 0 && fogColor.a > 1.5) sky = fogColor.rgb * 0.92;
    // 3.0.20-beta.32 (the owner's «6,7,8,9», 7): under the open sky the 3D sky itself along the way the water reflects
    // - its zenith, sun and clouds (skyAlong; holeX the night, holeY 1 open, holeG-holeUz the way to the sun) - not one
    // horizon's colour all over it
    // 3.0.20-beta.62 (the owner: «на воде небо не отражается»): the sky's mirror by calmer waves than the water's own
    // (a fifth of their slope) - each ripple threw the way to the sky degrees aside, its moon, stars and clouds
    // scattered into noise no one could tell for a sky
    if (fogEnable == 0 && fogColor.a > 1.5 && holeY > 0.5) {
        float3 calm = normalize(float3(-slope.x * 0.2, -1.0, -slope.y * 0.2));
        float3 way = reflect(-toEye, calm);
        [branch] if (((stage0.y >> 30) & 1) != 0) {  // 3.0.24-beta.129: the frame's sky map (water_sky_ps)
            sky = skyFromMap(way) * 0.92;
        } else {
            sky = skyAlong(way, fogColor.rgb, holeX, float3(holeG, holeUy, holeUz), t, max(holeY - 1.0, 0.0), 0.0,
                           0.0) * 0.92;  // 3.0.20-beta.49: holeY 1 and the sky's parts
        }
    }
    // 3.0.24-beta.129: in the 3D view (its open sky: fogColor's alpha 2) the open sea's every pixel marched all 28
    // steps to the sky. 3.0.24-beta.130 (the owner on .129: «направил на скалу, там если двигать мышкой то блымает
    // отражение в воде» - .129's coarser march past 250 of the water's depth along the look swept the water as the view
    // turned, the rock's reflection jumping at its line): the march the same at every distance, its hit fading out by
    // the water's own distance (reflectedFar: the same as the view turns), none marched past; the game's top view as
    // before
    float hit = 0.0;
    float3 seen = float3(0.0, 0.0, 0.0);
    bool wide = fogColor.a > 1.5;
    bool lean = (life & 64) != 0;
    float farOff = reflectedFar(wide, length(i.view));
    [branch] if (farOff > 0.0) {
        // 3.0.29-beta.28 (TestHD 30.12, Alberta: black dashes on the waves' crests): a steep ripple threw the way down
        // under the water, onto its dark bed - level at the least, along the world
        float3 back = reflect(normalize(i.view), nv), down3 = float3(r1, r4, r7);
        back = normalize(back - down3 * max(dot(back, down3) + 0.02, 0.0));
        seen = reflectionMarch(i.view, back, targetSize, lean ? 10 : 28, lean ? 1.6 : 1.22, hit);
        hit *= farOff;
    }
#ifndef UAGFX_SAFE
    if (((stage0.y >> 27) & 1) != 0) {  // 1.16: the world mirrored (t5) where the picture has nothing to reflect
        float4 mirrored = mirrorTex.SampleLevel(samp0, saturate(i.pos.xy / targetSize + slope * 0.02), 0);
        seen = lerp(mirrored.rgb, seen, hit);
        hit = max(hit, mirrored.a);
    }
#endif
    float3 reflection = lerp(sky, seen, hit);
    float3 c = body;
    [branch] if (drawn) {
        float3 ray = -toEye;  // straight down is +y
        float down = path / max(dot(ray, float3(r6, r7, r8)), 0.05) * max(ray.y, 0.0);
        // what stands in the water by the pixel: another depth there close to the water's own
        float beside = 0.0, shoal = 1.0, bank = 0.0, reach = clamp(1.1 * f0 / waterZ * scale, 1.5, 12.0);
        [branch] if ((life & 8) != 0) {
            [unroll] for (int k = 0; k < 8; ++k) {
                float a = float(k) * 0.7853982;
                float2 o = float2(cos(a), sin(a)) * reach * (k % 2 == 0 ? 1.0 : 0.55);
                int2 q = clamp(int2(i.pos.xy + o), int2(0, 0), int2(targetSize) - 1);
                float above = viewDepth(sceneDepth.Load(int3(q, 0))) - (waterZ + dot(o, dz));
                beside += saturate(1.4 - abs(above + 0.4)) * 0.25;
                shoal += above < 5.0 ? 0.0 : -0.125;
                // the ground at the water's own height within four units, within nine
                float far_ = (k % 2 == 0 ? 9.0 : 4.0) * f0 / waterZ * scale;
                float2 o2 = float2(cos(a), sin(a)) * clamp(far_, 2.0, 160.0);
                int2 q2 = clamp(int2(i.pos.xy + o2), int2(0, 0), int2(targetSize) - 1);
                float there = viewDepth(sceneDepth.Load(int3(q2, 0))) - (waterZ + dot(o2, dz));
                bank += smoothstep(0.35, -0.10, there) * (k % 2 == 0 ? 0.35 : 0.8);
            }
            bank = saturate(bank);
            // 3.0.29-beta.11: deep water by it on most sides - a reed, a weed, a rope: none of a shore's foam
            shoal = smoothstep(0.45, 0.7, shoal);
        }
        // the map's water's colour: its picture's own mean (eight of its texels)
        float3 own = float3(0.0, 0.0, 0.0);
        [unroll] for (int e = 0; e < 8; ++e)
            own += tex0.SampleLevel(samp0, float2(frac(0.13 + float(e) * 0.618), (float(e) + 0.5) / 8.0), 0).rgb / 8.0;
        float4 made = animeWaterBody(bed, down, saturate(beside), shoal, i.world.xz, t, fw, own * i.diffuse.rgb, light,
                                     twinY, waves, (life & 8) != 0, bank);
        float fresnel = 0.02 + 0.10 * twinX + 0.80 * pow(1.0 - ndv, 4.0);
        c = lerp(made.rgb, reflection, fresnel * (1.0 - made.a));
        // the sun's glints: small and crisp, in drifting patches
        float3 h = normalize(normalize(float3(-0.45, -0.8, 0.4)) + toEye);
        float patch = smoothstep(0.45, 0.65, valueNoise(fp * 0.06 + t * float2(0.03, -0.02)));
        if ((life & 16) != 0)
            c += smoothstep(0.35, 0.6, pow(saturate(dot(n, h)), 260.0)) * 0.55 * patch * light * (1.0 - made.a);
    } else {
        c = lerp(body, reflection, seaMirror(ndv, twinX));
        // The sun's glints.
        float3 h = normalize(normalize(float3(-0.45, -0.8, 0.4)) + toEye);
        float ndh = saturate(dot(n, h));
        float sun = fogEnable != 0 ? 0.25 : 1.0;  // in a fog (dungeons, caves) hardly any sun
        // 2.7.34 (the tester in Alberta: «нравятся, но слишком шумно»): the sharp glints half as bright and in patches
        // that drift with the waves - all over the water they were a field of noise
        float patch = smoothstep(0.42, 0.62, valueNoise(fp * 0.06 + t * float2(0.03, -0.02)));
        if ((life & 16) != 0)
            c += (pow(ndh, 600.0) * 1.5 * patch + pow(ndh, 60.0) * 0.12) * light * (0.25 + 0.75 * waves) * sun;
        // 0.22.2: foam where the water meets the shore - near a pixel whose ground stands at or above the water there
        // (the water's own depth carried over by its slope on the screen), not over the whole of shallow water -
        // broken by noise that drifts with the waves.
        [branch] if ((life & 8) != 0 && thick < 3.0) {  // 3.0.24-beta.129: none deeper (1 - thick / 3)
            float shore = 0.0;
            float reach = 5.0 * scale;
            [unroll] for (int k = 0; k < 4; ++k) {
                float2 o = k == 0 ? float2(reach, 0.0) : k == 1 ? float2(-reach, 0.0) : k == 2 ? float2(0.0, reach)
                                                                                            : float2(0.0, -reach);
                int2 q = clamp(int2(i.pos.xy + o), int2(0, 0), int2(targetSize) - 1);
                float above = viewDepth(sceneDepth.Load(int3(q, 0))) - (waterZ + dot(o, dz));
                shore = max(shore, saturate(1.0 - above / 0.6));
            }
            shore *= saturate(1.0 - thick / 3.0);
            // 1.25: lines of foam along the shore (its depth's lines) rolling in and broken by noise, a thin rim
            // at the edge - the blobs of noise before lay as a row of white dabs
            float broken =
                smoothstep(0.3, 0.7, valueNoise(fp * 0.9 + t * 0.2) * 0.7 + valueNoise(fp * 2.3 - t * 0.3) * 0.3);
            float rim = smoothstep(0.35, 0.05, thick);
            float roll = frac(thick * 1.3 - t * 0.22);
            float swell = exp(-pow((roll - 0.5) * 9.0, 2.0)) * saturate(1.0 - thick / 2.5);
            float froth = saturate(rim * (0.5 + 0.5 * broken) + swell * broken * 0.7);
            c = lerp(c, float3(0.92, 0.95, 0.97) * light, saturate(shore * 2.0) * froth * 0.55);
        }
    }
    c = waterLife(c, life, i.world.xz, t, light);
    // 3.0.25-beta.5: the winter's sea greyer, slush along its shore. 3.0.29-beta.65: the snow in it in its tone
    float lit = 0.7 + 0.3 * light;  // the ice and the slush light of their own: a dark bed under them no darker
    float3 banked = snowColour((life >> 17) & 7u, 0.0, 1.0);
    [branch] if (wintry > 0.0) {
        float grey = dot(c, float3(0.299, 0.587, 0.114));
        c = lerp(c, grey * float3(0.92, 0.96, 1.0), 0.45 * wintry);
        float lumps = smoothstep(0.35, 0.65, valueNoise(fp * 0.35) * 0.6 + valueNoise(fp * 1.1) * 0.4);
        c = lerp(c, banked * float3(0.882, 0.910, 0.919) * lit, saturate(1.0 - thick / 2.2) * lumps * 0.7 * wintry);
    }
    // the ice: light and matte with a little of the sky in it, cracked, the snow on it by the banks and in drifts
    float shown = saturate(thick / (drawn ? 0.55 : 0.8));  // the shore line fades in, no hard edge
    [branch] if (ice > 0.0) {
        float3 iceColour = lerp(float3(0.70, 0.79, 0.85), float3(0.86, 0.91, 0.95), valueNoise(fp * 0.03)) * lit;
        iceColour = lerp(iceColour, reflection, 0.12) * (1.0 - 0.22 * iceCracks(fp * 0.035, fw * 0.05));
        float banks = saturate(1.0 - thick / 1.6) + smoothstep(0.62, 0.8, valueNoise(fp * 0.04 + 3.7)) * 0.6;
        c = lerp(c, lerp(iceColour, banked * lit, saturate(banks)), ice);
        shown = max(shown, ice * saturate(thick / 0.25));
    }
    return float4(c, shown);
}

// 0.20, soft shadows where surfaces meet (screen-space ambient occlusion): on the map and its models once they are
// drawn, before the characters and the effects. f0-farZ are the game's projection, scale and jitter the world's;
// uiPixels the world's size and the shadows' (half of it); footprint the radius in world units, sharpen the
// strength (0-1); sourceRect.xy the blur's direction.
float3 viewFrom(int2 wp, float raw) {  // 2.6.8: viewAt with the pixel's depth read already
    float z = viewDepth(raw);
    float2 g = (float2(wp) - float2(jitterX, jitterY)) / scale;
    return float3((g.x - cx) * z / f0, (g.y - cy) * z / f1, z);
}

float3 viewAt(int2 wp) {  // the point of the view the world pixel wp shows (its centre: game (wp - jitter) / scale)
    return viewFrom(wp, sceneDepth.Load(int3(wp, 0)));
}

// 3.0.27-beta.58 (core own_ground::seaAcross; F119): the level of the sea past the edges at its end, in a column of
// the picture - x in its middle, y and z how much it differs at its left and its right side
float seaLevelAt(float column, float3 level) {
    float t = column / uiPixels.x * 2.0 - 1.0;
    return level.x + (t < 0.0 ? level.y : level.z) * abs(t);
}

float3 viewFromZ(int2 wp, float z) {  // 3.0.5-beta.21: viewFrom with the view depth worked out already
    float2 g = (float2(wp) - float2(jitterX, jitterY)) / scale;
    return float3((g.x - cx) * z / f0, (g.y - cy) * z / f1, z);
}

// 3.0.27-beta.33 (TestHD 18.12 over Geffen in the winter: the snow ending in a ring round the eye, the land past the 3D
// view's sight green): viewAt past the game's far plane too - the own world's squeezed depth (own_ground::depthOf)
// back into the view by bedDepth; viewDepth put all of it at the far plane, one wall
// facing the eye (ground_life_ps: nothing there faced up)
float3 bedViewAt(int2 wp) {
    return viewFromZ(wp, bedDepth(sceneDepth.Load(int3(wp, 0)).r));
}

// 3.0.5-beta.21 (the user: «продолжаем» - the soft shadows 3.3 ms of a Radeon 610M's 17 on «Середні»): the view
// depth of each pixel of the shadows' mask once - its pixels' middle's, as ao_ps and ao_blur_ps took it from the
// picture's depth, a load and a division each, about twenty times a pixel - for them to read (ao_ps t0, ao_blur_ps
// t1): the same depths
float ao_depth_ps(PresentOut i) : SV_Target {
    int ratio = int(uiPixels.x / uiPixels.z + 0.5);
    return viewDepth(sceneDepth.Load(int3(min(int2(i.pos.xy) * ratio + ratio / 2, int2(uiPixels.xy) - 1), 0)));
}

float ao_ps(PresentOut i) : SV_Target {
    const float3 kernel[12] = {
        float3(-0.0933, 0.0078, 0.0503), float3(-0.1224, 0.0021, 0.0252), float3(-0.0230, -0.1494, 0.0394),
        float3(-0.0421, 0.1821, 0.0711), float3(0.0986, -0.0906, 0.2185), float3(0.2057, -0.0826, 0.2377),
        float3(0.1547, -0.0847, 0.3660), float3(0.3701, 0.2501, 0.2247), float3(0.0994, 0.0337, 0.5971),
        float3(-0.7008, -0.0222, 0.1846), float3(0.3223, 0.5069, 0.6102), float3(0.3189, 0.2700, 0.9085)};
    int ratio = int(uiPixels.x / uiPixels.z + 0.5);  // 0.39.3: 2, or 4 for a big world
    int2 last = int2(uiPixels.xy) - 1;
    int2 wp = min(int2(i.pos.xy) * ratio + ratio / 2, last);  // the middle of its pixels
    if (sceneDepth.Load(int3(wp, 0)) >= 0.99999) return 1.0;  // nothing drawn there
    // 3.0.5-beta.21: it and the mask's pixels beside it by their depths from ao_depth_ps (t0) - two pixels of the
    // picture apart at a half's size as before, four at a quarter's
    int2 m = int2(i.pos.xy), mLast = int2(uiPixels.zw) - 1;
    int2 ml = max(m - int2(1, 0), int2(0, 0)), mr = min(m + int2(1, 0), mLast);
    int2 mu = max(m - int2(0, 1), int2(0, 0)), md = min(m + int2(0, 1), mLast);
    float3 p = viewFromZ(wp, tex0.Load(int3(m, 0)).r);
    // The normal from the neighbours, each on the side nearer in depth, so that an edge does not bend it.
    float3 l = viewFromZ(min(ml * ratio + ratio / 2, last), tex0.Load(int3(ml, 0)).r);
    float3 r = viewFromZ(min(mr * ratio + ratio / 2, last), tex0.Load(int3(mr, 0)).r);
    float3 u = viewFromZ(min(mu * ratio + ratio / 2, last), tex0.Load(int3(mu, 0)).r);
    float3 d = viewFromZ(min(md * ratio + ratio / 2, last), tex0.Load(int3(md, 0)).r);
    // at the mask's edge the neighbour past it is the pixel itself - the one on the other side, mirrored (no slope of
    // nothing: the normal of none)
    if (m.x == 0) l = 2.0 * p - r;
    if (m.x == mLast.x) r = 2.0 * p - l;
    if (m.y == 0) u = 2.0 * p - d;
    if (m.y == mLast.y) d = 2.0 * p - u;
    float3 dx = abs(r.z - p.z) < abs(p.z - l.z) ? r - p : p - l;
    float3 dy = abs(d.z - p.z) < abs(p.z - u.z) ? d - p : p - u;
    float3 n = normalize(cross(dy, dx));
    if (dot(n, p) > 0.0) n = -n;  // towards the camera
    // The kernel turned around the normal by an angle of its own for each pixel; the blur evens the noise out.
    float a = hash12(float2(wp)) * 6.2831853;
    float3 t0 = normalize(abs(n.x) < 0.9 ? cross(n, float3(1, 0, 0)) : cross(n, float3(0, 1, 0)));
    float3 t1 = cross(n, t0);
    float3 tx = t0 * cos(a) + t1 * sin(a);
    float3 ty = cross(n, tx);
    float radius = footprint;
    float occlusion = 0.0;
    [unroll] for (int k = 0; k < 12; ++k) {
        float3 q = p + (tx * kernel[k].x + ty * kernel[k].y + n * kernel[k].z) * radius;
        if (q.z <= nearZ) continue;
        float2 t = float2(q.x / q.z * f0 + cx, q.y / q.z * f1 + cy) * scale + 0.5 + float2(jitterX, jitterY);
        if (any(t < 0.0) || any(t >= uiPixels.xy)) continue;
        float zs = viewDepth(sceneDepth.Load(int3(int2(t), 0)));
        if (zs < q.z - 0.02 * radius) occlusion += saturate(radius / max(abs(p.z - zs), 1e-3));  // near ones only
    }
    return 1.0 - occlusion / 12.0;
}

// Nine taps along one direction, weighed by distance and by how close in depth they are: the shadows stay on their
// side of an edge.
float ao_blur_ps(PresentOut i) : SV_Target {
    int2 p = int2(i.pos.xy);
    int2 dir = int2(sourceRect.xy);
    int2 last = int2(uiPixels.zw) - 1;
    // 3.0.5-beta.21: the mask's pixels' view depths from ao_depth_ps (t1) - their pixels' middles', as before
    float z0 = tex1.Load(int3(p, 0)).r;
    float sum = 0.0, weights = 0.0;
    [unroll] for (int k = -4; k <= 4; ++k) {
        int2 q = clamp(p + dir * k, int2(0, 0), last);
        float zq = tex1.Load(int3(q, 0)).r;
        float w = exp(-float(k * k) / 8.0) * saturate(1.0 - abs(zq - z0) / (0.04 * z0 + 1.0));
        sum += tex0.Load(int3(q, 0)).r * w;
        weights += w;
    }
    return sum / max(weights, 1e-4);
}

// Onto the picture: multiplied (blend ZERO, SRCCOLOR).
float4 ao_apply_ps(PresentOut i) : SV_Target {
    float ratio = floor(uiPixels.x / uiPixels.z + 0.5);  // 0.39.3: 2, or 4 for a big world
    float ao = tex0.SampleLevel(samp0, i.pos.xy / (ratio * uiPixels.zw), 0).r;
    float f = lerp(1.0, ao, sharpen);
    return float4(f, f, f, 1.0);
}

// 3.0.29-beta.6 ([effects] anime; the owner on .4/.5: «качество уменьшилось»): the anime world - its textures as sharp
// as they are, the light and the colours an anime's. First what is sun and what is shade, at a quarter of the size
// in three steps (twinY 0-2): the light of the picture (its L, L squared, how much of it is green, no sky); their means
// round the pixel turned to a guided filter's two numbers; those smoothed and the light a place needs to stand in the
// sun - half of what is usual round it, half of the whole picture's.
float2 animeKind(float3 c) {  // .x a plant's green, .y how full the colour is
    float most = max(c.r, max(c.g, c.b)), least = min(c.r, min(c.g, c.b)), span = most - least;
    float full = span / max(most, 1e-3);
    float hue = span < 1e-4 ? 0.0 : c.r >= most ? 60.0 * (c.g - c.b) / span
              : c.g >= most ? 120.0 + 60.0 * (c.b - c.r) / span : 240.0 + 60.0 * (c.r - c.g) / span;
    return float2(smoothstep(48.0, 66.0, hue) * (1.0 - smoothstep(150.0, 175.0, hue)) * smoothstep(0.2, 0.38, full),
                  full);
}
float4 anime_light_ps(PresentOut i) : SV_Target {
    float2 t = 1.0 / targetSize.xy;
    float2 uv = i.pos.xy * t;
    float4 made = float4(0.0, 0.0, 0.0, 0.0);
    [branch] if (twinY < 0.5) {
        [unroll] for (int k = 0; k < 4; ++k) {
            float2 at = uv + (float2(float(k & 1), float(k >> 1)) - 0.5) * 0.5 * t;
            float3 c = tex0.SampleLevel(samp0, at, 0).rgb;
            float l = animeLab(c).x;
            float there = sceneDepth.Load(int3(int2(at * uiPixels.xy), 0)).r < 0.99999 ? 0.25 : 0.0;
            made += float4(l, l * l, animeKind(c).x, 1.0) * there;
        }
    } else if (twinY < 1.5) {
        float4 sum = float4(0.0, 0.0, 0.0, 0.0);
        [unroll] for (int y = -2; y <= 2; ++y)
            [unroll] for (int x = -2; x <= 2; ++x)
                sum += tex0.SampleLevel(samp0, uv + float2(float(x), float(y)) * 3.0 * twinX * t, 0);
        float3 mean = sum.rgb / max(sum.a, 1e-3);
        float spread = max(mean.y - mean.x * mean.x, 0.0);
        float a = spread / (spread + 0.006);
        made = sum.a < 0.2 ? float4(0.0, 0.45, 0.0, 0.45) : float4(a, mean.x * (1.0 - a), mean.z, mean.x);
    } else {
        [unroll] for (int y = -1; y <= 1; ++y)
            [unroll] for (int x = -1; x <= 1; ++x)
                made.rgb += tex0.SampleLevel(samp0, uv + float2(float(x), float(y)) * 4.0 * twinX * t, 0).rgb / 9.0;
        float nearBy = 0.0, whole = 0.0;
        [unroll] for (int k = 0; k < 24; ++k) {
            float a = float(k) * 2.399963, off = sqrt((float(k) + 0.5) / 24.0) * 62.0 * twinX;
            nearBy += tex0.SampleLevel(samp0, uv + float2(cos(a), sin(a)) * off * t, 0).a / 24.0;
            float2 over = float2((float(k % 6) + 0.5) / 6.0, (float(k / 6) + 0.5) / 4.0);
            whole += tex0.SampleLevel(samp0, over, 0).a / 24.0;
        }
        made.a = 0.5 * nearBy + 0.46 * whole;
    }
    return made;
}

// The nearness (one over the distance: along a flat surface it changes evenly over the picture, so an edge or a corner
// alone bends it) of the pixel `p`.
float animeNear(int2 p) {
    return 1.0 / bedDepth(sceneDepth.Load(int3(clamp(p, int2(0, 0), int2(uiPixels.xy) - 1), 0)).r);
}
// The surface's way there from the nearness at p and how it changes one pixel right and down:
// a plane's nearness is a x + b y + c over the picture, (a, b, c) its normal.
float3 animeFacing(float2 p, float n, float right, float down) {
    float a = right * f0 * scale, b = down * f1 * scale;
    float2 v = float2((p.x / scale - cx) / f0, (p.y / scale - cy) / f1);
    return normalize(float3(a, b, n - a * v.x - b * v.y));
}

// 3.0.29-beta.37: how surely a colour of the day's picture is a lit window's glass (townWindows' line of colours, by
// its green and blue of its red: a wall between two panes or a yellow leaf is off it)
float litGlass(float3 c) {
    float2 k = c.gb / max(c.r, 1e-3);
    float off = abs(k.y - (0.274 + (k.x - 0.653) * 1.29));
    return smoothstep(0.80, 0.92, c.r) * (1.0 - smoothstep(0.03, 0.08, off)) * smoothstep(0.58, 0.64, k.x) *
           (1.0 - smoothstep(0.90, 0.94, k.x));
}

// 3.0.29-beta.65: how surely a colour looking up at the sky (its L, how full it is) is the snow in the map's light, a
// wave's hollow too - not its shade (snowColour's + 4)
float snowInSun(float l, float full) { return smoothstep(0.63, 0.69, l) * (1.0 - smoothstep(0.18, 0.26, full)); }

// A colour's light and hue (lab, kind: animeLab, animeKind) as an anime's: `dark` 0 in the sun - 1, `green` how much of
// the place is leaves, `held` how much of a white's light is kept back in the sun
float3 animeShown(float3 lab, float2 kind, float green, float dark, float held) {
    float l = saturate(lab.x);
    float l2 = lerp(saturate(pow(l, 0.80 - 0.08 * green) * 1.02 + 0.02), saturate(pow(l, 0.86) * 0.92 + 0.035), dark);
    // 3.0.29-beta.19 (17: Aldebaran's tower burnt white): a white wall in the sun keeps a tone for its drawing
    l2 *= 1.0 - held * smoothstep(0.80, 1.0, l) * (1.0 - dark);
    // 3.0.29-beta.22 (24: the church's windows and floor burnt): under a roof what is light gets no lighter
    if (twinY < 0.5) l2 = lerp(l2, l * 0.97, 0.9 * smoothstep(0.45, 0.80, l));
    // 3.0.29-beta.22 (the survey 30.12, 26: past a dungeon's floor not black but nearly): what is black stays so
    float some_ = smoothstep(0.02, 0.24, l);
    l2 = lerp(l, l2, some_);
    // 3.0.29-beta.9: wood and tiles stay warm - the violet of the shade over them came out pink
    float warm = smoothstep(12.0, 26.0, length(lab.yz)) * smoothstep(0.0, 6.0, lab.y) * smoothstep(0.0, 8.0, lab.z);
    float2 lit = float2(lab.y * lerp(1.34, 1.12, warm) - 7.0 * kind.x,
                        lab.z * 1.22 + 3.5 * twinY * (1.0 - 0.2 * kind.x));
    float2 dim = float2(lab.y * 1.05 + 6.5 * (1.0 - 0.85 * warm) - 5.0 * green - 5.0 * kind.x,
                        lab.z * lerp(0.76, 0.92, warm) - 15.0 * (1.0 - 0.75 * warm) + 5.0 * green);
    lit.y -= 3.0 * twinY * smoothstep(1.0, -4.0, lab.z);  // a blue cloth in the sun stays blue
    return float3(l2, lerp(lab.yz, lerp(lit, dim, dark), some_));
}

// Then the light itself: t0 what anime_light_ps found, t2 the picture, t3 the depth; sharpen how dark the outlines are
// (0-1), twinX the picture's height by the 1264 lines it was tuned at, twinY 1 outdoors, twinW 1 in the 3D view;
// sourceClamp the way to the sun (.w 1: known, and the view's turn in r0-r11), holeX the time.
float4 anime_ps(PresentOut i) : SV_Target {
    int2 p = int2(i.pos.xy);
    float2 t = 1.0 / uiPixels.xy;
    float3 was = sceneColor.Load(int3(p, 0)).rgb, c = was;
    float ink = 0.0, rim = 0.0, crowd = 0.0;
    float n0 = animeNear(p);
    bool sky = sceneDepth.Load(int3(p, 0)).r >= 0.99999;
    if (sky) return float4(was, 1.0);
    // a touch sharper, no blur anywhere
    float3 around = (sceneColor.SampleLevel(samp0, (i.pos.xy + float2(1.4, 0.5) * twinX) * t, 0).rgb +
                     sceneColor.SampleLevel(samp0, (i.pos.xy + float2(-0.5, 1.4) * twinX) * t, 0).rgb +
                     sceneColor.SampleLevel(samp0, (i.pos.xy + float2(-1.4, -0.5) * twinX) * t, 0).rgb +
                     sceneColor.SampleLevel(samp0, (i.pos.xy + float2(0.5, -1.4) * twinX) * t, 0).rgb) * 0.25;
    c = saturate(c + clamp(c - around, -0.12, 0.12) * 0.35);
    float3 lab = animeLab(c);
    float2 kind = animeKind(c);
    float4 found = tex0.SampleLevel(samp0, i.pos.xy * t, 0);
    float smoothLight = found.x * lab.x + found.y;
    float sun = smoothstep(-0.035, 0.035, smoothLight - found.w + 0.13 * found.z);
    // dark planks and tiles are dark by themselves, in the sun too
    float wood = smoothstep(0.30, 0.5, kind.y) * (1.0 - kind.x) * smoothstep(0.5, 0.2, lab.x);
    sun = max(sun, wood * 0.8);
    float3 facing = float3(0.0, 0.0, -1.0), world = float3(0.0, 0.0, 0.0);
    float flatHere = 0.0, toSky = 0.0;

    // the outlines by the depth: the near side of a jump, and a wall's corners; in a crown or a bush, where the depth
    // jumps every way at once, only its own edge against what is far behind
    {
        int w = max(int(1.4 * twinX + 0.5), 1), r = max(int(7.0 * twinX + 0.5), 3);
        const int2 ways[4] = {int2(1, 0), int2(0, 1), int2(1, 1), int2(1, -1)};
        float jump = 0.0, bend = 0.0;
        float side[4], broad[4];  // the nearness right, down, left, up; the same farther off
        [unroll] for (int e = 0; e < 4; ++e) {
            float a = animeNear(p + ways[e] * w), b = animeNear(p - ways[e] * w);
            if (e < 2) {
                side[e] = a;
                side[e + 2] = b;
            }
            jump = max(jump, 1.0 - min(a, b) / n0 - max(max(a, b) / n0 - 1.0, 0.0));
            bend = max(bend, (2.0 * n0 - a - b) / n0);
            float ra = animeNear(p + ways[e] * r), rb = animeNear(p - ways[e] * r);
            crowd += step(0.02, abs(ra + rb - 2.0 * n0) / n0);
            if (e < 2) {
                broad[e] = ra;
                broad[e + 2] = rb;
            }
        }
        crowd = smoothstep(1.5, 3.5, crowd);
        float edge = smoothstep(lerp(0.035, 0.14, crowd), lerp(0.09, 0.3, crowd), min(jump, bend));
        // how far the surface truly turns here: a low hill's facets seen along the ground bend the nearness as much as
        // a wall's corner does, yet turn a few degrees - no lines on them
        float2 q = i.pos.xy;
        float3 s1 = animeFacing(q, n0, (side[0] - n0) / float(w), (side[1] - n0) / float(w));
        float3 s2 = animeFacing(q, n0, (n0 - side[2]) / float(w), (n0 - side[3]) / float(w));
        float3 s3 = animeFacing(q, n0, (side[0] - n0) / float(w), (n0 - side[3]) / float(w));
        float3 s4 = animeFacing(q, n0, (n0 - side[2]) / float(w), (side[1] - n0) / float(w));
        float turned = 1.0 - min(dot(s1, s2), dot(s3, s4));
        edge *= max(smoothstep(0.06, 0.2, turned), smoothstep(0.15, 0.3, jump));
        edge *= lerp(1.0, 0.5, crowd);  // a crown's many leaves: softer, or it is all lines
        float corner = smoothstep(0.18, 0.4, turned) * step(0.0, bend) * (1.0 - crowd) * 0.6;
        // 3.0.29-beta.10: no line along a meadow's own crest - the green ground looking up on this side of the jump
        float3 low = -animeFacing(q, n0, (side[0] - side[2]) / float(2 * w), (side[1] - n0) / float(w));
        float up = dot(low, float3(r1, r4, r7));
        toSky = up;
        edge *= 1.0 - 0.9 * kind.x * (1.0 - crowd) * smoothstep(-0.45, -0.7, up) * step(0.5, sourceClamp.w);
        ink = max(edge, corner) * lerp(1.0, 0.35, smoothstep(500.0, 2200.0, 1.0 / n0));
        [branch] if (sourceClamp.w > 0.5) {
            // which way the surface looks, over a stretch of it (a nearness' slope points into it)
            float bent = max(abs(broad[0] + broad[2] - 2.0 * n0), abs(broad[1] + broad[3] - 2.0 * n0)) / n0;
            flatHere = smoothstep(0.03, 0.01, bent) * (1.0 - crowd);
            float3 f = -animeFacing(q, n0, (broad[0] - broad[2]) / float(2 * r), (broad[1] - broad[3]) / float(2 * r));
            facing = f.x * float3(r0, r1, r2) + f.y * float3(r3, r4, r5) + f.z * float3(r6, r7, r8);
            float3 v = float3((q.x / scale - cx) / f0, (q.y / scale - cy) / f1, 1.0) / n0;
            world = v.x * float3(r0, r1, r2) + v.y * float3(r3, r4, r5) + v.z * float3(r6, r7, r8) +
                    float3(r9, r10, r11);
            // the walls and roofs turned from the sun
            sun *= lerp(1.0, smoothstep(-0.08, 0.12, dot(facing, sourceClamp.xyz)), 0.75 * flatHere * twinY);
        }
        // the sun's rim: what is far behind it on the sun's side of the picture
        float2 toward = float2(dot(sourceClamp.xyz, float3(r0, r1, r2)), dot(sourceClamp.xyz, float3(r3, r4, r5)));
        toward = sourceClamp.w > 0.5 && length(toward) > 0.25 ? normalize(toward) : float2(-0.62, -0.78);
        toward.y = min(toward.y, -0.35);
        float behind = animeNear(p + int2(floor(toward * 5.5 * twinX + 0.5)));
        rim = smoothstep(0.25, 0.5, 1.0 - behind / n0) * lerp(0.30, 0.55, twinW) * twinY * lerp(0.4, 1.0, sun);
        rim *= smoothstep(-0.55, -0.35, facing.y);  // the ground's own crests have none: a line across a meadow
    }
    // 3.0.29-beta.65: the snow on the ground in a tone of its own was laid for this light: the hollows of its waves are
    // no shade, their crests need no holding back
    float snowLit = snowTone() != 0u && sourceClamp.w > 0.5
                        ? snowInSun(lab.x, kind.y) * smoothstep(-0.78, -0.90, min(facing.y, toSky)) : 0.0;
    sun = max(sun, snowLit);
    // 3.0.29-beta.18: under a rain's clouds (holeH how much) no sun - the light even, no rim
    sun = lerp(sun, 0.62, 0.75 * holeH);
    rim *= 1.0 - holeH;
    // 3.0.29-beta.11 (anime_leaves): hardly a line inside a crown; .12: nor round its small gaps, and under the snow
    float snowy = smoothstep(0.20, 0.10, kind.y) * smoothstep(0.4, 0.55, lab.x);
    ink *= 1.0 - 0.9 * holeY * twinY * saturate(crowd * 2.0) * max(smoothstep(0.1, 0.5, kind.x), snowy);
    float shade = (1.0 - sun) * (twinY > 0.5 ? 1.0 : 0.15) * (1.0 - 0.45 * wood);
    float3 shown = animeShown(lab, kind, found.z * kind.x, shade,
                              n0 > 0.0 && 1.0 / n0 < 6000.0 ? 0.08 * (1.0 - snowLit) : 0.0);
    float l2 = shown.x;
    float2 ab = shown.yz;
    // the wind over the grass: light waves going across the meadow
    [branch] if (twinY > 0.5 && sourceClamp.w > 0.5 && kind.x > 0.05) {
        float waves = sin(world.x * 0.075 + world.z * 0.045 + valueNoise(world.xz * 0.02) * 7.0 - holeX * 1.1);
        float band = smoothstep(0.62, 0.95, waves * 0.5 + 0.5) *
                     smoothstep(0.42, 0.62, valueNoise(world.xz * 0.013 - holeX * 0.05));
        band *= kind.x * smoothstep(0.55, 0.8, -facing.y) * lerp(0.35, 1.0, flatHere);
        l2 = saturate(l2 + band * 0.10 * (1.0 - 0.5 * shade));
        ab += float2(-4.0, 11.0) * band;
    }
    c = animeRgb(float3(l2, ab));
    // 3.0.29-beta.40 (Geffen's inn): a lit window's glass (fogColor.w how far, as night_ps) takes no wall's shade -
    // it came out a pale pink, and the night then darkened it as a wall
    if (fogColor.w > 0.0) c = lerp(c, was, litGlass(was) * fogColor.w);
    c *= lerp(float3(1.0, 1.0, 1.0), float3(0.34, 0.28, 0.42), saturate(ink * sharpen));
    c += float3(0.80, 0.66, 0.42) * rim;
    // clean blue air far off in the 3D view
    c = lerp(c, float3(0.68, 0.86, 0.97), 0.28 * twinW * twinY * smoothstep(700.0, 2600.0, 1.0 / n0));
    return float4(saturate(c), 1.0);
}

// 0.21, the picture's colours (grade): from its copy (t2) into the picture, before the interface. sharpen the
// saturation (0-2), footprint the contrast and twin.x the brightness (0.5-1.5), twin.y the warmth (-1 colder to 1
// warmer), twin.z the vignette (0-1); uiPixels.xy the world's size.
// 3.0.5-beta.4: the colours of a pixel at `pos` of a picture `size` big (grade_ps, world_grade_ps)
float3 gradeColour(float3 c, float2 pos, float2 size, float saturation, float contrast, float brightness,
                   float warmth, float vignette) {
    c = pow(max(c, 0.0), 1.0 / brightness);  // brighter middle tones, the white stays white
    float k = contrast;
    // 3.0.29-beta.19 (the survey 30.12, 10: pay_fild08 under its trees): the dark parts darkened by a third of it
    float dark = lerp(0.35, 1.0, smoothstep(0.05, 0.45, dot(c, float3(0.2126, 0.7152, 0.0722))));
    c = k >= 1.0 ? lerp(c, c * c * (3.0 - 2.0 * c), saturate((k - 1.0) * 2.0) * dark)  // an S curve: nothing clips
                 : lerp(float3(0.5, 0.5, 0.5), c, k);
    float l = dot(c, float3(0.2126, 0.7152, 0.0722));
    c = lerp(float3(l, l, l), c, saturation);
    c *= float3(1.0 + 0.1 * warmth, 1.0 + 0.02 * warmth, 1.0 - 0.1 * warmth);
    float2 q = (pos / size - 0.5) * float2(size.x / size.y, 1.0);
    c *= 1.0 - vignette * smoothstep(0.35, 1.0, length(q) * 1.15) * 0.8;
    return saturate(c);
}

float4 grade_ps(PresentOut i) : SV_Target {
    float3 c = sceneColor.Load(int3(int2(i.pos.xy), 0)).rgb;
    return float4(gradeColour(c, i.pos.xy, uiPixels.xy, sharpen, footprint, twinX, twinY, twinW), 1.0);
}

// 3.0.5-beta.4 (R-DEYFZY, a Radeon 610M: the world at 75 % made larger 6-7 ms, its colours another 0.9): Direct3D 11's
// smaller world made larger by one tap and coloured on the way - the colours' copy and pass spared. r0-r4 the
// colours' saturation, contrast, brightness, warmth and vignette, r5 and r6 the picture's size.
float4 world_grade_ps(PresentOut i) : SV_Target {
    float2 dx = ddx(i.uv);
    float2 dy = ddy(i.uv);
    float3 c = tex0.SampleGrad(samp0, clamp(i.uv, sourceClamp.xy, sourceClamp.zw), dx, dy).rgb;
    return float4(gradeColour(c, i.pos.xy, float2(r5, r6), r0, r1, r2, r3, r4), 1.0);
}

// 2.7.20, the moon's beams (the user: «хочется чтобы было видно сам луч света луны на карте»): broad slanting bands
// of moonlight on the ground as through gaps in the clouds - kept to the map (g its world x and z, ten units a cell),
// drifting slowly (t seconds); 1 in a beam's middle, 0 between the beams
float moonBeam(float2 g, float t) {
    float u = dot(g, float2(0.7071, 0.7071)) / 150.0 + t * 0.012;  // across the beams: one every 15 cells
    float v = dot(g, float2(-0.7071, 0.7071)) / 420.0 - t * 0.004;  // along them
    float band = smoothstep(-0.1, 0.6, sin(6.2832 * (u + 0.15 * sin(6.2832 * v))));  // a little bent
    float gap = smoothstep(-0.8, 0.2, sin(6.2832 * (1.7 * v + 0.37 * u) + 1.3));  // clouds close one here and there
    return band * gap;
}

// 3.0.27-beta.52 (the 3D view by night: moonBeam's rows a lattice of light tiles on the
// land and the sea to the horizon): in the 3D view the moonlight through the clouds in patches no two alike, drawn out
// the same slanting way
float moonGlade(float2 g, float t) {
    float2 p = float2(dot(g, float2(0.7071, 0.7071)) / 105.0 + t * 0.017,
                      dot(g, float2(-0.7071, 0.7071)) / 300.0 - t * 0.0056);
    return smoothstep(0.49, 0.75, 0.65 * valueNoise(p) + 0.35 * valueNoise(p * 2.03 + float2(1.7, -0.9)));
}

// 3.0.27-beta.52 (TestHD 22.12, alb2trea by night: the sea by the horizon bluer than the sea before it): whether the
// way `dir` from the eye (the world's, down +y; of any length) meets the sea drawn past the land (core
// outskirts::seaFrame) - at `level`, out to `reach` from the map's middle, bent past `start` by k (core
// own_ground::Bend)
// - before the sea's own horizon, past which the bend hides it. Its bed's horizon lies under its own: the sea between
// the two has nothing drawn under it, as the sky
bool meetsSea(float3 dir, float level, float2 reach, float start, float k) {
    float over = level - r10;
    if (over <= 0.0 || dir.y <= 0.0) return false;
    float run = max(length(dir.xz), 1e-5 * dir.y);
    float2 side = float2(dir.x > 0.0 ? 1.0 : -1.0, dir.z > 0.0 ? 1.0 : -1.0);
    float2 to = (side * reach - float2(r9, r11)) / (side * max(abs(dir.xz / run), 1e-5));  // the frame's end
    float end = min(to.x, to.y);
    if (k > 0.0) end = min(end, sqrt(start * start + over / k));
    if (end <= 0.0) return false;
    float past = max(end - start, 0.0);
    return dir.y / run * end > over + k * past * past;
}

// 3.0.27-beta.52: how much of the 3D view's moonlight in patches stays `away` from the eye: whole to 600, none past
// 2000
float moonGladeShare(float away) { return 1.0 - smoothstep(600.0, 2000.0, away); }

// 0.63, night: the world from its copy (t2) darker and colder - the bright stays (a fire, a lamp, a spark), and the
// torches' light (after this) shines out of it. sharpen how much (0-1). 0.74: first the time of day's light (twinX,
// twinY, twinW: its tint, 1 none); 0.79: and the region's look - its tint in that too, its saturation 1 + sourceRect.w.
float4 night_ps(PresentOut i) : SV_Target {
    // 3.0.20-beta.48: the 3D view's sky laid before the night (fogColor.x 1) has its own night - left as it is.
    // 3.0.27-beta.52: not the sea past the last of its bed (fogColor.z 1: a sea drawn past the land - holeX, holeUy
    // and holeUz its level, holeY and holeH how far out, holeZ and holeG the far bend's start and k): the night over
    // it as over the rest
    [branch] if (fogColor.x > 0.5) {
        bool bare = sceneDepth.Load(int3(int2(i.pos.xy), 0)) >= 0.99999;
        [branch] if (bare && fogColor.z > 0.5) {
            float3 v = viewFromZ(int2(i.pos.xy), 1.0);
            float3 dir = v.x * float3(r0, r1, r2) + v.y * float3(r3, r4, r5) + v.z * float3(r6, r7, r8);
            float level = seaLevelAt(i.pos.x, float3(holeX, holeUy, holeUz));  // 3.0.27-beta.58: its own there
            bare = !meetsSea(dir, level, float2(holeY, holeH), holeZ, holeG);
        }
        if (bare) return float4(sceneColor.Load(int3(int2(i.pos.xy), 0)).rgb, 1.0);
    }
    // 2.7.20: the moon's beams where the map is drawn (sourceRect.y their strength, 0-1; sourceRect.z the time; the
    // depth t3, the view's place in the world r0-r11): 1.56 times the moonlight in them, 0.86 between - the map as
    // bright as before on the whole (a fifth of it in the beams)
    float beam = 0.0, lift = 1.0;
    if (sourceRect.y > 0.0) {
        float raw = sceneDepth.Load(int3(int2(i.pos.xy), 0));
        if (raw < 0.99999) {
            // 3.0.27-beta.52: in the 3D view moonGlade, none far off, the far land where it lies (viewDepth had all of
            // it past 1500 on one wall: upright stripes along the horizon)
            bool wide = fogColor.x > 0.5;
            float3 v = viewFromZ(int2(i.pos.xy), wide ? bedDepth(raw) : viewDepth(raw));
            float3 w =
                v.x * float3(r0, r1, r2) + v.y * float3(r3, r4, r5) + v.z * float3(r6, r7, r8) + float3(r9, r10, r11);
            float share = sourceRect.y * (wide ? moonGladeShare(length(v)) : 1.0);
            [branch] if (share > 0.0)
                beam = share * (wide ? moonGlade(w.xz, sourceRect.z) : moonBeam(w.xz, sourceRect.z));
            lift = 1.0 + 0.7 * beam - 0.14 * share;
        }
    }
    float3 day = sceneColor.Load(int3(int2(i.pos.xy), 0)).rgb;
    float3 c = nightOf(day, float3(twinX, twinY, twinW), sourceRect.w, sourceClamp.xyz, fogColor.y, sourceRect.x,
                       footprint, twinH, beam, lift, sharpen);
    // 3.0.29-beta.37: a marked town's windows (fogColor.w how far they are lit) stay as bright as they are
    if (fogColor.w > 0.0) c = lerp(c, day, litGlass(day) * fogColor.w);
    return float4(c, 1.0);
}

// 0.78, bloom (ao.cpp applyBloom): the picture's bright parts at a quarter of its size - over footprint, the brighter
// the more - blurred by dof_blur_ps, then added onto it (bloom_apply_ps: sharpen how much). 2.6.11: the filmic curve
// over all (the highlights rolled off, an S-curve) gone at the player's word.
// 3.0.6-beta.5 (R-N7WZE8, cmd_fild02's beach in the afternoon, the user: «от сяйва больше всего пересвет»): a place
// glows only past what is round it - pale sand at 0.90-0.95 was over 0.88 everywhere, and the whole beach glowed
// white. The brightness round it from sixteen taps on two rings (3 % and 7 % of the picture's height off); it glows
// past the larger of footprint and that + 0.05: a fire or a lamp over darker ground as before, an even bright place
// (sand, snow, a white wall in the sun) not at all
static const float2 kBloomRing[8] = {float2(1.0, 0.0),   float2(0.7071, 0.7071),   float2(0.0, 1.0),
                                     float2(-0.7071, 0.7071), float2(-1.0, 0.0),    float2(-0.7071, -0.7071),
                                     float2(0.0, -1.0),  float2(0.7071, -0.7071)};
static const float2 kBloomRingTurned[8] = {float2(0.9239, 0.3827),   float2(0.3827, 0.9239),  float2(-0.3827, 0.9239),
                                           float2(-0.9239, 0.3827),  float2(-0.9239, -0.3827), float2(-0.3827, -0.9239),
                                           float2(0.3827, -0.9239),  float2(0.9239, -0.3827)};

float bloomAround(float2 c, float2 t) {
    float near = 0.03 * uiPixels.y, far = 0.07 * uiPixels.y, sum = 0.0;
    [unroll] for (int k = 0; k < 8; ++k) {
        float3 a = sceneColor.SampleLevel(samp0, (c + kBloomRing[k] * near) * t, 0).rgb;
        float3 b = sceneColor.SampleLevel(samp0, (c + kBloomRingTurned[k] * far) * t, 0).rgb;
        sum += max(a.r, max(a.g, a.b)) + max(b.r, max(b.g, b.b));
    }
    return sum / 16.0;
}

float4 bloom_down_ps(PresentOut i) : SV_Target {
    float2 c = i.pos.xy * 4.0;
    float2 t = 1.0 / uiPixels.xy;
    float3 s = sceneColor.SampleLevel(samp0, (c + float2(-1.0, -1.0)) * t, 0).rgb +
               sceneColor.SampleLevel(samp0, (c + float2(1.0, -1.0)) * t, 0).rgb +
               sceneColor.SampleLevel(samp0, (c + float2(-1.0, 1.0)) * t, 0).rgb +
               sceneColor.SampleLevel(samp0, (c + float2(1.0, 1.0)) * t, 0).rgb;
    s *= 0.25;
    float l = max(s.r, max(s.g, s.b));
    float over = max(l - max(footprint, bloomAround(c, t) + 0.05), 0.0) / max(1.0 - footprint, 1e-3);
    return float4(s * (over * over / max(l, 1e-3)), 1.0);
}

float4 bloom_apply_ps(PresentOut i) : SV_Target {
    int2 p = int2(i.pos.xy);
    float3 c = sceneColor.Load(int3(p, 0)).rgb;
    float3 glow = tex0.SampleLevel(samp0, i.pos.xy * 0.25 / uiPixels.zw, 0).rgb;
    c += glow * sharpen;
    // 0.83: the world coming in from black after a new map (twinH, 0-1); 2.6.11: the film grain gone
    return float4(saturate(c) * twinH, 1.0);
}

float4 dof_blur_ps(PresentOut i) : SV_Target {  // nine taps along one direction
    int2 p = int2(i.pos.xy);
    int2 dir = int2(sourceRect.xy);
    int2 last = int2(uiPixels.zw) - 1;
    float3 sum = float3(0.0, 0.0, 0.0);
    float weights = 0.0;
    [unroll] for (int k = -4; k <= 4; ++k) {
        float w = exp(-float(k * k) / 12.5);
        sum += tex0.Load(int3(clamp(p + dir * k, int2(0, 0), last), 0)).rgb * w;
        weights += w;
    }
    return float4(sum / weights, 1.0);
}

// 0.75, TAA (device.cpp applyTaa) for any graphics card: the world (t0, drawn with a sub-pixel jitter at the
// picture's size) blended into the last frame's result (t2) fetched where each pixel was (t1, the motion), that
// history first held within the colours around the pixel (a box of their mean and spread in YCoCg) so that what moved
// or appeared leaves no trail. twinX 1: no history (a jump, a new size); twinY 1: t3 holds the characters' and the
// effects' mask - they move on their own, so less of their history is taken. uiPixels.xy the size.
float3 toYCoCg(float3 c) {
    return float3(dot(c, float3(0.25, 0.5, 0.25)), dot(c, float3(0.5, 0.0, -0.5)), dot(c, float3(-0.25, 0.5, -0.25)));
}
float3 fromYCoCg(float3 c) { return float3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }

float4 taa_ps(PresentOut i) : SV_Target {
    int2 p = int2(i.pos.xy);
    int2 last = int2(uiPixels.xy) - 1;
    float3 now = tex0.Load(int3(p, 0)).rgb;
    float3 mean = float3(0.0, 0.0, 0.0), square = float3(0.0, 0.0, 0.0);
    [unroll] for (int y = -1; y <= 1; ++y)
        [unroll] for (int x = -1; x <= 1; ++x) {
            float3 s = toYCoCg(tex0.Load(int3(clamp(p + int2(x, y), int2(0, 0), last), 0)).rgb);
            mean += s;
            square += s * s;
        }
    mean /= 9.0;
    float3 spread = sqrt(max(square / 9.0 - mean * mean, 0.0));
    float2 was = float2(p) + 0.5 + tex1.Load(int3(p, 0)).rg;
    bool outside = any(was < 0.0) || any(was > uiPixels.xy);
    float3 history = sceneColor.SampleLevel(samp0, was / uiPixels.xy, 0).rgb;
    history = fromYCoCg(clamp(toYCoCg(history), mean - 1.25 * spread, mean + 1.25 * spread));
    float w = twinX > 0.5 || outside ? 1.0 : 0.1;
    if (twinY > 0.5) w = max(w, lerp(0.1, 0.35, sceneDepth.Load(int3(p, 0))));
    return float4(lerp(history, now, w), 1.0);
}

// 0.22.3: the world's alpha - the coverage of its characters and effects - as DLSS's mask.
// 3.0.24-beta.113 (the owner on the 3D grass's cards: «мигает когда иду», «когда камеру двигаю тоже мигает»; turning
// in place it held still): three times the coverage - a pixel a third covered or more takes no history. The cards'
// thin blades cover a pixel in part (their edges, their mips far off), so DLSS took part of its history there by the
// ground's motion under them, and the clumps standing over it move otherwise as the eye goes: smeared and blinking.
// Where the ground shows between the blades its history stays (rightly); the characters' soft edges take none either
float mask_ps(PresentOut i) : SV_Target { return saturate(tex0.Load(int3(int2(i.pos.xy), 0)).a * 3.0); }

float4 water_ps(WaterIn i) : SV_Target { return water(i); }

GlowOut water_glow_ps(WaterIn i) {
    GlowOut o;
    o.c = water(i);
    o.g = float4(0.0, 0.0, 0.0, o.c.a);  // the water covers the light under it
    return o;
}

// 2.7.31 (the tester in Prontera's sewers: «стены от огня очень гладкие»): a surface under a fire's light - its
// brightness lifted on a curve that keeps every step of it (the darks the most, four times at the bottom, never past
// white) and its own colour a third under the light's. 0.23.3's lift - the darks 3.4 times, the mid-tones up to 0.9 -
// pressed the stones' faces into one even orange (a lighter stone came out darker than a duller one: 0.5 -> 0.86, 0.7
// -> 0.7), and the light's colour took the surface's whole.
// 2.7.47 (R-PH6H7S, the Wizard by a Fire Wall at deep night: «скин персонажа просто поменял цвет»; the user: «хотелось
// бы, чтобы когда появляется свет, то цвета у персонажа становились нормальные»): in its own colours - the picture's
// before the night (day; fogColor.rgb the time of day's and the region's tint night_ps gave it, fogColor.a the
// region's saturation, sourceClamp.x the lightning) warmed by half the light's colour. 2.7.31 took a third of the hue
// from the night's grey-blue and the rest from the light: a dark robe came out pale pink, the grass by a fire brown.
// Under the open sky at night (twinH) no brighter than by day, a tenth over at most: the darks lifted fourfold out of
// the night flattened a figure.
float3 litSurface(float3 day, float lum, float3 colour) {
    const float3 luma = float3(0.2126, 0.7152, 0.0722);
    float3 base = day * fogColor.rgb;
    float g = dot(base, luma);
    base = max(lerp(float3(g, g, g), base, 1.0 + fogColor.a), 0.0);
    base += (base * 1.3 + float3(0.10, 0.11, 0.15)) * sourceClamp.x;
    float b = dot(base, luma);
    float target = lum * 4.0 / (1.0 + lum * 3.0);
    target = lerp(target, min(target, b * 1.1), twinH);
    float3 hue = base / max(b, 1e-3) * lerp(float3(1.0, 1.0, 1.0), colour / max(dot(colour, luma), 0.05), 0.5);
    return hue * (target / max(dot(hue, luma), 1e-3));
}

// 3.0.16-beta.16 (the owner: «тени от факелов и ламп»): how much of a light with a shadow (slot: its row of faces in
// the atlas, t5 - torch_shadows.cpp) reaches the view's p, its surface's n towards the camera; L its place, reach its
// reach. The way from the light into the world (r0-r8 the view's axes there), the face it goes through - the axis it
// goes most along, its x and y the next two axes round (core/point_shadows.hpp faceOf) - and nine texels about it
// against the way's length of the reach, a little further from the further pixels (softer).
// 3.0.16-beta.30 ([effects] torch_leaf_light, leaves > 0.5): the leaves' depths in the rows kMostLights (8) further
// down - where only they stand in the light's way a part of it comes through, green (per colour: a float3).
float3 torchShadow(float3 p, float3 n, float3 L, float reach, float slot, float leaves) {
    float3 dv = p + n * 0.6 - L;
    float3 d = dv.x * float3(r0, r1, r2) + dv.y * float3(r3, r4, r5) + dv.z * float3(r6, r7, r8);
    float len = length(d);
    float dist = len / reach;
    if (dist >= 1.0 || len < 8.0) return float3(1.0, 1.0, 1.0);  // point_shadows::kNearIgnore
    float3 ad = abs(d);
    int a = 0;
    if (ad.y > ad.x && ad.y >= ad.z) a = 1;
    else if (ad.z > ad.x && ad.z > ad.y) a = 2;
    float along = a == 0 ? d.x : (a == 1 ? d.y : d.z);
    float m = abs(along);
    float u = (a == 0 ? d.y : (a == 1 ? d.z : d.x)) / m;
    float v = (a == 0 ? d.z : (a == 1 ? d.x : d.y)) / m;
    float face = float(a * 2 + (along >= 0.0 ? 0 : 1));
    const float F = 256.0;  // point_shadows::kFaceTexels
    float2 t = float2((u * 0.5 + 0.5) * F, (0.5 - v * 0.5) * F);
    float2 base = float2(face * F, slot * F);
    // a light inside a model or a wall (a lamp of the map's file can be): its faces' middles all near - no shadow,
    // its light as before
    float openFaces = 0.0;
    [unroll] for (int k = 0; k < 6; ++k)
        openFaces += mirrorTex.Load(int3(int(float(k) * F + F * 0.5), int(slot * F + F * 0.5), 0)).r > 0.15 ? 1.0 : 0.0;
    if (openFaces < 2.0) return float3(1.0, 1.0, 1.0);
    float bias = 0.012 + 0.02 * dist;
    float spread = 1.0 + 1.5 * dist;
    float lit = 0.0, leafLit = 0.0;
    float2 leafBase = base + float2(0.0, 8.0 * F);  // point_shadows::kMostLights rows down
    [unroll] for (int y = -1; y <= 1; ++y) {
        [unroll] for (int x = -1; x <= 1; ++x) {
            float2 q = clamp(t + float2(float(x), float(y)) * spread, float2(0.5, 0.5), float2(F - 0.5, F - 0.5));
            float stored = mirrorTex.Load(int3(int2(base + q), 0)).r;
            lit += dist - bias <= stored ? 1.0 : 0.0;
            if (leaves > 0.5) leafLit += dist - bias <= mirrorTex.Load(int3(int2(leafBase + q), 0)).r ? 1.0 : 0.0;
        }
    }
    // through the leaves: about half the light, its red and blue held back more than its green
    float3 through = leaves > 0.5 ? lerp(float3(0.38, 0.55, 0.3), float3(1.0, 1.0, 1.0), leafLit / 9.0)
                                  : float3(1.0, 1.0, 1.0);
    return lit / 9.0 * through;
}

// 0.23, the torches (torches.cpp). Their light, from the picture's copy (t2) and its depth (t3) into the picture -
// the pixels it reaches only: t1 holds two texels a light (0.25: the torches' and the lamps'), its place in the view
// (xyz) and (0.39.2) reach (w, world units), then its colour and strength (w: with its flicker and the game's
// fade); footprint is how many, uiPixels.xy the world's size. 0.23.3: bounded ("everything white" around torches
// on bright ground, two side by side) - the light takes a surface over towards a coloured, brighter version of
// itself, never past white, the more the darker the surface; several lights saturate instead of adding up; what the
// sun lights already a light hardly changes. Under it the map's tint (the caves' purple) gives way to the light's
// colour.
float4 torch_light_ps(PresentOut i) : SV_Target {
    int2 wp = int2(i.pos.xy);
    if (sceneDepth.Load(int3(wp, 0)) >= 0.99999) discard;  // nothing drawn there
    float3 p = viewAt(wp);
    int2 last = int2(uiPixels.xy) - 1;
    float3 l = viewAt(max(wp - int2(1, 0), int2(0, 0))), r = viewAt(min(wp + int2(1, 0), last));
    float3 u = viewAt(max(wp - int2(0, 1), int2(0, 0))), d = viewAt(min(wp + int2(0, 1), last));
    float3 dx = abs(r.z - p.z) < abs(p.z - l.z) ? r - p : p - l;
    float3 dy = abs(d.z - p.z) < abs(p.z - u.z) ? d - p : p - u;
    float3 n = normalize(cross(dy, dx));
    if (dot(n, p) > 0.0) n = -n;  // towards the camera
    // 0.79, round characters (0.84: their own switch, sourceRect.x): something narrow in front of what is behind it - a
    // character, a monster, a post - is lit as if round across: its normal turns towards the nearer of its edges.
    if (sourceRect.x > 0.5) {
        float stepPx = max(1.0, scale * 1.5);
        float dl = 0.0, dr = 0.0;
        [loop] for (int k = 1; k <= 16 && (dl == 0.0 || dr == 0.0); ++k) {
            int2 o = int2(int(round(float(k) * stepPx)), 0);
            if (dl == 0.0 && viewDepth(sceneDepth.Load(int3(max(wp - o, int2(0, 0)), 0))) - p.z > 4.0) dl = float(k);
            if (dr == 0.0 && viewDepth(sceneDepth.Load(int3(min(wp + o, last), 0))) - p.z > 4.0) dr = float(k);
        }
        if (dl > 0.0 && dr > 0.0) {
            float across = (dl - dr) / (dl + dr);  // -1 at the left edge, 1 at the right
            n = normalize(n + float3(across * 1.3, 0.0, 0.0) * length(n));
        }
    }
    float light = 0.0;
    float3 colour = float3(0.0, 0.0, 0.0);
    int count = int(footprint);
    [loop] for (int k = 0; k < count; ++k) {
        float4 t = tex1.Load(int3(2 * k, 0, 0));  // 0.39.2: its place and reach; its colour and strength only if it
        float3 v = t.xyz - p;                      // reaches here
        float d2 = dot(v, v), reach2 = t.w * t.w;
        if (d2 >= reach2) continue;
        float4 c = tex1.Load(int3(2 * k + 1, 0, 0));
        float strength = abs(c.w), f = 1.0 - d2 / reach2;  // 2.7.24: negative a ground light's (below)
        float facing = saturate(dot(n, v * rsqrt(max(d2, 1e-4))) * 0.7 + 0.3);  // wrapped: soft on what turns away
        float a = strength * f * f / (1.0 + d2 / (0.2 * reach2)) * facing;  // brighter near the source
        // 0.68, rim light (sharpen: its strength): the flat characters and the models' outlines lit more on the side
        // that faces the light - where the depth a few pixels towards the light on the screen is far behind.
        if (sharpen > 0.0) {
            float2 sd = float2(f0 * (v.x * p.z - p.x * v.z), f1 * (v.y * p.z - p.y * v.z));
            float sl = length(sd);
            if (sl > 1e-4) {
                int2 q = clamp(wp + int2(round(sd / sl * 3.0 * scale)), int2(0, 0), last);
                float gap = viewDepth(sceneDepth.Load(int3(q, 0))) - p.z;
                a += strength * f * smoothstep(3.0, 12.0, gap) * sharpen;
            }
        }
        // 2.7.24: a ground light (an orb of light's, its strength negative) lights what lies near the ground alone -
        // the ground effect_light::kGroundLight (20) under it, the world's up -(r1, r4, r7): not the orb's own sprites
        // in the air, whose depth the game writes over their whole soft discs
        if (c.w < 0.0) a *= 1.0 - smoothstep(3.0, 7.0, dot(p - t.xyz, -float3(r1, r4, r7)) + 20.0);
        // 3.0.16-beta.35 (Direct3D 11's torches11.cpp, as torch_accum_ps): its shadow - t1's second row its slot (0
        // none), darkness and the leaves' (torchShadow, the atlas t5)
        float4 sh = tex1.Load(int3(2 * k, 1, 0));
        float3 reached = float3(1.0, 1.0, 1.0);  // not «shade»: shade() is a function's name
        if (sh.x > 0.5) reached = 1.0 - sh.y * (1.0 - torchShadow(p, n, t.xyz, t.w, sh.x - 1.0, sh.z));
        light += a * dot(reached, float3(0.3333, 0.3333, 0.3334));
        colour += a * c.rgb * reached;
    }
    float3 sc = sceneColor.Load(int3(wp, 0)).rgb;
    const float3 luma = float3(0.2126, 0.7152, 0.0722);
    float lum = dot(sc, luma);
    // 2.7.47: at night under the open sky (twinH) a light surface too - the night's grey-blue gone from it
    float w = (1.0 - exp(-2.4 * light)) * (1.0 - 0.6 * smoothstep(0.3, 0.8, lum) * (1.0 - twinH));
    if (w < 0.004) discard;
    colour /= max(light, 1e-4);
    float3 warm = litSurface(tex0.Load(int3(wp, 0)).rgb, lum, colour);  // 2.7.47: t0 the picture before the night
    // 2.5.17: a triangular noise of a step either way against the rings an 8-bit picture shows in a wide soft light
    // (a skill's fire round a character, R-HNEYBN)
    float3 lit = lerp(sc, saturate(warm), w * 0.9);
    return float4(lit + (hash12(i.pos.xy) + hash12(i.pos.xy + 17.3) - 1.0) / 255.0, 1.0);
}

// 2.5: the same light in two passes instead of one over every pixel of the lights' union: each light's own quad on
// the screen (torch_light_vs, from its texels) adds what it gives each pixel into a buffer of light (torch_accum_ps:
// rgb its colour times the amount, a the amount), then one pass turns the sums into the picture (torch_apply_ps) -
// the arithmetic of torch_light_ps, but a pixel's work is its own lights', not all of them, and a pixel no light
// reaches costs nothing (a tower's sixty torches cost 3-7 ms at 1080p). uiPixels.xy the buffer's size, the world's.
struct TorchIn {
    float4 pos : SV_Position;
    nointerpolation uint light : TEXCOORD1;
};

// the cube about a light (its place in the view and its reach) on the screen: its left, top, right and foot in the
// buffer's pixels. 3.0.29-beta.64: each by the cube's near face or by its far one, whichever lies farther out - a cube
// wholly to one side of the view's middle has its inner edge where its far face ends; taken by the near one the light
// of a torch beside the picture ended in a straight line
float4 lightOnScreen(float4 light) {
    float2 from = light.xy - light.w, to = light.xy + light.w;
    float nearer = light.z - light.w, farther = light.z + light.w;
    from = min(from / nearer, from / farther);
    to = max(to / nearer, to / farther);
    return float4(from.x * f0 + cx, from.y * f1 + cy, to.x * f0 + cx, to.y * f1 + cy) * scale +
           float4(jitterX, jitterY, jitterX, jitterY);
}

TorchIn torch_light_vs(uint id : SV_VertexID, uint inst : SV_InstanceID) {
    float4 t = tex1.Load(int3(2 * int(inst), 0, 0));  // its place in the view and its reach
    float2 lo = float2(0.0, 0.0), hi = uiPixels.xy;    // the whole buffer: the camera within its reach
    if (t.z - t.w > nearZ) {
        float4 box = lightOnScreen(t);
        lo = clamp(box.xy - 1.0, float2(0.0, 0.0), uiPixels.xy);
        hi = clamp(box.zw + 1.0, float2(0.0, 0.0), uiPixels.xy);
    }
    uint corner = id == 3 ? 2 : id == 4 ? 1 : id == 5 ? 3 : id;  // two triangles: 0 1 2, 2 1 3
    float2 p = float2((corner & 1) != 0 ? hi.x : lo.x, (corner & 2) != 0 ? hi.y : lo.y);
    TorchIn o;
    o.pos = float4(p.x / uiPixels.x * 2.0 - 1.0, 1.0 - p.y / uiPixels.y * 2.0, 0.0, 1.0);
    o.light = inst;
    return o;
}

float4 torch_accum_ps(TorchIn i) : SV_Target {
    int2 wp = int2(i.pos.xy);
    if (sceneDepth.Load(int3(wp, 0)) >= 0.99999) discard;  // nothing drawn there
    float3 p = viewAt(wp);
    float4 t = tex1.Load(int3(2 * int(i.light), 0, 0));
    float3 v = t.xyz - p;
    float d2 = dot(v, v), reach2 = t.w * t.w;
    if (d2 >= reach2) discard;
    float4 c = tex1.Load(int3(2 * int(i.light) + 1, 0, 0));  // its colour and strength (2.7.24: < 0 a ground light's)
    float strength = abs(c.w);
    int2 last = int2(uiPixels.xy) - 1;
    float3 l = viewAt(max(wp - int2(1, 0), int2(0, 0))), r = viewAt(min(wp + int2(1, 0), last));
    float3 u = viewAt(max(wp - int2(0, 1), int2(0, 0))), d = viewAt(min(wp + int2(0, 1), last));
    float3 dx = abs(r.z - p.z) < abs(p.z - l.z) ? r - p : p - l;
    float3 dy = abs(d.z - p.z) < abs(p.z - u.z) ? d - p : p - u;
    float3 n = normalize(cross(dy, dx));
    if (dot(n, p) > 0.0) n = -n;  // towards the camera
    if (sourceRect.x > 0.5) {  // 0.79, round characters (torch_light_ps)
        float stepPx = max(1.0, scale * 1.5);
        float dl = 0.0, dr = 0.0;
        [loop] for (int k = 1; k <= 16 && (dl == 0.0 || dr == 0.0); ++k) {
            int2 o = int2(int(round(float(k) * stepPx)), 0);
            if (dl == 0.0 && viewDepth(sceneDepth.Load(int3(max(wp - o, int2(0, 0)), 0))) - p.z > 4.0) dl = float(k);
            if (dr == 0.0 && viewDepth(sceneDepth.Load(int3(min(wp + o, last), 0))) - p.z > 4.0) dr = float(k);
        }
        if (dl > 0.0 && dr > 0.0) {
            float across = (dl - dr) / (dl + dr);
            n = normalize(n + float3(across * 1.3, 0.0, 0.0) * length(n));
        }
    }
    float f = 1.0 - d2 / reach2;
    float facing = saturate(dot(n, v * rsqrt(max(d2, 1e-4))) * 0.7 + 0.3);
    float a = strength * f * f / (1.0 + d2 / (0.2 * reach2)) * facing;
    if (sharpen > 0.0) {  // 0.68, rim light (torch_light_ps)
        float2 sd = float2(f0 * (v.x * p.z - p.x * v.z), f1 * (v.y * p.z - p.y * v.z));
        float sl = length(sd);
        if (sl > 1e-4) {
            int2 q = clamp(wp + int2(round(sd / sl * 3.0 * scale)), int2(0, 0), last);
            float gap = viewDepth(sceneDepth.Load(int3(q, 0))) - p.z;
            a += strength * f * smoothstep(3.0, 12.0, gap) * sharpen;
        }
    }
    if (c.w < 0.0) a *= 1.0 - smoothstep(3.0, 7.0, dot(p - t.xyz, -float3(r1, r4, r7)) + 20.0);  // 2.7.24: the ground's
    // 3.0.16-beta.16: its shadow's slot (0 none), darkness; .30 z: the leaves let a part through (green)
    float4 sh = tex1.Load(int3(2 * int(i.light), 1, 0));
    float3 lit3 = float3(1.0, 1.0, 1.0);  // 3.0.16-beta.34: not «pass» - a word FXC keeps (R-KHP3BE)
    if (sh.x > 0.5) lit3 = 1.0 - sh.y * (1.0 - torchShadow(p, n, t.xyz, t.w, sh.x - 1.0, sh.z));
    return float4(c.rgb * a * lit3, a * dot(lit3, float3(0.3333, 0.3333, 0.3334)));
}

// The buffer's sums (tex0) into the picture's copy (t2), as torch_light_ps ended; 2.7.47: tex1 the picture before the
// night, the lit surfaces' own colours.
float4 torch_apply_ps(PresentOut i) : SV_Target {
    int2 wp = int2(i.pos.xy);
    float4 sum = tex0.Load(int3(wp, 0));
    float light = sum.a;
    if (light <= 0.0) discard;
    float3 sc = sceneColor.Load(int3(wp, 0)).rgb;
    const float3 luma = float3(0.2126, 0.7152, 0.0722);
    float lum = dot(sc, luma);
    float w = (1.0 - exp(-2.4 * light)) * (1.0 - 0.6 * smoothstep(0.3, 0.8, lum) * (1.0 - twinH));  // 2.7.47
    if (w < 0.004) discard;
    float3 colour = sum.rgb / max(light, 1e-4);
    float3 warm = litSurface(tex1.Load(int3(wp, 0)).rgb, lum, colour);  // 2.7.47: t1 the picture before the night
    // 2.5.17: a triangular noise of a step either way against the rings an 8-bit picture shows in a wide soft light
    // (a skill's fire round a character, R-HNEYBN)
    float3 lit = lerp(sc, saturate(warm), w * 0.9);
    return float4(lit + (hash12(i.pos.xy) + hash12(i.pos.xy + 17.3) - 1.0) / 255.0, 1.0);
}

// 2.7.54, the map warps (effect 321, draw.cpp; core/portal.hpp partOf): the game's own draws of a warp shaded anew
// where it draws them. 2.7.56 (the tester on 2.7.55, the game's pictures averaged: «новый и старый порталы не
// отличаются совсем»; on 2.7.54's lilac walls: «аккуратнее ... более похожим на оригинал»): the game's ring_blue.tga
// (2.7.55's record of it) drawn anew at full resolution - its white band at the ground and its crown of light spikes
// rising up the wall and turning blue as they fade, every edge smooth (the game's: 64 texels round a whole ring, 16
// steps of alpha), the spikes breathing slowly; the floor's ramp (alpha_down.tga: alpha 0.93 x v) without its 16
// steps, a little less (80 %); the sparks stay the game's. uv0.y 1 on the ground, uv0.x round the ring in 21sts.
// sourceRect.w the part (1 a ring, 2 the floor); twinH the time; footprint the strength (1 = 100 %).
float warpHash(float i, float s) { return frac(sin(i * 12.9898 + s * 78.233) * 43758.5453); }

// n spikes round the ring (phi: turns), w0 wide at the root (of a spike's share of the turn), each hmin-hmax of the
// wall high; 1 in a spike at its root, fading to its tip
float warpSpikes(float phi, float y, float n, float w0, float hmin, float hmax, float seed, float aa) {
    float x = phi * n;
    float cell = floor(x);
    float id = cell - n * floor(cell / n);  // round the ring: the last and the first are one (no seam where it closes)
    float local = x - cell - 0.5 - (warpHash(id, seed) - 0.5) * 0.5;
    float h = lerp(hmin, hmax, warpHash(id, seed + 1.7));
    h *= 0.88 + 0.12 * sin(twinH * (1.1 + warpHash(id, seed + 3.1)) + 6.28 * warpHash(id, seed + 5.3));
    float along = saturate(1.0 - y / max(h, 1e-3));
    float soft = aa * n * 1.2 + 0.035;  // soft as light, a pixel at least
    return smoothstep(-soft, soft, w0 * along - abs(local)) * along;
}

float4 warpShade(PsIn i) {
    float v = saturate(i.uv0.y);
    float y = 1.0 - v;                            // 0 at the ground, 1 at the wall's top
    float phi = i.uv0.x * (21.0 / 20.0);          // turns round the ring: whole ones, no seam
    float dy = max(fwidth(y), 1e-4), dphi = fwidth(phi);  // the slopes first, outside any choice
    float fog = fogEnable != 0 ? i.specular.a : 1.0;
    float strength = max(footprint, 0.0);
    // a ring, added: its band and its spikes, white turning blue up the wall, the game's tint and fade
    float band = 1.0 - smoothstep(0.24 - dy, 0.24 + dy, y);
    float spikes = max(max(warpSpikes(phi, y, 13.0, 0.26, 0.45, 0.85, 1.0, dphi),
                           warpSpikes(phi, y, 31.0, 0.28, 0.28, 0.55, 7.0, dphi) * 0.8),
                       warpSpikes(phi, y, 67.0, 0.24, 0.20, 0.42, 13.0, dphi) * 0.6);
    float3 light = lerp(float3(1.0, 1.0, 1.0), float3(0.15, 0.55, 1.0), smoothstep(0.1, 0.6, y));
    float3 ring = i.diffuse.rgb * light * (max(band, spikes) * i.diffuse.a) * strength * fog;
    // the floor, laid over: the game's ramp, smooth
    float3 floorColour = fogEnable != 0 ? lerp(fogColor.rgb, i.diffuse.rgb, i.specular.a) : i.diffuse.rgb;
    float floorAlpha = saturate(v * 0.93 * i.diffuse.a * 0.8 * min(strength, 1.25));
    return sourceRect.w < 1.5 ? float4(ring, 1.0) : float4(floorColour, floorAlpha);
}

float4 portal_draw_ps(PsIn i) : SV_Target { return warpShade(i); }

GlowOut portal_draw_glow_ps(PsIn i) {  // the rings' light into the glow; the floor hides what it covers
    GlowOut o;
    o.c = warpShade(i);
    o.g = sourceRect.w > 1.5 ? float4(0.0, 0.0, 0.0, o.c.a) : o.c;
    return o;
}


// A flame at q (x across, its half width 1; y up from its base 0 to its tip 1), premultiplied, and a few sparks rising
// from it. hw and h are its half width and height in pixels (the sparks' size), seed its own pattern (0-1), flick its
// flicker (about 1). 2.6.16: "alive", the player's pick of four (R-N3ZZ3F: the fire "not very beautiful" - a smooth
// candle drop): a wide drop that keeps its width far up, its top torn by the noise rising through it into licking
// tongues and flamelets, coloured as heat glows - dark red, red, orange, yellow, near white at the heart (1.5c, 1.5c^3,
// c^6). Each torch its own ("several fires burn alike, repeating each other"): its seed sets its pace, height, lean
// and moment, and shifts the noise.
float3 torchFlame(float2 q, float t, float seed, float flick, float hw, float h) {
    float pace = 0.85 + 0.3 * frac(seed * 7.13);
    float tall = 0.92 + 0.16 * frac(seed * 3.71);
    float lean = (frac(seed * 5.37) - 0.5) * 0.12;
    float tt = t * pace + seed * 37.0;
    float y = q.y / ((0.95 + 0.45 * (flick - 1.0)) * tall);  // a brighter moment burns taller
    float sway = sin(tt * 2.1 + seed * 4.0) * 0.05 + sin(tt * 4.7 + seed * 1.3) * 0.025;
    float bend = (fbm4(float2(q.x * 0.8 + seed * 3.1, y * 1.1 - tt * 1.3)) - 0.47) * 0.6 * y;
    float x = q.x + (sway + lean) * y + bend;
    float wid = pow(saturate(1.0 - y * 0.72), 0.42) * smoothstep(-0.12, 0.2, y);
    float env = saturate(1.0 - abs(x) / max(wid, 1e-3));
    float n = fbm4(float2(x * 3.4 + seed * 5.0, y * 2.1 - tt * 3.1)) * 0.65 +
              fbm4(float2(x * 7.14 - seed, y * 4.4 - tt * 4.8)) * 0.35;
    float fire = env * 1.75 - n * (0.45 + 2.0 * y) + 0.1;
    float c1 = saturate(fire) * (1.0 - 0.32 * saturate(y)) * smoothstep(-0.06, 0.05, q.y);
    float3 o = float3(1.5 * c1, 1.5 * c1 * c1 * c1, pow(c1, 6.0)) * (1.0 + 0.5 * (flick - 1.0));
    t *= 0.75;  // the sparks' clock, as it was
    float size = max(h / 160.0, 0.35);
    [unroll] for (int k = 0; k < 4; ++k) {  // sparks: each rises, drifts and dies out, then starts again elsewhere
        float phase = t * (0.45 + 0.11 * float(k)) + seed * 3.7 + float(k) * 0.29;
        float life = frac(phase);
        float sx = (hash12(float2(seed * 13.0 + float(k), floor(phase))) - 0.5) * 0.9 +
                   sin(life * 9.0 + float(k)) * 0.12;
        float2 d = (q - float2(sx, 0.55 + life * 1.1)) * float2(hw, h);
        float e = exp(-dot(d, d) / (2.2 * size * size)) * (1.0 - life) * (1.0 - life);
        o += float3(1.0, 0.55, 0.15) * (e * 1.1);
    }
    return o;
}

// A torch's flame and the soft glow around it, over the picture (premultiplied: blend ONE, INVSRCALPHA - the glow
// adds light, the flame hides some of what is behind it; under DLSS its alpha marks it in the mask). sourceRect.xy its
// base and .zw base to tip in target pixels, sourceClamp.x its half width in target pixels, .y its view depth, .z how
// many of the game's effects it stands for (2.6.18: a map torch's two, core/torch.hpp), .w its seed (0-1);
// uiPixels.xy the world's size, .z its flicker, .w the time (seconds); twinX the glow's strength, twinY the
// game's fade, twinW the flame's brightness (0: the game draws its own), fogColor its colour. Hidden behind what stands
// in front of it - a character, the bowl's rim - by the picture's depth (t3).
// 3.0.18-beta.191 (R-F7U2Q6 «огонь за стенами не прячится с факлов»): its depth along it - .y at its base, twinH at
// its tip (its true place on its map torch's upright line: the camera looks down, the tip is nearer); the glow by its
// middle's, not over what stands more than a few units in front of it (15 before: the tops of the walls in front of the
// torches behind them glowed red)
float4 torch_fire_ps(PresentOut i) : SV_Target {
    float2 pos = i.pos.xy;
    float h = max(length(sourceRect.zw), 1.0);
    float2 up = sourceRect.zw / h;
    float2 rel = pos - sourceRect.xy;
    float2 q = float2(dot(rel, float2(-up.y, up.x)) / max(sourceClamp.x, 1.0), dot(rel, up) / h);
    float flick = uiPixels.z;
    float flameZ = lerp(sourceClamp.y, twinH, saturate(q.y));
    float midZ = lerp(sourceClamp.y, twinH, 0.38);
    float z = viewDepth(sceneDepth.Load(int3(int2(pos), 0)));
    float seen = saturate((z - flameZ + 2.0) / 2.0);
    float2 mid = sourceRect.xy + sourceRect.zw * 0.38;
    // The glow: as much as the fire is seen, and not on what stands well in front of it.
    int2 m = int2(clamp(mid, float2(0.0, 0.0), uiPixels.xy - 1.0));
    float midSeen = saturate((viewDepth(sceneDepth.Load(int3(m, 0))) - midZ + 3.0) / 3.0);
    float r2 = dot(pos - mid, pos - mid) / (h * h);
    float fade = saturate(1.0 - r2 / 4.84);  // none at 2.2 heights, the edge of its pass
    // 0.25.2: half of 0.23.3's - as the game's torch looks while it comes up from its fade, which the player liked.
    float glow = (0.105 * exp(-r2 / 0.16) + 0.045 / (1.0 + r2 / 0.5)) * fade * fade;  // 0.25.4: three quarters
    glow *= (1.0 + (flick - 1.0) * 0.5) * twinX * twinY * midSeen * saturate((z - midZ + 6.0) / 6.0);
    // 0.23.3: on bright ground the glow only washes it out - less of it there.
    float under = dot(sceneColor.Load(int3(int2(pos), 0)).rgb, float3(0.2126, 0.7152, 0.0722));
    glow *= 1.0 - 0.6 * smoothstep(0.3, 0.9, under);
    float3 f = twinW > 0.0 ? torchFlame(q, uiPixels.w, sourceClamp.w, flick, sourceClamp.x, h) * (seen * twinY * twinW)
                           : float3(0.0, 0.0, 0.0);
    // 0.25: a torch the game does not show burns in its own colour (fogColor; white: the fire's own).
    float3 tint = fogColor.rgb;
    bool coloured = any(tint < 0.99);
    if (coloured) f = lerp(f, tint * dot(f, float3(0.3, 0.5, 0.2)) * 1.8, 0.85);
    float3 glowColour = coloured ? tint * 0.8 : float3(1.0, 0.5, 0.18);
    float a = saturate(max(f.r, max(f.g, f.b)) * 0.45);
    float3 c = glowColour * glow * (1.0 - a) + f;
    // 2.6.18: as two of it over each other (premultiplied: c + (1 - a) c, 1 - (1 - a)^2) - the look the torches had
    // while each of the game's two effects of a torch drew its own
    return sourceClamp.z > 1.5 ? float4(c * (2.0 - a), a * (2.0 - a)) : float4(c, a);
}

// 0.24, the chimneys' smoke (draw.cpp): a puff the game sends up, drawn as the game would (its colour, fade and fog:
// shade) with billowing inside - wisps, curls and gaps that rise and churn. The noise lies in the world, at each
// pixel's place on the puff (a billboard at its view depth, twinX): the puffs that overlap show the same wisps, so the
// column reads as one body of smoke rather than a stack of the same picture. r0-r11 the camera backwards (or the view
// itself when it is not known), f0-farZ the projection, twinH the time (seconds), footprint the density (1 = 100 %).
float4 smokeShade(PsIn i) {
    float4 c = shade(i);
    float2 g = (i.pos.xy - 0.5 - float2(jitterX, jitterY)) / scale;
    float z = twinX;
    float3 v = float3((g.x - cx) * z / f0, (g.y - cy) * z / f1, z);
    float3 w = v.x * float3(r0, r1, r2) + v.y * float3(r3, r4, r5) + v.z * float3(r6, r7, r8) + float3(r9, r10, r11);
    float t = twinH;
    float2 p = float2(w.x + w.z * 0.7, w.y) * 0.1 + float2(0.0, t * 0.3);  // up is -y: the wisps rise
    float2 warp = float2(fbm4(p + float2(0.0, t * 0.1)), fbm4(p + float2(5.2 + t * 0.05, 1.3)));
    float n = fbm4(p * 1.4 + warp * 1.5);
    c.a *= saturate(smoothstep(0.22, 0.66, n) * 1.6 * footprint);
    c.rgb *= 0.78 + 0.4 * n;  // the thick folds lighter, the thin ones darker: a little depth
    return c;
}

float4 smoke_ps(PsIn i) : SV_Target { return smokeShade(i); }

// 0.30, the forest's light (draw.cpp): a face of one of its beams - five-sided tubes from above to the ground - drawn
// as the game would (its picture, colour, fade and fog: shade) with soft ends, brighter along the face's middle, and
// light shimmering as through moving leaves. The noise lies in the world at the pixel's place on the beam (its depth:
// i.pos.w), so the tube's sides show one pattern as the camera turns. r0-r11 the camera backwards, f0-farZ the
// projection, twinH the time, footprint the brightness (1 = 100 %).
// 3.0.27-beta.77 (F187): how bright, apart from the picture - with both in one function FXC failed inside at every
// level but none ("argument pulled into unrelated predicate"), so that ray_glow_ps, the players' own with the glow
// on, had twice the instructions (5380 to ray_ps's 2666)
float rayLight(PsIn i) {
    float v = saturate(i.uv0.y), u = saturate(i.uv0.x);
    float ends = smoothstep(0.0, 0.22, v) * (1.0 - smoothstep(0.62, 1.0, v));
    float across = 0.55 + 0.45 * sin(u * 3.14159);
    float2 g = (i.pos.xy - 0.5 - float2(jitterX, jitterY)) / scale;
    float z = i.pos.w;
    float3 p = float3((g.x - cx) * z / f0, (g.y - cy) * z / f1, z);
    float3 w = p.x * float3(r0, r1, r2) + p.y * float3(r3, r4, r5) + p.z * float3(r6, r7, r8) + float3(r9, r10, r11);
    float t = twinH;
    float leaves = fbm4(float2(w.x * 0.07 + t * 0.06, w.z * 0.07 - t * 0.045) + float2(w.y * 0.015, w.y * -0.01));
    float shimmer = 0.5 + 1.0 * smoothstep(0.3, 0.78, leaves);
    return ends * across * shimmer * footprint;
}

float4 ray_ps(PsIn i) : SV_Target {
    float4 c = shade(i);
    c.rgb *= rayLight(i);
    return c;
}

// 0.31, lava (draw.cpp): a cell of it - the game's own picture in the map's light, drifting slowly as a crust over a
// glowing flow: the cracks between its plates glow and pulse, the crust is darker; the glow is its own (the map's
// light does not dim it) and goes into the glow target. The noise lies in the world at the pixel's place (its depth
// i.pos.w, r0-r11 the camera backwards, f0-farZ the projection), twinH the time, footprint the brightness (1 = 100 %).
float3 lavaShade(PsIn i, out float glow) {
    float2 g = (i.pos.xy - 0.5 - float2(jitterX, jitterY)) / scale;
    float z = i.pos.w;
    float3 p = float3((g.x - cx) * z / f0, (g.y - cy) * z / f1, z);
    float3 w = p.x * float3(r0, r1, r2) + p.y * float3(r3, r4, r5) + p.z * float3(r6, r7, r8) + float3(r9, r10, r11);
    float t = twinH;
    float2 q = w.xz * 0.045;
    float2 flow = float2(t * 0.012, t * 0.008);
    float2 warp = float2(fbm4(q * 1.3 + flow + float2(3.1, 0.0)), fbm4(q * 1.3 - flow + float2(0.0, 7.7)));
    float plates = fbm4(q * 2.2 + warp * 1.6 + flow * 2.0);
    float crack = 1.0 - smoothstep(0.02, 0.12, abs(plates - 0.5));
    float pulse = 0.75 + 0.25 * sin(t * 1.3 + plates * 9.0);
    float4 tex = tex0.Sample(samp0, i.uv0 + (warp - 0.5) * 0.06);  // the game's lava, drifting
    float heat = saturate(dot(tex.rgb, float3(0.5, 0.35, 0.15)) * 1.1 + crack * pulse * 0.8 - 0.15);
    const float3 coal = float3(0.08, 0.02, 0.01), red = float3(0.6, 0.09, 0.02), orange = float3(1.0, 0.42, 0.06);
    const float3 yellow = float3(1.0, 0.85, 0.45);
    float3 ramp = heat < 0.4    ? lerp(coal, red, heat / 0.4)
                  : heat < 0.75 ? lerp(red, orange, (heat - 0.4) / 0.35)
                                : lerp(orange, yellow, (heat - 0.75) / 0.25);
    float emissive = smoothstep(0.45, 1.0, heat);
    float3 lit = tex.rgb * i.diffuse.rgb;
    float amount = saturate(footprint);
    float3 c = lerp(lit, ramp, 0.65 * amount) + ramp * emissive * 0.8 * footprint;
    if (fogEnable != 0) c = lerp(c, fogColor.rgb, (1.0 - i.specular.a) * fogColor.a);
    glow = emissive * footprint;
    return c;
}

float4 lava_ps(PsIn i) : SV_Target {
    float glow;
    return float4(lavaShade(i, glow), 1.0);
}

// 0.32, the characters' shadows (actor_shadows.cpp). A layer's shadow into the half-sized mask: its picture's alpha
// times its own, the darkest where several fall (blend MAX); none where the ground there is hidden by something nearer
// than the character's feet - the world's depth (t3, uiPixels.xy its size, twinX the mask's pixels to its).
struct ShadowIn {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float2 az : TEXCOORD1;    // the layer's alpha, the feet's view depth
    float2 feet : TEXCOORD2;  // 0.39.1: where they stand, world pixels
};

ShadowIn shadow_vs(float4 pos : POSITION, float2 uv : TEXCOORD0, float2 az : TEXCOORD1, float2 feet : TEXCOORD2) {
    ShadowIn o;
    o.pos = pos;
    o.uv = uv;
    o.az = az;
    o.feet = feet;
    return o;
}

float4 shadow_ps(ShadowIn i) : SV_Target {
    int2 last = int2(uiPixels.xy) - 1;
    int2 wp = min(int2(i.pos.xy * twinX), last);
    // 0.39.1: the ground's depth here, from the feet's along the ground's slope under them on the screen (nothing but
    // the ground is drawn yet there): the shadow lies nearer the camera than the feet, on the ground - only what
    // stands well in front of the ground hides it. (0.32 hid all of it nearer than the feet.)
    float step = 12.0 * scale;
    float z0 = viewDepth(sceneDepth.Load(int3(clamp(int2(i.feet), int2(0, 0), last), 0)));
    float z1 = viewDepth(sceneDepth.Load(int3(clamp(int2(i.feet + float2(0.0, step)), int2(0, 0), last), 0)));
    float slope = clamp((z1 - z0) / step, -0.6, 0.6);
    float expected = i.az.y + (float(wp.y) - i.feet.y) * slope;
    // 2.6.3 (actor_shadows::groundDepth): never deeper than the flat ground through the feet (r1, r4, r7 the world's
    // up in view space; none without the camera) - that depth below the feet fell on the wall below a ledge or on a
    // post in front, and the shadow falling there was cut: it blinked as a character walked along a ledge
    float3 up = float3(r1, r4, r7);
    if (dot(up, up) > 0.5) {
        float2 g = (i.feet - 0.5) / max(scale, 1e-3), q = float2(wp) / max(scale, 1e-3);  // game pixels
        float3 ray = float3((q.x - cx) / max(f0, 1e-3), (q.y - cy) / max(f1, 1e-3), 1.0);
        float3 at = float3((g.x - cx) * i.az.y / max(f0, 1e-3), (g.y - cy) * i.az.y / max(f1, 1e-3), i.az.y);
        float across = dot(up, ray);
        float level = abs(across) < 1e-4 ? -1.0 : dot(up, at) / across;
        if (level > 0.0) expected = min(expected, level);  // past the horizon: none
    }
    float z = viewDepth(sceneDepth.Load(int3(wp, 0)));
    if (z < expected - 6.0) discard;  // a wall, a tree in front of the ground there
    float a = saturate(tex0.Sample(samp0, i.uv).a * i.az.x);
    return float4(a, a, a, a);
}

// 0.34, haze and fog (haze.cpp) - 2.6.8: the far haze and the dungeons' dark and low fog gone at the player's word,
// the low mists left (the morning's over the fields and the towns, a swamp's). The picture's depth (t3) gives each
// pixel's place in the world (r0-r11 the camera backwards, f0-farZ the projection); over the low ground the mist
// drifts - sourceRect.rgb its colour, .w how much, the ground's height the character's (2.2.2: sourceClamp.x, .y 1
// when known; else that near the middle of the view); sharpen the time. Blended over the picture by its alpha.
// 3.0.27-beta.44 (alb2trea's south sea, TestHD 22.12: a darker patch with straight edges - the wisps lay on the bed
// under the water, Alberta's 27 over the bed beside it: cut along the step): over the water on its face (sourceClamp.z
// its height, .w 1 when known)
// 3.0.27-beta.45 (the patch stayed, coming and going with the camera's turn: the fog's level was the 3D view's axis's,
// not the character's ground - camera::characterPlace now): how thick it lies by the water's face too, not by the bed
// under it; the places past the far plane at their own depth (bedViewAt - put on the far plane all of them they rose
// over the level: a straight edge across the sea), thinned out there; the wisps even where a pixel holds many of them
// 3.0.27-beta.51 (from over Nameless Island, Alberta: the wisps cut along the end of the bed far out, a darker band of
// bare sea past it): with the sea past the map's edges drawn (sourceClamp.w 2) on its face there too, till it thins out
// (3.0.27-beta.58: that sea's level holeX, holeY and holeH - seaLevelAt)
float4 mist_ps(PresentOut i) : SV_Target {
    int2 wp = int2(i.pos.xy);
    bool bare = sceneDepth.Load(int3(wp, 0)) >= 0.99999;  // nothing drawn there but that sea
    if (bare && sourceClamp.w < 1.5) discard;
    float3 v = bare ? viewFromZ(wp, farZ) : bedViewAt(wp);
    float gy = sourceClamp.x;  // 2.2.2: the ground's height at the character (.y 1 when known)
    if (sourceClamp.y < 0.5) {
        int2 last = int2(uiPixels.xy) - 1;
        int2 mid = int2(uiPixels.xy * float2(0.5, 0.58));
        gy = 0.0;
        [unroll] for (int k = 0; k < 5; ++k) {
            float3 m = bedViewAt(clamp(mid + int2((k - 2) * int(uiPixels.x) / 16, 0), int2(0, 0), last));
            gy += m.x * r1 + m.y * r4 + m.z * r7 + r10;
        }
        gy *= 0.2;
    }
    float3 w = v.x * float3(r0, r1, r2) + v.y * float3(r3, r4, r5) + v.z * float3(r6, r7, r8) + float3(r9, r10, r11);
    // the eye (r9, r10, r11): its height over the water, the place; 3.0.27-beta.58: that sea at its own level there
    float level = bare ? seaLevelAt(i.pos.x, float3(holeX, holeY, holeH)) : sourceClamp.z;
    float over = level - r10, down = w.y - r10;
    if (bare && (over <= 0.0 || down * 2.4 <= over)) discard;  // the sky, or past where it has thinned out
    if (sourceClamp.w > 0.5 && over > 0.0 && (bare || down > over)) {  // under the water: its face on the way there
        v *= over / down;
        w = lerp(float3(r9, r10, r11), w, over / down);
        down = over;
    }
    // 3.0.27-beta.51 (hu_fild01 in the morning, TestHD 22.12: a ruled line across the far mountains - its top, 8 units
    // high, a few pixels there): soft over a tenth of the picture's height at least, at the character's ground half
    float soft = max(6.0, 0.05 * uiPixels.y * v.z / max(f1 * scale, 1.0));
    float low = smoothstep(-soft, soft, w.y - gy);  // up is -y: the lower, the thicker
    float t = sharpen;
    float wisps = fbm4(w.xz * 0.025 + float2(t * 0.02, -t * 0.013));
    float across = v.z * length(v) / max(abs(down) * f1 * scale, 1.0);  // the level ground a pixel's height holds there
    wisps = lerp(wisps, 0.5, smoothstep(8.0, 30.0, across));            // (a wisp is some 40 across)
    float f = low * (0.45 + 0.55 * smoothstep(0.3, 0.7, wisps)) * sourceRect.w;
    f *= 1.0 - smoothstep(farZ, 2.4 * farZ, v.z);
    if (f < 0.003) discard;
    return float4(sourceRect.rgb, f);
}

// 3.0.19-beta.6 (the 3D view, core/view3d; haze.cpp applySky3d): the game's camera from behind or from the eyes sees
// past what it ever drew. Where nothing is drawn (t3 the picture's depth at its far end): the sky - the horizon's
// colour (sourceRect.rgb) up to the zenith's, the sun the map's light comes from (sourceClamp.xyz, towards it, the
// world's y down) with its glow, soft clouds drifting (sharpen the time); a dungeon (twinY 1) a dark vault, no sun.
// Over what is drawn: a haze to the horizon's colour by its distance (sourceRect.w the reach). twinX the night (0-1).
// Blended over the picture by its alpha.
// 3.0.19-beta.32 (the concept's decision 4, core/cave_vault): a dungeon's vault - tex1 its height over each cell (up
// positive), fogColor.x a cell's units, .yz the cells, .w the up axis's sign, twinW/twinH the ground's x and z signs;
// the world's y of it over xz, between the cells' middles
// 3.0.24-beta.11 (core/cave_look; the owner 26.11 «Небо в разломе» with the sketches 1 and 2): Comodo's cave -
// holeF its rift's middle in the ground's cells (x + z * 1024), uiPixels.w its half sizes and its parts (rx + rz *
// 256 + parts * 65536: 1 the rift, 2 the crystals, 4 the grotto); 0 none. Exact integers in floats
uint caveParts() { return uint(uiPixels.w / 65536.0 + 1e-3); }
float2 riftMid() {
    float z = floor(holeF / 1024.0 + 1e-4);
    return float2(holeF - z * 1024.0, z);
}
float2 riftHalf() {
    float s = uiPixels.w - float(caveParts()) * 65536.0;
    float z = floor(s / 256.0 + 1e-4);
    return max(float2(s - z * 256.0, z), float2(1.0, 1.0));
}
float2 vaultCell(float2 xz) {  // the ground's cells (fractional) of a place of the world, as vaultY reads them
    return float2(xz.x * twinW, xz.y * twinH) / max(fogColor.x, 1e-3) + fogColor.yz * 0.5;
}
// How far within the rift (its half sizes 1): over 0 inside; its edge ragged
float riftInside(float2 cell) {
    float2 d = (cell - riftMid()) / riftHalf();
    float a = atan2(d.y, d.x);
    float edge = 1.0 + 0.11 * sin(a * 3.0 + 1.3) + 0.06 * sin(a * 7.0 + 0.4) + 0.16 * (fbm4(cell * 0.11) - 0.5);
    return edge - length(d);
}
// 3.0.24-beta.13 (the owner on R-R6EG4H: «сами скалы не заходят», the sketch Б «скульптурный свод»): the vault in big
// folds of rock - two families of ribs some 60-90 units apart, bent by a slow wave; 1 on a rib's crest, 0 in a hollow.
// No noise: the ray's march asks it some 80 times a pixel
float foldAt(float2 xz) {
    float2 p = xz * 0.016 + 1.6 * float2(sin(xz.y * 0.011 + 1.3), sin(xz.x * 0.009 + 0.7));
    // 3.0.29-beta.18 (the survey 30.12, 5: thin arcs over a black vault): a rib's crest round, not an edge
    float s1 = sin(p.x * 2.6 + p.y * 1.1), s2 = sin(p.y * 2.1 - p.x * 0.8 + 1.7);
    float r1 = 1.0 - s1 * s1, r2 = 1.0 - s2 * s2;  // .19: rounder still
    return saturate(r1 * r1 * r1 * 0.7 + r2 * r2 * r2 * 0.45);
}
// A stalactite hanging there (units down): 3.0.24-beta.13 in clusters along the folds' crests (cells of 6 units, most
// of them where a rib runs), 8-30 long
float stalactiteAt(float2 xz, float fold) {
    if (fold < 0.5) return 0.0;
    float2 p = xz / 6.0;
    float2 c = floor(p), f = p - c;
    float h = hash12(c + 0.37);
    if (h > 0.25 + 0.6 * (fold - 0.5)) return 0.0;
    float2 at = 0.3 + 0.4 * float2(hash12(c + 17.1), hash12(c + 31.7));
    float d = length(f - at) / (0.14 + 0.12 * hash12(c + 5.3));
    if (d >= 1.0) return 0.0;
    return (8.0 + 22.0 * hash12(c + 9.9)) * pow(1.0 - d, 2.4);
}
float vaultY(float2 xz) {
    float2 cells = fogColor.yz;
    float2 g = float2(xz.x * twinW, xz.y * twinH) / max(fogColor.x, 1e-3) + cells * 0.5 - 0.5;
    float2 lo = clamp(floor(g), float2(0.0, 0.0), cells - 1.0);
    float2 f = saturate(g - lo);
    int2 a = int2(lo);
    int2 b = int2(min(lo + 1.0, cells - 1.0));
    float h00 = tex1.Load(int3(a.x, a.y, 0)).r, h10 = tex1.Load(int3(b.x, a.y, 0)).r;
    float h01 = tex1.Load(int3(a.x, b.y, 0)).r, h11 = tex1.Load(int3(b.x, b.y, 0)).r;
    float up = lerp(lerp(h00, h10, f.x), lerp(h01, h11, f.x), f.y);
    uint cave = caveParts();
    [branch] if (cave != 0u) {  // 3.0.24-beta.13: Comodo's vault in folds (ribs hanging 18 down), stalactites on them
        float fold = foldAt(xz);
        up -= 14.0 * fold;  // 3.0.24-beta.17: 18 before
        if ((cave & 4u) != 0u) up -= stalactiteAt(xz, fold);
    }
    return -fogColor.w * up;
}

// 3.0.24-beta.11: the water's light thrown up on the grotto's rock (the moving lines of light a sea makes), 0-1
float grottoLightAt(float2 xz, float t) {
    float2 p = xz * 0.045;
    float2 q = p;
    float c = 1.0;
    [unroll] for (int n = 0; n < 4; ++n) {
        float tt = t * 0.32 * (1.0 - 3.5 / float(n + 1));
        q = p + float2(cos(tt - q.x) + sin(tt + q.y), sin(tt - q.y) + cos(tt + q.x));
        c += 1.0 / max(length(float2(p.x / (sin(q.x + tt) / 0.005), p.y / (cos(q.y + tt) / 0.005))), 1e-3);
    }
    c = 1.17 - pow(c / 4.0, 1.4);
    return saturate(pow(abs(c), 8.0));
}

// 3.0.24-beta.11: the crystals' light on the vault there - clusters in some of the cells of 14 units, more of them
// where the vault slopes down to the walls (steep), pink or blue. 3.0.24-beta.12 (the owner's R-95QHUS: pink and blue
// squares, flat stars): fewer, smaller, a few shards of their own lengths each, the glow ending well within the cell
float3 crystalsAt(float2 xz, float steep, float t) {
    float2 p = xz / 14.0;
    float2 c = floor(p), f = p - c;
    float h = hash12(c + 3.3);
    if (h > 0.008 + 0.05 * saturate(steep * 1.2)) return float3(0.0, 0.0, 0.0);  // 3.0.24-beta.17: few
    float2 d = (f - (0.35 + 0.3 * float2(hash12(c + 1.7), hash12(c + 8.1)))) * 14.0;  // 4.9 units from its edges
    float r = length(d), a = atan2(d.y, d.x);
    float n = 3.0 + floor(hash12(c + 4.4) * 3.0);  // 3-5 shards
    float turn = hash12(c + 0.9) * 6.2832;
    float sector = floor(frac((a + turn) / 6.2832) * n);
    float len = 0.45 + 0.55 * hash12(c + sector * 3.7 + 11.0);  // each shard its own length
    float spike = pow(abs(cos((a + turn) * n * 0.5)), 9.0);
    float size = 1.6 + 1.8 * hash12(c + 2.2);
    float body = smoothstep(0.0, 0.25, 1.0 - r / (size * (0.18 + 0.82 * spike * len)));
    float facet = sin((a + turn) * n) > 0.0 ? 1.0 : 0.6;
    float3 col = hash12(c + 6.6) > 0.5 ? float3(1.0, 0.40, 0.78) : float3(0.45, 0.85, 1.0);
    float glow = exp(-r / (size * 0.9)) * smoothstep(4.6, 2.2, r);  // none past 4.6: the cell's own
    float pulse = 0.80 + 0.20 * sin(t * (0.8 + hash12(c + 7.7)) + h * 40.0);
    return col * (body * facet * 0.8 + glow * 0.18) * pulse;  // 3.0.24-beta.17: dimmer (R-BJAQSN «блистящий»)
}

// 3.0.24-beta.11: fireworks seen through the rift, each 2.6 s of its cycle: a flash, a ring of sparks opening and
// sinking, fading; pink, blue or gold. 3.0.24-beta.15 (R-RX26WK: none seen - they burst 40-65 degrees up, the rift
// seen from the town low by the horizon): bursts at places of the world past the rift's opening along the eye's way
// through it - each ring some 70 units across at its widest, so seen wherever the eye is
float3 riftMidWorld() {
    float2 cell = riftMid() - fogColor.yz * 0.5;
    float2 xz = float2(cell.x * twinW, cell.y * twinH) * fogColor.x;
    return float3(xz.x, vaultY(xz), xz.y);
}
float3 fireworksAt(float3 dir, float t) {
    float3 sum = float3(0.0, 0.0, 0.0);
    float3 eye = float3(r9, r10, r11);
    float3 mid = riftMidWorld();
    float2 half0 = riftHalf() * fogColor.x;
    [unroll] for (int k = 0; k < 5; ++k) {  // 3.0.24-beta.13 (the owner: «побольше фейерверков»): five, 2.3-4.3 s
        float period = 2.3 + 0.5 * float(k);
        float run = t / period + float(k) * 0.37;
        float cyc = floor(run);
        float lt = (run - cyc) * period;
        if (lt > 2.6) continue;
        float h1 = frac(sin(cyc * 12.9898 + float(k) * 78.233) * 43758.5453);
        float h2 = frac(sin(cyc * 39.346 + float(k) * 11.135) * 24634.6345);
        float h3 = frac(sin(cyc * 73.156 + float(k) * 5.913) * 31415.9265);
        // a place in the rift's opening (within 0.6 of its size, at its vault) and the burst past it along the eye's
        // way through it, 150-450 further - seen through the opening wherever the eye stands
        float2 openXZ = mid.xz + float2((h1 - 0.5) * 1.2 * half0.x, (h3 - 0.5) * 1.2 * half0.y);
        float3 open0 = float3(openXZ.x, vaultY(openXZ), openXZ.y);
        float3 through = normalize(open0 - eye);
        float3 at = open0 + through * (150.0 + 300.0 * frac(h1 * 7.31 + h3));
        at.y += fogColor.w * 6.0 * lt * lt;  // the sparks sink (the ground's up axis, fogColor.w its sign)
        float3 toAt = at - eye;
        float dist = max(length(toAt), 1.0);
        float3 way = toAt / dist;
        float along = dot(dir, way);
        float ang = acos(clamp(along, -1.0, 1.0));
        float reach = (36.0 / dist) * (1.0 - exp(-2.6 * lt));  // its ring's angle now
        float width = max(3.0 / dist, 0.0015);
        float3 u = normalize(cross(way, float3(0.0, 1.0, 0.0)));
        float3 v = cross(way, u);
        float3 off = dir - way * along;
        float th = atan2(dot(off, v), dot(off, u));
        float rays = pow(saturate(cos(th * 16.0 + h1 * 40.0)), 18.0);
        // 3.0.24-beta.14 (the owner: «феерверки должны быть поярче»): wide bright sparks, a soft bloom
        float ring = exp(-pow((ang - reach) / width, 2.0)) * rays;
        float bloom = exp(-pow((ang - reach) / (width * 3.5), 2.0));
        float trail = (ang < reach ? smoothstep(reach * 0.35, reach, ang) : 0.0) *
                      pow(saturate(cos(th * 16.0 + h1 * 40.0)), 50.0);
        float fade = exp(-1.3 * lt) * smoothstep(0.0, 0.08, lt);
        float flash = exp(-pow(ang / (width * 3.0), 2.0)) * exp(-10.0 * lt);
        float3 col = h2 < 0.34 ? float3(1.0, 0.45, 0.80) : (h2 < 0.67 ? float3(0.45, 0.85, 1.0)
                                                                     : float3(1.0, 0.80, 0.42));
        sum += col * ((ring * 6.0 + trail + bloom * 0.35) * fade + flash * 3.5);
    }
    return sum;
}

// 3.0.24-beta.14: the fireworks' light on the cave now (no direction) - the bursts' colours by how fresh they are, for
// the rock round the rift
float3 fireworksLight(float t) {
    float3 sum = float3(0.0, 0.0, 0.0);
    [unroll] for (int k = 0; k < 5; ++k) {
        float period = 2.3 + 0.5 * float(k);
        float run = t / period + float(k) * 0.37;
        float cyc = floor(run);
        float lt = (run - cyc) * period;
        float h2 = frac(sin(cyc * 39.346 + float(k) * 11.135) * 24634.6345);
        float3 col = h2 < 0.34 ? float3(1.0, 0.45, 0.80) : (h2 < 0.67 ? float3(0.45, 0.85, 1.0)
                                                                     : float3(1.0, 0.80, 0.42));
        sum += col * exp(-2.2 * lt) * smoothstep(0.0, 0.06, lt);
    }
    return sum;
}

// the sky through the rift - 3.0.24-beta.13 (the owner: «Разлом по часам») by the clock: the day's sky with its sun
// (stage0.xy, stage1.x: towards it, as asfloat; 0 none), the night's stars and the fireworks from dusk on
float3 riftSun() { return float3(asfloat(stage0.x), asfloat(stage0.y), asfloat(stage1.x)); }
float3 riftSky(float3 dir) {
    float night = saturate(twinX);
    float3 horizon = lerp(float3(0.76, 0.83, 0.90), float3(0.09, 0.11, 0.17), night);
    return skyAlong(dir, horizon, night, riftSun(), sharpen, night > 0.3 ? 1.0 : 0.0, 0.0, 0.0) +
           fireworksAt(dir, sharpen) * smoothstep(0.30, 0.75, night);
}
// 3.0.24-beta.13: by day the sun's light falls through the rift - a shaft along it (a slanted cylinder of the rift's
// size from its middle), lit by how much of the ray from the eye up to `dist` runs within it
float3 riftShaft(float3 eye, float3 dir, float dist) {
    float3 toSun = riftSun();
    float day = 1.0 - saturate(twinX);
    if (day < 0.05 || dot(toSun, toSun) < 0.25 || -toSun.y < 0.15) return float3(0.0, 0.0, 0.0);
    float3 a = -normalize(toSun);  // the light's way (down into the cave)
    float3 mid = riftMidWorld();
    float radius = 0.55 * min(riftHalf().x, riftHalf().y) * fogColor.x;
    float3 o = eye - mid;
    float3 dp = dir - a * dot(dir, a), op = o - a * dot(o, a);
    float A = dot(dp, dp), B = dot(op, dp), C = dot(op, op) - radius * radius;
    float disc = B * B - A * C;
    if (A < 1e-6 || disc <= 0.0) return float3(0.0, 0.0, 0.0);
    float s = sqrt(disc);
    float t0 = max((-B - s) / A, 0.0), t1 = min((-B + s) / A, dist);
    if (t1 <= t0) return float3(0.0, 0.0, 0.0);
    float closest = sqrt(max(dot(op, op) - B * B / A, 0.0)) / radius;
    float soft = exp(-closest * closest * 2.2);
    return float3(1.0, 0.88, 0.66) * day * soft * saturate((t1 - t0) / (2.5 * radius)) * 0.45;
}

// 3.0.20-beta.54 (the owner's «делай 1-9», 5, part 2 - the map's own rock on its vault; core cave_vault rockPatch):
// t0 a patch of the map's own rock, holeZ texels a side with holeG levels, holeUy of its texels a unit of the world,
// its mean colour holeX holeY holeH. A level's texels between four of them - by Load: the pass's samplers neither
// wrap nor know the levels, and a piece never leaves the patch
float3 rockPatchLevel(float2 texel, float level) {
    float k = exp2(-level);
    float size = max(floor(holeZ * k), 1.0);
    float2 p = clamp(texel * k - 0.5, 0.0, size - 1.0);
    float2 lo = floor(p), f = p - lo;
    float2 hi = min(lo + 1.0, size - 1.0);
    int l = int(level);
    float3 c00 = tex0.Load(int3(int(lo.x), int(lo.y), l)).rgb, c10 = tex0.Load(int3(int(hi.x), int(lo.y), l)).rgb;
    float3 c01 = tex0.Load(int3(int(lo.x), int(hi.y), l)).rgb, c11 = tex0.Load(int3(int(hi.x), int(hi.y), l)).rgb;
    return lerp(lerp(c00, c10, f.x), lerp(c01, c11, f.x), f.y);
}
float3 rockPatchAt(float2 texel, float lod) {
    float last = max(holeG - 1.0, 0.0);
    float l = clamp(lod, 0.0, last), l0 = floor(l);
    return lerp(rockPatchLevel(texel, l0), rockPatchLevel(texel, min(l0 + 1.0, last)), l - l0);
}
// a corner of the lattice's own piece of the patch at a place of the world: about a middle of its own in the patch
// (so far from its edges that the piece stays within), no turn - the rock's grain runs one way over the whole vault
float3 rockPiece(float2 corner, float2 xz, float lod, float piece) {
    float reach = piece * holeUy;                 // a piece's reach, the patch's texels
    float room = holeZ - 2.0 * reach - 2.0;       // where its middle may lie
    float2 at = float2(corner.x + 0.5 * corner.y, 0.8660254 * corner.y) * piece;  // the corner in the world
    float2 middle = reach + 1.0 + room * float2(hash12(corner + 17.3), hash12(corner * 1.7 + 41.9));
    return rockPatchAt(middle + (xz - at) * holeUy, lod) - float3(holeX, holeY, holeH);
}
// The patch laid over the vault in pieces: a lattice of triangles a third of the patch on a side, each corner a
// piece; a place takes its triangle's three corners' pieces by its nearness to each (the cube of it: a narrow
// seam), their difference from the patch's mean kept as large as one piece's - no seam, no repeat, no washed-out
// middle between the pieces
float3 rockMosaic(float2 xz, float lod) {
    float piece = holeZ / max(holeUy, 1e-3) / 3.0;
    float2 u = xz / piece;
    float2 s = float2(u.x - 0.57735027 * u.y, 1.15470054 * u.y);
    float2 b = floor(s), f = s - b;
    bool lower = f.x + f.y < 1.0;
    float3 w = lower ? float3(1.0 - f.x - f.y, f.y, f.x) : float3(f.x + f.y - 1.0, 1.0 - f.y, 1.0 - f.x);
    float2 v0 = lower ? b : b + float2(1.0, 1.0);
    float2 v1 = lower ? b + float2(0.0, 1.0) : b + float2(1.0, 0.0);
    float2 v2 = lower ? b + float2(1.0, 0.0) : b + float2(0.0, 1.0);
    w = w * w * w;
    w /= max(w.x + w.y + w.z, 1e-6);
    float3 sum = rockPiece(v0, xz, lod, piece) * w.x + rockPiece(v1, xz, lod, piece) * w.y +
                 rockPiece(v2, xz, lod, piece) * w.z;
    return max(float3(holeX, holeY, holeH) + sum / sqrt(max(dot(w, w), 1e-6)), 0.0);
}

// The vault a ray from the eye meets, in its rock's light and the haze (footprint 1: there is one); its alpha 0 where
// the ray meets none within the haze's reach and a little past
float4 vaultSeen(float3 eye, float3 dir, float3 dark) {
    float reachEnd = max(sourceRect.w, 1.0) + 100.0;
    float room = eye.y - vaultY(eye.xz);  // the air over the ray's point up to the vault (y points down)
    if (room <= 0.0) return float4(dark, 0.0);  // the eye over it
    // 3.0.20-beta.46 (R-3T9MZC: the vault comes down to a dungeon's posts - a funnel some 20 units across by a post's
    // head): a step as long as the room over the ray lets it be - the vault no steeper than 1.5 along the ground and
    // the ray's own climb - a unit and 2 % of the way at least, 64 of them. Beta.32's 48 even steps of 15.6 stepped
    // over a funnel's edge and a far ridge's: against steps of half a unit 2242-4155 pixels of 518400 wrong from
    // four places in pay_dun00, this way 238-337 (/root/uagfx-tools/audit/vault/vaultview.cpp)
    float flat = length(dir.xz), climb = max(-dir.y, 0.0);
    float before = 0.0, t = 0.0;
    bool met = false;
    [loop] for (int k = 0; k < 64; ++k) {
        t = before + max(room / (1.5 * flat + climb + 1e-3), 1.0 + 0.02 * before);
        float3 q = eye + dir * t;
        room = q.y - vaultY(q.xz);
        if (room <= 0.0) {
            met = true;
            break;
        }
        before = t;
        if (before >= reachEnd) break;
    }
    if (!met) return float4(dark, 0.0);
    float near0 = before, far0 = t;
    [unroll] for (int j = 0; j < 6; ++j) {
        float half0 = 0.5 * (near0 + far0);
        float3 q = eye + dir * half0;
        if (q.y - vaultY(q.xz) <= 0.0) far0 = half0;
        else near0 = half0;
    }
    float3 at = eye + dir * far0;
    uint cave = caveParts();  // 3.0.24-beta.11: Comodo's cave (core/cave_look)
    float inside = cave != 0u ? riftInside(vaultCell(at.xz)) : -1.0;
    if ((cave & 1u) != 0u && inside > 0.0) return float4(riftSky(dir), 1.0);  // the rift: the night sky
    float e = cave != 0u ? 1.0 : max(fogColor.x, 1.0);  // the folds' and the stalactites' shapes in the light
    float gx = (vaultY(at.xz + float2(e, 0.0)) - vaultY(at.xz - float2(e, 0.0))) / (2.0 * e);
    float gz = (vaultY(at.xz + float2(0.0, e)) - vaultY(at.xz - float2(0.0, e))) / (2.0 * e);
    float3 n = normalize(float3(-gx, 1.0, -gz));  // towards the floor (+y)
    float lit = 0.5 + 0.5 * saturate(dot(n, normalize(float3(0.25, 1.0, 0.15))));
    float rock = 0.78 + 0.32 * fbm4(at.xz * 0.045) + 0.12 * fbm4(at.xz * 0.21 + 3.7);
    // 3.0.20-beta.52 (core cave_vault buildCeiling; sourceClamp.w its height, 0 a vault): a ceiling indoors - even,
    // a plaster's faint stains, darker by a wall that stands higher than it (the ceiling rises over such a wall)
    float flatCeiling = sourceClamp.w > 0.0 ? 1.0 : 0.0;
    rock = lerp(rock, 0.95 + 0.07 * (rock - 0.98), flatCeiling);
    float byWall = saturate((-fogColor.w * vaultY(at.xz) - sourceClamp.w) / 4.0) * flatCeiling;
    rock *= 1.0 - 0.35 * byWall;
    // 3.0.19-beta.38 (R-S3NQBF: near black under walls three times lighter): its rock by the map's own light
    // (sourceClamp.rgb, core cave_vault::rockOf), the haze's colour if none
    float3 base = dot(sourceClamp.xyz, sourceClamp.xyz) > 1e-6 ? sourceClamp.xyz : sourceRect.rgb * 1.15;
    float3 stone = base * lit * rock;
    // 3.0.20-beta.54: the map's own rock (holeZ: there is a patch of it; base the map's light alone then) - its
    // level by a pixel's size there, the more of the picture the flatter the ray lies along the vault
    [branch] if (holeZ > 0.5 && flatCeiling < 0.5) {
        float pixel = far0 / max(f0 * scale, 1e-3);
        float facing = max(abs(dot(dir, n)), 0.08);
        float lod = log2(max(holeUy * pixel / sqrt(facing), 1e-3));
        // 3.0.29-beta.18 (the survey 30.12, 4: Geffen's, Payon's, the ice cave's vaults like scales, fir branches):
        // the patch's picture calmer - under half its contrast, the more so far off - and the rock's own large and
        // small unevenness over it
        float calm = lerp(0.45, 0.2, smoothstep(60.0, 320.0, far0));
        float3 patch0 = lerp(float3(holeX, holeY, holeH), rockMosaic(at.xz, lod), cave != 0u ? 1.0 : calm);
        float uneven = cave != 0u ? 0.86 + 0.24 * fbm4(at.xz * 0.045)
                                  : (0.62 + 0.72 * fbm4(at.xz * 0.028)) * (0.80 + 0.40 * fbm4(at.xz * 0.13 + 9.1));
        stone = patch0 * base * lit * uneven;
    }
    [branch] if (cave != 0u) {  // 3.0.24-beta.11: Comodo's cave
        // 3.0.24-beta.13 (the sketch Б): the vault in folds. 3.0.24-beta.17 (the owner on R-BJAQSN: «такой блистящий
        // потолок не очень, надо ближе к стенам и тем текстурам которых на стенах»): the folds' shapes alone - the
        // rock the map's own walls wear (its mosaic above, [view3d] vault_rock), the hollows in shade, the folds'
        // sides lit faintly in the map's light; no wet glints, no glossy rims
        float fold = foldAt(at.xz);
        bool town = (cave & 8u) != 0u;
        float3 own = (holeZ > 0.5 ? float3(holeX, holeY, holeH) : float3(1.0, 1.0, 1.0)) * base;
        if (holeZ < 0.5) stone = own * (0.62 + 0.38 * fbm4(at.xz * 0.09));  // no picture of the rock: its colour
        stone *= (0.40 + 0.60 * fold) * (town ? float3(0.80, 0.72, 0.92) : float3(1.0, 1.0, 1.0));
        float side = saturate(1.0 - abs(n.y));
        stone += own * pow(side, 1.5) * 0.18 * fold;
        // 1 at the rift's edge, 0 some way off it; a cave with no rift (3.0.24-beta.16) - its water's light even
        float byRift = (cave & 1u) != 0u ? saturate(1.0 + inside * 1.4) : 0.55;
        if ((cave & 4u) != 0u)  // the water's light, most round the rift (the sea under it)
            stone += float3(0.50, 0.82, 1.0) * grottoLightAt(at.xz, sharpen) *
                     (0.05 + 0.30 * byRift * byRift);  // 3.0.24-beta.17: calmer
        if ((cave & 2u) != 0u) stone += crystalsAt(at.xz, length(float2(gx, gz)), sharpen);
        if ((cave & 1u) != 0u) {  // the rift's lip lit pink by the town's light and the fireworks
            stone += float3(1.0, 0.42, 0.78) * 0.9 * pow(saturate(1.0 + inside / 0.09), 3.0);
            // 3.0.24-beta.14: each burst flashes on the rock round the rift (from dusk on, as the fireworks)
            stone += fireworksLight(sharpen) * smoothstep(0.30, 0.75, saturate(twinX)) * 0.22 * byRift * byRift *
                     (0.4 + 0.6 * fold);
        }
    }
    float reach = max(sourceRect.w, 1.0);
    float haze = smoothstep(reach * 0.1, reach, far0);
    haze = max(haze * haze * 0.92, smoothstep(reach, reach + 100.0, far0));
    return float4(lerp(stone, dark, haze), 1.0);
}

// what a ray from the eye meets under a roof where nothing is drawn: the vault or the ceiling over it, the dark past it
float3 underVault(float3 dir, float3 horizon) {
    float rise = -dir.y;  // the world's y points down
    float3 dark = horizon * lerp(0.55, 0.25, smoothstep(0.0, 0.6, rise));
    if (footprint > 0.5 && rise > -0.3) {  // 3.0.19-beta.32: the vault over the passages
        float4 v = vaultSeen(float3(r9, r10, r11), dir, dark);
        float3 c = v.a > 0.5 ? v.rgb : dark;
        // 3.0.24-beta.13: the day's shaft of light through Comodo's rift
        if ((caveParts() & 1u) != 0u) c += riftShaft(float3(r9, r10, r11), dir, 1500.0);
        return c;
    }
    return dark;
}

// 3.0.20-beta.57 (R-J3GKD9 «тут другие комнаты видны», core/rooms): a house's map keeps its rooms side by side -
// t0 the map's rooms a cell (a room's number, widened to the cells beside it; 0 none), holeUz the number of the room
// the player stands in (0: no rooms). A place of the world in another room, or in none
bool otherRoom(float2 xz) {
    float2 cells = fogColor.yz;
    float2 g = float2(xz.x * twinW, xz.y * twinH) / max(fogColor.x, 1e-3) + cells * 0.5;
    int2 at = int2(clamp(floor(g), float2(0.0, 0.0), cells - 1.0));
    return abs(tex0.Load(int3(at, 0)).r * 255.0 - holeUz) > 0.5;
}

// 3.0.20-beta.48 (the owner's «делай 1-9», 6): the two apart. The sky (sky3d_ps) is laid where nothing is drawn
// before the world's blended draws - a skill's effect, an item or a blade of grass seen against it stays over it;
// until now the one pass came at the world's end and went over all of them but the characters, whose shapes were
// put into the depth for it. The haze over what is drawn (sky3d_haze_ps) stays at the world's end.
// 3.0.22-beta.19 (the owner's R-QB3SBW, einbroch: the city in its smog, the panorama green and clear through a gate):
// the game's own fog this frame (fogColor.rgb, .w 1; the sky passes under the open sky) over the 3D sky's horizon -
// whole at it and under, none from 0.3 up: a fog's layer over the land, the sky high up clear
float3 gameFogOver(float3 c, float rise) {
    return fogColor.w > 0.5 ? lerp(c, fogColor.rgb, smoothstep(0.30, -0.02, rise)) : c;
}
float4 sky3d_haze_ps(PresentOut i) : SV_Target {
    int2 wp = int2(i.pos.xy);
    if (sceneDepth.Load(int3(wp, 0)) >= 0.99999) discard;  // nothing drawn there: the sky's own
    bool vault = twinY > 0.5;
    float3 seen = viewAt(wp);
    // 3.0.20-beta.57: what is drawn of another room - its floor, its walls, those who stand in it - gives way to what
    // the eye would see with nothing there
    [branch] if (holeUz > 0.5) {
        float3 eye = float3(r9, r10, r11);
        float3 world = eye + seen.x * float3(r0, r1, r2) + seen.y * float3(r3, r4, r5) + seen.z * float3(r6, r7, r8);
        // 3.0.29-beta.63: asked a little nearer to the eye - a wall of ours stands on its room's very border
        float3 way = normalize(world - eye);
        if (otherRoom(world.xz - way.xz * 0.5)) return float4(underVault(way, sourceRect.rgb), 1.0);
    }
    float dist = length(seen);
    float reach = max(sourceRect.w, 1.0);
    // 3.0.24-beta.59 (the owner on beta.58: «какая-то дымка, туман всю картину портит»): with the panorama's land
    // behind (its part 128) the haze comes late and light - from 0.45 of the reach, 0.6 at most before it is whole -
    // the map's far ground meets the land beyond as it is, not through a veil from 0.1 of the reach
    bool panorama = !vault && (uint(uiPixels.z + 0.5) & 128u) != 0u;
    float haze = smoothstep(reach * (panorama ? 0.45 : 0.1), reach, dist);
    haze = haze * haze * (vault ? 0.92 : panorama ? 0.6 : 0.78);
    // 3.0.19-beta.21 (R-4JGBJS): whole 100 past the reach (core view3d::kHazeWholePast) - the own ground ends
    // there in the 3D view, the game's far plane (1500) no edge
    // 3.0.24-beta.78 (the owner: «есть какаято дымка - ее надо убрать»): none over the land outdoors where it bends
    // under the horizon (twinW 1: its end hidden by the land itself) - the world's end alone, as before
    if (!vault && twinW > 0.5) haze = 0.0;
    float whole = smoothstep(reach, reach + 100.0, dist);
    haze = max(haze, whole);
    if (haze < 0.003) discard;
    // 3.0.20-beta.62 (the owner: «в дали здания, если не влазят в дальность, обрезанные», «горизонт есть, но сделать
    // бы его красивее»): under the open sky the haze's colour is the sky's own along the pixel's way - its horizon
    // with the dawn's band and the sun's halo for the far ground, its blue (the night's dark) for what stands
    // against it, and where the haze is whole the sky itself, stars, moon and clouds: a far house dissolves into the
    // sky behind it. Until now one colour, the horizon's - a thing at the sight's end stood as a cut-out of that
    // colour against the sky's own shades
    float3 tone = sourceRect.rgb;
    [branch] if (!vault) {
        float3 way = normalize(seen.x * float3(r0, r1, r2) + seen.y * float3(r3, r4, r5) + seen.z * float3(r6, r7, r8));
        float night = saturate(twinX);
        uint all = uint(uiPixels.z + 0.5);
        // the dawn's glow, a rain's clouds (3.0.29-beta.18: bits 14-21 without 13); no stars, moon, sun's disc
        float soft = float((all & 4194308u) | 8u | ((all & 8192u) == 0u ? all & 4177920u : 0u));
        // 3.0.22-beta.21 (the owner's R-CRTNNN, payon: «какие-то квадраты, не поля»): the air's colour - the sky's
        // along the way, a shade darker and bluer under the horizon (hzAir, the panorama's own haze)
        tone = skyAlong(way, sourceRect.rgb, night, sourceClamp.xyz, sharpen, soft, 0.0, 0.0) *
               lerp(float3(1.0, 1.0, 1.0), hzAir(float3(1.0, 1.0, 1.0)), smoothstep(0.0, -0.02, -way.y));
        // 3.0.22-beta.13 (R-XHUSQB «дымка, или что-то белое», R-D4PY2Y «чего домик в дали белый?»): the panorama's land
        // in it - what is far fades into the land behind it; 3.0.22-beta.21: from 0.6 of the reach on alone, where the
        // haze nears whole (beta.13 took it all the way: over flat land its colour along each way drew fans from the
        // eye)
        [branch] if ((uint(uiPixels.z + 0.5) & 128u) != 0u) {
            float landShare = smoothstep(reach * 0.6, reach, dist);
            [branch] if (landShare > 0.0)
                tone = lerp(tone, skyAlong(way, sourceRect.rgb, night, sourceClamp.xyz, sharpen, soft + 128.0, holeX,
                                           holeY), landShare);
        }
        [branch] if (whole > 0.0)  // 3.0.22-beta.11: holeX the panorama's fade; 3.0.24-beta.82: holeY its dip
            tone = lerp(tone, skyAlong(way, sourceRect.rgb, night, sourceClamp.xyz, sharpen, uiPixels.z, holeX, holeY),
                        whole);
        tone = gameFogOver(tone, -way.y);  // 3.0.22-beta.19
    }
    return float4(tone, haze);
}

float4 sky3d_ps(PresentOut i) : SV_Target {
    int2 wp = int2(i.pos.xy);
    if (sceneDepth.Load(int3(wp, 0)) < 0.99999) discard;  // something drawn there: the haze's (sky3d_haze_ps)
    float night = saturate(twinX);
    bool vault = twinY > 0.5;
    float3 horizon = sourceRect.rgb;
    float2 g = (float2(wp) - float2(jitterX, jitterY)) / max(scale, 1e-3);
    float3 ray = float3((g.x - cx) / max(f0, 1e-3), (g.y - cy) / max(f1, 1e-3), 1.0);
    float3 dir = normalize(ray.x * float3(r0, r1, r2) + ray.y * float3(r3, r4, r5) + ray.z * float3(r6, r7, r8));
    if (vault) return float4(underVault(dir, horizon), 1.0);
    // 3.0.20-beta.32: shared with the water's reflection; 3.0.20-beta.49: uiPixels.z the sky's parts;
    // 3.0.22-beta.11: holeX the horizon panorama's fade; 3.0.22-beta.19: the game's fog over its horizon;
    // 3.0.24-beta.82: holeY the bent land's horizon under the eye's level (the panorama that far down)
    uint has = uint(uiPixels.z + 0.5);
    float3 whole = skyOpen(dir, horizon, night, sourceClamp.xyz, sharpen, has);
    // 3.0.27-beta.59 (F135): the sky the sea painted on the horizon mirrors - its clouds and the sun's halo as in the
    // drawn sea up to it; holeF [effects] water_reflections
    float3 mirrored = whole;
    [branch] if ((has & 128u) != 0u && dir.y > 0.0)
        mirrored = skyOpen(float3(dir.x, -dir.y, dir.z), horizon, night, sourceClamp.xyz, sharpen, has);
    return float4(gameFogOver(skyOver(whole, dir, horizon, night, sourceClamp.xyz, has, holeX, holeY, mirrored, holeF),
                              -dir.y), 1.0);
}

// 0.82, the skills' sparks (torches.cpp applyEmbers), added on: about each place a skill burns or shines (t1, two
// texels: its middle (target pixels) .xy, its size .z, strength .w; then its colour .rgb and kind .w - 1 fire, 0
// another) - footprint how many - a dozen sparks: a fire's embers rise, swaying, and die out; another skill's
// glints spread out around it and fade. sharpen the time, scale k.
float4 embers_ps(PresentOut i) : SV_Target {
    float2 p = i.pos.xy;
    float t = sharpen;
    float3 sum = float3(0.0, 0.0, 0.0);
    int count = int(footprint);
    [loop] for (int k = 0; k < count; ++k) {
        float4 s = tex1.Load(int3(2 * k, 0, 0));
        float2 d0 = p - s.xy;
        if (dot(d0, d0) > 9.0 * s.z * s.z) continue;
        float4 c = tex1.Load(int3(2 * k + 1, 0, 0));
        bool fire = c.w > 0.5;
        [unroll] for (int j = 0; j < 12; ++j) {
            float seed = hash12(float2(float(k) * 13.1, float(j) * 7.7));
            float phase = frac(t * (fire ? 0.55 : 0.8) * (0.7 + 0.6 * seed) + seed * 3.1);
            float2 jitter = float2(hash12(float2(seed, 1.3)), hash12(float2(seed, 7.9))) - 0.5;
            float2 pos;
            if (fire) {
                pos = s.xy + jitter * s.z * 1.4 + float2(sin(t * 2.3 + seed * 6.28) * s.z * 0.12, -phase * s.z * 2.2);
            } else {
                float a = seed * 6.28 + t * 0.6;
                pos = s.xy + jitter * s.z * 0.5 + float2(cos(a), sin(a) * 0.6) * phase * s.z * 1.3;
            }
            float size = (0.9 + 1.4 * hash12(float2(seed, 4.2))) * scale;
            float2 d = p - pos;
            float glow = exp(-dot(d, d) / (size * size)) * sin(phase * 3.14159);
            float3 colour = fire ? lerp(float3(1.0, 0.85, 0.45), c.rgb, phase)
                                 : lerp(float3(1.0, 1.0, 1.0), c.rgb, 0.6);
            sum += colour * glow * s.w;
        }
    }
    if (dot(sum, sum) < 1e-6) discard;
    return float4(sum, 1.0);
}

// 0.81, grass (ao.cpp applyGrass), before the characters are drawn: each pixel looks down the screen for a blade
// rooted below it that reaches up to it - a root on green ground (the picture's copy, t2), at a spot of the world
// that has a blade (its place on the ground, so the blades stay put as the camera moves), the nearest root (lowest on
// the screen) in front. The blades sway in the wind and lie down where a step was left lately (t1, as steps_ps reads
// it; footprint how many). twinX the blades' longest (target pixels), twinY how many (0-1), sharpen the time.
// 1.7: the trodden blades lean away from the step; twinW the share of flowers (flowers), sourceRect.y their colours
// (living::Place::flowers); twinH the dew (dew) glinting on the tips. 2.7.10: the gusts gone (too faint to see).
// 2.6.8 (R-9K2F6E: 22 ms on an HD 6570): the steps' hold read from their grid (footprint 1: t1, core/trample.hpp;
// fogColor its corner, one over a texel's side, texels a side) instead of up to 64 steps a pixel; the root's depth
// read once; the map's ground looked up only for a root that has a blade; uiPixels.z 2 (Direct3D 11) looks for roots
// on every second row only - a blade still found whole, its root a row higher or lower.
float4 trampleAt(float2 xz) {  // 2.6.8: the grid between its four texel centres around xz, past its edge the edge's
    float2 g = (xz - fogColor.xy) * fogColor.z - 0.5;
    int last = int(fogColor.w + 0.5) - 1;
    int2 i = int2(floor(g));
    float2 f = g - float2(i);
    int2 a = clamp(i, int2(0, 0), int2(last, last)), b = clamp(i + int2(1, 1), int2(0, 0), int2(last, last));
    float4 t00 = tex1.Load(int3(a.x, a.y, 0)), t10 = tex1.Load(int3(b.x, a.y, 0));
    float4 t01 = tex1.Load(int3(a.x, b.y, 0)), t11 = tex1.Load(int3(b.x, b.y, 0));
    return lerp(lerp(t00, t10, f.x), lerp(t01, t11, f.x), f.y);
}

float3 flowerColour(float pick, int palette) {
    float3 a = float3(0.98, 0.86, 0.25), b = float3(0.97, 0.96, 0.92), c = float3(0.72, 0.58, 0.92);  // a meadow
    if (palette == 1) { a = float3(0.92, 0.28, 0.18); b = float3(0.98, 0.62, 0.20); c = float3(0.98, 0.88, 0.40); }
    else if (palette == 2) { a = float3(0.98, 0.72, 0.82); b = float3(0.99, 0.93, 0.95); c = float3(0.90, 0.50, 0.70); }
    else if (palette == 3) { a = float3(0.95, 0.25, 0.55); b = float3(0.99, 0.60, 0.15); c = float3(0.98, 0.92, 0.30); }
    return pick < 0.4 ? a : pick < 0.75 ? b : c;
}

// 2.7.57: the picture there is green ground (the grass's test of a root, at its neighbours)
bool greenGround(int2 p, int2 last) {
    float3 c = sceneColor.Load(int3(clamp(p, int2(0, 0), last), 0)).rgb;
    return c.g >= c.r * 1.04 && c.g >= c.b * 1.15 && c.g >= 0.12;
}

// 3.0.5-beta.12 (the user: «1 и 2» - the grass 9-11 ms of a Radeon 610M's frame, nine roots of ten a pixel looked at
// thrown out by what their own place decides): grass_ps's tests of a root that its own place decides - the picture
// green ground there, not under the water, a blade at that spot of the world (its hash), the root near the blade's
// middle (a flower's head reaches further: grass_ps), not too small to see, a green patch round it, the map's own
// ground - and what grass_ps goes on with: its view place, its colour, the blade's cell, its nearness, its height
// before the steps tread it, whether a flower. grass_mask_ps puts it into a mask once a pixel; grass_ps reads the
// mask first (tex0) - the same blades, most of its work gone.
struct GrassRoot {
    float3 v;
    float3 rc;
    float2 id;
    float near;
    float height;
    bool flower;
};

// 3.0.5-beta.16: the parts of a root that grassRoot and grassRootAt both work out, one expression each - the root's
// place in the world, how near it is to its cell's blade's spot, whether a flower, the blade's height
float3 grassWorld(float3 v) {
    return v.x * float3(r0, r1, r2) + v.y * float3(r3, r4, r5) + v.z * float3(r6, r7, r8) + float3(r9, r10, r11);
}
float grassNear(float2 cell, float2 id) {
    float2 at = frac(cell) - (0.3 + 0.4 * float2(hash12(id + 11.3), hash12(id + 5.7)));
    return dot(at, at);
}
// 1.8.3: flowers in patches, a few in each (scattered over the whole field they were a speckle); 2.7.29: the
// patches' noise for a flower's root alone (an && of HLSL works both its sides out: for every root)
bool grassFlower(float2 id, float3 w) {
    bool flower = false;
    if (hash12(id + 31.7) < twinW) flower = valueNoise(w.xz * 0.07 + 3.3) > 0.72;
    return flower;
}
float grassHeight(float2 id, bool flower) { return (0.45 + 0.55 * hash12(id + 2.1)) * (flower ? 1.15 : 1.0); }

bool grassRoot(int2 root, int2 last, out GrassRoot g) {
    g = (GrassRoot)0;
    float rd = sceneDepth.Load(int3(root, 0));
    if (rd >= 0.99999) return false;
    g.rc = sceneColor.Load(int3(root, 0)).rgb;
    if (g.rc.g < g.rc.r * 1.04 || g.rc.g < g.rc.b * 1.15 || g.rc.g < 0.12) return false;  // not green ground
    g.v = viewFrom(root, rd);
    float3 w = grassWorld(g.v);
    // 2.7.2: none on a pond's or a river's bed - under the water (uiPixels.w its level, up is -y; none known: far
    // below): its green bed showed through the shallow water and grew blades over it (R-32CYUV, cmd_fild01)
    if (w.y > uiPixels.w) return false;
    float2 cell = w.xz * 2.0;  // a blade or none every half unit
    g.id = floor(cell);
    if (hash12(g.id) > twinY) return false;  // no blade here
    g.near = grassNear(cell, g.id);
    if (g.near > 0.2) return false;  // 2.7.29: off even a flower's head - before the patches' noise
    // 2.7.4: thinned out, then none, as the camera goes far back - a blade stands on a disc about a ninth of a unit
    // across, under a pixel there: its root came and went with every frame's jitter and the grass blinked
    float disc = 0.11 * f0 * scale / max(g.v.z, 1.0);  // the disc's radius in the picture's pixels
    if (hash12(g.id + 7.7) > smoothstep(0.8, 1.6, disc)) return false;
    g.flower = grassFlower(g.id, w);
    g.height = grassHeight(g.id, g.flower);
    if (!g.flower && g.near > 0.05) return false;  // a blade's own spot (a flower's head: up to 0.2, grass_ps)
    // 2.7.57 (the tester: «трава на брусчатке мигает когда идешь»): a root on a green patch, not a speck - the grass
    // painted in the paving's cracks is a few pixels across: as the camera moved by parts of a pixel they came and
    // went, and their blades with them. Green three of the game's pixels round it, each way.
    int reach = max(int(3.0 * scale + 0.5), 3);
    if (!greenGround(root + int2(reach, 0), last) || !greenGround(root - int2(reach, 0), last) ||
        !greenGround(root + int2(0, reach), last) || !greenGround(root - int2(0, reach), last))
        return false;
    // 2.2.1: on the map's own ground only - sourceClamp the cells' grid (its corner, one over a side, the cells across
    // + 1024 * down), t5 each cell's lowest and highest y: umbala's green decks and bridges stand above it (2.6.8:
    // looked up only for a root that has a blade - most have none)
    if (sourceClamp.z > 0.0) {
        int cellsAcross = int(fmod(sourceClamp.w, 1024.0) + 0.5), cellsDown = int(sourceClamp.w / 1024.0);
        int2 cellAt = int2(floor((w.xz - sourceClamp.xy) * sourceClamp.z));
        if (all(cellAt >= int2(0, 0)) && cellAt.x < cellsAcross && cellAt.y < cellsDown) {
            float2 cellSpan = mirrorTex.Load(int3(cellAt, 0)).rg;
            if (cellSpan.x > cellSpan.y || w.y < cellSpan.x - 0.75 || w.y > cellSpan.y + 0.75) return false;
        }
    }
    return true;
}

// 3.0.5-beta.16 (R-APBSRU: the grass 5.4 ms of a Radeon 610M's 24 on «Середні»): what grassRoot makes of a root,
// without its tests - for one the mask says passed them (the same picture and root: the same answers); grass_ps
// worked each marked root out whole again for every pixel above it
GrassRoot grassRootAt(int2 root) {
    GrassRoot g = (GrassRoot)0;
    g.rc = sceneColor.Load(int3(root, 0)).rgb;
    g.v = viewFrom(root, sceneDepth.Load(int3(root, 0)));
    float3 w = grassWorld(g.v);
    float2 cell = w.xz * 2.0;
    g.id = floor(cell);
    g.near = grassNear(cell, g.id);
    g.flower = grassFlower(g.id, w);
    g.height = grassHeight(g.id, g.flower);
    return g;
}

// 3.0.5-beta.12: each pixel as a blade's root, once: 1 where grassRoot finds one could stand (grass_ps then looks
// at it), 0 where none can. 3.0.5-beta.16: with the roots on every second row only (uiPixels.z 2: Direct3D 11's, a
// thinned grass's) half as tall - its row j the picture's row 2j (the odd rows' half of the work was never read)
float grass_mask_ps(PresentOut i) : SV_Target {
    int every = uiPixels.z > 1.5 ? 2 : 1;
    GrassRoot g;
    return grassRoot(int2(int(i.pos.x), int(i.pos.y) * every), int2(uiPixels.xy) - 1, g) ? 1.0 : 0.0;
}

// 3.0.5-beta.20 (the user: «делай 1 и 2» - the grass pass worked every pixel of a town's paving, a road, the sand,
// where no root can give a blade): the picture in tiles of 8 x 8 - grass_tiles_ps whether any pixel of a tile is a
// root the mask marked (r3 the mask's rows); grass_near_ps whether a tile's pixels can reach one - the tiles below
// within the longest blade and aside within the sway at its most (r0, r1 the tiles to the left and the right, r2
// below; t0 the tiles), written under the mask's rows of its texture; grass_ps leaves a pixel of a tile that cannot
// before anything else
float grass_tiles_ps(PresentOut i) : SV_Target {
    int every = uiPixels.z > 1.5 ? 2 : 1;
    int2 tile = int2(i.pos.xy);
    int rows = 8 / every, top = tile.y * rows, maskRows = int(r3), width = int(uiPixels.x);
    [loop] for (int y = top; y < top + rows && y < maskRows; ++y)
        [loop] for (int x = tile.x * 8; x < tile.x * 8 + 8 && x < width; ++x)
            if (tex0.Load(int3(x, y, 0)).r > 0.5) return 1.0;
    return 0.0;
}

float grass_near_ps(PresentOut i) : SV_Target {
    int maskRows = int(r3);
    int2 tile = int2(int(i.pos.x), int(i.pos.y) - maskRows);
    int2 tiles = int2((int(uiPixels.x) + 7) / 8, (int(uiPixels.y) + 7) / 8);
    int x0 = max(tile.x - int(r0), 0), x1 = min(tile.x + int(r1), tiles.x - 1);
    int y1 = min(tile.y + int(r2), tiles.y - 1);
    [loop] for (int y = tile.y; y <= y1; ++y)
        [loop] for (int x = x0; x <= x1; ++x)
            if (tex0.Load(int3(x, y, 0)).r > 0.5) return 1.0;
    return 0.0;
}

float4 grass_ps(PresentOut i) : SV_Target {
    int2 wp = int2(i.pos.xy);
    int2 last = int2(uiPixels.xy) - 1;
    int every = uiPixels.z > 1.5 ? 2 : 1;  // 2.6.8: every second row's roots only (the roots on the even rows)
    // 3.0.5-beta.20: a tile none of whose pixels can reach a marked root (grass_near_ps, under the mask's rows)
    int maskRows = (int(uiPixels.y) + every - 1) >> (every - 1);
    if (tex0.Load(int3(wp.x >> 3, maskRows + (wp.y >> 3), 0)).r < 0.5) discard;
    float here = sceneDepth.Load(int3(wp, 0));
    float hereZ = here >= 0.99999 ? 1e6 : viewDepth(here);
    int longest = int(twinX);
    float t = sharpen;
    // 1.7: the way the steps near here push the blades, along the screen (the view's x axis in the world: r0-r2).
    // 1.8.3: the wind's sway by the place in the world under the pixel, not by the pixel - by the pixel the waves
    // moved over the grass with the camera as one walked.
    // 1.9.9: how far the steps trod the grass down here, once a pixel (until 1.9.8 for every root it looked at: up
    // to 28 roots times 64 steps a pixel - the costliest effect, 1.3-3.2 ms at 4K)
    float lean = 0.0, swayPhase = 0.0, trod = 1.0;
    float windStrength = length(sourceRect.zw);
    float2 windWay = windStrength > 1e-4 ? sourceRect.zw / windStrength : float2(0.943, 0.33);
    // 1.22: the blades lean the wind's way on the screen (the view's x axis in the world: r0-r2)
    float windLean = windStrength * dot(float3(windWay.x, 0.0, windWay.y), float3(r0, r1, r2)) * 0.35;
    if (here < 0.99999) {
        float3 hv = viewAt(wp);
        float3 hw = hv.x * float3(r0, r1, r2) + hv.y * float3(r3, r4, r5) + hv.z * float3(r6, r7, r8) +
                    float3(r9, r10, r11);
        swayPhase = hw.x * 0.35 + hw.z * 0.22;
        if (footprint > 0.5) {  // 2.6.8: the steps' hold, from their grid
            float4 hold = trampleAt(hw.xz);
            lean = clamp(dot(float3(hold.x, 0.0, hold.y) * 2.0, float3(r0, r1, r2)), -1.0, 1.0);
            trod = hold.z;
        }
    }
    int first = longest - (every == 2 ? ((wp.y + longest) & 1) : 0);
    // 2.7.29: the sway's wave once a pixel, not at every root (the user: «можешь оптимизировать?» - the grass 3-5 ms
    // of a frame at 4K)
    float swayAll = (sin(t * 1.7 + swayPhase) * 0.25 + lean * 0.5 + windLean) * twinX;
    // 3.0.5-beta.12: grass_mask_ps's mask in tex0. 3.0.5-beta.17 (R-RAFYSB: beta.16's grass 0.9 ms dearer - with a
    // way without the mask beside the masked one in its loop, the old cards' compiler worked a marked root out both
    // ways): the masked way alone; without its mask the grass is not drawn (the renderers)
    [loop] for (int k = first; k >= 1; k -= every) {
        float up = float(k) / twinX;
        float sway = swayAll * up * up;
        int2 root = clamp(wp + int2(int(round(-sway)), k), int2(0, 0), last);
        // the mask's row of it (3.0.5-beta.16: every second row's - an odd row's root, the picture's last row clamped,
        // has none), then only what grassRoot makes of it
        if ((root.y & (every - 1)) != 0 || tex0.Load(int3(root.x, root.y >> (every - 1), 0)).r < 0.5) continue;
        GrassRoot g = grassRootAt(root);
        if (hereZ < g.v.z - 1.0) continue;  // something in front of the blade
        bool head = g.flower && up > g.height * 0.78;
        if (g.near > (head ? 0.2 : 0.05)) continue;
        float height = g.height * trod;  // trodden down
        if (up > height) continue;
        // 3.0.29-beta.10: fogEnable 1 the anime world's - an even blade, no dark specks over the meadow
        float3 colour = g.rc * (fogEnable != 0 ? lerp(0.88, 1.16, up / max(height, 1e-3))
                                               : lerp(0.65, 1.25, up / max(height, 1e-3)));
        if (head) colour = flowerColour(hash12(g.id + 17.9), int(sourceRect.y + 0.5)) * (0.75 + 0.4 * g.rc.g);
        if (twinH > 0.0 && up > height * 0.85) {  // a dew drop on the tip, now and then catching the sun
            float seed = hash12(g.id + 43.1);
            float glint = pow(saturate(sin(t * (0.9 + seed * 1.7) + seed * 40.0)), 24.0) * step(0.8, seed);
            colour = lerp(colour, float3(1.0, 1.0, 0.97), glint * twinH);
        }
        return float4(colour, 1.0);
    }
    discard;
    return float4(0.0, 0.0, 0.0, 0.0);
}
// 3.0.19-beta.33 (the owner: «кстати, я так траву в 3д и не увидел»; core/grass3d; ao.cpp applyGrass3d): the 3D
// view's grass as blades in the world - grass_ps's are lengths in the picture's pixels for the game's own distance. A
// grid round the eye, the world's own (twinX roots a side, twinY apart, twinH rings; twinW how many, 0-1): a root
// stands on what the picture shows there - its place seen at the ground cell's height (t5's span, as grass_ps keeps
// to the map's own ground) or the feet's, its height found along its upright line against the picture's depth; only
// on green ground (grass_ps's test), on the map's own, not under the water (uiPixels.w). It sways (sourceRect.zw the
// wind, sharpen the time) and the steps tread it (footprint 1: t1 the steps' grid, fogColor its corner, one over a
// texel, texels a side).
// 3.0.20-beta.47 (the owner's «делай 1-9», 1 - «Трава-луг»; R-YAB82P «трава гораздо лучше, но в 3д она не
// смотрится»: a brush of short straight triangles, all one height, the ground's own colour): the meadow (core
// grass3d). meadow_roots_ps finds each root once a frame - a texel of the roots' picture (twinX wide, a ring a band of
// twinX rows): r its height (the world's y), g its tuft's height (0: none), b the ground's colour round it (three
// bytes), a its hue, flower and the steps' push (three bytes). meadow_vs draws a tuft's blades from it: bent, of two
// or three links, the furthest ring's first and each ring's rows from the furthest (a near blade over a far one);
// meadow_ps darkens the root and lightens the tip. Beta.33-46 searched the root anew at each of a tuft's nine
// vertices.
struct BladeOut {
    float4 pos : SV_Position;
    float3 colour : TEXCOORD0;
    float viewZ : TEXCOORD1;
    float tip : TEXCOORD2;    // how far up the blade, 0-1
    float fade : TEXCOORD3;   // its alpha
    float4 head : TEXCOORD4;  // a flower's colour; a: 1 a clump with flowers (0: none)
    float2 uv : TEXCOORD5;    // 3.0.24-beta.111: on the cards' picture (core grass_card)
};
// How green a pixel is for a blade, 0 to 1: none below 0.96 of its red or 1.08 of its blue, all past 1.01 and 1.16 -
// prt_fild08's olive meadow in (its green 0.99-1.03 of its red), its sand out (0.94-0.96). 3.0.20-beta.26 (R-PKPE9D
// «впечатление что трава мигает»): a share, not a hard edge - beta.25's ran through the meadow, and a root whose pixel
// crossed it as the camera moved came and went
float bladeGreen(float3 c) {
    float a = min((c.g / max(c.r, 1e-4) - 0.96) / 0.05, (c.g / max(c.b, 1e-4) - 1.08) / 0.08);
    return saturate(min(a, (c.g - 0.08) / 0.04));
}
// 3.0.20-beta.26: a root by an edge (of the green ground, of its slope) grows and shrinks with how far inside it lies:
// its height's share by its chance p and its own number u (0-1) - all whole at p 1, none at 0
float bladeGrow(float p, float u) { return saturate((p * 1.15 - u) / 0.15); }
// 3.0.20-beta.47: the field's own shape by its noise (`clump` 0-1): a tuft's height from 1.6 in its bald spots to 4.6
// in its clumps (a character stands some 16 tall), three roots of four left in the bald spots
float bladeTall(float clump) { return 1.6 + 3.0 * clump * sqrt(clump); }
float bladeChance(float clump) { return 0.75 + 0.25 * clump; }
// ... its share by the green ground round it (its own place and four about it): none under a quarter, whole from 0.85 -
// the grass goes down to nothing at the green's edge, not ends in a wall
float bladeEdge(float greens) { return saturate((greens - 0.25) / 0.6); }
// 3.0.20-beta.58 (the owner: «когда двигаешься трава становится маленькой»): ... by the share of it the steps LEFT
// there (core/trample: 1 where no step fell) - whole where none trod, 0.4 where trodden flat
float bladeTrodden(float left) { return 0.4 + 0.6 * saturate(left); }
// 3.0.24-beta.128 (R-YVRSQ5 «висит в воздухе»: a pale veil of tufts over Payon's rock face): ... by its cell's slope
// (its heights' range across its side): whole to some 24 degrees, none past some 40 - on a steep face one half of a
// tuft's upright cards went into the rock and the other hung over it
float bladeFlat(float slope) { return 1.0 - smoothstep(0.45, 0.85, slope); }
// 3.0.20-beta.62 (the owner: «трава вдали дорисовывается»): ... by its distance - whole to the reach's half, none at
// its end: the field goes down into the ground's own picture, no tuft sprouts at its edge
float bladeTaper(float dist, float reach) { return 1.0 - smoothstep(reach * 0.5, reach * 0.97, dist); }
// 3.0.24-beta.126: a root on its ground whose colour is not green this frame keeps a tuft of no height, eased to as any
// other - a pale rock's pixel green one frame and not the next as the camera moved: the tuft whole and none
float bladeAlive(float tall) { return max(tall, 0.001); }
// a root's level - the times its half units' cell halves evenly both ways, at most the last ring's -; the level wanted
// `dist` from the centre, 0 up to `full` and one more each time it doubles; how much of a root of `level` stands there:
// whole up to its level, none a level past it (the last ones to the reach: bladeTaper)
uint bladeLevel(float2 cell, uint rings) {
    int2 c = int2(cell);
    return min(min(firstbitlow(uint(c.x)), firstbitlow(uint(c.y))), rings - 1u);
}
float bladeNeed(float dist, float full) { return dist <= full ? 0.0 : log2(dist / full); }
float bladePresence(uint level, float need, uint rings) {
    return level + 1u >= rings ? 1.0 : saturate(float(level) + 1.0 - need);
}
// 3.0.24-beta.126 (the owner on .125: «когда вожу возле нее камеру то она мигает»): a tuft fades over half its level's
// band, one after another by its own number - the camera behind stands 45 from the character and the first ring's finer
// tufts thin out 27-54 from the eye, round the character: one went whole to none over 9 % of its distance
float bladeFade(float presence, float own) { return saturate((presence - 0.5 * own) * 2.0); }
// 3.0.24-beta.112: a clump's third card gone before the first ring's edge: a clump crossing it keeps its cards
float thirdCard(float dist, float full) { return 1.0 - smoothstep(full * 1.25, full * 1.8, dist); }
// a card's width, `own` the tuft's own share of it (0-1)
float bladeWide(float own) { return 1.3 + 0.6 * own; }
// 3.0.24-beta.111: a card wider and a tuft taller a level wanted - the sparser clumps far off still cover
float cardWider(float need, uint rings) { return 1.0 + 0.6 * min(need, float(rings - 1u)); }
float tuftTaller(float need, uint rings) { return 1.0 + 0.35 * min(need, float(rings - 1u)); }
// 3.0.27-beta.80 (F194): a flowers' card so wide for its height that the round heads painted on it are not drawn out
// into buds
float flowerWide(float wide, float tall) { return max(wide, tall * 0.6); }
// 3.0.24-beta.126: a tuft at the camera (z off it) fades out over 2.5 before it is left out - it went whole as the
// camera came to it, a rock's grass by the camera pushed against the rock
float bladeClose(float z) { return saturate((z - nearZ - 1.0) / 2.5); }
// 3.0.24-beta.128 (the owner: «мигает именно по поверхности»): a card's point so far before the surface behind it -
// fading into it over 0.8, not cut whole 0.08 behind it: a stepped line where the cards go into the ground or a rock
// ran over the pixels as the camera moved
float bladeInto(float inFront) { return saturate((inFront + 0.08) / 0.88); }
// the root (its column and row on a ring's grid) of the clump drawn at this turn: row by row from the furthest, the
// rows across the way the eye looks; 3.0.20-beta.69: inside a row from the furthest too. 3.0.24-beta.114 (the owner on
// .113: «когда хожу мигает там где трава»): these rows again - .112's rings round the window's middle swapped some 3
// 600 overlapping neighbours each time the window moved a cell in a walk; the rows keep every neighbour's order
uint2 tuftAt(uint side, uint turn, float3 ahead) {
    uint a = turn % side, b = turn / side;
    uint column = ahead.x >= 0.0 ? side - 1u - a : a, row = ahead.z >= 0.0 ? side - 1u - b : b;
    if (abs(ahead.z) < abs(ahead.x)) {
        row = ahead.z >= 0.0 ? side - 1u - a : a;
        column = ahead.x >= 0.0 ? side - 1u - b : b;
    }
    return uint2(column, row);
}
// which corner of which card of which clump a vertex is (x its ring, y its clump, z the card, w the corner): the
// furthest ring's clumps first (a near card over a far one), three cards in the first ring and two further off, a card
// two triangles - bottom left, bottom right, top right; bottom left, top right, top left. The core's numbers
// (grass3d::kCardsNear, kCardsFar, kCardVertices: the draw's vertices)
uint4 cardCorner(uint id, uint side, uint rings) {
    uint ringVertices = side * side * 12u, outer = ringVertices * (rings - 1u);
    uint ring = 0u, local = id - outer;
    if (id < outer) {
        uint turn = id / ringVertices;
        ring = rings - 1u - turn;
        local = id - turn * ringVertices;
    }
    uint cards = ring == 0u ? 3u : 2u;
    uint within = local % (cards * 6u);
    return uint4(ring, local / (cards * 6u), within / 6u, within % 6u);
}
// the picture's colour at a place on it (target pixels) between its four pixels' middles round it - a root's colour
// glides as the camera moves, not jumps a pixel at a time (uiPixels.xy the picture's size)
float3 groundColourAt(float2 tp) {
    float2 p = clamp(tp - 0.5, float2(0.0, 0.0), max(uiPixels.xy - 2.0, float2(0.0, 0.0)));
    int2 i = int2(floor(p));
    float2 f = p - floor(p);
    float3 a = sceneColor.Load(int3(i, 0)).rgb, b = sceneColor.Load(int3(i + int2(1, 0), 0)).rgb;
    float3 c = sceneColor.Load(int3(i + int2(0, 1), 0)).rgb, d = sceneColor.Load(int3(i + int2(1, 1), 0)).rgb;
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float3 bladeView(float3 w) {  // the world -> the view (viewToWorld's rows the view's axes in the world)
    float3 d = w - float3(r9, r10, r11);
    return float3(dot(d, float3(r0, r1, r2)), dot(d, float3(r3, r4, r5)), dot(d, float3(r6, r7, r8)));
}

// three bytes in a float's 24 bits, whole
float packBytes(float3 b) { return b.x + b.y * 256.0 + b.z * 65536.0; }
float3 unpackBytes(float packed) {
    uint v = uint(packed);
    return float3(float(v & 255u), float((v >> 8u) & 255u), float((v >> 16u) & 255u));
}

// 3.0.20-beta.27 (R-TBD86F «когда идешь трава двигается не естественно»; the owner: «и трава не такая как вид
// сверху»): the top view's grass in the world (grass_ps) - a root at most every half unit of it, in its cell's own spot
// (grassNear's), there by the same chance (twinW: grass_ps's twinY), a flower in the same patches (uiPixels.z the
// flowers' share, sourceRect.y the map's palette). A ring the half units of its own step's corners alone (bladeLevel):
// a further ring's root the same root nearer, the finer ones growing in round it (bladePresence)
// 3.0.25-beta.4 (the owner 9.12 «делай все» - the seasons page's 8): under the winter's snow the picture is white - a
// root's ground told grassy by the map's cells (`cellGrass`: no road the map's makers painted there) where the snow
// lies on it (bright and grey: Lutie's colours, lit or in the shade). 3.0.29-beta.65: a hollow's blue (snowColour) is
// snow as well, a sand's warmth is not
float winterGreen(float3 c, float cellGrass) {
    float lo = min(c.r, min(c.g, c.b)), hi = max(c.r, max(c.g, c.b));
    float coloured = hi - lo - max(c.b - c.r, 0.0) * 0.6;
    return cellGrass * smoothstep(0.4, 0.6, lo) * 0.92 * saturate(1.0 - coloured * 5.0);
}
// 3.0.25-beta.17: a cell's texel (core trodden texels) past its painted road's soft edge (each 4 of it): its tread,
// plus 2 on a road the map's makers painted (as waysAt reads it)
float roadRest(float texel) {
    return texel - floor(texel * 0.25) * 4.0;
}
// 3.0.24-beta.120 (the owner: «трава когда ходишь блымает» - a root's height was found on the frame's picture, a pixel
// up or down each frame as the eye moved): the map's own ground's height (y) at `within` a cell (0-1 each way) by its
// corners, the same in every frame - t5's texel (core ground_cells::packed): its lowest height, its highest, then the
// corners over the lowest as two halves each - or all ones, the corners not known
bool cornersTold(float4 cell) { return asuint(cell.b) != 0xFFFFFFFFu; }
float cellGround(float4 cell, float2 within) {
    uint b = asuint(cell.b), a = asuint(cell.a);
    float c00 = cell.r + f16tof32(b & 0xFFFFu), c10 = cell.r + f16tof32(b >> 16);
    float c01 = cell.r + f16tof32(a & 0xFFFFu), c11 = cell.r + f16tof32(a >> 16);
    return lerp(lerp(c00, c10, within.x), lerp(c01, c11, within.x), within.y);
}
// 3.0.25-beta.4: the winter's dry grass between the snow, lit as the ground it stands on (`light`). 3.0.29-beta.67
// (TestHD 1.01, prt_fild08 in the 3D view): for the anime world's light paler - it made a mustard yellow of the other
float3 winterStraw(float light, bool anime) {
    return (anime ? float3(0.76, 0.70, 0.58) : float3(0.74, 0.64, 0.40)) * (0.55 + 0.5 * saturate(light));
}
// 3.0.29-beta.10: the anime world's blade of grass from its deep root (`tip` 0) to its light yellow tip (1).
// 3.0.29-beta.67: `frosted` the winter's (0-1), its root grey and its tip white
float3 animeBlade(float tip, float frosted) {
    return lerp(lerp(float3(0.52, 0.66, 0.62), float3(0.62, 0.61, 0.66), frosted),
                lerp(float3(1.26, 1.22, 0.92), float3(1.20, 1.20, 1.20), frosted), tip);
}
float4 meadow_roots_ps(PresentOut i) : SV_Target {
    float4 none = float4(0.0, 0.0, 0.0, 0.0);  // its g 0: no tuft there
    // 3.0.24-beta.122 (the owner: «поводи мышкой и увидишь мигание ... надо режче мышку водить»): its g under 0 - not
    // seen this frame (behind the eye, off the picture, its ground covered by a tree or a house): the hold keeps it as
    // it was (a quick turn grew a band of tufts from a third where the picture had just turned; a tree's edge sweeping
    // over the meadow withered and grew them back)
    float4 unseen = float4(0.0, -1.0, 0.0, 0.0);
    int2 at = int2(i.pos.xy);
    int side = max(int(twinX + 0.5), 1);
    int rings = max(int(twinH + 0.5), 1);
    int ring = at.y / side;
    if (ring >= rings || at.x >= side) return none;
    float step0 = max(twinY, 0.05);
    float pitch = step0 * float(1 << ring);
    float3 eye = float3(r9, r10, r11);
    // 3.0.24-beta.127 (the owner on .126: «мигает на скале»): the grid and its rings round the grass's centre (hole
    // 4-5, core view3d::grassCentre: behind, by the character), not the eye 45 off
    float2 centre = float2(holeG, holeUy);
    float2 cid = floor(centre / pitch) - float(side / 2) + float2(float(at.x), float(at.y - ring * side));
    float2 cell = cid * float(1 << ring);  // the root's half unit's cell - the same one in every ring
    if (hash12(cell) > twinW) return none;  // grass_ps's chance of a blade there
    float2 xz = (cell + 0.3 + 0.4 * float2(hash12(cell + 11.3), hash12(cell + 5.7))) * step0;  // grassNear's spot
    float full = float(side / 4) * step0;  // every root up to it (core Grid::fullTo)
    float reach = full * float(2 << ring);
    float dist = length(xz - centre);
    if (dist >= reach || dist < (ring > 0 ? reach * 0.5 : 0.0)) return none;  // past it, or the ring within's
    // 3.0.24-beta.126: every root of its ring's band found, whatever its level's presence there - meadow_vs fades
    // the tufts by it (bladeFade), and the hold keeps a faded one's height and colour for when it comes in
    // 3.0.20-beta.47: the field's own clumps and bald spots
    float clump = saturate((valueNoise(xz * 0.085) * 0.65 + valueNoise(xz * 0.2295 + 9.0) * 0.35 - 0.22) / 0.56);
    if (hash12(cell + 13.9) > bladeChance(clump)) return none;
    float y = eye.y + 13.0;  // the feet's, about (y down: the eyes 13 over them)
    bool cellKnown = false, cornersKnown = false;
    float2 span = float2(0.0, 0.0);
    if (sourceClamp.z > 0.0) {
        int cellsAcross = int(fmod(sourceClamp.w, 1024.0) + 0.5), cellsDown = int(sourceClamp.w / 1024.0);
        int2 cellAt = int2(floor((xz - sourceClamp.xy) * sourceClamp.z));
        // 3.0.24-beta.123 (the owner: «мигает ... дальняя трава, не та что под ногами»): the cells are the last frame's
        // ground, and the game works its far ground out one frame in 8 ([view3d] fast_ground) - far cells gone from
        // them seven frames of eight, their tufts withered and grew back. A root on a cell this frame does not name,
        // or off its grid, is not seen - held as it was
        if (!(all(cellAt >= int2(0, 0)) && cellAt.x < cellsAcross && cellAt.y < cellsDown)) return unseen;
        {
            float4 cellData = mirrorTex.Load(int3(cellAt, 0));
            span = cellData.rg;
            // 3.0.27-beta.79 (F188): ground where no grass grows (core ground_cells kBareFrom: paving, a hall, a
            // trodden path) - none stands there, and one that stood (its root by the last map's heights) withers
            if (span.x > 1.5e30) return none;
            if (span.x > span.y) return unseen;  // none of the ground noted in that cell this frame
            cellKnown = true;
            y = 0.5 * (span.x + span.y);
            if (cornersTold(cellData)) {  // 3.0.24-beta.120: the root stands on the map's own ground there
                y = cellGround(cellData, saturate((xz - sourceClamp.xy) * sourceClamp.z - float2(cellAt)));
                cornersKnown = true;
            }
        }
    }
    float2 size = uiPixels.xy;  // the picture's (targetSize here the roots' own)
    float2 tp = float2(0.0, 0.0);
    // 3.0.20-beta.28 (the owner: «когда водишь мышкой в 3д режиме трава то пропадает то появляется»): a root off the
    // picture - a near blade's, hundreds of pixels tall on it, its root under the bottom edge - left its blade out:
    // the edges went over the roots as the camera turned. Off the picture it stands on its cell's ground (its heights'
    // middle; its foot unseen), its colour the picture's nearest - while its blade may still reach the picture
    float3 q = bladeView(float3(xz.x, y, xz.y));
    if (q.z <= nearZ) return unseen;  // behind the eye
    float2 tq = float2(q.x / q.z * f0 + cx, q.y / q.z * f1 + cy) * scale + 0.5 + float2(jitterX, jitterY);
    bool rooted = false, off = !(all(tq >= 0.0) && all(tq < size));
    float edge = -1e30;  // where its line leaves the picture's bottom, its ground under it (y down)
    if (cornersKnown) {  // 3.0.24-beta.120: on the map's own ground - no search on the picture
        float reachOff = 9.0 / q.z * max(f0, f1) * scale;  // a blade's most on the picture, leaning
        if (off && (any(tq < -reachOff) || any(tq > size + reachOff))) return unseen;
        rooted = true;
        tp = off ? clamp(tq, float2(1.0, 1.0), size - 2.0) : tq;
        if (!off) {  // 3.0.24-beta.122: its ground covered (a tree, a house before it): not seen
            float rawRoot = sceneDepth.Load(int3(int2(tp), 0));
            if (rawRoot < 0.99999 && viewDepth(rawRoot) < q.z - (2.0 + 0.03 * q.z)) return unseen;
        }
    } else if (!off) {
        // 3.0.20-beta.35 (R-G8FGSV «прямо форму она меняет постоянно»): its height by halves along its upright line
        // between its cell's heights - where the picture's surface crosses it, a pixel up or down at most.
        // 3.0.20-beta.41 (the audit): a point of the line is under the ground only where the picture's surface lies
        // near in front of it - as far as the ground over it can (the way to it by its steepness); something nearer
        // than that (a wall, a ridge, a crown before it) hides it, and the search goes on down. As many halves as
        // bring it within half a pixel there (a steep cell near by: twelve, not seven)
        float top = cellKnown ? span.x - 1.0 : y - 60.0, bottom = cellKnown ? span.y + 1.0 : y + 60.0;
        float top0 = top;
        float pixelWorld = q.z / (f1 * scale);  // a pixel's height at the root, world units
        float away = max(length(xz - eye.xz), 1.0);
        int halves = clamp(int(ceil(log2((bottom - top) / max(0.5 * pixelWorld, 0.008)))), 4, 12);
        bool over = false;  // a point of the line over its ground (or hidden) met
        float lies = 0.0;   // how far before the last point under the ground the picture's surface lies
        [loop] for (int k = 0; k < halves; ++k) {
            float mid = 0.5 * (top + bottom);
            float3 m = bladeView(float3(xz.x, mid, xz.y));
            if (m.z <= nearZ + 0.01) return none;
            float2 mp;
            if (!viewToPixelIn(m, size, mp)) {  // off the picture: towards the root's own place on it
                off = true;
                if (mp.y > tq.y) bottom = mid;
                else top = mid;
                continue;
            }
            float raw = sceneDepth.Load(int3(int2(mp), 0));
            float before = raw >= 0.99999 ? -1.0 : m.z - viewDepth(raw);  // the surface before it (under 0: behind)
            float steep = max(abs(mid - eye.y) / away, 0.05);
            float most = ((mid - top0) + 1.0 + 1.5 * pixelWorld) / steep + 0.3;
            if (before >= 0.0 && before <= most) {  // its own ground before it: under the ground
                bottom = mid;
                rooted = true;
                lies = before;
            } else {  // the picture further there (in the air), or something nearer in the way: on down
                top = mid;
                over = true;
            }
        }
        if (rooted && over) {
            // the ground itself met, not an edge of something nearer the line passes behind: the surface before the
            // last point under it as near as the ground's own lie lets it be (its cell's tilt known: by that)
            float yb = 0.5 * (top + bottom);
            float tilt = cellKnown ? (span.y - span.x) * sourceClamp.z : 0.3;
            float steepEnd = max(abs(yb - eye.y) / away - tilt, 0.03);
            rooted = lies <= ((bottom - top) + 1.5 * pixelWorld) / steepEnd + 0.3;
            if (rooted) {
                y = yb;
                viewToPixelIn(bladeView(float3(xz.x, y, xz.y)), size, tp);
            }
        } else {
            rooted = false;
        }
        if (!rooted) {
            if (!off) return unseen;  // no ground of its seen there: hidden, covered down all its line (.122: held)
            edge = bottom;          // in the air down to the picture's edge: its ground under it
        }
    }
    if (!rooted) {  // its ground off the picture: its cell's middle, never over the edge its line leaves by
        float reachPx = 9.0 / q.z * max(f0, f1) * scale;  // a blade's most on the picture, leaning
        if (!cellKnown || any(tq < -reachPx) || any(tq > size + reachPx)) return unseen;
        y = max(0.5 * (span.x + span.y), edge);
        tp = clamp(tq, float2(1.0, 1.0), size - 2.0);
    }
    // 3.0.24-beta.106 (the owner 30.11: «когда двигаешься то трава мигает» - payon's river bank; frames in a row: the
    // tufts on its steep moss and by its water in and out from frame to frame as the camera moved): by the water's
    // edge a tuft going down to nothing over 1.5 units, not cut whole as its found height crossed the level; on a
    // slope steeper than some 30 degrees fewer and shorter, none past some 50 (a cliff's face: its root's height found
    // anew each frame came and went there)
    float dry = saturate((uiPixels.w - y) / 1.5);  // the water's level (up is -y)
    if (dry <= 0.0) return none;  // under the water
    if (cellKnown && (y < span.x - 0.75 || y > span.y + 0.75)) return none;  // a deck, a bridge over the ground
    float flatness = cellKnown ? bladeFlat((span.y - span.x) * sourceClamp.z) : 1.0;
    if (flatness <= 0.0) return none;  // a cliff's face
    // 3.0.20-beta.26 (R-PKPE9D «впечатление что трава мигает»): its colour between the pixels round it, how green a
    // chance against its own
    float3 rc = groundColourAt(tp);
    float green = bladeGreen(rc);
    // 3.0.25-beta.4: the winter (sourceRect.x the snow lying; tex0 the map's cells, holeUz by holeF, core trodden
    // texels - a painted road's tread + 2; core trodden kCellSide 5 units): the snow's straw, sparser
    float winter = sourceRect.x;
    float cellGrass = 1.0;
    if (winter > 0.0) {
        if (holeUz > 0.5) {
            int2 most = int2(int(holeUz + 0.5), int(holeF + 0.5)) - 1;
            int2 ci = int2(floor(xz / 5.0 + floor(float2(holeUz, holeF) * 0.5)));
            bool painted = roadRest(tex0.Load(int3(ci, 0)).x) >= 1.5;  // 3.0.25-beta.17: past the soft edge
            cellGrass = all(ci >= int2(0, 0)) && all(ci <= most) && !painted ? 1.0 : 0.0;
        }
        green = max(green, winterGreen(rc, cellGrass)) * lerp(1.0, 0.4, saturate(winter * 1.6));
    }
    float growGreen = bladeGrow(green, hash12(cell + 21.7));
    // 3.0.24-beta.126 (the owner on .125: «когда трава на скале и когда вожу возле нее камеру то она мигает и бывает
    // меняет свой размер»): a root on its own ground whose pixel is not green this frame stays, its tuft of no height
    // (bladeAlive) eased to as any height - a pale rock's light streaks lie at the edge of green, its pixel
    // green one frame and not the next as the camera moved: the tuft withered and sprouted. Off the picture the
    // colour is the edge's, not its own: held
    if (off && growGreen <= 0.0) return unseen;
    // 3.0.20-beta.47: the ground round the root, four places kEdgeOff from it (where the picture shows the ground
    // there, not something standing before it) - the blades its colour, not one texel's; by the share of green the
    // grass goes down to nothing at the green's edge (bladeEdge)
    float3 sum = rc;
    float greens = green, count = 1.0;
    [unroll] for (int n = 0; n < 4; ++n) {
        float2 aside = (n == 0 ? float2(1.0, 0.0) : n == 1 ? float2(-1.0, 0.0) : n == 2 ? float2(0.0, 1.0)
                                                                                         : float2(0.0, -1.0)) * 1.6;
        float3 v = bladeView(float3(xz.x + aside.x, y, xz.y + aside.y));
        float2 np;
        float seen = viewToPixelIn(v, size, np) ? 1.0 : 0.0;
        np = clamp(np, float2(0.0, 0.0), size - 1.0);
        float rawThere = sceneDepth.Load(int3(int2(np), 0));
        seen *= rawThere < 0.99999 && abs(viewDepth(rawThere) - v.z) <= 2.0 + 0.03 * v.z ? 1.0 : 0.0;
        float3 there = groundColourAt(np);
        sum += there * seen;
        greens += (winter > 0.0 ? max(bladeGreen(there), winterGreen(there, cellGrass)) : bladeGreen(there)) * seen;
        count += seen;
    }
    float byEdge = bladeEdge(greens / count);
    rc = lerp(rc, sum / count, 0.8);
    if (winter > 0.0) {  // 3.0.25-beta.4: dry straw, lit as the snow round it
        // 3.0.29-beta.67: fogEnable 1 under the anime world's light (this pass alone)
        rc = lerp(rc, winterStraw(dot(rc, float3(0.299, 0.587, 0.114)), fogEnable != 0), saturate(winter * 1.6));
    } else if (sourceRect.y > 0.0) {  // 3.0.25-beta.7 (the seasons page's 11): the bright autumn's blades yellow
        float3 gold = float3(0.80, 0.68, 0.30) * (0.6 + 0.8 * saturate(dot(rc, float3(0.299, 0.587, 0.114))));
        rc = lerp(rc, gold, saturate(sourceRect.y) * 0.55);
    }
    // the top view's flower (grassFlower: in patches, a few in each); none in the winter
    bool flower = hash12(cell + 31.7) < uiPixels.z && valueNoise(xz * 0.07 + 3.3) > 0.72 && winter <= 0.0;
    // the steps' hold: pushed away from the step (.xy), the share of its height left there (.z - 1 where no step fell)
    float3 hold = float3(0.0, 0.0, 1.0);
    if (footprint > 0.5) hold = trampleAt(xz).xyz;
    float gridReach = full * float(1 << rings);  // the grass's reach (core Grid::reach)
    float taper = bladeTaper(dist, gridReach);
    if (taper <= 0.0) return none;
    // 3.0.24-beta.125 (the owner: «когда иду трава как будто вырастает впереди»): the tuft its whole height whatever
    // its distance - the field's thinning far off (its level's presence) and the reach's end (taper) by its cards'
    // coverage in meadow_vs, not by a height that grew out of the ground as one walked up
    // 3.0.24-beta.126: its height but for its green share (bladeAlive below) and the level wanted where it stands -
    // meadow_vs takes that by the eye's distance as it draws (tuftTaller): a root held unseen kept the
    // height of where the eye had been, and grew or shrank as it was seen again
    float base = (0.7 + 0.3 * hash12(cell + 2.1)) * bladeTall(clump) * (flower ? 1.1 : 1.0) * bladeTrodden(hold.z) *
                 dry * bladeGrow(flatness, hash12(cell + 8.8)) *  // 3.0.24-beta.106: by the water, on a slope
                 lerp(1.0, 0.55, saturate(winter * 1.6));          // 3.0.25-beta.4: lower in the winter
    if (base < 0.05) return none;
    float tall = bladeAlive(base * growGreen * byEdge);
    float hue = valueNoise(xz * 0.045 + float2(20.0, 5.0));  // the field's patches of lighter and darker green
    float3 marks = float3(floor(saturate(hue) * 127.0 + 0.5) * 2.0 + (flower ? 1.0 : 0.0),
                          floor(saturate(hold.x * 0.5 + 0.5) * 255.0 + 0.5),
                          floor(saturate(hold.y * 0.5 + 0.5) * 255.0 + 0.5));
    return float4(y, tall, packBytes(floor(saturate(rc) * 255.0 + 0.5)), packBytes(marks));
}
// 3.0.24-beta.108 (the owner 30.11: «на стебле травы мигает цвет» - payon's bush by the totems, under DLAA, even
// standing still), 3.0.24-beta.110 (the owner: «не вижу траву» - .109 put this into meadow_roots_ps after its own root,
// and the players' compiler (FXC) gave up on it: «internal error: compilation aborted unexpectedly»): the roots held
// from frame to frame, a pass of its own - this frame's roots as meadow_roots_ps found them (tex0) and the last
// frame's held ones (tex1) into the held ones the tufts are drawn from. The same root (its cell of the world's grid)
// a texel the eye's move away there (holeX, holeY the last eye, holeH 1 while it holds): found
// both times on one surface, its colour a fifth and its tuft's height a third of this frame's (a twentieth and a
// sixteenth now); not there the last time, it sprouts at 0.3 of its height; not found now, it keeps 0.85 of its last.
// Under DLSS's jitter the picture round a root on a mottled texture changed from
// frame to frame, its neighbours seen and not, and some roots were found every other frame: colours and tufts blinked
float4 meadow_hold_ps(PresentOut i) : SV_Target {
    int2 at = int2(i.pos.xy);
    float4 now = tex0.Load(int3(at, 0));
    if (holeH <= 0.5) return now;
    int side = max(int(twinX + 0.5), 1);
    int rings = max(int(twinH + 0.5), 1);
    int ring = at.y / side;
    float step0 = max(twinY, 0.05);
    float pitch = step0 * float(1 << ring);
    float2 centre = float2(holeG, holeUy);  // 3.0.24-beta.127: the grass's centre now, holeX-Y the last one
    float2 cid = floor(centre / pitch) - float(side / 2) + float2(float(at.x), float(at.y - ring * side));
    float2 cell = cid * float(1 << ring);
    float2 xz = (cell + 0.3 + 0.4 * float2(hash12(cell + 11.3), hash12(cell + 5.7))) * step0;
    // 3.0.24-beta.126 (the owner on .125: «когда вожу возле нее камеру то она мигает»): the
    // same root in the last frame's grid - in whichever ring's band it lay then (meadow_roots_ps's bands, the same
    // sums), its texel there. .112 took a root crossing between two rings as this frame's whole, and one not seen as it
    // crossed - its ground behind a rock's edge, a tree - was lost until seen again: a tuft gone as the camera swung.
    // Not in the last grid at all: this frame's whole
    float full = float(side / 4) * step0;
    float reach = full * float(2 << ring), inner = ring > 0 ? reach * 0.5 : 0.0;
    float dNow = length(xz - centre), dLast = length(xz - float2(holeX, holeY));
    if (!(dNow < reach && dNow >= inner)) return now;  // not this ring's root now (none): no ghost of it withering
    int was = -1;
    [unroll] for (int k = 0; k < 4; ++k)
        if (was < 0 && k < rings && dLast < full * float(2 << k)) was = k;
    if (was < 0) return now;
    if (int(bladeLevel(cell, uint(rings))) < was) return now;
    float pitchWas = step0 * float(1 << was);
    int2 lt = int2(cell / float(1 << was) - (floor(float2(holeX, holeY) / pitchWas) - float(side / 2)));
    if (any(lt < int2(0, 0)) || any(lt >= int2(side, side))) return now;
    float4 before = tex1.Load(int3(lt.x, lt.y + was * side, 0));
    float4 held = now;
    // 3.0.24-beta.120 (the owner: «трава когда ходишь блымает»): the colour a twentieth of this frame's (a second or so
    // to follow the light, not a blink as the eye moves over the pixels round the root), the base eased as the height
    // (the roots on cells with no corners known still found on the picture), a root missed one frame withering slowly
    if (now.g < 0.0) {
        held = before;  // 3.0.24-beta.122: not seen this frame - as it was (none stays none, a tuft its tuft)
    } else if (now.g > 0.0 && before.g > 0.0) {
        if (abs(before.r - now.r) < 1.0) {  // the same surface: eased (another one there now: a root of its own)
            float3 rc = lerp(unpackBytes(before.b), unpackBytes(now.b), 0.05);
            // 3.0.24-beta.126: its height a sixteenth a frame (a third followed a pale
            // rock's pixel's green share from frame to frame - the tuft swung by half its height)
            held = float4(lerp(before.r, now.r, 0.3), lerp(before.g, now.g, 0.06), packBytes(floor(rc + 0.5)), now.a);
        }
    } else if (now.g > 0.0) {
        // sprouting (3.0.24-beta.122: not seen the last frame - whole, into the picture as it is)
        if (before.g == 0.0) held = float4(now.r, now.g * 0.3, now.b, now.a);
    } else if (before.g * 0.85 >= 0.05) {
        held = float4(before.r, before.g * 0.85, before.b, before.a);  // withering
    }
    return held;
}

BladeOut meadow_vs(uint id : SV_VertexID) {
    BladeOut o;
    o.pos = float4(2.0, 2.0, 2.0, 1.0);  // off the picture: no card
    o.colour = float3(0.0, 0.0, 0.0);
    o.viewZ = 0.0;
    o.tip = 0.0;
    o.fade = 0.0;
    o.head = float4(0.0, 0.0, 0.0, 0.0);
    o.uv = float2(0.0, 0.0);
    // 3.0.24-beta.111 (the owner: «огромные стебли, не выглядит как трава, толстые очень» - way Б of
    // uaro.kiev.ua/docs/grass-3d/, «пучки-картинки»): a clump of crossed cards, each a picture of many thin blades
    // (core grass_card), where the meadow's root stands
    uint side = max(uint(twinX + 0.5), 1u);
    uint rings = max(uint(twinH + 0.5), 1u);
    uint4 corner = cardCorner(id, side, rings);
    uint ring = corner.x, card = corner.z, k = corner.w;
    float sideOf = k == 0u || k == 3u || k == 5u ? -1.0 : 1.0;
    float upOf = k == 2u || k == 4u || k == 5u ? 1.0 : 0.0;
    uint2 stood = tuftAt(side, corner.y, float3(r6, r7, r8));
    uint column = stood.x, row = stood.y;
    float4 root = tex0.Load(int3(int(column), int(row + ring * side), 0));
    float tall = root.y;
    if (tall <= 0.0) return o;
    float step0 = max(twinY, 0.05);
    float3 eye = float3(r9, r10, r11);
    float2 centre = float2(holeG, holeUy);  // 3.0.24-beta.127: the grid round the grass's centre (meadow_roots_ps)
    float2 cid = floor(centre / (step0 * float(1u << ring))) - float(side / 2u) + float2(float(column), float(row));
    float2 cell = cid * float(1u << ring);
    float2 xz = (cell + 0.3 + 0.4 * float2(hash12(cell + 11.3), hash12(cell + 5.7))) * step0;
    float y = root.x;
    float full = float(side / 4u) * step0;
    float dist = length(xz - centre);
    float need = bladeNeed(dist, full);
    float3 rc = unpackBytes(root.z) / 255.0;
    float3 marks = unpackBytes(root.w);
    float hue = floor(marks.x * 0.5) / 127.0;
    bool flower = fmod(marks.x, 2.0) > 0.5;
    float2 hold = marks.yz / 255.0 * 2.0 - 1.0;
    if (abs(hold.x) < 0.01 && abs(hold.y) < 0.01) hold = float2(0.0, 0.0);  // a byte's half step is no push
    // the card: its way along the ground (the clump's cards evenly round), its width and its height (0.8 of the tuft's)
    float fc = float(card);
    float own = hash12(cell + float2(fc * 3.7, fc * 1.3) + 2.9);
    // 3.0.24-beta.112: the cards 60 degrees apart in every ring
    float turnBy = hash12(cell + 7.3) * 3.14159 + fc * 1.0471976;
    float2 along = float2(cos(turnBy), sin(turnBy));
    float wide = bladeWide(hash12(cell + 3.3)) * cardWider(need, rings);
    // 3.0.24-beta.126: taller by the eye's distance now - it was in the held height, of where the eye had been when the
    // root was last seen
    float h = tall * 0.8 * (0.85 + 0.3 * own) * tuftTaller(need, rings);
    if (h < 0.05) return o;
    // 3.0.27-beta.80 (F194): the first two cards of a clump with flowers bear heads (60 degrees apart: from wherever
    // one looks, one of them does not stand edge-on)
    bool blooms = flower && card < 2u;
    if (blooms) wide = flowerWide(wide, h);
    // 3.0.24-beta.125 (the owner: «когда иду трава как будто вырастает впереди»): the field's thinning far off (the
    // roots' presence by their level, meadow_roots_ps's growKeep), the reach's end (taper) and the third card's going
    // (thirdCard) by the cards' coverage - the tufts came in growing out of the ground as one walked up to them
    float presence = bladePresence(bladeLevel(cell, rings), need, rings);
    float coming = bladeFade(presence, hash12(cell + 4.4)) * bladeTaper(dist, full * float(1u << rings));
    if (card == 2u) coming *= thirdCard(dist, full);
    if (coming <= 0.01) return o;
    // its top edge leans: the wind in waves over the field, a little flutter of its own, the steps' push, a little
    // its own way across
    float2 wind = sourceRect.zw + float2(0.05, 0.04);
    float2 way = normalize(wind);
    float wave = dot(xz, way) * 0.09 - sharpen * 1.4 +
                 1.7 * sin(dot(xz, float2(-way.y, way.x)) * 0.05 + sharpen * 0.2);
    float2 lean = wind * ((0.15 + 0.30 * (0.5 + 0.5 * sin(wave))) * h);
    lean += float2(sin(sharpen * 1.3 + own * 6.2832), cos(sharpen * 1.1 + own * 4.4)) * (0.03 * h);
    lean += hold * (1.2 * h);
    lean += float2(-along.y, along.x) * ((own - 0.5) * 0.35 * h);
    float over2 = dot(lean, lean) / max(h * h, 1e-4);
    float droop = min(0.4, 0.5 * over2);  // the further it leans the lower its top
    // the clump in front of the eye whole: none of its cards (all the card's corners agree)
    float rootZ = bladeView(float3(xz.x, y, xz.y)).z;
    if (rootZ <= nearZ + 1.0) return o;
    float topZ = bladeView(float3(xz.x + lean.x, y - h * (1.0 - droop), xz.y + lean.y)).z;
    if (topZ <= nearZ + 0.5) return o;
    float close = bladeClose(min(rootZ, topZ + 0.5));
    float3 at = float3(xz.x + along.x * wide * 0.5 * sideOf, y, xz.y + along.y * wide * 0.5 * sideOf);
    at += float3(lean.x, -h * (1.0 - droop), lean.y) * upOf;
    float3 v = bladeView(at);
    // the picture: one of its two variants side by side, flipped or not, by the clump's own numbers
    float variant = hash12(cell + float2(fc * 5.1, 9.9)) < 0.5 ? 0.0 : 0.5;
    float u = sideOf < 0.0 ? 0.0 : 1.0;
    if (hash12(cell + float2(fc * 2.3, 4.1)) < 0.5) u = 1.0 - u;
    o.uv = float2(variant + u * 0.5, 1.0 - upOf);
    // each card a little its own, the field's patches of hue
    o.colour = rc * (0.95 + 0.10 * own) * (0.9 + 0.2 * hue);
    o.tip = upOf;
    o.fade = coming * close;
    if (blooms)  // the heads (the picture's R) in the map's colours
        o.head = float4(flowerColour(hash12(cell + 17.9), int(sourceRect.y + 0.5)) * (0.75 + 0.4 * rc.g), 1.0);
    float2 px = float2(v.x / v.z * f0 + cx, v.y / v.z * f1 + cy) * scale + 0.5 + float2(jitterX, jitterY);
    o.pos = float4(px.x * 2.0 / targetSize.x - 1.0, 1.0 - px.y * 2.0 / targetSize.y, 0.5, 1.0);
    o.viewZ = v.z;
    return o;
}

float4 meadow_ps(BladeOut i) : SV_Target {
    // 3.0.24-beta.111 (way Б): the cards' picture (core grass_card; t1, s1 a linear sampler with mips) - G the blades'
    // shade (dark at their roots, light to their tips), A their coverage - by the root's colour. 3.0.27-beta.80 (F194):
    // over them, on a card that bears flowers, the heads - R their coverage, B their hearts'
    float4 card = tex1.Sample(samp1, i.uv);
    float heads = card.r * i.head.a;
    float covered = heads + card.a * (1.0 - heads);
    float raw = sceneDepth.Load(int3(int2(i.pos.xy), 0));
    float sceneZ = raw >= 0.99999 ? 1e6 : viewDepth(raw);
    float soft = bladeInto(sceneZ - i.viewZ);
    if (soft <= 0.0) discard;  // something nearer in front of it
    float a = covered * i.fade * soft;
    if (a < 0.02) discard;
    // 3.0.24-beta.124: only the nearest blade laid where one covers the pixel (meadow_near_ps's, t5; holeZ 1 while it
    // is there) - the cards' overlaps no longer by the order they are drawn in
    if (holeZ > 0.5 && i.viewZ > mirrorTex.Load(int3(int2(i.pos.xy), 0)).r + 0.05) discard;
    float3 c = i.colour * (0.25 + 0.95 * card.g) * (0.94 + 0.10 * i.tip);
    // 3.0.29-beta.10: fogEnable 1 the anime world's - from a deep root to a light yellow tip, their own shade soft
    if (fogEnable != 0) {
        float tip = smoothstep(0.05, 0.95, 1.0 - i.uv.y);
        c = i.colour * animeBlade(tip, saturate(sourceRect.x * 1.6)) * (0.55 + 0.62 * card.g);  // .67: the winter's
    }
    if (heads > 0.0) {  // by how much of the pixel each has: far off the flowers melt into the grass, none blinks
        float3 heart = float3(0.86, 0.60, 0.14) * (0.75 + 0.4 * i.colour.g);
        c = (c * card.a * (1.0 - heads) + i.head.rgb * (card.r - card.b) + heart * card.b) / covered;
    }
    return float4(c, a);
}

// 3.0.24-beta.124 (the owner: «мигает», «надо режче мышку водить ... медленно не мигает»): the nearest blade each pixel
// shows, before the blades are laid. They are laid by their alpha in rows across the way the eye looks
// (tuftAt), and the rows turn with the view: at a diagonal every overlapping pair swapped its order at once and the
// meadow blinked - a quick turn of the mouse crossed the diagonals again and again. Here: a card's depth where its
// blade covers the pixel (half its coverage and more), the least of them kept (its target's blend MIN; cleared far)
float meadow_near_ps(BladeOut i) : SV_Target {
    float4 card = tex1.Sample(samp1, i.uv);
    float raw = sceneDepth.Load(int3(int2(i.pos.xy), 0));
    float sceneZ = raw >= 0.99999 ? 1e6 : viewDepth(raw);
    float soft = bladeInto(sceneZ - i.viewZ);  // 3.0.24-beta.128: as meadow_ps's
    float heads = card.r * i.head.a;           // 3.0.27-beta.80: as well
    if ((heads + card.a * (1.0 - heads)) * i.fade * soft < 0.5) discard;
    return float4(i.viewZ, 0.0, 0.0, 0.0);
}

// 3.0.19-beta.40 (the owner's «делаем все по порядку»: in the 3D view the weather fell as flat layers over the
// picture; core/weather3d, weather.cpp applyWeather3d): the 3D view's weather - particles in the world round the eye.
// A box the world's own (twinY a side, twinW high: from 15 under the eye up) they repeat in - each its place by its
// number, falling sourceRect.z units a second (y down), blown sourceRect.xy so far, wrapped into the box round the
// eye; a quad each turned to the camera (rain: a streak along its fall - fogColor.xy the wind's way, units a second -
// sourceRect.w long), twinH its half size, footprint its alpha. twinX the kind (weather_ps's: 1 snow, 2 rain, 3
// leaves, 5 pollen, 6 dust - lit by the picture's copy t2 under it), sharpen the time; the depth's copy t3 hides one
// behind what is nearer. Nearer than the game's near plane too: the flakes pass the eyes.
struct FlakeOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float viewZ : TEXCOORD1;
    float3 colour : TEXCOORD2;
    float alpha : TEXCOORD3;
    float spin : TEXCOORD4;
};

float2 flakePixel(float3 v) {  // a view point -> the target's pixel (grass3d_vs's)
    return float2(v.x / v.z * f0 + cx, v.y / v.z * f1 + cy) * scale + 0.5 + float2(jitterX, jitterY);
}

float4 flakeClip(float2 px) {
    return float4(px.x * 2.0 / targetSize.x - 1.0, 1.0 - px.y * 2.0 / targetSize.y, 0.5, 1.0);
}

FlakeOut weather3d_vs(uint id : SV_VertexID) {
    FlakeOut o;
    o.pos = float4(2.0, 2.0, 2.0, 1.0);  // off the picture: none
    o.uv = float2(0.0, 0.0);
    o.viewZ = 0.0;
    o.colour = float3(1.0, 1.0, 1.0);
    o.alpha = 0.0;
    o.spin = 0.0;
    uint n = id / 6u, k = id % 6u;
    uint corner = k == 0u ? 0u : (k == 1u || k == 4u) ? 1u : (k == 2u || k == 3u) ? 2u : 3u;  // 0 1 2, 2 1 3
    float2 c2 = float2(corner == 1u || corner == 3u ? 1.0 : -1.0, corner >= 2u ? 1.0 : -1.0);
    int kind = int(twinX + 0.5);
    float side = max(twinY, 1.0), high = max(twinW, 1.0);
    float3 box = float3(side, high, side);
    float fn = float(n);
    float3 h = float3(hash12(float2(fn, 1.37)), hash12(float2(fn, 7.91)), hash12(float2(fn, 3.17)));
    float t = sharpen;
    float3 eye = float3(r9, r10, r11);
    float3 p = h * box + float3(sourceRect.x, sourceRect.z * t, sourceRect.y);  // falling (y down) and blown
    float ph = hash12(float2(fn, 5.53)) * 6.2832;
    if (kind == 1) p.xz += float2(sin(t * 0.9 + ph), cos(t * 0.7 + ph * 1.3)) * 0.6;  // a flake sways
    if (kind == 3) p.xz += float2(sin(t * 1.1 + ph), cos(t * 0.8 + ph * 0.7)) * 1.5;  // a leaf drifts
    if (kind >= 5) p += float3(sin(t * 0.37 + ph), 0.5 * sin(t * 0.23 + ph * 1.7), cos(t * 0.29 + ph * 0.3)) * 1.2;
    float3 low = eye - float3(side * 0.5, high - 15.0, side * 0.5);
    float3 rel = p - low;
    rel -= box * floor(rel / box);
    float3 w = low + rel;
    float fade = 1.0 - smoothstep(0.3 * side, 0.5 * side, length(w.xz - eye.xz));
    if (fade <= 0.0) return o;
    float3 v = bladeView(w);
    if (v.z <= 1.0) return o;
    float alpha = kind == 1 ? 0.85 : kind == 2 ? 0.4 : kind == 3 ? 0.92 : kind == 5 ? 0.55 : 0.35;
    float3 colour = kind == 2   ? float3(0.78, 0.83, 0.92)
                    : kind == 5 ? float3(1.0, 0.95, 0.75)
                    : kind == 6 ? float3(0.85, 0.80, 0.70)
                                : float3(1.0, 1.0, 1.0);
    if (kind == 3)
        colour = h.x < 0.4 ? float3(0.86, 0.45, 0.13) : h.x < 0.75 ? float3(0.58, 0.36, 0.16) : float3(0.62, 0.66, 0.2);
    if (kind == 5) alpha *= 0.55 + 0.45 * sin(t * (0.8 + h.y) + h.x * 20.0);  // catching the light, now and then
    float2 px = flakePixel(v);
    if (kind == 6) {  // the dust shows in the light under it (weather_ps's weatherLight)
        int2 at = clamp(int2(px), int2(0, 0), int2(targetSize) - int2(1, 1));
        float3 under = sceneColor.Load(int3(at, 0)).rgb;
        float l = dot(under, float3(0.299, 0.587, 0.114));
        alpha = min(alpha * (0.3 + 2.1 * smoothstep(0.12, 0.55, l)), 0.8);
        colour = lerp(colour, saturate(under * 1.6 + 0.35), 0.6);
    }
    float nearFade = saturate((v.z - 1.0) / 2.0);  // none sharp at the eye
    float want = twinH / v.z * f0 * scale;          // its half size in pixels
    if (kind == 2) {  // a streak along its fall
        float3 way = normalize(float3(fogColor.x, max(sourceRect.z, 1.0), fogColor.y));
        float3 a = bladeView(w - way * sourceRect.w * 0.5), b = bladeView(w + way * sourceRect.w * 0.5);
        if (a.z <= 1.0 || b.z <= 1.0) return o;
        float2 pa = flakePixel(a), pb = flakePixel(b);
        float2 dir = pb - pa;
        float len = length(dir);
        dir = len > 1e-3 ? dir / len : float2(0.0, 1.0);
        float wide = max(want, 0.6 * scale);
        float2 across = float2(-dir.y, dir.x) * wide;
        o.pos = flakeClip((c2.y < 0.0 ? pa : pb) + across * c2.x);
        o.uv = float2(c2.y, c2.x);  // along, across
        o.alpha = alpha * fade * nearFade * min(1.0, want / wide) * footprint;
    } else {
        float size = want * (kind == 3 ? 1.6 : 1.0);
        float r = max(size, 0.8 * scale);
        o.pos = flakeClip(px + c2 * r);
        o.uv = c2;
        float share = size / r;  // under a pixel: fainter, not smaller
        o.alpha = alpha * fade * nearFade * share * share * footprint;
        o.spin = t * 2.1 + ph;
    }
    o.viewZ = v.z;
    o.colour = colour;
    return o;
}

float4 weather3d_ps(FlakeOut i) : SV_Target {
    float raw = sceneDepth.Load(int3(int2(i.pos.xy), 0));
    float sceneZ = raw >= 0.99999 ? 1e6 : viewDepth(raw);
    if (sceneZ < i.viewZ - 0.05) discard;  // something nearer in front of it
    int kind = int(twinX + 0.5);
    float2 uv = i.uv;
    float shape;
    if (kind == 2) {
        shape = exp(-uv.y * uv.y * 2.5) * saturate(1.2 - abs(uv.x));  // a streak, fading at its ends
    } else if (kind == 3) {
        // 3.0.24-beta.103 (the owner's frame 30.11 in payon: brown discs hanging in the sky): a leaf - pointed at both
        // ends, a darker vein along it, its width turning as it tumbles
        float turn = max(abs(sin(i.spin)), 0.2);
        float along = uv.y / 0.9;
        float wide = turn * 0.5 * saturate(1.0 - along * along);
        float across = abs(uv.x) / max(wide, 0.001);
        shape = (1.0 - smoothstep(0.7, 1.0, across)) * (abs(along) < 1.0 ? 1.0 : 0.0);
        float a3 = saturate(shape) * i.alpha;
        if (a3 < 0.004) discard;
        return float4(i.colour * (0.72 + 0.28 * smoothstep(0.0, 0.2, across)), a3);
    } else {
        shape = exp(-dot(uv, uv) * 2.6);  // a soft round flake, a mote
    }
    float a = saturate(shape) * i.alpha;
    if (a < 0.004) discard;
    return float4(i.colour, a);
}

// 1.7, the ground of the living world (ao.cpp applyGroundLife), before the characters, blended over by its alpha:
// twinX sand drifting over desert ground in the wind (sand_drift); twinY (3.0.25-beta.3) the trodden paths (tex1 their
// cells, twinH a cell's side, sourceClamp.xy their size); twinW the walls of a damp cave with water running
// down them where light falls (wet_walls); 2.7.45: the snow's glints (twinY) gone. sharpen the time;
// r0-r11 the view -> the world; the picture's copy t2.
// 3.0.25-beta.4 (the owner 9.12 «делай все» - the seasons page's 1, 4): the winter's snow lying at a place of the world
// by its amount (core seasons Look snow: 0.25 patches, 0.7 all of it) - ground_life_ps's drifts, steps_ps's prints in
// them alone; `shift` moves the edge (less in deep shade)
float winterCover(float2 xz, float amount, float shift) {
    float drift = valueNoise(xz * 0.045) * 0.55 + valueNoise(xz * 0.16 + 4.1) * 0.3 + valueNoise(xz * 0.6 + 9.3) * 0.15;
    float edge = 1.0 - saturate(amount * 1.45);
    return smoothstep(edge - 0.1, edge + 0.1, drift + shift);
}
// 3.0.25-beta.39: the wind's ripples' phase at `xz` - one a ridge, the ridges across the wind's way `wd` (crests along
// its side) 12 units (some two cells and a half) apart, winding along their length as the approved mock-up's, the
// next ones alike
float ripplePhase(float2 xz, float2 wd) {
    float along = dot(xz, wd), side = dot(xz, float2(-wd.y, wd.x));
    float bend = valueNoise(float2(side * 0.04, along * 0.01) + 2.7) * 1.6 +
                 valueNoise(float2(side * 0.11, along * 0.03) + 6.1) * 0.3;
    return along / 12.0 + bend;
}

// 3.0.25-beta.4: the map's cells (tex1, a .gat cell a texel, core trodden_paths texels: x its tread 0-1 - plus 2 on a
// road the map's makers painted, past each 4 the painted roads' soft edge -, y its ground's height) blended from the
// four round `cell` (in cells, a cell's middle at a whole number): x the tread, y how much of it painted road, z the
// ground's height (past the cells the nearest one's on their edge), w 1 over them. Each texel's road mark is taken
// apart from its tread before the blending
float4 waysAt(float2 cell) {
    int2 most = int2(sourceClamp.xy) - 1;
    int2 c0 = int2(floor(cell));
    float2 f = cell - float2(c0);
    int2 a0 = clamp(c0, int2(0, 0), most), a1 = clamp(c0 + 1, int2(0, 0), most);
    float2 s00 = tex1.Load(int3(a0.x, a0.y, 0)).xy, s10 = tex1.Load(int3(a1.x, a0.y, 0)).xy;
    float2 s01 = tex1.Load(int3(a0.x, a1.y, 0)).xy, s11 = tex1.Load(int3(a1.x, a1.y, 0)).xy;
    float4 marks = float4(s00.x, s10.x, s01.x, s11.x);
    marks -= floor(marks * 0.25) * 4.0;  // 3.0.25-beta.17: the soft edge's (roadSoftAt) off
    float4 roads = step(1.5, marks);
    float4 weigh = float4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y);
    float inside = all(c0 >= int2(-1, -1)) && all(c0 <= most) ? 1.0 : 0.0;
    return float4(dot(marks - 2.0 * roads, weigh) * inside, dot(roads, weigh) * inside,
                  dot(float4(s00.y, s10.y, s01.y, s11.y), weigh), inside);
}
// 3.0.25-beta.16: the painted roads' mark (tex1's x past 1.5, core trodden_paths) blended from the four cells round
// `cell` (in cells, as ground_life_ps's own) - the winter's roads looked up aside of the point. 3.0.25-beta.17: their
// soft edge (each 4 of tex1's x a 255th of it: the painted cells blurred, core trodden kRoadSoft), not the cells' mark
float roadSoftAt(float2 cell) {
    int2 most = int2(sourceClamp.xy) - 1;
    int2 c0 = int2(floor(cell));
    float inside = all(c0 >= int2(-1, -1)) && all(c0 <= most) ? 1.0 : 0.0;
    float2 f = cell - float2(c0);
    // 3.0.28-beta.2: the four round it at once (was four reads), past the edge the edge's own: (0,1) (1,1) (1,0) (0,0)
    float4 marks = tex1.GatherRed(samp0, float2(c0 + 1) / sourceClamp.xy);
    float4 weigh = float4((1.0 - f.x) * f.y, f.x * f.y, f.x * (1.0 - f.y), (1.0 - f.x) * (1.0 - f.y));
    return dot(floor(marks * 0.25) / 255.0, weigh) * inside;
}

// 3.0.25-beta.35 (the owner 11.12 on the drifts page /docs/snow-drifts/): the drifts (core snowdrifts) and the
// painted roads' soft edge (each 4 of tex1's x, as roadSoftAt's) at `cell` (in cells, as ground_life_ps's own), a
// quadratic B-spline over the 3x3 cells round it: smooth over the cells' borders, their slopes too - no steps where
// the light falls across them. 3.0.25-beta.38 (the .37 check over the MCP 11.12: narrow but faint): `wall` the drift's
// place by the walls, the trees, the rocks and the cliffs (tex1 .z, core snowdrifts packPlace, each of the nine
// unpacked before weighing: the distance's B-spline as straight as a wall's face) - x the distance from the nearest
// obstacle's face, yz its slope a cell, w the reach there; `post` the posts' heaps (.w; x the share of a full drift,
// yz its slope); `road` the soft edge, its slope (x east, y north)
void driftsAt(float2 cell, out float4 wall, out float3 post, out float3 road) {
    int2 most = int2(sourceClamp.xy) - 1;
    int2 c = int2(floor(cell + 0.5));
    float2 t = cell - float2(c);
    float3 wx = float3(0.5 * (0.5 - t.x) * (0.5 - t.x), 0.75 - t.x * t.x, 0.5 * (0.5 + t.x) * (0.5 + t.x));
    float3 wy = float3(0.5 * (0.5 - t.y) * (0.5 - t.y), 0.75 - t.y * t.y, 0.5 * (0.5 + t.y) * (0.5 + t.y));
    float3 dx = float3(t.x - 0.5, -2.0 * t.x, t.x + 0.5);
    float3 dy = float3(t.y - 0.5, -2.0 * t.y, t.y + 0.5);
    wall = float4(0.0, 0.0, 0.0, 0.0);
    post = float3(0.0, 0.0, 0.0);
    road = float3(0.0, 0.0, 0.0);
    [unroll] for (int j = 0; j < 3; ++j) {
        [unroll] for (int k = 0; k < 3; ++k) {
            float4 s = tex1.Load(int3(clamp(c + int2(k - 1, j - 1), int2(0, 0), most), 0));
            float3 weigh = float3(wx[k] * wy[j], dx[k] * wy[j], wx[k] * dy[j]);
            float steps = floor(s.z * (1.0 / 256.0));  // the distance's 64ths from -2, the reach's 127.5ths under them
            wall += float4((steps * (1.0 / 64.0) - 2.0) * weigh, (s.z - steps * 256.0) * (1.0 / 127.5) * weigh.x);
            post += s.w * weigh;
            road += floor(s.x * 0.25) / 255.0 * weigh;
        }
    }
    float inside = all(c >= int2(-1, -1)) && all(c <= most + 1) ? 1.0 : 0.0;
    wall.w *= inside;
    post *= inside;
    road *= inside;
}

// 3.0.25-beta.38 (the .37 check over the MCP 11.12: narrow but faint, a third of the approved mock-up's white by the
// walls): a drift's snow by its place, the mock-up's own profile - how near a point `off` (cells) lies to the face of
// what heaps it: 1 there and inside it, 0 at the drift's reach and past it, or where nothing reaches -, and how much of
// the ground is covered so near to it: three quarters by the face (its grain a quarter through, .36), then thinning
float driftNear(float off, float reach) { return reach > 0.02 ? saturate(1.0 - off / max(reach, 1e-3)) : 0.0; }
float driftOver(float nearness) { return 0.75 * min(1.0, 1.25 * pow(nearness, 1.6)); }

// 3.0.25-beta.41 (the owner 11.12 «да, ёлку оставь зелёной»): how far w lies in Lutie's tree's cone (core holiday
// crownAt, the same numbers): stage0.xy its trunk's foot along the ground, stage1.x its height, stage1.y its size, as
// floats (0: none on the map)
float treeCrown(float3 w) {
    float size = asfloat(stage1.y);
    if (size <= 0.0) return 0.0;
    float h = (asfloat(stage1.x) - w.y) / size;
    float r = length(w.xz - float2(asfloat(stage0.x), asfloat(stage0.y))) / size;
    float reach = max(57.0 - 44.0 * (h - 10.0) / 110.0, 12.0);
    return smoothstep(6.0, 10.0, h) * (1.0 - smoothstep(122.0, 126.0, h)) * (1.0 - smoothstep(reach, reach + 4.0, r));
}

// 3.0.27-beta.51 (F87; core/snow_hold): the ground at the world's xz by tex0 - a texel a cell of ours and the
// neighbours', its corners' heights and holds; colorKey the cells across | down << 16 (0: none bound), alphaTest and
// fogEnable twice the cell the world's 0 lies at, footprint a unit in cells. x: how much of the snow the ground holds
// by its slope, y: whether what stands at the height y is that ground (1; a model over it, a wall's face, off the
// grid: 0 - farther off, at z, its height less exact), z: how much of a makers' black pit it is; 3.0.27-beta.52: w its
// height there (1e5: none known). 3.0.27-beta.53 (F104: the slopes past the map's edge in hard rectangular steps of
// snow): with no ground there the land's own, by its cells two of the ground's a side, their header (cells across and
// down, the land's cell the ground's 0 begins at) in the row under the ground's; the pit then how near one is
float4 snowHeld(float2 xz, float y, float z) {
    int2 cells = int2(colorKey & 0xFFFFu, colorKey >> 16);
    float2 at = xz * footprint + float2(alphaTest, fogEnable) * 0.5;
    int2 cell = int2(floor(at));
    float nearPit = 0.0;
    float2 f = at - float2(cell);
    float4 weigh = float4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y);
    float4 texel = float4(0.0, 0.0, 0.0, 0.0), steps = float4(64000.0, 0.0, 0.0, 0.0), low = texel;
    if (all(cell >= 0) && all(cell < cells)) {
        texel = tex0.Load(int3(cell, 0));
        steps = floor(texel / 256.0);
        low = texel - steps * 256.0;
        if (steps.x >= 64000.0) nearPit = dot(low, weigh) / 127.0;
    }
    if (steps.x >= 64000.0) {  // no ground: the land past it
        float4 land = tex0.Load(int3(0, cells.y, 0));
        at = at * 0.5 + land.zw;
        cell = int2(floor(at));
        if (any(cell < 0) || any(cell >= int2(land.xy))) return float4(1.0, 0.0, nearPit, 1e5);
        f = at - float2(cell);
        weigh = float4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y);
        texel = tex0.Load(int3(cell.x, cells.y + 1 + cell.y, 0));
        steps = floor(texel / 256.0);
        low = texel - steps * 256.0;
        if (steps.x >= 64000.0) return float4(1.0, 0.0, nearPit, 1e5);
    }
    float4 pits = step(127.5, low);
    float4 h = steps / 8.0;
    float range = max(max(h.x, h.y), max(h.z, h.w)) - min(min(h.x, h.y), min(h.z, h.w));
    float height = dot(h, weigh);
    float off = abs(height - y) / (3.0 + 0.3 * range + 0.004 * z);
    return float4(dot(low - pits * 128.0, weigh) / 127.0, 1.0 - smoothstep(1.0, 1.6, off),
                  max(dot(pits, weigh), nearPit), height);
}

// 3.0.27-beta.58 (F125; the winter round Einbroch and Rachel: the neighbours' land lower than our water bare, the
// beds under their higher waters white): the height the snow stops at at the world's xz (up is -y) - on our own map
// its water's one line (sourceRect.y, the grass's), past it the water's that lies there, 1e9 where none does (core
// snowhold::addWaters): under the land's cells two of them a texel across and down, eased between the cells
// with water (their waters let down to each other's levels). uiMode our own map's cells across | down << 12; 0: none
// told (Direct3D 11, no land drawn past the map) - the one line everywhere (over them the snow's tone: snowTone)
float snowLine(float2 xz) {
    uint cells = uiMode & 0xFFFFFFu;
    float2 own = float2(cells & 0xFFFu, cells >> 12);
    float2 at = xz * footprint;
    if (cells == 0u || all(abs(at) * 2.0 <= own)) return sourceRect.y;
    int down = int(colorKey >> 16);
    float4 land = tex0.Load(int3(0, down, 0));
    at = (at + float2(alphaTest, fogEnable) * 0.5) * 0.5 + land.zw - 0.5;
    int2 first = int2(floor(at));
    float2 f = at - float2(first);
    float sum = 0.0, weigh = 0.0, wet = 0.0;
    [unroll] for (int k = 0; k < 4; ++k) {
        int2 cell = first + int2(k & 1, k >> 1);
        bool off = any(cell < 0) || any(cell >= int2(land.xy));
        float4 lines = tex0.Load(int3(cell.x >> 1, down + 1 + int(land.y) + (cell.y >> 1), 0));
        float2 two = (cell.y & 1) != 0 ? lines.zw : lines.xy;
        float level = off ? 1e9 : (cell.x & 1) != 0 ? two.y : two.x;
        float2 part = float2((k & 1) != 0 ? f.x : 1.0 - f.x, (k >> 1) != 0 ? f.y : 1.0 - f.y);
        float share = level < 1e8 ? part.x * part.y : 0.0;
        sum += share * level;
        weigh += share;
        if (level < 1e8 && all(part >= 0.5)) wet = 1.0;
    }
    return wet > 0.0 ? sum / weigh : 1e9;
}

// 3.0.27-beta.52 (F100): how the point at the height y (up is -y, the far bend taken back)
// stands to the ground under it - x how far over it (a roof), y how far from it either way (what lies on the ground).
// byCells: the ground by our own .gat cells, `inside` false: past them, the nearest one's on their edge; drawn: the
// ground as it is drawn there (snowHeld's w). A neighbour's cliff over our edge's level was a roof, white facet by
// facet
float2 standOf(float y, float byCells, bool inside, float drawn) {
    float over = inside ? byCells - y : 0.0, off = abs(byCells - y);
    if (drawn < 8000.0) {
        over = inside ? min(over, drawn - y) : drawn - y;
        if (!inside) off = abs(drawn - y);
    }
    return float2(over, off);
}

// an octave of the snow's ragged edge on a slope: waves 1 / `often` units long, down the slope too; none where a pixel
// spans half of one
// 3.0.28-beta.1 (core/snow_light): the picture's light for the winter's snow in two small pictures, so that each pixel
// of the snow reads it once. The first, a quarter of the size: x the brighter of each pair across the place (a stone's
// joints, a tile's grain swept over as the snow lies over them), y the plain mean
float4 snow_light_down_ps(PresentOut i) : SV_Target {
    const float3 lw = float3(0.299, 0.587, 0.114);
    float2 c = i.pos.xy * 4.0, t = 1.0 / uiPixels.xy;
    float reach = 4.0 * max(scale, 1.0), soft = 0.0, mean = 0.0;
    [unroll] for (int k = 0; k < 4; ++k) {
        float2 across = float2(cos(float(k) * 0.785398), sin(float(k) * 0.785398)) * reach;
        soft += max(dot(sceneColor.SampleLevel(samp0, (c + across) * t, 0).rgb, lw),
                    dot(sceneColor.SampleLevel(samp0, (c - across) * t, 0).rgb, lw));
        float2 corner = float2((k & 1) != 0 ? 1.0 : -1.0, (k & 2) != 0 ? 1.0 : -1.0);
        mean += dot(sceneColor.SampleLevel(samp0, (c + corner) * t, 0).rgb, lw);
    }
    return float4(soft * 0.25, mean * 0.25, 0.0, 1.0);
}
// The second, an eighth of that: the mean over a disc a fifth of the picture's height round the place (was three rings)
float4 snow_light_wide_ps(PresentOut i) : SV_Target {
    float2 c = i.pos.xy * 8.0, t = 1.0 / uiPixels.zw;
    float reach = 0.05 * uiPixels.y, sum = 0.0;
    [unroll] for (int k = 0; k < 16; ++k) {
        float ang = float(k) * 2.399963;
        float2 at = c + float2(cos(ang), sin(ang)) * (sqrt((float(k) + 0.5) / 16.0) * reach);
        sum += tex0.SampleLevel(samp0, at * t, 0).y;
    }
    return float4(sum / 16.0, 0.0, 0.0, 1.0);
}
// Both in one, a quarter of the size: x the light at the place spread evenly, y the light round it
float4 snow_light_ps(PresentOut i) : SV_Target {
    float2 t = 1.0 / uiPixels.zw;
    float reach = max(scale, 1.0), at = 0.0, round4 = 0.0;
    [unroll] for (int k = 0; k < 9; ++k) {
        int2 o = int2(k % 3, k / 3) - 1;
        float weigh = (o.x == 0 ? 0.5 : 0.25) * (o.y == 0 ? 0.5 : 0.25);
        at += tex0.SampleLevel(samp0, (i.pos.xy + float2(o) * reach) * t, 0).x * weigh;
    }
    float2 most;
    tex1.GetDimensions(most.x, most.y);
    [unroll] for (int j = 0; j < 4; ++j) {
        float2 o2 = float2((j & 1) != 0 ? 0.5 : -0.5, (j & 2) != 0 ? 0.5 : -0.5);
        round4 += tex1.SampleLevel(samp0, (i.pos.xy / 8.0 + o2) / most, 0).x;
    }
    // 3.0.28-beta.2: z the noise of snowNoise, a texel a point of its grid, the last row and column the first again
    int2 grid = int2(uiPixels.zw) - 1, cell = int2(i.pos.xy);
    return float4(at, round4 * 0.25, hash12(float2(cell.x < grid.x ? cell.x : 0, cell.y < grid.y ? cell.y : 0)), 1.0);
}
// 3.0.28-beta.2: valueNoise's own for the snow's looks, read ready from the small picture (mirrorTex.z) - some twenty
// of them worked out for every pixel were the snow's cost (a third of a frame without DLSS on an RTX 5060 Ti)
float snowNoise(float2 p) {
    float2 size;
    mirrorTex.GetDimensions(size.x, size.y);
    float2 i = floor(p), f = p - i, u = f * f * (3.0 - 2.0 * f);
    i -= floor(i / (size - 1.0)) * (size - 1.0);
    return mirrorTex.SampleLevel(samp0, (i + 0.5 + u) / size, 0).z;
}

// 3.0.29-beta.65: how high the broad waves the wind laid in the snow stand at the world's xz (the approved page's) -
// some nine cells from one to the next, twice as long across the wind, wandering
float snowWaves(float2 xz) {
    float2 at = float2(xz.x * 0.87 + xz.y * 0.5, xz.y * 0.87 - xz.x * 0.5) * 0.2;  // along the wind, across it: cells
    float aside = (snowNoise(xz / 45.0 + float2(4.4, 6.1)) - 0.5) * 5.0;
    return snowNoise(float2((at.x + aside) / 8.5 + 3.1, at.y / 17.0 + 8.2)) +
           0.2 * snowNoise(float2((at.x + aside * 0.6) / 4.2 + 11.7, at.y / 9.0 + 1.4));
}
// and how they take the light (snowColour's wave; its spread 0.4): by their slope over a cell toward the sun (toSun,
// up is -y), its way leant across them - a light along the waves would show none; in the anime world in broad tones
float snowRelief(float2 xz, float3 toSun, bool drawn) {
    const float2 kWind = float2(0.867, 0.498);
    float level = length(toSun.xz);
    float2 way = level > 1e-3 ? toSun.xz / level : kWind;
    way = normalize(way + (dot(way, kWind) < 0.0 ? -1.2 : 1.2) * kWind);
    float r = clamp((snowWaves(xz) - snowWaves(xz + way * 5.0)) * 8.5, -1.0, 1.0);
    if (drawn) r = 0.45 * r + 0.55 * (smoothstep(0.10, 0.55, r) - smoothstep(0.10, 0.55, -r));
    return r;
}

// 3.0.29-beta.66: how much of the waves lies at a place - on the ground alone once the map's cells tell it (onGround),
// eased in with them (cellsIn, sourceClamp.w); till they come, and where there are none, everywhere: they are but a
// light in the snow (.65: none at all without the cells)
float wavesHere(float onGround, float cellsIn) { return lerp(1.0, onGround, saturate(cellsIn)); }
// 3.0.29-beta.66 (the live check of .65 on Prontera's square against the approved page): the ground's grain through the
// snow - the white snow lay at the top of the picture's light, where the anime world and the grading press it flat; a
// tone lies lower, and a quarter of the grain drew every joint of the paving through it, four times as dark as before
float snowGrain(uint tone) { return (tone & 3u) == 0u ? 0.25 : (tone & 4u) != 0u ? 0.065 : 0.18; }
// and a road's packed snow: darker than the white snow by seven hundredths, than a tone, darker itself, by half of it -
// a town's paving is all a road, and the page's colours were chosen on it
float3 packedSnow(uint tone) { return (tone & 3u) == 0u ? float3(0.93, 0.925, 0.92) : float3(0.965, 0.962, 0.958); }
// 3.0.29-beta.66 (the live check of .65, prt_fild08): the earth showing through a road's packed snow - in the anime
// world a grey brown: its own ochre, made richer by the painting after, lay in the snow as yellow stains
float3 earthShown(uint tone, float3 c) {
    if ((tone & 4u) == 0u) return c;
    return lerp(c, dot(c, float3(0.299, 0.587, 0.114)) * float3(1.02, 0.985, 0.96), 0.7);
}

float snowRag(float3 w, float often, float pixel) {
    return (valueNoise(w.xz * often + often * 13.0 + w.y * often * 0.6) - 0.5) * saturate(1.6 - pixel * often * 2.0);
}

// winterCover by the ready noise
float snowCover(float2 xz, float amount, float shift) {
    float drift = snowNoise(xz * 0.045) * 0.55 + snowNoise(xz * 0.16 + 4.1) * 0.3 + snowNoise(xz * 0.6 + 9.3) * 0.15;
    float edge = 1.0 - saturate(amount * 1.45);
    return smoothstep(edge - 0.1, edge + 0.1, drift + shift);
}

// 3.0.25-beta.11: how much of the snow lies at the height y (up is -y) over the water's line there: none under it,
// whole a unit over it
float snowOver(float y, float waterAt) { return 1.0 - saturate(y - waterAt + 1.0); }
// how much of a roof what stands so far over the ground is: none to 10 units, whole from 18
float roofShare(float over) { return smoothstep(10.0, 18.0, over); }
// 3.0.28-beta.1 (Alberta over the MCP 27.12): how much of the snow a roof holds - by its slope at the point and a few
// pixels round it, ragged: over the ridge it was cut by a straight line
float roofHold(float up, float roundUp, float rag) { return smoothstep(0.3, 0.6, 0.5 * (up + roundUp) + 0.3 * rag); }
// 3.0.25-beta.6: the soft darker line along a roof's edge, by how far the picture steps away to the point's left,
// right, above and below (`steps`, shares of its distance). 3.0.29-beta.67 (TestHD 1.01, prt_fild08: the snowed crowns
// all over little rings and crosses - each hole between their leaves had its line): `beyond` the steps a little
// farther on - where the same height is there again it is a hole, and has none
float eaveLine(float4 steps, float4 beyond) {
    float4 edge = smoothstep(0.015, 0.05, steps) * smoothstep(0.008, 0.02, beyond);
    return max(max(edge.x, edge.y), max(edge.z, edge.w));
}
// 3.0.28-beta.1: a green leaf hanging down is frosted (a palm's tips stood bright green among the white ones); an
// upright one (a banner) is not
float leafFrost(float up, float green) { return 0.8 * smoothstep(0.04, 0.30, up) * green; }
// 3.0.28-beta.29 (Payon behind its gate 29.12: the turf a house stands on white above, its bank a bare green slab in
// the snow): the snow on a turfed bank `over` the ground a little - green or olive, no wood nor thatch, sloping
float turfSnow(float3 c, float up, float over) {
    float turf = smoothstep(0.24, 0.38, (c.g - c.b) / max(c.g, 0.02)) * smoothstep(0.90, 0.96, c.g / max(c.r, 0.02));
    return 0.92 * turf * smoothstep(0.08, 0.17, up) * smoothstep(0.2, 0.7, over) * (1.0 - smoothstep(8.0, 14.0, over));
}
// 1.20: the green ground by the season - `dry` autumn's and winter's straw in it, `lush` spring's. 3.0.29-beta.67
// (TestHD 1.01, Hugel's mountains: the slopes the snow does not hold lime green in the anime world's winter): with a
// snow made for that world's light (`tone`, snowTone) more than half of their green out of it
float3 groundGreen(float3 c, float dry, float lush, uint tone) {
    float luma = dot(c, float3(0.299, 0.587, 0.114));
    float3 to = lerp(c, float3(luma * 1.2, luma * 1.05, luma * 0.55), dry * 0.7);
    to = lerp(to, c * float3(0.9, 1.12, 0.88), lush * 0.6);
    if ((tone & 4u) != 0u) to = lerp(to, luma * float3(1.03, 1.03, 0.97), 0.6);
    return to;
}
// 3.0.27-beta.34: the height w lies at on the land as it is - the far bend's drop (its from targetSize.x, its k by the
// axes' y targetSize.y; 0 none) taken back
float unbentY(float3 w) {
    float past = max(length(w.xz - float2(r9, r11)) - targetSize.x, 0.0);
    return w.y - targetSize.y * past * past;
}

float4 ground_life_ps(PresentOut i) : SV_Target {
    int2 wp = int2(i.pos.xy);
    if (sceneDepth.Load(int3(wp, 0)) >= 0.99999) discard;
    int2 last = int2(uiPixels.xy) - 1;
    float3 v = bedViewAt(wp);  // 3.0.27-beta.33: past the sight too (the far land's snow)
    float3 w = v.x * float3(r0, r1, r2) + v.y * float3(r3, r4, r5) + v.z * float3(r6, r7, r8) + float3(r9, r10, r11);
    float3 col = sceneColor.Load(int3(wp, 0)).rgb;
    float luma = dot(col, float3(0.299, 0.587, 0.114));
    float t = sharpen;
    float3 o = col;
    float a = 0.0;
    if (twinX > 0.0 && col.r > col.g * 1.02 && col.g > col.b * 1.05 && col.r > 0.22) {  // sand
        float2 wind = any(uiPixels.zw != 0.0) ? normalize(uiPixels.zw) : float2(0.94, 0.34);  // 1.22: shared
        float2 q = float2(dot(w.xz, wind), dot(w.xz, float2(-wind.y, wind.x)));
        float n = valueNoise(float2(q.x * 0.07 - t * 1.4, q.y * 0.8)) * 0.6 +
                  valueNoise(float2(q.x * 0.16 - t * 2.3 + 3.1, q.y * 1.9)) * 0.4;
        // 1.25: fewer and fainter, in drifting runs (the whole ground hatched looked drawn on)
        float run = smoothstep(0.45, 0.7, valueNoise(float2(q.x * 0.012 - t * 0.3, q.y * 0.05)));
        float streak = smoothstep(0.68, 0.86, n) * run * twinX;
        o = lerp(o, min(col * 1.15 + 0.05, 1.0), streak);
        a = max(a, streak * 0.32);
    }
    if (twinW > 0.0) {  // a damp cave
        float3 l = bedViewAt(max(wp - int2(1, 0), int2(0, 0))), r = bedViewAt(min(wp + int2(1, 0), last));
        float3 u = bedViewAt(max(wp - int2(0, 1), int2(0, 0))), d = bedViewAt(min(wp + int2(0, 1), last));
        float3 n = normalize(cross(d - u, r - l));
        float3 nw = n.x * float3(r0, r1, r2) + n.y * float3(r3, r4, r5) + n.z * float3(r6, r7, r8);
        float wall = 1.0 - smoothstep(0.55, 0.85, abs(nw.y));
        float2 s = float2(w.x + w.z, w.y);
        float lit = smoothstep(0.12, 0.45, luma);
        // 2.6.21: the glints gone - blinking dots in cells half a unit wide, "looks like dots in the air"; the
        // trickles run down: the world's y grows downwards, and + t had them crawl up the walls
        float run = smoothstep(0.93, 1.0, valueNoise(float2(s.x * 2.5, s.y * 0.12 - t * 0.35))) * 0.5 * lit;
        float wet = run * wall * twinW;
        o = lerp(o, min(col * 1.6 + 0.12, 1.0), saturate(wet));
        a = max(a, saturate(wet));
    }
#ifndef UAGFX_SAFE
    // 3.0.25-beta.4: the map's cells (waysAt; twinY > 0 bound, its bits the ways shown: 1 the paths' earth on the grass
    // (trodden_paths), 2 the winter's roads packed (season_roads), 4 the paths trodden in the winter's snow
    // (season_paths), 8 (3.0.25-beta.6) the roofs white (season_roofs); twinH a cell's side, sourceClamp.xy the cells
    // across and down)
    float tread = 0.0, road = 0.0, cellY = 0.0;
    bool inCells = false;  // 3.0.27-beta.52: over our own cells (cellY past them the nearest one's on their edge)
    uint ways = uint(max(twinY, 0.0) + 0.5);
    if (twinY > 0.0) {
        float4 here = waysAt(w.xz / max(twinH, 1.0) + floor(sourceClamp.xy * 0.5) - 0.5);
        tread = here.x;
        road = here.y;
        cellY = here.z;
        inCells = here.w > 0.5;
    }
    // 1.20, the year and the rain on the whole map (core/seasons.hpp): sourceRect.x winter's snow on what faces up,
    // .z the green ground drier (autumn, winter), .w greener (spring); sourceClamp.z the rain's wet on the walls, the
    // roofs and the models (rain_wet) - darker, a sheen where one looks along them. 2.4: .y (autumn's leaves on the
    // ground) and 1.9.8's pebbles (sourceClamp.y) are gone - specks a few pixels across over every paved square.
    // 3.0.25-beta.11: .y the water's line the snow stops at (set with the snow alone)
    if (any(sourceRect > 0.0) || sourceClamp.z > 0.0 || twinY > 0.0) {
        // 3.0.27-beta.51 (F87: a hatch over the far slopes): past the game's far plane the depth is kept in steps of a
        // pixel's size and more (bedDepth) - its slope by pixels farther apart there
        int apart = 1 + int(clamp((v.z - farZ) / 300.0, 0.0, 5.0));
        float3 l = bedViewAt(max(wp - int2(apart, 0), int2(0, 0))), r = bedViewAt(min(wp + int2(apart, 0), last));
        float3 u = bedViewAt(max(wp - int2(0, apart), int2(0, 0))), d = bedViewAt(min(wp + int2(0, apart), last));
        // 3.0.27-beta.51 (F87: a thin dark line along every crest): where the depth steps on one side - 1 / z runs even
        // over a plane - the slope by the other, the ground the point lies on
        float4 q = v.z / float4(l.z, r.z, u.z, d.z) - 1.0;
        q = float4(wp.x < apart ? 9.0 : q.x, wp.x > last.x - apart ? 9.0 : q.y, wp.y < apart ? 9.0 : q.z,
                   wp.y > last.y - apart ? 9.0 : q.w);  // off the picture: by the side in it
        float3 overX = abs(q.x + q.y) > 0.004 * float(apart) ? (abs(q.x) < abs(q.y) ? v - l : r - v) : r - l;
        float3 overY = abs(q.z + q.w) > 0.004 * float(apart) ? (abs(q.z) < abs(q.w) ? v - u : d - v) : d - u;
        float3 n = normalize(cross(overY, overX));
        float3 nw = n.x * float3(r0, r1, r2) + n.y * float3(r3, r4, r5) + n.z * float3(r6, r7, r8);
        float up = smoothstep(0.55, 0.85, abs(nw.y));
        // 3.0.27-beta.51 (F87; TestHD 22.12 over El Mes, Thanatos' mountain, Mjolnir's river: the snow and the
        // season's grass on the cliffs in hard-edged triangles - each facet by its own slope): on the ground of ours
        // and the neighbours' the snow by what it holds there (snowHeld: its corners' mean slopes, eased between
        // them), its edge ragged, none on faces all but upright; the flat ground as it was; far off, where the depth
        // knows no slopes, all of it. The season's grass whatever the ground's slope
        float upSnow = up, upGrass = up, inPit = 0.0, drawnY = 1e5;
        float levelY = unbentY(w);
        if (colorKey != 0u) {
            float4 held = snowHeld(w.xz, levelY, v.z);
            inPit = held.z;
            drawnY = held.w;
            upGrass = max(up, held.y);
            float past = smoothstep(0.85, 1.0, v.z / farZ);
            float slope = max(1.0 - smoothstep(0.95, 0.985, held.x), past) * held.y;
            [branch] if (slope > 0.0) {
                float pixel = v.z / (f0 * scale);
                float rag = snowRag(w, 0.11, pixel) * 0.45 + snowRag(w, 0.37, pixel) * 0.35 +
                            snowRag(w, 1.1, pixel) * 0.2;
                float whole = smoothstep(0.60, 0.80, held.x + rag * 0.30) *
                              lerp(smoothstep(0.08, 0.25, abs(nw.y)), 1.0, past);
                upSnow = lerp(up, whole, slope);
            }
        }
        float green = saturate((col.g - max(col.r, col.b)) * 6.0);
        // on what faces up within a few units of the ground's height alone (not a crown or a roof over a path)
        // 3.0.27-beta.52 (F100): past our cells by the neighbours' ground as it is drawn (standOf), a roof too
        float2 stand = standOf(levelY, cellY, inCells, drawnY);
        float onGround = twinY > 0.0 ? 1.0 - smoothstep(4.0, 10.0, stand.y) : 0.0;
        // 3.0.25-beta.6 (the seasons page's 20): a roof - well over the ground (up along -y) - takes the snow on its
        // steeper slopes too (to 70 degrees; a wall none); its edges against what lies beyond (a jump in the depth)
        // a soft darker line under the snow
        float roof = (ways & 8u) != 0u ? roofShare(stand.x) * saturate(sourceClamp.w) : 0.0;
        // 3.0.28-beta.1: the snow over a roof's ridge ends ragged, by the slope a few pixels round the point too; the
        // leaves hanging down frosted
        float snowUp = upSnow;
        [branch] if (roof > 0.0 && sourceRect.x > 0.0) {
            int wide = apart + int(5.0 * max(scale, 1.0));
            float3 lw3 = bedViewAt(max(wp - int2(wide, 0), int2(0, 0)));
            float3 rw3 = bedViewAt(min(wp + int2(wide, 0), last));
            float3 uw3 = bedViewAt(max(wp - int2(0, wide), int2(0, 0)));
            float3 dw3 = bedViewAt(min(wp + int2(0, wide), last));
            float step3 = 0.03 * max(v.z, 1.0);  // another thing behind or before it: this point's own slope
            bool whole3 = abs(lw3.z - v.z) < step3 && abs(rw3.z - v.z) < step3 && abs(uw3.z - v.z) < step3 &&
                          abs(dw3.z - v.z) < step3;
            float roundUp = abs(nw.y);
            if (whole3) {
                float3 n3 = normalize(cross(dw3 - uw3, rw3 - lw3));
                roundUp = abs(n3.x * r1 + n3.y * r4 + n3.z * r7);
            }
            float pixel3 = v.z / (f0 * max(scale, 1.0));
            float rag3 = snowRag(w, 0.37, pixel3) * 0.6 + snowRag(w, 1.1, pixel3) * 0.4;
            float hold = roofHold(abs(nw.y), roundUp, rag3);
            float frost = leafFrost(abs(nw.y), green);
            snowUp = max(snowUp, max(hold, frost) * roof);
        }
        // 3.0.28-beta.29: a turfed bank takes the snow; 3.0.28-beta.30: by the ground as it is drawn - the cells walked
        // on there are the turf's own top, its bank under them (.29's rule never took it)
        float overDrawn = drawnY < 8000.0 ? drawnY - levelY : stand.x;
        [branch] if (sourceRect.x > 0.0 && overDrawn > 0.2 && overDrawn < 14.0) {
            snowUp = max(snowUp, turfSnow(col, abs(nw.y), overDrawn));
        }
        float eave = 0.0;
        [branch] if (roof > 0.0 && sourceRect.x > 0.0) {
            float4 steps = abs(float4(l.z, r.z, u.z, d.z) - v.z) / (max(v.z, 1.0) * float(apart));
            [branch] if (any(steps > 0.015)) {
                // near a unit of the world and twice that farther on: past a crown's hole, not past a roof's edge
                int past1 = max(int(clamp(0.9 * f0 * max(scale, 1.0) / max(v.z, 1.0), 3.0, 40.0)), 3 * apart);
                int past2 = past1 * 2;
                float4 first = float4(bedViewAt(max(wp - int2(past1, 0), int2(0, 0))).z,
                                      bedViewAt(min(wp + int2(past1, 0), last)).z,
                                      bedViewAt(max(wp - int2(0, past1), int2(0, 0))).z,
                                      bedViewAt(min(wp + int2(0, past1), last)).z);
                float4 second = float4(bedViewAt(max(wp - int2(past2, 0), int2(0, 0))).z,
                                       bedViewAt(min(wp + int2(past2, 0), last)).z,
                                       bedViewAt(max(wp - int2(0, past2), int2(0, 0))).z,
                                       bedViewAt(min(wp + int2(0, past2), last)).z);
                eave = eaveLine(steps, min(abs(first - v.z), abs(second - v.z)) / max(v.z, 1.0)) * roof;
            }
        }
        if (sourceRect.z > 0.0 || sourceRect.w > 0.0) {  // the grass's colour by the season
            float3 c2 = groundGreen(col, sourceRect.z, sourceRect.w, snowTone());
            float k = green * upGrass;
            o = lerp(o, c2, k / max(a + k, 1e-3));
            a = saturate(max(a, k));
        }
        float snowed = 0.0;
        if (sourceRect.x > 0.0) {
            // 3.0.25-beta.4 (the owner 9.12 «делай все, все нравится» - the seasons page's 1-3): Lutie's snow, not
            // patches - whole by the land's winter (sourceRect.x: 0.25 patches, 0.7 all of it), soft at its edge;
            // cool white in the light, grey in the map's own shade (its lightmaps' and the models' shadows stay): the
            // light here against the ground round it and its own brightness; the texture's grain faintly through
            // 3.0.25-beta.15 (the owner 10.12 «слабый снег на карте, то есть оно все не такое белое как должно быть»,
            // the winter page's 1-4 «давай»): as the approved mock-up - its light from the picture a few pixels round
            // the point, the brighter of each pair across it (a stone's joints, a tile's grain, a blade's shade swept
            // over as the snow lies over them), against three rings round it (near, wider, a fifth of the picture off):
            // the map's shadows, small or large, and the roofs' planes stay; whiter in the light, the ground's grain a
            // quarter through (the 7x7 spread of the snow 0.06-0.08 down to some 0.035, the mock-up's 0.013-0.039)
            const float3 lw = float3(0.299, 0.587, 0.114);
            int2 m = int2(last);
            float sc = max(scale, 1.0);
            // 3.0.28-beta.1: from the small picture made of it (snow_light_ps) - twenty-six reads a pixel before, a
            // roof's rows of tiles showing through them as a woven cloth
            float2 quarter;
            mirrorTex.GetDimensions(quarter.x, quarter.y);
            float2 light = mirrorTex.SampleLevel(samp0, i.pos.xy * 0.25 / quarter, 0).xy;
            float soft = light.x, around = light.y;
            float lit = smoothstep(0.35, 1.05, soft / max(around, 0.04)) * (0.4 + 0.6 * smoothstep(0.1, 0.4, soft));
            float cover = snowUp * snowCover(w.xz, sourceRect.x, 0.12 * (lit - 0.5));  // less in deep shade
            // 3.0.25-beta.35 (the owner 11.12 on the drifts page: «где-то много, где-то мало», the posts, the trees,
            // the road «опционально», the ripples, the height by the winter): the drifts (twinY's 16; core
            // snowdrifts) - their height over the ground (h, the world's units) and its slope (g, a unit) from the
            // cells round the point, looked up as far aside as the roads' edge (the cells' grid not in their edges);
            // fresh snow on them, up the walls' and the posts' feet within their height; the roads sunk below the
            // snow round them (holeZ 1) or banked along their edges (2) by holeF, the winter's depth. The ground keeps
            // its shape: the drifts are drawn by the light on their slopes (fogColor the way to the sun)
            float2 aside = float2(0.0, 0.0);
            if ((ways & 18u) != 0u)
                aside = float2(snowNoise(w.xz * 0.045 + 9.1), snowNoise(w.xz * 0.045 + 4.4)) * 0.75 +
                        float2(snowNoise(w.xz * 0.13 + 1.7), snowNoise(w.xz * 0.13 + 6.2)) * 0.25 - 0.5;
            float2 cellAside = w.xz / max(twinH, 1.0) + floor(sourceClamp.xy * 0.5) - 0.5 + aside;
            // 3.0.27-beta.53 (F105: a thin blue line on the snow all along the towns' edges): how much of the roads'
            // look shows here, by the way in from the map's edge in cells (core ground_way awayFromEdge; the drifts'
            // own reach fades in the cells)
            float2 inMap = w.xz / max(twinH, 1.0) + floor(sourceClamp.xy * 0.5);
            float2 toEdge = min(inMap, sourceClamp.xy - inMap);
            float roadIn = smoothstep(2.0, 6.0, min(toEdge.x, toEdge.y));
            float h = 0.0, driftCover = 0.0, climb = 0.0, bank = 0.0, lip = 0.0, litBelow = 0.0, roadFloor = 0.0;
            float driftWhole = 0.0;  // 3.0.25-beta.45: the drifts' cover before the ways' easing in
            float2 g = float2(0.0, 0.0);
            if ((ways & 16u) != 0u) {
                float4 wall;
                float3 post, roadS;
                driftsAt(cellAside, wall, post, roadS);
                const float kDrift = 4.0;  // a full drift's height, the world's units (a cell 5 across)
                float lumpy = 0.85 + 0.3 * snowNoise(w.xz * 0.21 + 3.3);
                // 3.0.25-beta.38: the walls' drift by its place (driftNear), the distance taken back most of the way
                // aside (the drift hugs its wall: a fifth of the roads' wander kept)
                float distW = wall.x - dot(wall.yz, aside) * 0.8;
                float reachW = holeX > 0.0 ? wall.w : 0.0;
                float qW = driftNear(distW, reachW);
                float pW = pow(qW, 1.6);
                // its height at the face kWallRise a cell of its reach (a wider drift higher) by the winter and the
                // slider (holeX), its slope down from the face
                const float kWallRise = 2.2;
                float hW = kWallRise * holeX * reachW * pW * lumpy;
                float slopeW = qW > 0.0 && qW < 1.0 ? -1.6 * kWallRise * holeX * lumpy * pow(qW, 0.6) : 0.0;
                // the posts' heaps as they were: their share of a full drift
                float hP = post.x * kDrift * holeY * lumpy;
                h = max(hW, hP);
                g = hW >= hP ? wall.yz * (slopeW / max(twinH, 1.0))
                             : post.yz * (kDrift * holeY * lumpy / max(twinH, 1.0));
                if (holeZ > 0.5) {
                    float edgeN = snowNoise(w.xz * 0.11 + 3.7) * 0.65 + snowNoise(w.xz * 0.37 + 1.3) * 0.35;
                    float rs = roadS.x + (edgeN - 0.5) * 0.25;
                    // 3.0.25-beta.39 (the .37 check over the MCP 11.12 at the field mock-up's place: the banks a
                    // dark band two cells wide a cell past the packed snow, the trench as wide and as far - the
                    // mock-up's a narrow ridge, a narrow step at the packed snow's very edge, shaded to 0.87 at
                    // most): both from that edge - the cells outside it the share's first-order distance from its
                    // kRoadLevel (core trodden) by its change a cell (none on a path too narrow to have a packed
                    // edge: its share flat where it peaks), wider and narrower along the road
                    float rise = length(roadS.yz);
                    float dOut = (0.38 - rs) / max(rise, 0.02);
                    float2 outward = -roadS.yz / (max(rise, 1e-4) * max(twinH, 1.0));  // dOut's change a unit
                    float wide = 0.75 + 0.5 * snowNoise(w.xz * 0.12 + 5.5);
                    // 3.0.25-beta.40 (the .39 check over the MCP 11.12 at the same place: the step and the ridge
                    // where the mock-up's are, but its road a blue band a cell wide - 0.88 its light, bluer - ours
                    // white between them): the road's floor in the shade of the snow beside it - where the snow is
                    // within 0.9 cells across or along (a narrow road whole, a wide one a cell in from its edge, the
                    // paved towns' streets and a patchy field's middle none), a third of a cell past the edge; none
                    // under the drifts (h theirs yet)
                    const float2 kAcross = float2(0.9, 0.0), kAlong = float2(0.0, 0.9);
                    [branch] if (dOut < 0.3 * wide) {  // 3.0.28-beta.2: nothing of it farther out
                        float nearest = min(roadSoftAt(cellAside + kAcross), roadSoftAt(cellAside - kAcross));
                        nearest = min(nearest, min(roadSoftAt(cellAside + kAlong), roadSoftAt(cellAside - kAlong)));
                        roadFloor = (1.0 - smoothstep(0.30, 0.42, nearest)) *
                                    (1.0 - smoothstep(0.0, 0.3 * wide, dOut)) *
                                    (1.0 - smoothstep(0.1, 0.6, h)) * saturate(holeF * 1.2) * roadIn;
                    }
                    if (holeZ < 1.5) {  // sunk: the snow round it kSink over the road, stepping down to it over
                                        // 0.7 cells from the packed edge out
                        const float kSink = 0.19;
                        float bw = 0.7 * wide;
                        float u = saturate(dOut / bw);
                        h -= kSink * holeF * roadIn * (1.0 - u * u * (3.0 - 2.0 * u));
                        g += kSink * holeF * roadIn * (6.0 * u * (1.0 - u) / bw) * outward;
                    } else {  // banks: the snow pushed aside, a ridge from the packed edge out over 0.8 cells -
                              // steep to the road (its first third), gentle outward - lumpy, fresh snow on it.
                              // 3.0.25-beta.40 (the .39 check: a third of the mock-up's lit ridge): over 1.1 cells,
                              // half as high again, its crest whiter
                        const float kBank = 0.12;
                        float bw = 1.1 * wide;
                        float tb = dOut / bw;
                        float prof = 0.0, slope = 0.0;
                        if (tb > 0.0 && tb < 1.0) {
                            if (tb < 0.3) {
                                prof = sin(tb * (1.5708 / 0.3));
                                slope = cos(tb * (1.5708 / 0.3)) * (1.5708 / 0.3);
                            } else {
                                float a = (tb - 0.3) * (1.5708 / 0.7);
                                float ca = max(cos(a), 0.0);
                                prof = ca * sqrt(ca);
                                slope = -1.5 * sqrt(ca) * sin(a) * (1.5708 / 0.7);
                            }
                        }
                        float lumps = kBank * holeF * roadIn * (0.55 + 0.9 * snowNoise(w.xz * 0.4 + 2.9));
                        h += lumps * prof;
                        g += lumps * (slope / bw) * outward;
                        bank = saturate(prof * 1.3) * 0.75 * onGround * roadIn;
                    }
                }
                // 3.0.25-beta.36 (the .35 check over the MCP 11.12: the drifts flat white and wide, the ground gone
                // under them, the walls' feet grey and misty): as the approved mock-up - three quarters over the
                // ground at most (its grain a quarter through). 3.0.25-beta.38: the walls' as the mock-up's own
                // (driftOver); the posts' by their heap's share (.37's)
                float coverP = holeY > 0.0 ? 0.75 * saturate(1.9 * post.x - 0.05) : 0.0;
                driftCover = max(driftOver(qW), coverP) * onGround;
                // up the walls' and the posts' feet: what does not face up, over its cell's ground (up is -y) by
                // less than the drift's height there, ragged along the wall; .36: its top edge sharp, the wall a
                // little darker just over it (the mock-up's lip), the snow on it lit as the ground's under it - as
                // many pixels down as the point is units up
                float above = cellY - w.y;
                float reach = max(h, 0.0) * (0.75 + 0.5 * snowNoise(float2(w.x + w.z, w.y) * 0.35 + 7.1));
                float onWall = (1.0 - snowUp) * step(-1.0, above) * smoothstep(0.3, 1.2, h);
                climb = onWall * (1.0 - smoothstep(reach - 0.15, reach + 0.05, above));
                lip = onWall * smoothstep(reach - 0.05, reach + 0.15, above) *
                      (1.0 - smoothstep(reach + 0.3, reach + 1.0, above));
                if (climb > 0.0) {
                    float perPixel = max(0.5 * length(d - u) / float(apart), 1e-3);
                    int down = int(min(max(above, 0.0) / perPixel + 3.0 * sc, 80.0));
                    // 3.0.26-beta.21 (the beta.20 check 14.12, prt_fild08 179,374 on both renderers: the snow up a
                    // wall's foot in upright streaks - each column lit by the one ground pixel under it, the grass's
                    // grain drawn up the wall): the light under it from seven pixels across, 2 of the scale's apart
                    float lb = 0.0;
                    [unroll] for (int k7 = -3; k7 <= 3; ++k7)
                        lb += dot(sceneColor.Load(int3(clamp(wp + int2(int(float(k7) * 2.0 * sc), down), int2(0, 0), m),
                                                       0)).rgb, lw);
                    lb *= 1.0 / 7.0;
                    litBelow = smoothstep(0.35, 1.05, lb / max(around, 0.04)) * (0.4 + 0.6 * smoothstep(0.1, 0.4, lb));
                }
                driftWhole = driftCover;
                driftCover *= saturate(sourceClamp.w);
                climb *= saturate(sourceClamp.w);
                lip *= saturate(sourceClamp.w);
                cover = max(cover, max(driftCover * snowUp, climb));
            }
            // already white (was from 0.7: the pale stones left bare); 3.0.29-beta.65: on the ground in the snow's
            // tone as all of it - white patches stood out of the soft snow
            uint toned = snowTone();
            cover *= 1.0 - smoothstep(0.93, 1.0, soft) * (toned != 0u ? 1.0 - onGround : 1.0);
            // 3.0.27-beta.51 (F87: El Mes Gorge, Od Canyon's black plain a grey-violet snow field): the makers' black
            // depths stay black, snow there only where they are lit
            cover *= lerp(1.0, smoothstep(0.05, 0.3, soft), inPit);
            // 3.0.25-beta.11 (the desktop check 9.12: Izlude's sea white): none under the water - sourceRect.y its
            // line (the grass's, up is -y; none known: far below). The game's water writes no depth: the sea's
            // floor under it, flat and facing up, took the snow over the water's colour
            // 3.0.27-beta.34 (TestHD 18.12 over Izlude on .33: the far land green past some way off, white with
            // [view3d] world_bend 0): the line measured on the far land as it lies (levelY)
            // 3.0.27-beta.58 (F125): past our own map by the water at the place (snowLine)
            cover *= snowOver(levelY, snowLine(w.xz));
            // 3.0.25-beta.41 (the owner 11.12 «да, ёлку оставь зелёной»): none on Lutie's tree - its own painted snow
            float crown = treeCrown(w);
            cover *= 1.0 - crown;
            lip *= 1.0 - crown;
            // 3.0.29-beta.65: in its tone, the broad waves the wind laid in it on the ground - none far off, where a
            // pixel spans one - and a roof's sides a little by their turn to the sun
            float wave = 0.0;
            [branch] if (toned != 0u) {
                float3 toSun = fogColor.w > 0.5 ? normalize(fogColor.xyz) : normalize(float3(0.4, -0.8, 0.45));
                float across = 0.5 * max(length(r - l), length(d - u)) / float(apart);
                wave = snowRelief(w.xz, toSun, (toned & 4u) != 0u) * (1.0 - smoothstep(5.0, 14.0, across)) *
                       wavesHere(onGround, sourceClamp.w);
                float turned = (dot(nw.y > 0.0 ? -nw : nw, toSun) + toSun.y) / max(-toSun.y, 0.25);
                wave += clamp(turned * 1.2, -0.4, 0.4) * roof * (1.0 - onGround);
            }
            float3 snow = snowColour(toned, wave, lit);
            snow += (luma - soft) * snowGrain(toned);
            snow *= 0.965 + 0.035 * snowNoise(w.xz * 0.12 + 2.2);
            // 3.0.25-beta.36: the snow up a wall's foot as the ground's snow under it, not grey by the wall's dark
            snow = lerp(snow, snowColour(toned, 0.0, litBelow) * 1.02, climb);
            // the roads packed (bit 2: the painted road's own pixels - its ground not green - on its cells), the paths
            // between the warps trodden in it (bit 4). 3.0.25-beta.15 (the winter page's 2, 4): trodden snow a little
            // greyer than the snow round it, the stone or the earth through in spots alone (some 5-15 % of it, were
            // 30-75 % over the whole road - the paved towns all road, grey), the road's edge ragged over a cell or two
            // (not the cells' steps); eased in with the cells' coming (sourceClamp.w, core trodden::waysIn - the map's
            // first seconds had none: white, then grey at once)
            // 3.0.25-beta.16 (the desktop check 10.12: the field road's edge still in the cells' steps): its cells
            // looked up a cell or so aside of the point, the side wandering over the ground - the steps' corners bent.
            // 3.0.25-beta.17 (the check of .16: still the steps - the packed snow cut where the painted ground turned
            // green, a tile's square at a time; a road a tile wide in pieces): from the roads' soft edge alone (core
            // trodden kRoadSoft, packed past kRoadLevel 0.38), not the green - as smooth as the blur, wandering a cell
            float packed = 0.0;
            if ((ways & 2u) != 0u) {
                float roadSoft = roadSoftAt(cellAside);  // 3.0.25-beta.35: its aside the drifts' too
                float edge = snowNoise(w.xz * 0.11 + 3.7) * 0.65 + snowNoise(w.xz * 0.37 + 1.3) * 0.35;
                packed = smoothstep(0.26, 0.50, roadSoft + (edge - 0.5) * 0.25);
            }
            if ((ways & 4u) != 0u) {
                float rag = snowNoise(w.xz * 0.45) * 0.6 + snowNoise(w.xz * 1.7 + 5.3) * 0.4;
                packed = max(packed, smoothstep(0.2, 0.7, tread + (rag - 0.5) * 0.35));
            }
            packed *= onGround * roadIn;
            // 3.0.25-beta.45 (the .44 check over the MCP 11.12: Prontera's streets with season_road_ripples off showed
            // a quarter of the ripples a second after the map's cells came, gone a second later - the ripples and
            // the ways eased in by one clock, the ripples kept off by the eased share: e (1 - e)): the ripples kept
            // off the roads by their whole share, the look past the easing as it was
            float packedWhole = packed * (1.0 - max(driftWhole, bank));
            packed *= saturate(sourceClamp.w);
            packed *= 1.0 - max(driftCover, bank);  // 3.0.25-beta.35: fresh snow on the drifts and the banks
            float spot = snowNoise(w.xz * 0.07 + 7.7) * 0.7 + snowNoise(w.xz * 0.27 + 2.1) * 0.3;
            // 3.0.25-beta.16 (the desktop check 10.12: Geffen's paving through in dark spots, as slush): fewer, a
            // third through at most
            // 3.0.25-beta.17: the stone or the earth through, not the grass (the packed snow's soft edge over it)
            float showing = smoothstep(0.70, 0.86, spot) * 0.32 * (1.0 - green);
            snow = lerp(snow, lerp(snow * packedSnow(toned), earthShown(toned, col), showing), packed);
            if ((ways & 16u) != 0u) {  // 3.0.25-beta.35: the drifts' slopes in the sun's light, cooler in their shade
                float3 sun = fogColor.w > 0.5 ? normalize(fogColor.xyz) : normalize(float3(0.4, -0.8, 0.45));
                float3 sunUp = float3(sun.x, -sun.y, sun.z);  // up positive, as the slope's normal
                // .36: the slopes turned twice as steep for their light (the mock-up's relief: a drift's side read
                // by its shade - the true slopes, a few units over cells 5 across, left them all but flat)
                float3 nUp = normalize(float3(-g.x * 2.0, 1.0, -g.y * 2.0));
                // flat snow as it was (1), the slopes lighter or darker by how they turn to the sun
                float lambert = 1.0 + (dot(nUp, sunUp) - sunUp.y) / max(sunUp.y, 0.25);
                float shade = lerp(1.0, clamp(lambert, 0.78, 1.08), onGround * saturate(sourceClamp.w));
                snow *= shade;
                snow = lerp(snow, snow * float3(0.93, 0.96, 1.05), saturate((1.0 - shade) * 4.0));
                // 3.0.25-beta.40: the road's floor in the shade of the snow beside it (the mock-up's 0.88, bluer),
                // the banks' crests fresh snow
                float fl = roadFloor * onGround * saturate(sourceClamp.w);
                snow = lerp(snow, snow * float3(0.869, 0.882, 0.9225), fl);
                snow *= 1.0 + 0.05 * bank;
            }
            if (holeH > 0.0) {  // 3.0.25-beta.35: the wind's ripples across its way, in patches, not on the roads
                // 3.0.25-beta.39 (the .38 check over the MCP 11.12 at the field mock-up's place: even stripes of light
                // half a cell apart all over a patch - the approved mock-up's a few long winding ridges some two cells
                // apart, each a narrow crest lit on the sun's side and blue in its shade, coming and going along its
                // length): the crests' slopes (ripplePhase) in the sun's light as the drifts' are
                float2 wd = normalize(float2(holeG, holeUy) + float2(1e-4, 0.0));
                float patch = smoothstep(0.48, 0.68, snowNoise(w.xz * 0.025 + 8.8));
                // none where a pixel spans a third of a crest (far off, the 3D view's distance)
                float foot = 0.5 * max(length(r - l), length(d - u)) / float(apart);
                // 3.0.25-beta.44 (the owner 11.12 «1», [effects] season_road_ripples): over the packed roads and
                // paths too (holeUz 1)
                float keep = patch * (1.0 - smoothstep(0.2, 1.0, abs(h))) *
                             (1.0 - packedWhole * (1.0 - saturate(holeUz))) *
                             (1.0 - smoothstep(0.4, 0.8, foot)) * onGround * snowUp * holeH;
                if (keep > 0.0) {
                    float t0 = ripplePhase(w.xz, wd);
                    float2 grad = float2(ripplePhase(w.xz + float2(0.25, 0.0), wd) - t0,
                                         ripplePhase(w.xz + float2(0.0, 0.25), wd) - t0) * 4.0;  // its change a unit
                    float t = frac(t0) - 0.5;
                    // the crest's width, of the ridges' spacing: gentle to the wind, steep away from it
                    float crestW = t < 0.0 ? 0.16 : 0.07;
                    float crest = exp(-t * t / (crestW * crestW));
                    float along = dot(w.xz, wd), side = dot(w.xz, float2(-wd.y, wd.x));
                    float comes = smoothstep(0.15, 0.4, valueNoise(float2(side * 0.02, along * 0.05) + 4.4));
                    const float kRidge = 0.11;  // the crest's height, the world's units
                    float2 gR = kRidge * comes * keep * (-2.0 * t / (crestW * crestW)) * crest * grad;
                    float3 sunR = fogColor.w > 0.5 ? normalize(fogColor.xyz) : normalize(float3(0.4, -0.8, 0.45));
                    float3 upR = float3(sunR.x, -sunR.y, sunR.z);
                    // 3.0.25-beta.40 (the .39 check over the MCP 11.12: prt_fild08's sun near along the crests - a
                    // third of their light, all but unseen): its way leant across them (toward the wind's way on
                    // the sun's side), its height kept - the crests read whichever way the sun stands to the wind
                    float horiz = length(upR.xz);
                    float2 dirR = horiz > 1e-3 ? upR.xz / horiz : wd;
                    float2 across = normalize(dirR + (dot(dirR, wd) < 0.0 ? -1.2 : 1.2) * wd);
                    upR = float3(across.x * horiz, upR.y, across.y * horiz);
                    float3 nR = normalize(float3(-gR.x * 2.0, 1.0, -gR.y * 2.0));
                    float shadeR = clamp(1.0 + (dot(nR, upR) - upR.y) / max(upR.y, 0.25), 0.85, 1.07);
                    snow *= shadeR;
                    snow = lerp(snow, snow * float3(0.93, 0.96, 1.05), saturate((1.0 - shadeR) * 4.0));
                }
            }
            snow *= 1.0 - 0.16 * eave;  // 3.0.25-beta.6: a roof's edge
            // 3.0.25-beta.15 (the winter page's 3): laid over the winter's dry grass, not averaged with it (the grass
            // half through it, straw on the fields): over it as its own layer
            float aOver = a + cover * (1.0 - a);
            o = (o * a * (1.0 - cover) + snow * cover) / max(aOver, 1e-3);
            a = saturate(aOver);
            // 3.0.25-beta.36: the wall a little darker just over the drift's edge on it (the mock-up's lip)
            float lipA = 0.2 * lip * (1.0 - cover);
            float aLip = a + lipA * (1.0 - a);
            o = o * a * (1.0 - lipA) / max(aLip, 1e-3);
            a = saturate(aLip);
            snowed = cover;
        }
        if (sourceClamp.z > 0.0) {  // wet in the rain
            float along = pow(1.0 - saturate(abs(dot(normalize(v), n))), 3.0);
            float wall = 1.0 - up;
            float run = smoothstep(0.9, 1.0, valueNoise(float2((w.x + w.z) * 2.0, w.y * 0.1 + t * 0.6))) * wall;
            float3 wet = col * lerp(0.78, 0.9, up) + float3(0.55, 0.6, 0.65) * (along * 0.25 + run * 0.15);
            float k = sourceClamp.z * 0.8;
            o = lerp(o, wet, k / max(a + k, 1e-3));
            a = saturate(max(a, k));
        }
        // 3.0.25-beta.3 (Reddit 9.12, a player's remake: paths between the map's portals; the owner «бери все»): the
        // paths trodden between the map's warps (bit 1). The grass on them worn towards earth, ragged at their edges;
        // on green alone (the map's sand, earth and paving as they are); 3.0.25-beta.4: not under the winter's snow
        if ((ways & 1u) != 0u && tread > 0.004) {
            float hue = max(col.r, max(col.g, col.b)) - min(col.r, min(col.g, col.b));
            float grassy = saturate((col.g - col.r) * 8.0 + 0.6) * saturate(hue * 5.0);
            float rag = valueNoise(w.xz * 0.45) * 0.6 + valueNoise(w.xz * 1.7 + 5.3) * 0.4;
            float k = smoothstep(0.2, 0.7, tread + (rag - 0.5) * 0.35) * up * onGround * grassy * 0.85 *
                      (1.0 - snowed) * saturate(sourceClamp.w);
            float3 earth = float3(luma * 1.22, luma * 1.04, luma * 0.68);  // warm, as the maps' own dirt roads
            float3 trod = lerp(col * float3(0.95, 0.88, 0.75), earth, 0.65);
            o = lerp(o, trod, k / max(a + k, 1e-3));
            a = saturate(max(a, k));
        }
    }
#endif
    if (a < 0.004) discard;
    return float4(o, a);
}

// 1.7, the living world's creatures and particles (critters.cpp; core/critters.hpp): a quad each (critters_vs, six
// vertices a sprite), premultiplied over the world. t1 four texels a sprite - its middle (target pixels), size
// (pixels) and view depth; its kind, two numbers of its kind and its alpha; its heading on the screen (radians) and
// how flat a circle on the ground looks; for a dragonfly the water's surface under it (pixels, depth, 1). Kind 13:
// the light from above under the sea, over the whole picture. sharpen the time, twinW the creatures' light. 2.6.11:
// kind 14 a firefly (q.y how lit).
float segment(float2 p, float2 a, float2 b) {
    float2 pa = p - a, ba = b - a;
    return length(pa - ba * saturate(dot(pa, ba) / max(dot(ba, ba), 1e-6)));
}

float2 turned(float2 d, float angle) {
    float c = cos(angle), s = sin(angle);
    return float2(d.x * c + d.y * s, -d.x * s + d.y * c);
}

struct CritterIn {
    float4 pos : SV_Position;
    float2 d : TEXCOORD0;
    nointerpolation uint k : TEXCOORD1;
};

CritterIn critters_vs(uint id : SV_VertexID) {
    CritterIn o;
    uint k = id / 6, v = id % 6;
    float2 corner = float2(v == 1 || v == 4 || v == 5 ? 1.0 : -1.0, v == 2 || v == 3 || v == 5 ? 1.0 : -1.0);
    float4 s = tex1.Load(int3(4 * k, 0, 0));
    float kind = tex1.Load(int3(4 * k + 1, 0, 0)).x;
    float2 px = abs(kind - 13.0) < 0.5 ? (corner * 0.5 + 0.5) * targetSize : s.xy + corner * s.z * 3.5;
    o.pos = float4(px.x * 2.0 / targetSize.x - 1.0, 1.0 - px.y * 2.0 / targetSize.y, 0.0, 1.0);
    o.d = (px - s.xy) / max(s.z, 1.0);
    o.k = k;
    return o;
}

float4 critters_ps(CritterIn i) : SV_Target {
    uint k = i.k;
    float2 d = i.d;
    float2 p = i.pos.xy;
    float4 s = tex1.Load(int3(4 * k, 0, 0));
    float4 q = tex1.Load(int3(4 * k + 1, 0, 0));
    float4 r = tex1.Load(int3(4 * k + 2, 0, 0));
    int kind = int(q.x + 0.5);
    float t = sharpen;
    if (kind == 13) {  // under the sea: light from above in slanting bands, swaying
        float2 u = p / targetSize;
        float band = 0.0;
        [unroll] for (int b = 0; b < 4; ++b) {
            float x = u.x + u.y * 0.35 + sin(t * 0.3 + float(b) * 1.7) * 0.04 - float(b) * 0.27 - 0.1;
            band += smoothstep(0.05, 0.0, abs(frac(x) - 0.5) - 0.02 * (1.0 + float(b % 2)));
        }
        return float4(float3(0.55, 0.8, 1.0) * band * 0.07 * (1.0 - u.y * 0.7) * q.w, 0.0);
    }
    float raw = sceneDepth.Load(int3(int2(p), 0));
    if ((raw >= 0.99999 ? 1e6 : viewDepth(raw)) < s.w - 0.8) discard;  // behind something
    float a = 0.0;
    float3 c = float3(0.0, 0.0, 0.0);
    float3 glow = float3(0.0, 0.0, 0.0);
    if (kind == 1) {  // a butterfly: q.y its wings' beat, q.z its colour
        float2 l = turned(d, r.x);
        float f = 0.2 + 0.8 * abs(sin(q.y));
        float2 wg = float2(abs(l.y) / f, l.x);
        float wing = max(smoothstep(1.0, 0.75, length((wg - float2(0.5, 0.15)) / float2(0.5, 0.45))),
                         smoothstep(1.0, 0.75, length((wg - float2(0.4, -0.3)) / float2(0.38, 0.32))));
        int ci = int(q.z + 0.5);
        c = ci == 0 ? float3(0.97, 0.96, 0.9) : ci == 1 ? float3(0.98, 0.8, 0.22)
          : ci == 2 ? float3(0.45, 0.66, 0.98) : float3(0.96, 0.55, 0.2);
        float body = smoothstep(0.1, 0.05, abs(l.y)) * step(abs(l.x), 0.42);
        c = lerp(c, float3(0.15, 0.12, 0.1), body);
        a = max(wing, body);
    } else if (kind == 2) {  // a dragonfly, over the water only
        float4 u = tex1.Load(int3(4 * k + 3, 0, 0));
        if (u.w > 0.5) {
            float under = sceneDepth.Load(int3(clamp(int2(u.xy), int2(0, 0), int2(targetSize) - 1), 0));
            if ((under >= 0.99999 ? 1e6 : viewDepth(under)) < u.z - 0.3) discard;  // ground there, not water
        }
        float2 l = turned(d, r.x);
        float body = smoothstep(0.09, 0.04, abs(l.y)) * step(-0.75, l.x) * step(l.x, 0.45);
        float flick = 0.6 + 0.4 * sin(q.y);
        float wings = 0.0;
        [unroll] for (int w = 0; w < 4; ++w) {
            float2 c0 = float2(w < 2 ? 0.18 : 0.0, (w % 2 == 0 ? 1.0 : -1.0) * 0.32);
            wings = max(wings, smoothstep(1.0, 0.7, length((l - c0) / float2(0.11, 0.36 * flick))));
        }
        c = lerp(float3(0.7, 0.8, 0.85), float3(0.12, 0.36, 0.42), body);
        a = max(body, wings * 0.22);  // 1.25: the wings a faint shimmer, not a pale outline
    // 3, 4: a bird pecking on the ground, one flying - gone in 3.0.25-beta.41 (the owner 11.12: «утки на снегу не
    // очень смотрятся. давай вообще утки убери»)
    } else if (kind == 5) {  // a leaf turning: q.y its angle, q.z its colour (2.7.30: 4 a summer's yellow-green)
        float2 l = turned(d, q.y);
        float e = length(l / float2(1.0, 0.45 + 0.35 * abs(sin(q.y * 0.7))));
        int ci = int(q.z + 0.5);
        c = ci == 0 ? float3(0.42, 0.62, 0.2) : ci == 1 ? float3(0.86, 0.66, 0.16)
          : ci == 2 ? float3(0.82, 0.38, 0.12) : ci == 4 ? float3(0.74, 0.84, 0.32) : float3(0.97, 0.76, 0.84);
        c *= 0.85 + 0.25 * step(0.0, l.y);
        a = smoothstep(1.0, 0.8, e);
    } else if (kind == 6) {  // an ember
        glow = float3(1.0, 0.62, 0.22) * exp(-dot(d, d) * 3.0) * 1.4;
    } else if (kind == 8) {  // a drop
        c = float3(0.85, 0.93, 1.0);
        a = smoothstep(1.0, 0.6, length(d));
        glow = c * 0.15 * a;
    } else if (kind == 9) {  // a bubble: a bright rim, a glint
        a = smoothstep(0.25, 0.05, abs(length(d) - 0.8)) * 0.8;
        c = float3(0.8, 0.95, 1.0);
        glow = float3(1.0, 1.0, 1.0) * smoothstep(0.3, 0.1, length(d - float2(-0.35, -0.35))) * 0.6;
    } else if (kind == 10) {  // a falling drip: a streak q.y sizes long
        c = float3(0.8, 0.9, 1.0);
        a = smoothstep(0.9, 0.3, segment(d, float2(0.0, -q.y), float2(0.0, 0.0))) * 0.8;
    } else if (kind == 14) {  // 2.6.11: a firefly - a yellow-green light and its soft halo, lit a while (q.y)
        float rr = dot(d, d);
        glow = float3(0.78, 1.0, 0.38) * (exp(-rr * 3.0) * 1.5 + exp(-rr * 0.35) * 0.3) * q.y;
    } else if (kind == 11) {  // a ring on the ground
        a = smoothstep(0.12, 0.0, abs(length(d / float2(1.0, r.y)) - 0.9)) * 0.7;
        c = float3(0.85, 0.92, 1.0);
    } else {  // a shadow on the ground
        a = smoothstep(1.0, 0.4, length(d / float2(1.0, r.y))) * 0.9;
    }
    a = saturate(a) * q.w;
    if (kind != 12) c *= twinW;
    float3 o = c * a + glow * q.w;
    if (a < 0.002 && dot(o, o) < 1e-6) discard;
    return float4(o, a);
}

// 3.0.25-beta.6 (the seasons page's 21 and 23; holiday.cpp, holiday11.cpp; core/holiday_sprites): the holiday's
// lights - a quad each (holiday_vs, six vertices a light), added over the world. t1 three texels a light: its middle
// (target pixels), size (pixels), view depth (0: none - over everything); its kind (0 a garland's bulb, 1 a firework's
// spark, 2 a burst's flash; 3.0.25-beta.13: 3 an icicle, 4 a puff of breath - laid over), its streak behind it
// (pixels), how bright; its colour
struct HolidayIn {
    float4 pos : SV_Position;
    nointerpolation uint k : TEXCOORD0;
};

HolidayIn holiday_vs(uint id : SV_VertexID) {
    HolidayIn o;
    uint k = id / 6, v = id % 6;
    float2 corner = float2(v == 1 || v == 4 || v == 5 ? 1.0 : -1.0, v == 2 || v == 3 || v == 5 ? 1.0 : -1.0);
    float4 s = tex1.Load(int3(3 * k, 0, 0));
    float4 q = tex1.Load(int3(3 * k + 1, 0, 0));
    float2 mid = s.xy;
    float reach = s.z * 3.2 + length(q.yz);
    if (q.x > 3.5) {  // 3.0.25-beta.13: a puff of breath, its lumps a little past its radius
        reach = s.z * 1.3 + 1.0;
    } else if (q.x > 2.5) {  // an icicle: round the middle of its root and its tip
        mid = s.xy + q.yz * 0.5;
        reach = 0.5 * length(q.yz) + s.z + 2.0;
    }
    float2 px = mid + corner * reach;
    o.pos = float4(px.x * 2.0 / targetSize.x - 1.0, 1.0 - px.y * 2.0 / targetSize.y, 0.0, 1.0);
    o.k = k;
    return o;
}

// 3.0.25-beta.13 (the owner 9.12 «Зимние мелочи: сосульки по карнизам»; core/holiday_sprites kind 3): an icicle - a
// thin cone from its root (s.xy, s.z pixels wide there) down to its tip (s.xy + q.yz): ice, white and a little blue,
// clearer in its middle and thicker at its edges, a bright line down one side and a shadowed other (seen on white
// snow and on a dark wall alike); a glint running down it now and then (c.a: where, 0 the root - 1 the tip). Laid over
// the world by its cover (premultiplied); q.w how much of it shows
float4 holidayIcicle(float2 p, float4 s, float4 q, float4 c) {
    float len = max(length(q.yz), 1e-3);
    float2 dir = q.yz / len;
    float2 rel = p - s.xy;
    float t = dot(rel, dir) / len;  // 0 the root, 1 the tip
    float across = dot(rel, float2(-dir.y, dir.x));
    float hw = 0.5 * s.z * pow(saturate(1.0 - t), 0.85) + 0.3;
    float cover = saturate(hw - abs(across) + 0.5);  // its edge smoothed over a pixel
    cover *= saturate((1.0 - t) * len * 0.6 + 0.3) * saturate(t * len + 1.0);
    if (cover <= 0.0) discard;
    float side = across / max(hw, 0.35);  // -1 - 1 across it
    float lit = saturate(1.0 - abs(side + 0.45) * 2.4);  // the bright line
    float3 ice = c.rgb * (0.86 - 0.24 * saturate(side)) + dot(c.rgb, float3(0.33, 0.33, 0.34)) * lit * 0.4;
    float a = (0.5 + 0.35 * saturate(abs(side))) * cover;
    if (c.a >= 0.0) {  // the glint: a short light running down it
        float off = (t - c.a) * len / max(s.z * 1.5, 2.0);  // FXC: pow() of a negative is NaN - squared by hand
        float g = exp(-off * off * 2.0) * (1.0 - c.a * 0.5);
        ice += float3(1.0, 1.0, 1.0) * g * 0.8 * dot(c.rgb, float3(0.33, 0.33, 0.34));
        a = max(a, g * cover);
    }
    a *= q.w;
    if (a < 0.003) discard;
    return float4(ice * a, a);
}

// 3.0.25-beta.13 (the owner 9.12 «пар изо рта на морозе»; core/holiday_sprites kind 4): a puff of breath - a short
// plume along its way on the screen (q.z, radians): its body, a lump ahead where it goes and a smaller one behind
// toward the mouth, bent by its own number (q.y); white where it is thick, a cold grey at its thin edge and under it
// (seen on the snow too: 2.7.41's «почти белое терялось на снегу»); laid over the world by its thickness q.w
// (premultiplied)
float4 holidayPuff(float2 p, float4 s, float4 q, float3 col) {
    float r = max(s.z, 0.75);
    float2 d = (p - s.xy) / r;
    float2 dir = float2(cos(q.z), sin(q.z));
    float2 nrm = float2(-dir.y, dir.x);
    float bend = (q.y - 0.5) * 0.5;
    float2 ahead = d - dir * 0.5 - nrm * bend * 0.6;
    float2 behind = d + dir * 0.45 + nrm * bend * 0.4;
    float dens = exp(-dot(d, d) * 2.4) + exp(-dot(ahead, ahead) * 4.0) * 0.85 + exp(-dot(behind, behind) * 6.0) * 0.6;
    dens = saturate(dens * 0.75) * saturate((1.3 - length(d)) * 4.0);
    float a = dens * q.w * 0.85;
    if (a < 0.003) discard;
    float3 c = col * lerp(0.74, 1.0, saturate(dens * 1.3 - 0.15)) * lerp(0.85, 1.0, saturate(0.55 - d.y * 0.5));
    return float4(c * a, a);
}

float4 holiday_ps(HolidayIn i) : SV_Target {
    float4 s = tex1.Load(int3(3 * i.k, 0, 0));
    float4 q = tex1.Load(int3(3 * i.k + 1, 0, 0));
    float4 c4 = tex1.Load(int3(3 * i.k + 2, 0, 0));
    float3 col = c4.rgb;
    float2 p = i.pos.xy;
    if (s.w > 0.0) {  // behind a roof, a wall, the character: hidden
        float raw = sceneDepth.Load(int3(int2(p), 0));
        if ((raw >= 0.99999 ? 1e6 : viewDepth(raw)) < s.w - 1.5) discard;
    }
    if (q.x > 3.5) return holidayPuff(p, s, q, col);  // 3.0.25-beta.13
    if (q.x > 2.5) return holidayIcicle(p, s, q, c4);
    float r = max(s.z, 0.5);
    float3 o;
    if (q.x > 1.5) {  // a burst's flash: a soft round glow
        float d = length(p - s.xy) / r;
        o = col * exp(-d * d * 2.5) * 0.7;
    } else {  // a bulb round; a spark along its streak, its tail dimmer
        float along = 0.0;
        float d = length(p - s.xy) / r;
        if (q.x > 0.5 && dot(q.yz, q.yz) > 0.25) {
            d = segment(p, s.xy, s.xy - q.yz) / r;
            along = saturate(dot(p - s.xy, -q.yz) / dot(q.yz, q.yz));
        }
        float core = smoothstep(1.0, 0.3, d);
        float halo = exp(-d * d * 0.5);
        o = (lerp(col, float3(1.0, 1.0, 1.0), 0.55) * core + col * halo * 0.45) * (1.0 - 0.75 * along);
    }
    o *= q.w;
    if (dot(o, o) < 1e-6) discard;
    return float4(o, 0.0);
}

// 1.8, a level of a texture's material (materials.cpp): from the picture (t0, its levels read whole, wrapped - the
// textures tile) at its level uiPixels.z (uiPixels.w levels; sourceRect.xy its size): its relief from the slopes of
// its brightness at four scales, its height against its far average, its gloss where it is grey and light (stone,
// tiles, metal) - rgba: the normal's xy, the height, the gloss.
float matLuma(int2 p, int lod) {
    int have = max(int(uiPixels.w + 0.5) - 1, 0);  // 1.8.1: past the source's levels, every 2^n-th texel of its last
    int at = min(lod, have);
    int2 size = max(int2(sourceRect.xy) >> at, int2(1, 1));
    int2 q = p << (lod - at);
    q = ((q % size) + size) % size;
    return dot(tex0.Load(int3(q, at)).rgb, float3(0.299, 0.587, 0.114));
}

// 3.0.29-beta.34 (the check 31.12, Izlude at night: a banner's folds and the gaps between planks glowed in blocks): a
// window's pane at a texel of the level `base` - it was any even patch darker than what is about it, in 1466 of 1743
// pictures of the towns. Now a dark box in a frame: from it to the four sides the dark ends at something clearly
// lighter, the box 5 to 44 of the game's texels a side, dark and even at its middles and its lower corners (an arch
// has none above), lighter just past its edges - in 189 of them, the openings of walls. Looked at in steps of two of
// the game's texels, whatever the picture's size. In step with core material_maps.cpp paneAt. 0 none, else 1-8: the
// window's own number by its middle - lit or dark whole (shade(): it was by three units of the world, a window in bits)
float paneAt(int2 p, int base) {
    float game = min(max(sourceRect.z, sourceRect.w), 256.0);
    int lod = max(int(floor(log2(max(sourceRect.x, sourceRect.y) * 2.0 / game) + 0.5)), 0);
    int2 size = max(int2(sourceRect.xy) >> lod, int2(1, 1));
    int2 q = base > lod ? (p << (base - lod)) + (1 << (base - lod)) / 2 : p >> (lod - base);
    float here = matLuma(q, lod);
    if (here >= 0.26) return 0.0;
    int4 reach = int4(0, 0, 0, 0);  // right, left, down, up
    [unroll] for (int side = 0; side < 4; ++side) {
        int2 way = side == 0 ? int2(1, 0) : side == 1 ? int2(-1, 0) : side == 2 ? int2(0, 1) : int2(0, -1);
        [loop] for (int k = 1; k <= 22; ++k) {
            int2 to = q + way * k;
            if (to.x < 0 || to.y < 0 || to.x >= size.x || to.y >= size.y) break;  // the picture's edge is no frame
            if (matLuma(to, lod) - here > 0.13) {
                reach[side] = k;
                break;
            }
        }
    }
    if (min(min(reach.x, reach.y), min(reach.z, reach.w)) == 0) return 0.0;
    float wide = float(reach.x + reach.y - 1) * 2.0, high = float(reach.z + reach.w - 1) * 2.0;
    if (min(wide, high) < 5.0 || max(wide, high) > 44.0 || wide > high * 2.6 || high > wide * 4.0) return 0.0;
    int x0 = q.x - reach.y, x1 = q.x + reach.x, y0 = q.y - reach.w, y1 = q.y + reach.z;
    int cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, ix = max((x1 - x0) / 5, 1), iy = max((y1 - y0) / 5, 1);
    int2 inner[7] = {int2(x0 + ix, y1 - iy), int2(x1 - ix, y1 - iy), int2(cx, y0 + iy), int2(cx, cy),
                     int2(x0 + ix, cy), int2(x1 - ix, cy), int2(cx, y1 - iy)};
    float least = 1.0, most = 0.0, sum = 0.0;
    [unroll] for (int a = 0; a < 7; ++a) {
        float l = matLuma(inner[a], lod);
        least = min(least, l);
        most = max(most, l);
        sum += l;
    }
    if (most >= 0.26 || most - least >= 0.13) return 0.0;
    int2 outer[10] = {int2(x0, cy), int2(x1, cy), int2(cx, y0), int2(cx, y1), int2(x0, y1 - iy), int2(x1, y1 - iy),
                      int2(x0 - 1, y0 - 1), int2(x1 + 1, y0 - 1), int2(x0 - 1, y1 + 1), int2(x1 + 1, y1 + 1)};
    int lighter = 0;
    [unroll] for (int b = 0; b < 10; ++b)
        if (matLuma(clamp(outer[b], int2(0, 0), size - 1), lod) - sum / 7.0 > 0.12) ++lighter;
    return lighter >= 9 ? 1.0 + floor(hash12(floor(float2(cx, cy) / 6.0) + 0.5) * 7.999) : 0.0;
}

float4 material_ps(PresentOut i) : SV_Target {
    int2 p = int2(i.pos.xy);
    int base = int(uiPixels.z + 0.5), most = base + 5;
    int top = most;
    float far = matLuma(p >> (top - base), top);
    float2 slope = float2(0.0, 0.0);
    float h = 0.0, weights = 0.0;
    [unroll] for (int s = 0; s < 4; ++s) {
        int lod = min(base + s, most);
        int2 q = p >> (lod - base);
        float w = s == 0 ? 1.0 : s == 1 ? 0.75 : s == 2 ? 0.55 : 0.4;
        float gx = matLuma(q + int2(1, 0), lod) - matLuma(q - int2(1, 0), lod);
        float gy = matLuma(q + int2(0, 1), lod) - matLuma(q - int2(0, 1), lod);
        slope += float2(gx, gy) * 0.5 * w / float(1 << (lod - base));
        h += (matLuma(q, lod) - far) * w;
        weights += w;
    }
    // 2.3, uaRO Studio's material of one texture: its gloss, relief and height scaled (sourceClamp.xyz, 1 as built)
    float3 n = normalize(float3(-slope * 5.0 * sourceClamp.y, 1.0));
    int have = max(int(uiPixels.w + 0.5) - 1, 0), at = min(base, have);
    int2 size = max(int2(sourceRect.xy) >> at, int2(1, 1));
    int2 q0 = p << (base - at);
    float3 rgb = tex0.Load(int3(((q0 % size) + size) % size, at)).rgb;
    float sat = max(rgb.r, max(rgb.g, rgb.b)) - min(rgb.r, min(rgb.g, rgb.b));
    float lum = dot(rgb, float3(0.299, 0.587, 0.114));
    float gloss = min(saturate((0.22 - sat) * 4.0) * smoothstep(0.2, 0.6, lum) * 0.7 * sourceClamp.x, 0.7);
    // 1.21: a window's pane: alpha 0.75-1 (gloss stays under 0.7), lit at night by shade(). 2.7.58 (R-JSBTFQ: a guild's
    // emblem on its flag lit in warm blocks at night): none in a picture under 64 texels a side (sourceRect.zw the
    // game's own size, the AI's copy four times it) - an emblem's 24 in 32, a house's walls 128 and more
    float pane = 0.0;
    [branch] if (min(sourceRect.z, sourceRect.w) >= 64.0 && lum < 0.34) pane = paneAt(p, base);
    if (pane > 0.5 && sourceClamp.x > 0.0) gloss = 0.84 + 0.02 * pane;  // 0.86-1
    return float4(n.xy * 0.5 + 0.5, saturate(0.5 + h / weights * 1.6 * sourceClamp.z), gloss);
}

// 3.0.29-beta.8 (the owner 30.12: drawn by the card, no file remade, a modern look): a picture of the world's ground,
// houses and trees drawn anew once (drawn_pictures.cpp), as a modern anime game's - clean fills with crisp borders (a
// Kuwahara filter of eight sectors), a thin line where the picture has a dark one, its strongest strokes kept, cleaned
// warm colours. kind: 0 a model's, 1 the ground's, 2 leaves.
float3 drawnLab(float3 c) {
    c = max(c, 0.0);
    c = lerp(pow((c + 0.055) / 1.055, float3(2.4, 2.4, 2.4)), c / 12.92, step(c, float3(0.04045, 0.04045, 0.04045)));
    float3 q = float3(dot(c, float3(0.4339, 0.3762, 0.1899)), dot(c, float3(0.2126, 0.7152, 0.0722)),
                      dot(c, float3(0.0178, 0.1095, 0.8730)));
    q = lerp(7.787 * q + 16.0 / 116.0, pow(max(q, 1e-6), float3(0.33333, 0.33333, 0.33333)),
             step(float3(0.008856, 0.008856, 0.008856), q));
    return float3(116.0 * q.y - 16.0, 500.0 * (q.x - q.y), 200.0 * (q.y - q.z));
}
float3 drawnRgb(float3 lab) {
    float y = (lab.x + 16.0) / 116.0;
    float3 q = float3(y + lab.y / 500.0, y, y - lab.z / 200.0);
    q = lerp((q - 16.0 / 116.0) / 7.787, q * q * q, step(float3(0.206893, 0.206893, 0.206893), q));
    float3 c = float3(dot(q, float3(3.0799, -1.5372, -0.5428)), dot(q, float3(-0.9213, 1.8760, 0.0453)),
                      dot(q, float3(0.0529, -0.2040, 1.1511)));
    c = max(c, 0.0);
    return saturate(lerp(1.055 * pow(max(c, 1e-6), float3(0.41667, 0.41667, 0.41667)) - 0.055, c * 12.92,
                         step(c, float3(0.0031308, 0.0031308, 0.0031308))));
}
float drawnLight(float3 c) { return dot(c, float3(0.30, 0.59, 0.11)); }
float4 drawnAt(float2 uv, float2 texel, float level, float ownLevel, float kind) {
    float4 own = tex0.SampleLevel(samp1, uv, ownLevel);
    float3 mean[8];
    float3 square[8];
    float weight[8];
    float3 near4 = float3(0.0, 0.0, 0.0);
    float near4Sum = 0.0;
    [unroll] for (int k = 0; k < 8; ++k) {
        mean[k] = float3(0.0, 0.0, 0.0);
        square[k] = float3(0.0, 0.0, 0.0);
        weight[k] = 1e-5;
    }
    [loop] for (int y = -5; y <= 5; ++y) {
        [loop] for (int x = -5; x <= 5; ++x) {
            float2 v = float2(float(x), float(y)) / 5.0;
            float far2 = dot(v, v);
            if (far2 <= 1.05) {
                float4 c = tex0.SampleLevel(samp1, uv + float2(float(x), float(y)) * texel, level);
                float w[8];
                float2 a = 0.34 - 3.0 * v * v;
                w[0] = max(0.0, v.y + a.x);
                w[2] = max(0.0, -v.x + a.y);
                w[4] = max(0.0, -v.y + a.x);
                w[6] = max(0.0, v.x + a.y);
                float2 d = 0.70711 * float2(v.x - v.y, v.x + v.y);
                a = 0.34 - 3.0 * d * d;
                w[1] = max(0.0, d.y + a.x);
                w[3] = max(0.0, -d.x + a.y);
                w[5] = max(0.0, -d.y + a.x);
                w[7] = max(0.0, d.x + a.y);
                float g = exp(-2.2 * far2) * (c.a > 0.5 ? 1.0 : 0.02);
                [unroll] for (int n = 0; n < 8; ++n) {
                    float s = w[n] * w[n] * g;
                    mean[n] += c.rgb * s;
                    square[n] += c.rgb * c.rgb * s;
                    weight[n] += s;
                }
                float m = exp(-9.0 * far2) * (c.a > 0.5 ? 1.0 : 0.02);
                near4 += c.rgb * m;
                near4Sum += m;
            }
        }
    }
    near4 /= max(near4Sum, 1e-5);
    float3 fill = float3(0.0, 0.0, 0.0);
    float sum = 0.0;
    float light[8];
    [unroll] for (int p = 0; p < 8; ++p) {
        float3 m = mean[p] / weight[p];
        float3 s = abs(square[p] / weight[p] - m * m);
        light[p] = drawnLight(m);
        float q = 1.0 / (1.0 + pow(900.0 * (s.r + s.g + s.b), 3.0));
        fill += m * q;
        sum += q;
    }
    fill /= max(sum, 1e-5);
    // the line: darker than both sides across it
    float here = drawnLight(own.rgb) * 0.6 + drawnLight(near4) * 0.4;
    float ridge = 0.0;
    [unroll] for (int e = 0; e < 4; ++e) ridge = max(ridge, min(light[e], light[e + 4]) - here);
    float ink = smoothstep(0.06, 0.16, ridge);
    float3 lab = drawnLab(fill);
    float stroke = (drawnLight(own.rgb) - drawnLight(near4)) * 100.0;
    float leaf = kind > 1.5 ? 1.0 : 0.0, ground = kind > 0.5 && kind < 1.5 ? 1.0 : 0.0, house = 1.0 - leaf - ground;
    lab.x += stroke * smoothstep(1.5, 6.0, abs(stroke)) * (0.55 + 0.25 * leaf);
    float up = (here - light[4]) * 100.0;  // lighter than what is over it: an upper edge, the sun on it
    lab.x += clamp(up, 0.0, 14.0) * 0.45 * house * smoothstep(12.0, 40.0, lab.x);
    float chroma = length(lab.yz);
    float hue = atan2(lab.z, lab.y);
    // lighter, the darkest kept; the greys of old plaster cream, the browns chestnut, the tiles red
    lab.x = 100.0 * pow(saturate(lab.x / 100.0), lerp(0.84, 0.70, house));
    float warm = smoothstep(3.0, 13.0, chroma) * smoothstep(0.2, 0.4, hue) * smoothstep(1.85, 1.65, hue);
    float red = smoothstep(1.35, 0.95, hue) * warm;
    float green = smoothstep(6.0, 16.0, chroma) * smoothstep(1.6, 1.85, hue) * smoothstep(3.0, 2.7, hue);
    float wood = smoothstep(50.0, 36.0, lab.x) * smoothstep(5.0, 12.0, lab.x) * smoothstep(16.0, 7.0, chroma) * house;
    float plaster = smoothstep(52.0, 68.0, lab.x) * smoothstep(26.0, 14.0, chroma) * house;
    lab.yz *= 1.0 + (0.50 * house + 0.12 * ground + 0.20 * leaf) * warm + 0.10 * red * house + 0.08 * green * leaf;
    lab.yz += float2(1.0, 8.0) * red * house + float2(3.5, 10.0) * wood + float2(0.8, 5.0) * plaster;
    lab.yz += float2(-1.0, 2.0) * green * leaf;
    lab.x += 7.0 * plaster + 2.0 * leaf * smoothstep(20.0, 50.0, lab.x);
    // the line in the fill's own darker colour, not black
    float drawnInk = ink * (0.80 * house + 0.38 * ground + 0.25 * leaf);
    lab = lerp(lab, float3(lab.x * 0.34 + 3.0, lab.y * 0.7 + 3.0, lab.z * 0.55 - 1.0), drawnInk);
    return float4(drawnRgb(float3(clamp(lab.x, 0.0, 98.0), lab.yz)), own.a);
}

// 3.0.29-beta.13 ([effects] anime_hand; the owner 30.12: «надо так чтобы оно было какбуто рисованое», on the trial
// pictures «давай»): a wall's picture taken apart by the card, once - its colours clean, without a line in them, and
// how far each point is from a line of the drawing; shade()'s handDrawn then draws the lines at the screen's size.
// The passes (footprint): 1.5 the picture at the game's own size, 2 its way, 3 its lines across it, 4 gathered along
// it, 5 their middles, 6 how far each point is from one; 7 the colours without them, 8 evened, 9 evened and graded.
// uiPixels.xy a texel of the game's own picture. The numbers tried on /root/uagfx-tools/audit/anime-houses (hand.hlsl).
float handL(float2 uv) {
    float2 p = uiPixels.xy * 0.45;
    float3 c = tex0.SampleLevel(samp1, uv, 0.0).rgb * 2.0 +
               tex0.SampleLevel(samp1, uv + float2(p.x, 0.0), 0.0).rgb +
               tex0.SampleLevel(samp1, uv - float2(p.x, 0.0), 0.0).rgb +
               tex0.SampleLevel(samp1, uv + float2(0.0, p.y), 0.0).rgb +
               tex0.SampleLevel(samp1, uv - float2(0.0, p.y), 0.0).rgb;
    return pow(max(dot(c, float3(0.30, 0.59, 0.11)) / 6.0, 1e-5), 0.75);
}
float4 handWay(float2 uv) {
    float3 t = float3(0.0, 0.0, 0.0);
    [loop] for (int y = -3; y <= 3; ++y) {
        [loop] for (int x = -3; x <= 3; ++x) {
            float2 at = uv + float2(float(x), float(y)) * uiPixels.xy * 0.9;
            float gx = handL(at + float2(uiPixels.x, 0.0)) - handL(at - float2(uiPixels.x, 0.0));
            float gy = handL(at + float2(0.0, uiPixels.y)) - handL(at - float2(0.0, uiPixels.y));
            t += float3(gx * gx, gy * gy, gx * gy) * exp(-float(x * x + y * y) / 7.0);
        }
    }
    float2 d = float2(t.x - t.y, 2.0 * t.z);
    d /= max(length(d), 1e-7);
    return float4(d * 0.5 + 0.5, saturate(sqrt(t.x + t.y) * 1.5), 1.0);
}
// the way along the lines at a point (the picture's way: tex1), as the one before it goes
float2 handAlong(float2 uv, float2 before) {
    float2 d = tex1.SampleLevel(samp1, uv, 0.0).xy * 2.0 - 1.0;
    float a = 0.5 * atan2(d.y, d.x) + 1.5708;
    float2 w = float2(cos(a), sin(a));
    return dot(w, before) < 0.0 ? -w : w;
}
float4 handAcross(float2 uv) {  // tex0 the picture, tex1 its way
    float2 along = handAlong(uv, float2(1.0, 0.0));
    float2 n = float2(-along.y, along.x) * uiPixels.xy;
    float here = handL(uv);
    float2 most = float2(here, here), least = float2(here, here);
    [unroll] for (int k = 1; k <= 4; ++k) {
        float o = float(k) * 0.6;
        float a = handL(uv + n * o), b = handL(uv - n * o);
        most = max(most, float2(a, b));
        least = min(least, float2(a, b));
    }
    float dark = min(most.x, most.y) - here;
    float light = here - max(least.x, least.y);
    // two colours meeting: the steepest place between them
    float3 a1 = tex0.SampleLevel(samp1, uv + n * 0.7, 0.0).rgb;
    float3 b1 = tex0.SampleLevel(samp1, uv - n * 0.7, 0.0).rgb;
    float3 a2 = tex0.SampleLevel(samp1, uv + n * 2.4, 0.0).rgb;
    float3 b2 = tex0.SampleLevel(samp1, uv - n * 2.4, 0.0).rgb;
    float whole = length(a2 - b2), steep = length(a1 - b1);
    float edge = smoothstep(0.14, 0.34, whole) * smoothstep(0.42, 0.62, steep / max(whole, 0.02));
    // a window's bar, a letter: too thin for a border on each side
    float3 a4 = tex0.SampleLevel(samp1, uv + n * 5.0, 0.0).rgb;
    float3 b4 = tex0.SampleLevel(samp1, uv - n * 5.0, 0.0).rgb;
    edge *= smoothstep(0.75, 0.45, max(length(a4 - a2), length(b4 - b2)) / max(whole, 0.02));
    float cut = tex0.SampleLevel(samp1, uv, 0.0).a;
    return float4(saturate(dark * 4.4), saturate(light * 4.0), edge * 0.8, cut);
}
float4 handFollow(float2 uv, float kind) {  // tex0 what was found across, tex1 the way
    float4 own = tex0.SampleLevel(samp1, uv, 0.0);
    float3 sum = own.rgb;
    float far = max(own.r, own.b), farSum = 1.0, sumW = 1.0;
    float2 first = handAlong(uv, float2(1.0, 0.0));
    float2 sides = float2(0.0, 0.0);  // 3.0.29-beta.22 (18: Veins' cliffs all in short worms): a line goes on both ways
    [loop] for (int side = 0; side < 2; ++side) {
        float2 at = uv, way = side == 0 ? first : -first;
        float mine = 0.0;
        [loop] for (int k = 1; k <= 18; ++k) {
            at += way * uiPixels.xy * 0.8;
            way = handAlong(at, way);
            float3 s = tex0.SampleLevel(samp1, at, 0.0).rgb;
            float w = exp(-float(k * k) / 22.0);
            sum += s * w;
            sumW += w;
            far += max(s.r, s.b);
            mine += max(s.r, s.b) / 18.0;
            farSum += 1.0;
        }
        sides = side == 0 ? float2(mine, sides.y) : float2(sides.x, mine);
    }
    sum /= sumW;
    // the walls and rocks alone: a floor's joints end at its picture's edge (.24: Ayothaya's were gone)
    if (kind < 0.5) far = lerp(far, min(sides.x, sides.y) * farSum, 0.8);
    return float4(max(sum.r, sum.b), far / farSum, sum.g, saturate(sum.r * 1.6));
}
float4 handMiddles(float2 uv) {  // tex0 followed, tex1 the way: only the highest across stays
    float2 along = handAlong(uv, float2(1.0, 0.0));
    float2 n = float2(-along.y, along.x) * uiPixels.xy * 0.5;
    float4 c = tex0.SampleLevel(samp1, uv, 0.0);
    float4 a = tex0.SampleLevel(samp1, uv + n, 0.0), b = tex0.SampleLevel(samp1, uv - n, 0.0);
    float top = step(a.r, c.r) * step(b.r, c.r + 0.002) * step(0.23, c.r);
    float light = step(a.b, c.b) * step(b.b, c.b + 0.002) * step(0.46, c.b);
    // where between the pixels its middle lies, in halves of a texel
    float off = clamp(0.5 * (a.r - b.r) / max(2.0 * c.r - a.r - b.r, 1e-3), -0.5, 0.5);
    float2 o = float2(-along.y, along.x) * off;
    top *= step(0.17, c.g);  // a stroke alone on a bare wall is no line
    return float4(top * lerp(0.5, 1.0, step(0.33, c.g)), o * 0.5 + 0.5, light);
}
float4 handFar(float2 uv) {  // tex0 the middles; how far (8 pixels to 1): small lines, main ones, light ones
    float3 d = float3(64.0, 64.0, 64.0);
    float mid = uiPixels.z * 0.5;  // .26: a part of half the size - its pixel's middle lies between four of these
    [loop] for (int y = -8; y <= 8; ++y) {
        [loop] for (int x = -8; x <= 8; ++x) {
            float2 o = float2(float(x), float(y)) + mid;
            float4 s = tex0.SampleLevel(samp1, uv + o * uiPixels.xy * 0.5, 0.0);
            float2 p = o + s.gb * 2.0 - 1.0;
            float l = dot(p, p);
            if (s.r > 0.75) d.y = min(d.y, l);
            else if (s.r > 0.25) d.x = min(d.x, l);
            if (s.a > 0.5) d.z = min(d.z, dot(o, o));
        }
    }
    return float4(sqrt(d) / 8.0, 1.0 - mid);
}
float4 handFill(float2 uv) {  // tex0 the picture, tex1 followed (its a: a line's groove): the evenest of eight sides
    float4 own = tex0.SampleLevel(samp1, uv, 0.0);
    float3 fill = float3(0.0, 0.0, 0.0), around = own.rgb * 0.01;
    float sum = 0.0, anyW = 0.01;
    [loop] for (int s = 0; s < 8; ++s) {
        float a = float(s) * 0.7854;
        float2 w = float2(cos(a), sin(a)), side = float2(-w.y, w.x);
        float3 m = float3(0.0, 0.0, 0.0), q = float3(0.0, 0.0, 0.0);
        float n = 1e-4;
        [loop] for (int k = 0; k < 12; ++k) {
            float r = 0.4 + 0.95 * float(k / 3), across = (float(k % 3) - 1.0) * (0.25 + 0.33 * r);
            float2 at = uv + (w * r + side * across) * uiPixels.xy;
            float4 c = tex0.SampleLevel(samp1, at, 0.0);
            float g = (c.a > 0.5 ? 1.0 : 0.02) * (1.02 - smoothstep(0.25, 0.6, tex1.SampleLevel(samp1, at, 0.0).a));
            m += c.rgb * g;
            q += c.rgb * c.rgb * g;
            n += g;
        }
        around += m;
        anyW += n;
        m /= n;
        float3 v = abs(q / n - m * m);
        float good = smoothstep(0.6, 4.0, n) / (0.0004 + pow(v.r + v.g + v.b, 1.5));
        fill += m * good;
        sum += good;
    }
    fill = sum > 1e-4 ? fill / sum : around / anyW;
    return float4(fill, own.a);
}
float4 handEven(float2 uv) {  // the colours near its own gathered: flat fields with a crisp border
    float4 own = tex0.SampleLevel(samp1, uv, 0.0);
    float3 sum = own.rgb;
    float n = 1.0;
    [loop] for (int y = -5; y <= 5; ++y) {
        [loop] for (int x = -5; x <= 5; ++x) {
            float4 c = tex0.SampleLevel(samp1, uv + float2(float(x), float(y)) * uiPixels.xy * 0.75, 0.0);
            float3 d = c.rgb - own.rgb;
            float w = exp(-dot(d, d) * 120.0 - float(x * x + y * y) / 30.0) * (c.a > 0.5 ? 1.0 : 0.02);
            sum += c.rgb * w;
            n += w;
        }
    }
    return float4(sum / n, own.a);
}
float4 handGrade(float3 fill, float a, float kind) {  // the anime world's colours (as drawnAt's)
    float3 lab = drawnLab(fill);
    // 3.0.29-beta.23: a large leaf (kind 2) keeps its green - paled as a wall, Comodo's palms were grey in its light
    [branch] if (kind > 1.5) {
        lab.x = 100.0 * pow(saturate(lab.x / 100.0), 0.86);
        return float4(drawnRgb(float3(clamp(lab.x, 0.0, 98.0), lab.yz * 1.30 + float2(-1.0, 2.0))), a);
    }
    float ground = kind > 0.5 ? 1.0 : 0.0, house = 1.0 - ground;
    float chroma = length(lab.yz), hue = atan2(lab.z, lab.y);
    // 3.0.29-beta.22 (the survey 30.12, 21 and 22): the blue and rose awnings of Rachel, the domes and Comodo's palm
    // keep a colour of their own - no old plaster's cream, no wood's brown over them
    float cool = smoothstep(1.5, 5.0, chroma) * smoothstep(0.5, -2.5, lab.z) * house;
    float rose = smoothstep(8.0, 16.0, lab.y) * smoothstep(0.8, 0.4, abs(hue)) * house;
    float leafy = smoothstep(4.0, 9.0, chroma) * smoothstep(1.62, 1.80, hue) * smoothstep(3.0, 2.7, hue) * house;
    lab.x = 100.0 * pow(saturate(lab.x / 100.0),
                        lerp(0.84, lerp(0.70, 0.80, smoothstep(45.0, 75.0, lab.x)), house));
    float warm = smoothstep(3.0, 13.0, chroma) * smoothstep(0.2, 0.4, hue) * smoothstep(1.85, 1.65, hue);
    float red = smoothstep(1.35, 0.95, hue) * warm;
    float wood = smoothstep(54.0, 40.0, lab.x) * smoothstep(5.0, 14.0, lab.x) * smoothstep(18.0, 8.0, chroma) * house;
    float plaster = smoothstep(55.0, 70.0, lab.x) * smoothstep(28.0, 14.0, chroma) * house;
    wood *= (1.0 - leafy) * (1.0 - cool);
    plaster *= (1.0 - cool) * (1.0 - rose);
    lab.yz *= 1.0 + (0.55 * house + 0.10 * ground) * warm + 0.15 * red * house + 0.40 * cool + 0.25 * rose;
    lab.yz = lab.yz * (1.0 + 0.25 * leafy) + float2(-2.0, 10.0) * leafy;
    lab.yz += float2(1.5, 7.0) * red * house + float2(4.0, 10.0) * wood + float2(0.8, 5.5) * plaster;
    lab.x += 8.0 * plaster;
    chroma = length(lab.yz);
    // .25: a leaf's own green stays (22: Comodo's great palm by the stage was cut to beige in its rose light)
    float most = lerp(38.0, 64.0, leafy);
    if (house > 0.5 && chroma > most) lab.yz *= (most + (chroma - most) * 0.35) / chroma;
    return float4(drawnRgb(float3(clamp(lab.x, 0.0, 98.0), lab.yz)), a);
}
float drawnGrey(float2 uv) { return dot(tex1.SampleLevel(samp1, uv, 0.0).rgb, float3(0.30, 0.59, 0.11)); }
// 3.0.29-beta.15: straw, bark, planks - a picture of fine strokes one way (tex1, the game's own) keeps them as a
// brush's: long, of three tones; plaster, stone, a tile's border none
float handFibre(float2 uv) {
    float2 p = uiPixels.xy;
    float gx = 0.0, gy = 0.0, most = 0.0;
    [loop] for (int y = -3; y <= 3; ++y) {
        [loop] for (int x = -4; x <= 4; ++x) {
            float2 at = uv + float2(float(x), float(y)) * p * 1.5;
            float here = drawnGrey(at);
            float a = abs(drawnGrey(at + float2(p.x, 0.0)) - here), b = abs(drawnGrey(at + float2(0.0, p.y)) - here);
            gx += min(a, 0.12);
            gy += min(b, 0.12);
            most = max(most, max(a, b));
        }
    }
    float way = (gx - gy) / max(gx + gy, 1e-4);  // 1: strokes down the picture, -1: across it
    float sure = smoothstep(0.16, 0.34, abs(way)) * smoothstep(0.010, 0.025, max(gx, gy) / 63.0);
    [branch] if (sure < 0.01) return 0.0;
    float2 along = way > 0.0 ? float2(0.0, p.y) : float2(p.x, 0.0);
    float2 side = way > 0.0 ? float2(p.x, 0.0) : float2(0.0, p.y);
    float line_ = 0.0, field = 0.0;
    [loop] for (int k = -5; k <= 5; ++k) {
        float2 at = uv + along * float(k) * 1.1;
        line_ += drawnGrey(at) + 0.5 * (drawnGrey(at + side * 0.6) + drawnGrey(at - side * 0.6));
        field += drawnGrey(at + side * 3.0) + drawnGrey(at - side * 3.0) + drawnGrey(at + side * 5.0) +
                 drawnGrey(at - side * 5.0);
    }
    float d = line_ / 22.0 - field / 44.0;
    float tone = smoothstep(0.013, 0.027, d) * 0.8 + smoothstep(0.035, 0.05, d) * 0.4 -
                 smoothstep(-0.013, -0.027, d) - smoothstep(-0.035, -0.05, d) * 0.6;
    return tone * sure;
}
float4 handAt(float2 uv, float pass_, float kind) {
    [branch] if (pass_ < 1.75) {  // the larger picture shrunk to the game's own size: a share of its texels each
        float4 sum = float4(0.0, 0.0, 0.0, 0.0);
        float most = 1e-4;
        [loop] for (int k = 0; k < 16; ++k) {
            float2 o = (float2(float(k % 4), float(k / 4)) - 1.5) * 0.25;
            float4 c = tex0.SampleLevel(samp1, uv + o * uiPixels.xy, 0.0);
            float w = c.a > 0.5 ? 1.0 : 0.02;
            sum += float4(c.rgb * w, c.a);
            most += w;
        }
        return float4(sum.rgb / most, sum.a / 16.0);
    }
    [branch] if (pass_ < 2.5) return handWay(uv);
    [branch] if (pass_ < 3.5) return handAcross(uv);
    [branch] if (pass_ < 4.5) return handFollow(uv, kind);
    [branch] if (pass_ < 5.5) return handMiddles(uv);
    [branch] if (pass_ < 6.5) return handFar(uv);
    [branch] if (pass_ < 7.5) return handFill(uv);
    float4 c = handEven(uv);
    if (pass_ < 8.5) return c;
    [branch] if (kind < 0.5) {
        // 3.0.29-beta.24 (Jawaii's sign, its rose letters run together): flat tones, but the picture's own colour
        float3 lab = drawnLab(c.rgb), own = drawnLab(tex1.SampleLevel(samp1, uv, 0.0).rgb);
        float left = smoothstep(4.0, 10.0, length(own.yz - lab.yz)) * smoothstep(8.0, 20.0, own.x);
        // .25: the light and dark of a painted rose letter too - its colour alone left it in a smear
        float painted = smoothstep(12.0, 20.0, own.y) * smoothstep(0.8, 0.4, abs(atan2(own.z, own.y)));
        lab = float3(lerp(lab.x, own.x, max(left * 0.6, painted)), lerp(lab.yz, own.yz, max(left, painted)));
        c.rgb = drawnRgb(lab);
    }
    c = handGrade(c.rgb, c.a, kind);
    float strokes = kind < 0.5 ? handFibre(uv) : 0.0;
    c.rgb = saturate(c.rgb * (1.0 + strokes * (strokes < 0.0 ? 0.20 : 0.14)));
    return c;
}

// A level of it: footprint 0 the first, from the picture (t0; uiPixels.xy the filter's step, .z its level, .w the
// finest one's, sharpen the kind); 1 a smaller one, half the level before it (t0), the holes the picture's own (t1)
float4 drawn_ps(PresentOut i) : SV_Target {
    [branch] if (footprint > 1.25) return handAt(i.uv, footprint, sharpen);  // 3.0.29-beta.13
    if (footprint > 0.5)
        return float4(tex0.SampleLevel(samp0, i.uv, 0).rgb, tex1.SampleLevel(samp1, i.uv, uiPixels.w).a);
    return drawnAt(i.uv, uiPixels.xy, uiPixels.z, uiPixels.w, sharpen);
}

#ifndef UAGFX_SAFE
// 1.16, the world mirrored under the water (mirror.cpp): the last frame's opaque world (the sun map's casters, x y z
// u v and the game's colour) turned over the water's level twinX (up is -y) and drawn by the game's camera -
// r0-r11 the world into the view, f0-farZ its projection, uiPixels.xy the game's screen - into a picture of its own;
// what lay under the water is left out. footprint 1: the texture's holes (alpha under twinY) let through.
struct MirrorIn {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float4 colour : COLOR0;
    float under : TEXCOORD1;
};

MirrorIn mirror_vs(float3 p : POSITION, float2 uv : TEXCOORD0, float4 colour : COLOR0) {
    MirrorIn o;
    o.under = p.y - twinX;
    float4 w = float4(p.x, 2.0 * twinX - p.y, p.z, 1.0);
    float3 v = float3(dot(w, float4(r0, r1, r2, r3)), dot(w, float4(r4, r5, r6, r7)), dot(w, float4(r8, r9, r10, r11)));
    float z = max(v.z, nearZ + 0.01);
    float sx = v.x / z * f0 + cx, sy = v.y / z * f1 + cy;
    float nz = farZ * (1.0 - nearZ / z) / (farZ - nearZ);
    o.pos = float4((sx / uiPixels.x * 2.0 - 1.0) * z, (1.0 - sy / uiPixels.y * 2.0) * z, nz * z, z);
    o.uv = uv;
    o.colour = colour;
    return o;
}

float4 mirror_ps(MirrorIn i) : SV_Target {
    if (i.under > 0.05) discard;
    float4 t = tex0.Sample(samp0, i.uv);
    if (footprint > 0.5 && t.a < twinY) discard;
    return float4(t.rgb * i.colour.rgb, 1.0);
}

// 3.0.16-beta.16, the torches' and lamps' shadows (torch_shadows.cpp): a caster's triangle (x y z, u v, the game's
// colour - the mirror's) from a light's place (f0 f1 cx, reach cy) into one face of its cube - r0-r2 the face's x,
// r4-r6 its y, r8-r10 its way (core/point_shadows.hpp face) - its distance of the reach the depth; what lies within
// point_shadows::kNearIgnore of the light (its own holder) casts nothing. footprint 1: the texture's holes (alpha
// under twinY) let the light through.
struct TorchShadowIn {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float3 d : TEXCOORD1;
};

TorchShadowIn torch_shadow_vs(float3 p : POSITION, float2 uv : TEXCOORD0, float4 colour : COLOR0) {
    TorchShadowIn o;
    float3 d = p - float3(f0, f1, cx);
    float w = dot(d, float3(r8, r9, r10));
    o.pos = float4(dot(d, float3(r0, r1, r2)), dot(d, float3(r4, r5, r6)), w - 0.5, w);
    o.uv = uv;
    o.d = d;
    return o;
}

float torch_shadow_ps(TorchShadowIn i) : SV_Depth {
    float len = length(i.d);
    if (len < 8.0) discard;  // point_shadows::kNearIgnore
    if (footprint > 0.5 && tex0.Sample(samp0, i.uv).a < twinY) discard;
    return saturate(len / cy);
}

// 3.0.20-beta.50 (the owner's «делай 1-9», 2 - a trial of real shadows in the 3D view; core/sun_shadows,
// sun_shadows.cpp): the map's own models and ground seen from the sun's side into a map of depths, and that map laid
// over the picture. The box (the map file's places): sourceRect.xyz the light's right and .w its half side,
// sourceClamp.xyz its up and .w its depth each way, fogColor.xyz the way to the sun, twinX twinY twinW its middle.
// A place in it (core placeIn): across, down, how deep (0 the sun's side)
float3 sunPlace(float3 w) {
    float3 d = w - float3(twinX, twinY, twinW);
    return float3(0.5 + dot(d, sourceRect.xyz) / (2.0 * sourceRect.w),
                  0.5 - dot(d, sourceClamp.xyz) / (2.0 * sourceRect.w),
                  0.5 - dot(d, fogColor.xyz) / (2.0 * sourceClamp.w));
}
struct SunCasterOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};
SunCasterOut sun_caster_vs(float3 p : POSITION, float2 uv : TEXCOORD0) {
    SunCasterOut o;
    float3 at = sunPlace(p);
    o.pos = float4(at.x * 2.0 - 1.0, 1.0 - at.y * 2.0, at.z, 1.0);
    o.uv = uv;
    return o;
}
// footprint 1: a model's picture's holes (its key made clear: leaves, fences) cast none
void sun_caster_ps(SunCasterOut i) {
    if (footprint > 0.5 && tex0.Sample(samp0, i.uv).a < 0.5) discard;
}
// The map over the picture, multiplied in: a pixel's place in the world from its depth (r0-r11, f0-farZ), into the
// map file's by the axes' signs (holeX, holeY, holeH), into the box. In the shade where the map (t1; uiPixels.w its
// side) holds something nearer the sun there - sixteen of its texels round the place, a tent over them: a soft edge.
// As dark as the map's makers painted their shadows (twinH; fogColor.w how much of it), none by the box's edges. A
// model's face turned from the sun is dark by the map's own light already - none over it (its way from its
// neighbours' depths, the nearer of each two).
// 3.0.27-beta.60 (F147; TestHD 24.12, gef_fild12: a cliff's foot in sharp facets with thin dark lines): the map's own
// ground takes them by its slopes eased over its cells, not facet by facet, and has the light its makers painted back
// where it is turned from the sun and past the box, where it had no shadow at all (core sun_shadows::Tops, t0: four
// places a cell - the height drawn near and far, how much of the real shadow it takes, the light painted; holeF 1 / the
// cell's size, 0: none told).
float3 sunFileAt(int2 wp) {
    float3 v = bedViewAt(wp);  // past the far plane too
    float3 w = v.x * float3(r0, r1, r2) + v.y * float3(r3, r4, r5) + v.z * float3(r6, r7, r8) + float3(r9, r10, r11);
    return w * float3(holeX, holeY, holeH);
}
// a place's light painted, the mark of a wall of the makers' off it (core kTopWalled)
float4 sunTopOf(int2 at) {
    float4 t = tex0.Load(int3(at, 0));
    return float4(t.xyz, t.w < 2.0 ? t.w : t.w - 2.0);
}
// what a place is of the map's own tops, `away` off the eye, its facet's way n: x whether one of theirs (1), y how much
// of the real shadow it takes, z the light painted there. One of theirs between the heights drawn near and far - 0
// twice `within` off them and more, square to it, farther off by more: the picture's depth tells a place less well; an
// upright facet by flat ground a fifth as near: a house's foot, seldom the ground between two leaves (1000 off and
// farther not: a facet's way is told by its neighbours' depths, and all that lies past the far plane shares the depth's
// last few hundred steps); on a wall of the makers' - upright, on the side of two cells, between their heights there -:
// as it is painted (its light keeps their shadows, laid by the same rule: a real one over it shaded it twice)
float3 sunTopAt(float3 p, float3 n, float away) {
    float3 none = float3(0.0, 1.0, 1.0);
    uint wide, high;
    tex0.GetDimensions(wide, high);
    float2 cells = float2(wide, high) / 4.0, c = p.xz * holeF + cells * 0.5;
    float within = 0.5 + away * 0.002;
    float3 way = abs(n);
    [branch] if (max(way.x, way.z) >= 0.8) {  // a wall of the makers' between two cells: as it is painted
        bool z = way.z > way.x;
        float over = z ? c.y : c.x, along = z ? c.x : c.y, side = floor(over + 0.5), by = floor(along);
        float2 most = z ? cells.yx : cells;
        if (side >= 1.0 && side < most.x && by >= 0.0 && by < most.y && abs(over - side) <= within * holeF) {
            float at = (along - by) * 3.0, first = min(floor(at), 2.0), part = at - first;
            int2 one = int2(int(side) * 4 - 1, int(by) * 4 + int(first)), on = int2(0, 1), past = int2(1, 0);
            int2 mark = int2(int(side) * 4, int(by) * 4 + 1);
            if (z) one = one.yx, on = on.yx, past = past.yx, mark = mark.yx;
            float2 before = lerp(tex0.Load(int3(one, 0)).xy, tex0.Load(int3(one + on, 0)).xy, part);
            float2 after = lerp(tex0.Load(int3(one + past, 0)).xy, tex0.Load(int3(one + past + on, 0)).xy, part);
            float lo = min(min(before.x, before.y), min(after.x, after.y));
            float hi = max(max(before.x, before.y), max(after.x, after.y));
            if (tex0.Load(int3(mark, 0)).w >= 2.0 && hi <= 5.0e5 && p.y >= lo - within && p.y <= hi + within)
                return float3(1.0, 0.0, 1.0);
        }
    }
    float2 cell = floor(c);
    if (any(c < 0.0) || any(cell >= cells)) return none;
    float2 at = (c - cell) * 3.0, first = min(floor(at), 2.0), part = at - first;
    int2 from = int2(cell) * 4 + int2(first);
    // the mesh's own triangle there: its quads are cut from their second corner to their third
    bool lower = part.x + part.y <= 1.0;
    float4 a = sunTopOf(from + int2(1, 0)), b = sunTopOf(from + int2(0, 1));
    float4 o = sunTopOf(from + (lower ? int2(0, 0) : int2(1, 1)));
    if (o.x >= 5.0e5) return none;  // kNoTop: another's ground
    float2 t = lower ? part : 1.0 - part.yx;
    float4 told = o + (a - o) * t.x + (b - o) * t.y;
    float4 slope = float4(a.x - o.x, b.x - o.x, a.y - o.y, b.y - o.y) * 3.0 * holeF;
    float2 steep = float2(dot(slope.xy, slope.xy), dot(slope.zw, slope.zw));
    // an upright facet by flat ground: a house's foot (farther off the depth tells no facet's way)
    float close = away < 1000.0 && way.y < 0.5 && max(steep.x, steep.y) < 0.5 ? within * 0.2 : within;
    float off = max(min(told.x, told.y) - p.y, p.y - max(told.x, told.y)) / sqrt(1.0 + steep.x);
    return float3(1.0 - smoothstep(close, 2.0 * close, off), told.z, told.w);
}
// how much of the sun's map's shadows lies at a place in its box: none past the box, over it or deeper than it, whole
// 0.06 of it within. 3.0.27-beta.74: their ends by the eye's own place (holeUy, holeUz: off the box's middle), half a
// step of the box - 16 texels - within its own
float sunInside(float3 place) {
    float2 about = place.xy - float2(holeUy, holeUz), fromEdge = min(about, 1.0 - about) - 16.0 / uiPixels.w;
    float inside = smoothstep(0.0, 0.06, min(fromEdge.x, fromEdge.y));
    if (place.z <= 0.0 || place.z >= 1.0) inside = 0.0;
    return inside;
}
// how light a place is left (1: as it is). `shadowed`: how much of it the map of depths has in the shade; `lit`: its
// facet turned to the sun; `inside`: 1 in the box, 0 past it; `top`: what it is of the map's own ground (sunTopAt) -
// there the light its makers painted back, whatever way its facets look
float sunLaid(float3 top, float shadowed, float lit, float inside) {
    float other = lerp(1.0, twinH, shadowed * lit * inside);
    float ours = lerp(top.z, lerp(1.0, twinH, shadowed), top.y * inside);
    return lerp(other, ours, top.x);
}
float4 sun_shadow_ps(PresentOut i) : SV_Target {
    int2 wp = int2(i.pos.xy);
    float raw = sceneDepth.Load(int3(wp, 0));
    if (raw >= 0.99999) discard;  // nothing drawn there
    float3 here = sunFileAt(wp);
    float3 place = sunPlace(here);
    float inside = sunInside(place);
    if (inside <= 0.0 && holeF <= 0.0) discard;
    // past the far plane the depth's steps are a pixel's size and more: the way by pixels farther apart there
    float away = bedDepth(raw);
    int apart = 1 + int(clamp((away - farZ) / 300.0, 0.0, 5.0));
    int2 last = int2(uiPixels.xy) - 1;
    float3 left = sunFileAt(max(wp - int2(apart, 0), int2(0, 0))), right = sunFileAt(min(wp + int2(apart, 0), last));
    float3 above = sunFileAt(max(wp - int2(0, apart), int2(0, 0))), below = sunFileAt(min(wp + int2(0, apart), last));
    // the nearer of each two; by the picture's edge the one there is
    bool onX = wp.x + apart <= last.x && dot(right - here, right - here) < dot(here - left, here - left);
    bool onY = wp.y + apart <= last.y && dot(below - here, below - here) < dot(here - above, here - above);
    float3 across = onX || wp.x < apart ? right - here : here - left;
    float3 down = onY || wp.y < apart ? below - here : here - above;
    float3 n = cross(across, down);
    float len = length(n);
    if (len < 1e-9) discard;
    n /= len;
    float3 eye = float3(r9, r10, r11) * float3(holeX, holeY, holeH);
    if (dot(n, eye - here) < 0.0) n = -n;  // towards the eye
    float facing = dot(n, fogColor.xyz);
    float lit = saturate(facing * 4.0);
    float3 top = float3(0.0, 1.0, 1.0);
    if (holeF > 0.0) {  // on the land as it lies: the far bend's drop (its from holeZ, its k holeG) taken back
        float past = max(length(here.xz - eye.xz) - holeZ, 0.0);
        top = sunTopAt(here - float3(0.0, holeG * past * past, 0.0), n, away);
    }
    if (top.x <= 0.0 && lit * inside <= 0.0) discard;
    float shade = 0.0;
    [branch] if (inside > 0.0 && max(lit * (1.0 - top.x), top.x * top.y) > 0.0) {
        float bias = (1.5 + 3.0 * (1.0 - saturate(facing))) / (2.0 * sourceClamp.w);
        float2 at = place.xy * uiPixels.w - 0.5;
        float2 base = floor(at), part = at - base;
        [unroll] for (int y = -1; y <= 2; ++y) {
            [unroll] for (int x = -1; x <= 2; ++x) {
                float depth = tex1.Load(int3(int2(base) + int2(x, y), 0)).r;
                float wx = x < 0 ? 1.0 - part.x : (x > 1 ? part.x : 1.0);
                float wy = y < 0 ? 1.0 - part.y : (y > 1 ? part.y : 1.0);
                shade += (depth < place.z - bias ? 1.0 : 0.0) * wx * wy;
            }
        }
        shade *= fogColor.w / 9.0;
    }
    float k = sunLaid(top, shade, lit, inside);
    return float4(k, k, k, 1.0);
}
#endif

// 0.80, footprints (ao.cpp applySteps): on the ground (the picture's depth, the camera backwards) about each step of
// t1 - two texels: its place (xyz) and way (w), then its age 0-1 (x) - footprint how many; twinX the kind: 1 snow,
// 2 sand (a foot's print, fading), 3 dust (a puff spreading and thinning). Blended over by its alpha.
// 3.0.25-beta.42 (the owner 11.12, the footprints page's 2: «так норм»): the second texel's y its gait (core/gait) -
// 1 a foot's print as before, 2 a hopper's round dent (its rim the deepest), 3 a crawler's furrow: a piece from its
// place z units back along its way, swaying across it with the furrow's length (w at the piece's start), no dust
float stepPrint(int k, float3 w, int kind) {  // step k's print (its alpha) at the world's w
    float4 s = tex1.Load(int3(2 * k, 0, 0));
    if (abs(w.y - s.y) > 3.0) return 0.0;  // core/step_tiles.hpp's kRise
    float4 t = tex1.Load(int3(2 * k + 1, 0, 0));  // its age, gait, a furrow piece's length, the furrow's at its start
    float age = t.x;
    int gait = int(t.y + 0.5);
    float2 d = w.xz - s.xz;
    float ca = cos(s.w), sa = sin(s.w);
    float2 l = float2(d.x * ca + d.y * sa, -d.x * sa + d.y * ca);  // along its way, across it
    if (gait == 3) {
        if (kind == 3 || l.x < -t.z - 0.4 || l.x > 0.4 || abs(l.y) > 1.4) return 0.0;
        float arc = t.w + t.z + l.x;  // the furrow's length here
        float sway = 0.4 * (sin(6.2832 * arc / 6.0) + 0.35 * sin(6.2832 * arc / 2.58 + 1.3));
        float furrow = smoothstep(0.7, 0.315, abs(l.y - sway));
        furrow *= smoothstep(-t.z - 0.4, -t.z, l.x) * smoothstep(0.4, 0.0, l.x);  // its ends under the next pieces'
        return furrow * (1.0 - age * age);
    }
    if (dot(d, d) > 40.0) return 0.0;  // its kReach
    if (kind == 3) {
        float r = 1.0 + 4.0 * age;
        float puff = exp(-dot(d, d) / (r * r)) * (1.0 - age) * (1.0 - age);
        return puff * (0.7 + 0.3 * valueNoise(w.xz * 0.8 + s.xz));
    }
    if (gait == 2) {
        float r = length(d) / 1.7;
        return smoothstep(1.0, 0.78, r) * (0.72 + 0.28 * smoothstep(0.25, 0.85, r)) * (1.0 - age * age);
    }
    float e = length(l / float2(1.6, 0.75));  // 2.7.35: half again as big (were 2.2 by 1 units)
    return smoothstep(1.0, 0.65, e) * (1.0 - age * age);
}

// 3.0.5-beta.9 (R-VMPQKX: 4.1 ms of a Radeon 610M's frame - every pixel went through all 64 steps): t1's rows from the
// second hold the screen's tiles of 64 pixels (core/step_tiles.hpp, twinY by twinW of them), a texel a tile - the steps
// that may touch it as four 16-bit masks, whole numbers in its channels; a pixel goes through its tile's alone
float4 steps_ps(PresentOut i) : SV_Target {
    int2 wp = int2(i.pos.xy);
    int2 tile = min(wp / 64, int2(int(twinY + 0.5), int(twinW + 0.5)) - 1);
    uint4 parts = uint4(tex1.Load(int3(tile.x, tile.y + 1, 0)) + 0.5);
    if (all(parts == 0)) discard;
    if (sceneDepth.Load(int3(wp, 0)) >= 0.99999) discard;
    float3 v = viewAt(wp);
    float3 w = v.x * float3(r0, r1, r2) + v.y * float3(r3, r4, r5) + v.z * float3(r6, r7, r8) + float3(r9, r10, r11);
    int kind = int(twinX + 0.5);
    float a = 0.0;
    [loop] for (int part = 0; part < 4; ++part) {
        uint bits = part == 0 ? parts.x : part == 1 ? parts.y : part == 2 ? parts.z : parts.w;
        [loop] while (bits != 0) {
            uint low = bits & (0u - bits);  // the lowest step left (no firstbitlow: shader model 4 too)
            bits ^= low;
            a = max(a, stepPrint(part * 16 + int(round(log2(float(low)))), w, kind));
        }
    }
    // 3.0.25-beta.4 (the seasons page's 4): in the winter's snow (sourceRect.x its amount; 0 the map's own snow,
    // white all over) the prints where it lies alone
    if (sourceRect.x > 0.0) a *= winterCover(w.xz, sourceRect.x, 0.0);
    if (a < 0.01) discard;
    float3 colour = kind == 1   ? float3(0.42, 0.48, 0.62)
                    : kind == 2 ? float3(0.50, 0.38, 0.24)
                                : float3(0.82, 0.74, 0.60);
    // 2.7.35 (the tester in Comodo: «Сліди на снігу й піску - еле заметно»): the prints darker
    float most = kind == 1 ? 0.62 : kind == 2 ? 0.52 : 0.35;
    return float4(colour, a * most);
}

// 3.0.27-beta.52: how much of the sun's rays lies before what is `away` from the eye - in the 3D view (holeY over 0)
// ever less of them past holeX, by holeY (the land's horizon) as little as before the sky: the sea past its bed's
// horizon has nothing drawn under it and stood a third as light as the sea before it, a line across the sea
float raysShare(float away) { return holeY > 0.0 ? lerp(1.0, 0.3, smoothstep(holeX, holeY, away)) : 1.0; }

// 0.73, light in the air (haze.cpp), added onto the picture: about each light of the torches' pass (t1, footprint of
// them, as torch_light_ps reads them) the air glows - the light scattered along the view up to what the pixel shows
// (its depth), so a wall hides the glow behind it - twinX its strength; and under the open sky (twinY its strength)
// rays from the sky where the map's edge shows it, streaming away from the sun (sourceRect.xy, target pixels). 2.5.7:
// drawn at a share of the world's size (sourceRect.w: 2 at half - a quarter of the pixels, of the rays' 24 depth reads
// each), each pixel the world's it stands for, then laid over smoothly (half_over_ps, added).
float4 shafts_ps(PresentOut i) : SV_Target {
    int2 last = int2(uiPixels.xy) - 1;
    int2 wp = min(int2(i.pos.xy * max(sourceRect.w, 1.0)), last);
    float raw = sceneDepth.Load(int3(wp, 0));
    float2 g = (float2(wp) - float2(jitterX, jitterY)) / scale;
    float3 dir = normalize(float3((g.x - cx) / f0, (g.y - cy) / f1, 1.0));
    float far = raw >= 0.99999 ? 1e4 : length(viewFromZ(wp, bedDepth(raw)));
    float3 sum = float3(0.0, 0.0, 0.0);
    int count = int(footprint);
    [loop] for (int k = 0; k < count; ++k) {
        float4 t = tex1.Load(int3(2 * k, 0, 0));
        float t0 = dot(t.xyz, dir);
        float h = sqrt(max(dot(t.xyz, t.xyz) - t0 * t0, 0.0));
        if (h >= t.w) continue;
        h = max(h, 2.0);
        float along = (atan((far - t0) / h) + atan(t0 / h)) / h;  // the integral of 1 / distance^2 along the view
        float4 c = tex1.Load(int3(2 * k + 1, 0, 0));
        float fall = 1.0 - h / t.w;
        // 2.7.36: the skills' lights (twinW to twinH in the list) a third - sixteen of a Magnus whitened the air
        float share = float(k) >= twinW && float(k) < twinH ? 0.33 : 1.0;
        sum += c.rgb * (abs(c.w) * along * fall * fall * twinX * share);  // 2.7.24: a ground light's negative
    }
    if (twinY > 0.0) {
        float2 toSun = sourceRect.xy - float2(wp);
        float2 stride = toSun / max(length(toSun), 1.0) * min(length(toSun), 0.45 * length(uiPixels.xy)) / 24.0;
        // 3.0.29-beta.19 (the survey 30.12, 7: Yuno, a level line over the sky by the sun's row): each pixel's way
        // a few degrees its own, and only what lies in the picture counts - past its edge every step read the one
        // outermost column, a tower's edge there drawn out across the whole sky
        float turn = (hash12(float2(wp) + 19.0) - 0.5) * 0.14;
        stride += float2(-stride.y, stride.x) * turn;
        float2 q = float2(wp) + stride * hash12(float2(wp));  // dithered: no bands
        float rays = 0.0, decay = 1.0, within = 0.0, all_ = 0.0;
        [loop] for (int s = 0; s < 24; ++s) {
            q += stride;
            // two pixels within the picture: its outermost row may tell of no sky
            if (q.x >= 2.0 && q.y >= 2.0 && q.x < float(last.x - 1) && q.y < float(last.y - 1)) {
                rays += (sceneDepth.Load(int3(int2(q), 0)) >= 0.99999 ? 1.0 : 0.0) * decay;
                within += decay;
            }
            all_ += decay;
            decay *= 0.94;
        }
        // 3.0.29-beta.28 (TestHD 30.12, Alberta: grain in the sky by the picture's side): with no step of its way in
        // the picture, or one, a pixel had none of the rays or all of them - the pixel's own sky told in their place
        float few = max(1.5 - within, 0.0);
        rays = (rays + (raw >= 0.99999 ? few : 0.0)) * all_ / (within + few);
        float share = raw >= 0.99999 ? 0.3 : raysShare(far);
        sum += sourceRect.z * float3(1.0, 0.93, 0.78) * (rays / 24.0 * twinY * share);
        // 3.0.29-beta.18 (the survey's 7): half a step of the eight bits at random - a level line over the clear sky
        sum = max(sum + (hash12(float2(wp) + 0.5) - 0.5) / 255.0, 0.0);
    }
    if (dot(sum, sum) < 1e-6) discard;
    return float4(sum, 1.0);
}

// 0.72, reflections on the floor (haze.cpp): what faces up - the floors of the dungeons and houses, the ground in the
// rain - reflects the picture (t2, before it) along the mirrored view, the more the flatter one looks
// along it. twinX its strength. 0.86: drawn at half the world's size (a pixel for four: a quarter of the rays),
// premultiplied - none where nothing reflects - then laid over the world by half_over_ps. 2.7.36: twinW the night.
float4 floor_reflect_ps(PresentOut i) : SV_Target {
    int2 last = int2(uiPixels.xy) - 1;
    int2 wp = min(int2(i.pos.xy) * 2, last);
    if (sceneDepth.Load(int3(wp, 0)) >= 0.99999) return float4(0.0, 0.0, 0.0, 0.0);
    // 3.0.27-beta.59 (F133; TestHD 23.12, ein_fild07 in the rain: a straight border across the far sea and the hills):
    // the ground past the game's far plane at its own depth (bedViewAt; on the plane, one wall facing the eye, none of
    // it was wet), its slope by pixels farther apart as ground_life_ps's - the wet thins out on the way to the painted
    // horizon, which has none
    float3 p = bedViewAt(wp);
    float sight = 1.0 - smoothstep(1.0, 2.6, p.z / farZ);
    if (sight <= 0.0) return float4(0.0, 0.0, 0.0, 0.0);
    int apart = 1 + int(clamp((p.z - farZ) / 300.0, 0.0, 5.0));
    float3 l = bedViewAt(max(wp - int2(apart, 0), int2(0, 0))), r = bedViewAt(min(wp + int2(apart, 0), last));
    float3 u = bedViewAt(max(wp - int2(0, apart), int2(0, 0))), d = bedViewAt(min(wp + int2(0, apart), last));
    float3 dx = abs(r.z - p.z) < abs(p.z - l.z) ? r - p : p - l;
    float3 dy = abs(d.z - p.z) < abs(p.z - u.z) ? d - p : p - u;
    float3 n = normalize(cross(dy, dx));
    if (dot(n, p) > 0.0) n = -n;  // towards the camera
    float3 v = normalize(p);
    // 2.2.2: where both neighbours of a side lie off this surface (a thin edge, a gap's or a step's rim) its normal is
    // a guess that changes as the camera turns, nearly across the view - a reflection flashed there. It fades out from
    // a jump of 0.8 % of the depth (a floor's own is under 0.1 % a pixel), and where the normal turns from the camera
    // (a floor faces it by half or more).
    float breakX = min(abs(r.z - p.z), abs(p.z - l.z)), breakY = min(abs(d.z - p.z), abs(p.z - u.z));
    float rim = smoothstep(0.008, 0.02, max(breakX, breakY) / p.z);
    float3 nw = n.x * float3(r0, r1, r2) + n.y * float3(r3, r4, r5) + n.z * float3(r6, r7, r8);
    // 2.7.16 (the tester at prt_fild08 in the rain: «квадратность на дороге», «отражения побитые»): the rain's water
    // lies level - it mirrors along the world's up, not each triangle's own slope - and a gentle hill's faces hold it
    // alike; by a face's own flatness (0.88-0.97) one face of a slope was wet and the next dry, a reflection cut at
    // their edges. The floors of dungeons and houses (no rain) as before.
    bool rain = twinY > 0.0;
    float3 up = normalize(float3(-r1, -r4, -r7));  // the world's up (-y) in the view
    if (dot(up, p) > 0.0) up = -up;
    float3 nr = rain ? up : n;
    float flat = rain ? smoothstep(0.6, 0.85, -nw.y) : smoothstep(0.88, 0.97, -nw.y);  // up is -y
    float shine = sight * flat * (1.0 - rim) * smoothstep(0.15, 0.3, dot(-v, nr));  // what reflects
    // 3.0.18-beta.252 (R-9UNG8S, the owner on prtg_cas01: «в замке трава плоская с отражением»): a castle's halls
    // reflect, its courtyards' grass does not - green ground about the pixel (the grass's own test of a root,
    // greenGround, softly over five pixels: a field's yellow and dark specks are no polished floor)
    if (!rain && shine > 0.0) {
        float3 m = sceneColor.Load(int3(wp, 0)).rgb;
        m += sceneColor.Load(int3(clamp(wp + int2(3, 0), int2(0, 0), last), 0)).rgb;
        m += sceneColor.Load(int3(clamp(wp - int2(3, 0), int2(0, 0), last), 0)).rgb;
        m += sceneColor.Load(int3(clamp(wp + int2(0, 3), int2(0, 0), last), 0)).rgb;
        m += sceneColor.Load(int3(clamp(wp - int2(0, 3), int2(0, 0), last), 0)).rgb;
        m *= 0.2;
        float grassy = smoothstep(1.0, 1.06, m.g / max(m.r, 1e-3)) * smoothstep(1.05, 1.2, m.g / max(m.b, 1e-3)) *
                       smoothstep(0.08, 0.14, m.g);
        shine *= 1.0 - grassy;
    }
    // the rain's wet darkens a rim as the floor about it (taken for floor): no light specks along the edges
    float wet = rain ? sight * lerp(flat, 1.0, rim) : 0.0;
    if (shine <= 0.0 && wet <= 0.0) return float4(0.0, 0.0, 0.0, 0.0);
    float weight = 0.0;
    float3 c = float3(0.0, 0.0, 0.0);
    if (shine > 0.0 && p.z < farZ)  // 2.7.17: the rain's water mirrors what stands close by
        c = rain ? puddleReflection(p + nr * 0.6, reflect(v, nr), uiPixels.xy, weight)
                 : reflectionIn(p + nr * 0.6, reflect(v, nr), uiPixels.xy, weight);
    float fresnel = 0.04 + 0.96 * pow(1.0 - saturate(dot(-v, nr)), 5.0);
    // 2.7.43 (the user: «отражение должно быть в калюжах, а не на песке под дождём»): in the rain only the puddles
    // mirror - the wet ground round them darker, no mirror
    float a = rain ? 0.0 : shine * weight * twinX * (0.35 + 0.65 * saturate(fresnel * 4.0));
    // 0.97, wet ground (twinY): the ground a little darker all over, and puddles - patches of noise over the world,
    // the same wherever the camera goes - mirroring nearly as water does.
    float dark = 0.0;
    if (twinY > 0.0) {
        float3 world = p.x * float3(r0, r1, r2) + p.y * float3(r3, r4, r5) + p.z * float3(r6, r7, r8) +
                       float3(r9, r10, r11);
        // 2.7.43: puddles only where the ground is hard - paving, stone, trodden earth: grey or dark, not much
        // colour; sand, grass and snow take the water in. Smaller (about 12 units, not 22) and fewer.
        float3 ground = sceneColor.Load(int3(wp, 0)).rgb;
        float top = max(ground.r, max(ground.g, ground.b)), low = min(ground.r, min(ground.g, ground.b));
        float tint = (top - low) / max(top, 1e-3);
        float light = dot(ground, float3(0.3, 0.59, 0.11));
        float hard = smoothstep(0.32, 0.18, tint) * (1.0 - smoothstep(0.62, 0.78, light));
        float n0 = valueNoise(world.xz * 0.08) * 0.7 + valueNoise(world.xz * 0.3 + 3.1) * 0.3;
        float puddle = smoothstep(0.6, 0.68, n0) * shine * hard;
        // 2.7.36 (the tester in Comodo: «меняется только отражение, а так визуально ничего не меняется»): the wet
        // ground darker - 16 % was hardly seen - and a puddle shows the sky where nothing close stands in it; 2.7.43:
        // a darker sky, and much of it only looking along the puddle - big grey stains lay over the sand
        dark = (0.3 + 0.15 * puddle) * wet * twinY;
        float3 sky = float3(0.42, 0.46, 0.52) * lerp(1.0, 0.15, twinW);
        float pa = puddle * (0.2 + 0.6 * saturate(fresnel * 3.0) + 0.3 * weight) * twinY;
        if (pa > a) {
            c = lerp(sky, c, weight);
            a = pa;
        }
        // 1.7: rings where the rain's drops fall into the puddles (sharpen the time); 2.7.36: thicker - a twentieth
        // of a unit was lost at the pass's half size
        float2 rc = world.xz * 0.6;
        float2 cid = floor(rc);
        float2 cf = frac(rc) - (0.3 + 0.4 * float2(hash12(cid + 1.3), hash12(cid + 4.1)));
        float age = frac(sharpen * 0.9 + hash12(cid));
        float ring = exp(-pow((length(cf) - age * 0.45) * 12.0, 2.0)) * (1.0 - age) * puddle * twinY;
        c = lerp(c, float3(0.92, 0.95, 1.0) * lerp(1.0, 0.35, twinW), saturate(ring * 0.7));
        a = max(a, ring * 0.45);
    }
    // Premultiplied over: the ground darkened by `dark`, then the reflection over it by `a`.
    return float4(c * a, 1.0 - (1.0 - dark) * (1.0 - a));
}

// 0.86: a half-size premultiplied picture (t0) laid over the world, smoothly (uiPixels.xy the world's size).
float4 half_over_ps(PresentOut i) : SV_Target {
    float4 c = tex0.SampleLevel(samp0, i.pos.xy / uiPixels.xy, 0);
    if (c.a < 0.003) discard;
    return c;
}

// 0.35, heat haze (heat.cpp): where the hot air rises - over the torches' flames, burning skills, lava, and far off
// in the desert - the picture is read from its copy (t2) a little aside, the aside drifting up. t1 holds a texel a
// spot - its middle (target pixels) .xy, radius .z, strength .w - footprint how many; twinX the desert's (0 none, by
// the depth, t3), sharpen the time, scale k, uiPixels.xy the world's size.
float4 heat_ps(PresentOut i) : SV_Target {
    float2 p = i.pos.xy;
    float heat = 0.0;
    int count = int(footprint);
    float2 swirl = float2(0.0, 0.0);
    float t = sharpen;
    [loop] for (int k = 0; k < count; ++k) {
        float4 s = tex1.Load(int3(k, 0, 0));
        float2 d = p - s.xy;
        if (s.w < 0.0) {  // 0.38: a portal - the air turns about it, faster near its middle
            float r = length(d) / max(s.z, 1.0);
            float f = saturate(1.0 - r);
            float turn = -s.w * f * f * (0.8 + 0.2 * sin(t * 1.5 + r * 6.0));  // 0.39.1: steadier
            swirl += float2(-d.y, d.x) / max(length(d), 1.0) * turn * 6.0 * scale;
            continue;
        }
        d.y *= d.y > 0.0 ? 2.0 : 0.6;  // further above than below
        float f = saturate(1.0 - dot(d, d) / max(s.z * s.z, 1.0));
        heat += s.w * f * f;
    }
    if (twinX > 0.0) heat += twinX * smoothstep(250.0, 900.0, viewDepth(sceneDepth.Load(int3(int2(p), 0))));
    // 3.0.16-beta.37: [effects] hallucination_wave (twinY its amount now, 0-1) - the whole picture sways: slow waves
    // across the screen's height, a smaller one across its width
    if (twinY > 0.0) {
        float2 at = p / uiPixels.xy;
        swirl += float2(sin(at.y * 14.0 + t * 2.1) * 7.0 + sin(at.y * 31.0 - t * 3.3) * 2.0,
                        sin(at.x * 9.0 + t * 1.6) * 3.0) * twinY * scale;
    }
    if (heat < 0.002 && dot(swirl, swirl) < 0.01) discard;
    float2 q = p / scale * 0.06;
    float2 n = float2(fbm4(q + float2(0.0, t * 1.4)), fbm4(q * 1.3 + float2(4.1, t * 1.7))) - 0.5;
    float2 aside = n * saturate(heat) * 4.0 * scale + swirl;
    return float4(sceneColor.SampleLevel(samp0, (p + aside) / uiPixels.xy, 0).rgb, 1.0);
}

// 0.39, the driver's own weather (weather.cpp): three layers of particles, far to near, falling (or blown) through
// cells of the screen - a particle a cell, some cells empty - each layer moved by the camera's moves (sourceRect.xy,
// game pixels) the more the nearer. twinX the kind (1 snow, 2 rain, 3 leaves, 4 sand; 0.70: 5 pollen, 6 dust - motes
// drifting in the air), footprint how much (1 = 100 %),
// sharpen the time, scale k. Blended over the picture by its alpha.
// 3.0.5-beta.19 (the user: «делай» - R-CRSXXA: the pollen still 2.37 ms of a Radeon 610M's 22 on «Середні» with its
// far particles left out: the full-screen pass's own work for each of two million pixels - its three layers' cells,
// the kind's numbers, the presence's hash): the particles as small quads (weather_vs - six vertices a cell, the
// layers far to near - each its particle's reach within its own cell), shaded by weather_quad_ps as weather_ps does
// (one function): the pixels near a particle alone. Sand keeps weather_ps: its air lies over the whole picture.

// A layer of the kind: how near it is (depth), its cells' side, its fall, how far the wind blows it, how many of its
// cells hold a particle
struct WeatherLayer {
    float depth;
    float cell;
    float2 fall;
    float blown;
    float presence;
};

WeatherLayer weatherLayer(int kind, int layer, float t) {
    WeatherLayer w;
    w.depth = 0.6 + 0.5 * float(layer);
    w.cell = (kind == 1 ? 36.0 : kind == 2 ? 22.0 : kind == 3 ? 110.0 : kind == 4 ? 60.0 : 80.0) * w.depth;
    w.fall = kind == 1 ? float2(8.0 * sin(t * 0.21), 34.0)
             : kind == 2 ? float2(-55.0, 520.0)
             : kind == 3 ? float2(18.0, 26.0)
             : kind == 4 ? float2(-300.0, 14.0)
                         : float2(5.0, kind == 5 ? -3.0 : 2.0);
    // 1.22: the shared wind blows it along the screen (sourceRect.z how far so far, .w how fast now)
    w.blown = kind == 1 ? 1.0 : kind == 2 ? 0.6 : kind == 3 ? 1.6 : kind == 4 ? 2.5 : 0.4;
    // 2.7.35: a few more leaves (the tester in Comodo: «Листопад плохо заметно»)
    w.presence = kind == 3 ? 0.24 : kind == 4 ? 0.35 : kind >= 5 ? 0.3 : 0.55;
    return w;
}

// a picture's place (game pixels) plus this: its place in the layer's cells
float2 weatherShift(WeatherLayer w, float t) {
    return sourceRect.xy * w.depth - w.fall * w.depth * t - float2(sourceRect.z * w.blown, 0.0) * w.depth;
}

// 3.0.5-beta.18 (R-H3QJBG): how far from its middle a particle reaches - its shape and its own motion at their most;
// past it a pixel gets under 1e-4 of it (a leaf's: none). x and y apart (weather_vs's quad), the kind's own test in
// weatherShare. fall: the layer's with the wind (rain's way).
float2 weatherReach(int kind, float depth, float2 fall) {
    if (kind == 1) return (3.01 * (0.9 + 0.8 * depth) + 4.0 * depth).xx;  // the flake and its sway
    if (kind == 2) {  // the streak, 10 depth along its way, its across under 1e-4 within sqrt(2.83 depth)
        float2 way = abs(normalize(fall));
        float along = 10.0 * depth, across = sqrt(2.83 * depth);
        return float2(along * way.x + across * way.y, along * way.y + across * way.x);
    }
    if (kind == 3) return (7.0 * depth).xx;  // the leaf, whichever way it lies (3.0.28-beta.29)
    if (kind == 4) return float2(70.02 * depth, 2.43 * depth);         // the ellipse under 1e-4
    return (3.0 * (0.45 + 0.35 * depth) + 8.49 * depth).xx;            // the mote and its wander
}

// The particle of the cell of the layer that the place q (the picture's place plus weatherShift) lies in: its share
// of the pixel (alpha; 0 none) and its colour. lit, litColour: the dust's light (weather_ps)
float weatherShare(int kind, int layer, WeatherLayer w, float2 q, float t, float lit, float3 litColour,
                   out float3 colour) {
    colour = float3(1.0, 1.0, 1.0);
    float2 id = floor(q / w.cell);
    float2 f = frac(q / w.cell);
    if (hash12(id + float2(91.0, 17.0) * float(layer + 1)) > w.presence * footprint) return 0.0;
    float2 h = float2(hash12(id + float(layer) * 17.0), hash12(id * 1.7 + float(layer) * 3.1));
    float2 d = (f - (0.2 + 0.6 * h)) * w.cell;  // from the particle, game pixels
    float2 fall = w.fall + float2(sourceRect.w * w.blown, 0.0);
    float depth = w.depth;
    // 3.0.5-beta.18: a pixel the particle does not reach (weatherReach) goes on before the sines and the exp
    bool close;
    if (kind == 1) {
        float reach = 3.01 * (0.9 + 0.8 * depth) + 4.0 * depth;
        close = dot(d, d) <= reach * reach;
    } else if (kind == 2) {
        float2 way = normalize(fall);
        float along = dot(d, way), across = dot(d, float2(-way.y, way.x));
        close = abs(along) < 10.0 * depth && across * across <= 2.83 * depth;
    } else if (kind == 3) {
        close = dot(d, d) < 49.0 * depth * depth;
    } else if (kind == 4) {
        float2 e = d / float2(26.0 * depth, 0.9 * depth);
        close = dot(e, e) <= 7.25;
    } else {
        float reach = 3.0 * (0.45 + 0.35 * depth) + 8.49 * depth;
        close = dot(d, d) <= reach * reach;
    }
    float share = 0.0;
    [branch] if (close) {
        float shape = 0.0;
        float alpha = 0.0;
        float leafLight = 1.0;
        if (kind == 1) {  // snow: a soft flake, swaying
            d.x += sin(t * 1.3 + h.x * 6.28) * 4.0 * depth;
            float r = 0.9 + 0.8 * depth;
            shape = exp(-dot(d, d) / (r * r));
            alpha = 0.85;
        } else if (kind == 2) {  // rain: a thin streak along its fall
            float2 dir = normalize(fall);
            float along = dot(d, dir), across = dot(d, float2(-dir.y, dir.x));
            shape = exp(-across * across / (0.35 * depth)) * saturate(1.0 - abs(along) / (10.0 * depth));
            colour = float3(0.78, 0.83, 0.92);
            alpha = 0.32;
        } else if (kind == 3) {  // a leaf: tumbling as it falls, its width turning
            // 2.7.35: twice as big - 7 by 4 game pixels in the middle layer read as orange specks at 1080p
            // 3.0.28-beta.29 (Payon in the summer 29.12: smooth discs - orange blobs on the ground): a leaf's own
            // outline - lying at its own angle, pointed at both ends and broader by the stalk, its vein darker, one
            // half in the shade - turning about its length, never past the reach (weatherReach)
            float lie = h.y * 6.28 + 0.5 * sin(t * 0.9 + h.x * 6.28);
            float2 way = float2(cos(lie), sin(lie));
            float turn = 0.35 + 0.65 * abs(sin(t * 2.1 + h.y * 6.28));
            float2 e = float2(dot(d, way), dot(d, float2(-way.y, way.x))) / (6.9 * depth);
            float body = saturate(1.0 - e.x * e.x);
            float side = 0.52 * turn * body * (1.0 - 0.28 * e.x);
            float edge = 0.6 / (6.9 * depth * max(scale, 1.0));
            shape = smoothstep(-edge, edge, side - abs(e.y)) * step(abs(e.x), 1.0);
            leafLight = (e.y > 0.0 ? 1.08 : 0.86) * (1.0 - 0.3 * smoothstep(0.09, 0.03, abs(e.y)));
            colour = h.x < 0.4    ? float3(0.86, 0.45, 0.13)
                     : h.x < 0.75 ? float3(0.58, 0.36, 0.16)
                                  : float3(0.62, 0.66, 0.2);
            colour *= leafLight;
            alpha = 0.92;
        } else if (kind == 4) {  // sand: a streak blown across
            float2 e = d / float2(26.0 * depth, 0.9 * depth);
            shape = exp(-dot(e, e));
            colour = float3(0.86, 0.76, 0.56);
            alpha = 0.14;
        } else {  // a mote: wandering slowly, now catching the light, now not
            d += float2(sin(t * 0.37 + h.x * 6.28), cos(t * 0.29 + h.y * 6.28)) * 6.0 * depth;
            float r = 0.45 + 0.35 * depth;
            shape = exp(-dot(d, d) / (r * r)) * (0.55 + 0.45 * sin(t * (0.8 + h.y) + h.x * 20.0));
            colour = kind == 5 ? float3(1.0, 0.95, 0.75) : litColour;
            alpha = kind == 5 ? 0.55 : min(0.35 * lit, 0.8);
        }
        share = saturate(shape) * alpha;
    }
    return share;
}

// 1.23, dust in the light (twinY): indoors the motes show where light falls on what is behind them (the picture's
// copy, t0) - in the beams, by the torches - and hardly in the dark; tinted by that light. 2.6.20: lit, a mote is
// lighter than what is behind it, and a third of it stays in the dark (by a torch's yellow wall the motes took the
// wall's own colour and the dark put them out - on, the dust was gone)
void weatherLight(int kind, float2 at, out float lit, out float3 litColour) {
    lit = 1.0;
    litColour = float3(0.85, 0.80, 0.70);
    if (twinY > 0.0 && kind == 6) {
        float3 under = tex0.Load(int3(int2(at), 0)).rgb;
        float l = dot(under, float3(0.299, 0.587, 0.114));
        lit = lerp(1.0, 0.3 + 2.1 * smoothstep(0.12, 0.55, l), twinY);
        litColour = lerp(litColour, saturate(under * 1.6 + 0.35), 0.6 * twinY);
    }
}

float4 weather_ps(PresentOut i) : SV_Target {
    float2 p = i.pos.xy / scale;  // game pixels
    float t = sharpen;
    int kind = int(twinX + 0.5);
    if (kind == 7) {  // 3.0.25-beta.5 (the seasons page's 16): a blizzard's air over its snow (twinW), rolling on the
                      // wind, dimmer by night (twinH)
        float storm = saturate(twinW);
        float way = sourceRect.w < 0.0 ? -1.0 : 1.0;
        float rolling = 0.6 + 0.4 * fbm4(p * 0.004 - float2(way * t * 0.5, -t * 0.08));
        float air = storm * 0.42 * rolling;
        if (air < 0.003) discard;
        return float4(float3(0.87, 0.90, 0.94) * lerp(1.0, 0.22, saturate(twinH)), saturate(air));
    }
    float3 sum = float3(0.0, 0.0, 0.0);
    float a = 0.0;
    float lit;
    float3 litColour;
    weatherLight(kind, i.pos.xy, lit, litColour);
    [unroll] for (int layer = 0; layer < 3; ++layer) {
        WeatherLayer w = weatherLayer(kind, layer, t);
        float3 colour;
        float s = weatherShare(kind, layer, w, p + weatherShift(w, t), t, lit, litColour, colour);
        sum += colour * s;
        a += s;
    }
    if (kind == 4) {  // and the air itself a little sandy; 3.0.22-beta.23: in a storm (twinW) thick with it, rolling
        float storm = saturate(twinW);
        float way = sourceRect.w < 0.0 ? -1.0 : 1.0;  // the shared wind's along the screen
        float rolling = 0.62 + 0.38 * fbm4(p * 0.0035 - float2(way * t * 0.30, -t * 0.04));
        float air = 0.05 * footprint + storm * 0.68 * rolling;
        sum += lerp(float3(0.86, 0.76, 0.56), float3(0.70, 0.55, 0.36), storm) * air;
        a += air;
    }
    if (a < 0.003) discard;
    return float4(sum / a, saturate(a));
}

// 3.0.5-beta.19: a cell of a layer each six vertices - the layers one after another, far to near (r0, r1: the first
// cells of layers 1 and 2; r2-r4: each layer's cells across, from its cell under the picture's corner); a quad over its
// particle's reach within its own cell, none for an empty cell
struct WeatherQuad {
    float4 pos : SV_Position;
    nointerpolation float4 cell : TEXCOORD0;  // the cell (xy) and its layer (z)
};

WeatherQuad weather_vs(uint id : SV_VertexID) {
    WeatherQuad o;
    o.pos = float4(2.0, 2.0, 0.5, 1.0);  // past the target's right: nothing drawn
    o.cell = float4(0.0, 0.0, 0.0, 0.0);
    uint n = id / 6, v = id % 6;
    uint layer = n < uint(r0) ? 0 : n < uint(r1) ? 1 : 2;
    uint local = n - (layer == 0 ? 0 : layer == 1 ? uint(r0) : uint(r1));
    uint across = uint(layer == 0 ? r2 : layer == 1 ? r3 : r4);
    int kind = int(twinX + 0.5);
    float t = sharpen;
    WeatherLayer w = weatherLayer(kind, int(layer), t);
    float2 shift = weatherShift(w, t);
    float2 cell = floor(shift / w.cell) + float2(float(local % across), float(local / across));
    if (hash12(cell + float2(91.0, 17.0) * float(layer + 1)) > w.presence * footprint) return o;  // an empty cell
    float2 h = float2(hash12(cell + float(layer) * 17.0), hash12(cell * 1.7 + float(layer) * 3.1));
    float2 middle = (cell + 0.2 + 0.6 * h) * w.cell - shift;  // the picture's game pixels
    float2 reach = weatherReach(kind, w.depth, w.fall + float2(sourceRect.w * w.blown, 0.0));
    float2 lo = max(middle - reach, cell * w.cell - shift), hi = min(middle + reach, (cell + 1.0) * w.cell - shift);
    if (lo.x >= hi.x || lo.y >= hi.y) return o;
    float2 corner = float2(v == 1 || v == 4 || v == 5 ? hi.x : lo.x, v == 2 || v == 3 || v == 5 ? hi.y : lo.y);
    float2 px = corner * scale;  // target pixels
    o.pos = float4(px.x * 2.0 / uiPixels.x - 1.0, 1.0 - px.y * 2.0 / uiPixels.y, 0.0, 1.0);
    o.cell = float4(cell, float(layer), 0.0);
    return o;
}

// 3.0.5-beta.19: a pixel of a particle's quad - weather_ps's share of its layer, for a pixel of its own cell only
// (the cell beside it gives its pixels its own particle); blended over by its alpha
float4 weather_quad_ps(WeatherQuad i) : SV_Target {
    float2 p = i.pos.xy / scale;  // game pixels
    float t = sharpen;
    int kind = int(twinX + 0.5);
    int layer = int(i.cell.z + 0.5);
    WeatherLayer w = weatherLayer(kind, layer, t);
    float2 q = p + weatherShift(w, t);
    if (any(floor(q / w.cell) != i.cell.xy)) discard;
    float lit;
    float3 litColour;
    weatherLight(kind, i.pos.xy, lit, litColour);
    float3 colour;
    float s = weatherShare(kind, layer, w, q, t, lit, litColour, colour);
    if (s < 0.003) discard;
    return float4(colour, s);
}

// 0.64, the rain's splashes: rings spreading where drops land, fixed on the ground - each pixel's place in the world
// from the picture's depth (t3) and the camera backwards (r0-r11, the projection f0-farZ) - on what faces up only,
// each patch of the ground its own drop now and then. sharpen the time, footprint how much rain.
float4 splash_ps(PresentOut i) : SV_Target {
    int2 wp = int2(i.pos.xy);
    if (sceneDepth.Load(int3(wp, 0)) >= 0.99999) discard;  // nothing drawn there
    int2 last = int2(uiPixels.xy) - 1;
    float3 p = viewAt(wp);
    float3 r = viewAt(min(wp + int2(1, 0), last)), d = viewAt(min(wp + int2(0, 1), last));
    float3 n = normalize(cross(d - p, r - p));
    float3 nw = n.x * float3(r0, r1, r2) + n.y * float3(r3, r4, r5) + n.z * float3(r6, r7, r8);
    if (abs(nw.y) < 0.8) discard;  // a wall, a tree trunk: no splash
    float3 w = p.x * float3(r0, r1, r2) + p.y * float3(r3, r4, r5) + p.z * float3(r6, r7, r8) + float3(r9, r10, r11);
    float2 g = w.xz / 3.0;  // patches of three world units
    float2 id = floor(g);
    if (hash12(id + float2(7.3, 1.9)) > 0.3 * footprint) discard;
    float phase = frac(sharpen / 0.8 + hash12(id));
    float2 o = (float2(hash12(id + 1.1), hash12(id + 2.2)) - 0.5) * 0.5;
    float dist = length(frac(g) - 0.5 - o);
    float radius = phase * 0.42;
    float ring = exp(-(dist - radius) * (dist - radius) / 0.0012) * (1.0 - phase);
    if (ring < 0.02) discard;
    return float4(0.86, 0.9, 1.0, saturate(ring * 0.4));
}

// 0.65, the waterfalls the maps' makers placed (821: bra_fild01's), which uaRO.exe never shows (waterfalls.cpp): a
// sheet of falling water - streaks running down it, foam and mist at its foot - hidden behind what stands nearer (the
// picture's depth, t3). uv: across 0-1, down 0-1; az.x how much, az.y the sheet's view depth; sharpen the time.
float4 waterfall_ps(ShadowIn i) : SV_Target {
    int2 wp = int2(i.pos.xy);
    float z = viewDepth(sceneDepth.Load(int3(wp, 0)));
    if (z < i.az.y - 4.0) discard;  // a rock, a tree in front of it
    float u = i.uv.x, v = i.uv.y, t = sharpen;
    float lane = floor(u * 36.0);
    float speed = 1.1 + 0.9 * hash12(float2(lane, 3.0));
    float fall = frac(v * 2.5 - t * speed + hash12(float2(lane, 9.0)));
    float streak = smoothstep(0.0, 0.2, fall) * (1.0 - smoothstep(0.5, 1.0, fall));
    float edge = smoothstep(0.0, 0.15, u) * smoothstep(0.0, 0.15, 1.0 - u) * smoothstep(0.0, 0.05, v);
    float foam = smoothstep(0.7, 1.0, v) * (0.75 + 0.25 * sin(t * 3.0 + u * 23.0));
    float a = ((0.3 + 0.35 * streak) * i.az.x + foam * 0.45) * edge;
    float3 c = lerp(float3(0.58, 0.74, 0.86), float3(0.94, 0.97, 1.0), saturate(streak * 0.6 + foam));
    // 3.0.25-beta.5 (the owner 9.12 «делай все» - the seasons page's 13; footprint 0-1): the fall frozen - still ice in
    // ridges, paler at its top, its foot broken into icicles, each lane's own length, narrowing to its point
    float frozen = saturate(footprint);
    if (frozen > 0.0) {
        float ridge = 0.5 + 0.5 * sin(u * 113.0 + hash12(float2(lane, 5.0)) * 6.28);
        float tip = 0.72 + 0.26 * hash12(float2(lane, 7.0));
        float narrow = saturate((tip - v) / 0.22);
        float hang = step(abs(frac(u * 36.0) - 0.5) * 2.0, narrow);
        float sides = smoothstep(0.0, 0.12, u) * smoothstep(0.0, 0.12, 1.0 - u) * smoothstep(0.0, 0.04, v);
        float3 ice = lerp(float3(0.70, 0.80, 0.88), float3(0.95, 0.97, 1.0), ridge * 0.5 + 0.25 * (1.0 - v));
        c = lerp(c, ice, frozen);
        a = lerp(a, (0.55 + 0.25 * ridge) * sides * hang * i.az.x, frozen);
    }
    if (a < 0.01) discard;
    return float4(c, saturate(a));
}

// The mask softened: nine taps along sourceRect.xy (across, then down), uiPixels.zw the mask's size.
float4 shadow_blur_ps(PresentOut i) : SV_Target {
    float2 step = sourceRect.xy / uiPixels.zw;
    float2 uv = i.pos.xy / uiPixels.zw;
    const float w[5] = {0.227, 0.194, 0.122, 0.054, 0.016};
    float m = tex0.SampleLevel(samp0, uv, 0).r * w[0];
    [unroll] for (int k = 1; k < 5; ++k)
        m += (tex0.SampleLevel(samp0, uv + step * float(k), 0).r + tex0.SampleLevel(samp0, uv - step * float(k), 0).r) *
             w[k];
    return float4(m, m, m, m);
}

// Multiplied into the picture (blend ZERO, SRC_COLOR): what light the shadows leave, sharpen their darkness.
float4 shadow_apply_ps(PresentOut i) : SV_Target {
    float m = tex0.SampleLevel(samp0, i.pos.xy / uiPixels.xy, 0).r;
    float f = 1.0 - saturate(m) * sharpen;
    return float4(f, f, f * 1.02, 1.0);
}

GlowOut lava_glow_ps(PsIn i) {
    GlowOut o;
    float glow;
    float3 c = lavaShade(i, glow);
    o.c = float4(c, 1.0);
    o.g = float4(c * glow, 1.0);  // its glow into the glow target: the lava shines
    return o;
}

GlowOut ray_glow_ps(PsIn i) {  // 0.39.2: a beam is light - its glow its colour
    GlowOut o;
    o.c = shade(i);
    o.c.rgb *= rayLight(i);
    o.g = o.c;
    return o;
}

// 0.28, the fireflies (torches.cpp): a glowing dot and its soft halo, added to the picture - sourceRect.xy its middle
// and .z its core's radius (target pixels), sourceClamp.y its view depth, fogColor its colour, twinX its brightness
// (its flash, the game's fade, the player's setting). Hidden behind what stands in front of it by the picture's depth.
// 0.29: also the maps' hidden glows, softer - sourceRect.w how sharp the core is (a firefly's 1.2), twinY how much
// halo (a firefly's 1).
float4 firefly_ps(PresentOut i) : SV_Target {
    float2 d = i.pos.xy - sourceRect.xy;
    float r = max(sourceRect.z, 0.5);
    float d2 = dot(d, d) / (r * r);
    float z = viewDepth(sceneDepth.Load(int3(int2(i.pos.xy), 0)));
    float seen = saturate((z - sourceClamp.y + 1.5) / 1.5);
    float core = exp(-d2 * sourceRect.w);
    float halo = (0.22 * exp(-d2 / 10.0) + 0.05 / (1.0 + d2 / 4.0)) * twinY;
    float fade = saturate(1.0 - d2 / 64.0);  // none at eight radii, the edge of its pass
    float3 c = fogColor.rgb * halo + lerp(fogColor.rgb, float3(1.0, 1.0, 1.0), 0.55) * core;
    return float4(c * (twinX * seen * fade), 0.0);
}

// 0.29, the towers' dust (torches.cpp): motes drifting about a place, each a tiny soft dot that twinkles -
// sourceRect.xy the cloud's middle (target pixels), .z pixels a world unit there, .w its radius (world units);
// sourceClamp.y its view depth, .w its seed; uiPixels.w the time; fogColor the motes' colour, twinX their brightness.
float4 dust_ps(PresentOut i) : SV_Target {
    float2 pos = i.pos.xy;
    float z = viewDepth(sceneDepth.Load(int3(int2(pos), 0)));
    float seen = saturate((z - sourceClamp.y + 6.0) / 6.0);
    float t = uiPixels.w;
    float r = max(0.12 * sourceRect.z, 0.7);  // a mote: a tenth of a unit, at least most of a pixel
    float sum = 0.0;
    [loop] for (int k = 0; k < 24; ++k) {
        float fk = float(k);
        float2 h = float2(hash12(float2(sourceClamp.w * 31.0 + fk, 1.7)),
                          hash12(float2(fk * 1.3, sourceClamp.w * 17.0)));
        float2 dir = float2(cos(h.x * 6.2832), sin(h.x * 6.2832)) * sqrt(h.y) * 0.8;
        float2 drift = float2(sin(t * (0.11 + 0.05 * h.y) + fk), cos(t * (0.09 + 0.04 * h.x) + fk * 1.7)) * 0.25;
        float2 d = pos - (sourceRect.xy + (dir + drift) * sourceRect.w * sourceRect.z);
        float twinkle = 0.35 + 0.65 * saturate(sin(t * (0.8 + h.x) + fk * 2.1) * 0.5 + 0.5);
        sum += exp(-dot(d, d) / (r * r)) * twinkle;
    }
    return float4(fogColor.rgb * (sum * twinX * seen), 0.0);
}

GlowOut smoke_glow_ps(PsIn i) {
    GlowOut o;
    o.c = smokeShade(i);
    o.g = ((alphaTest >> 19) & 1) != 0 ? o.c : float4(0.0, 0.0, 0.0, o.c.a);
    return o;
}

)HLSL";
}

}  // namespace uagfx::gpu
