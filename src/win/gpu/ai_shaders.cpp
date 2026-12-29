#include "win/gpu/ai_textures.hpp"

namespace uagfx::gpu {

// Neural textures' compute shaders (cs_5_0). Every buffer is raw (byte addressed) and bound as a root descriptor, so
// no descriptor heap is touched: t0 the network's weights, u0/u1/u2 by shader as noted. The constants (b0) are
// sixteen words whose meaning each entry point names.
const char* aiShaderSource() {
    return R"HLSL(
cbuffer Params : register(b0) {
    uint4 c0;
    uint4 c1;
    uint4 c2;
    uint4 c3;
};
ByteAddressBuffer W : register(t0);
RWByteAddressBuffer U0 : register(u0);
RWByteAddressBuffer U1 : register(u1);
RWByteAddressBuffer U2 : register(u2);

float weight(uint i) { return asfloat(W.Load(i * 4)); }

// One 3x3 convolution over rows [rowBegin, rowEnd) of the input, 16 output channels per thread (z picks which 16),
// PReLU after it when preluAt is not ~0. U0: input planes, U1: output planes. Past an edge (border, ai::Border) it
// reads the other side (0, Wrap): a texture repeats on the ground, and so must the enlarged one; zeros (1, Zero): a
// cell of the sprite cache, a picture of its own; or the edge pixel again (2, Clamp): a picture of the interface.
#define CONV_WIDTH c0.x
#define CONV_HEIGHT c0.y
#define CONV_IN c0.z
#define CONV_OUT c0.w
#define CONV_BIAS c1.x
#define CONV_WEIGHT c1.y
#define CONV_PRELU c1.z
#define CONV_ROW_BEGIN c1.w
#define CONV_ROW_END c2.x
#define CONV_BORDER c2.y  // bits 0-1 the border; 1.5: bit 2 the input half the size (read nearest), bit 3 RES1 x 0.2
// 1.5 (RRDB): where the planes are, in words - the input's first CONV_SPLIT channels from IN_A, the rest from IN_B,
// the output from OUT_AT; RES1 and RES2 (not ~0) are added after it, from U0. Real-ESRGAN's compact network: all
// zeros but SPLIT 0 (every channel from IN_B, 0) and no RES.
#define CONV_IN_A c2.z
#define CONV_IN_B c2.w
#define CONV_SPLIT c3.x
#define CONV_OUT_AT c3.y
#define CONV_RES1 c3.z
#define CONV_RES2 c3.w

// 1.5.6: four input channels a pass, and the group's sixteen outputs' weights for them read into the group's memory
// once (by all 64 threads together) instead of by every thread - RRDB's 192 input channels made the old way crawl.
groupshared float tile[4][10][10];
groupshared float wsh[16][4][9];

[numthreads(8, 8, 1)]
void ai_conv(uint3 g : SV_GroupID, uint3 t : SV_GroupThreadID) {
    const uint plane = CONV_WIDTH * CONV_HEIGHT;
    const uint border = CONV_BORDER & 3;
    const bool halfIn = (CONV_BORDER & 4) != 0;  // not "half": a type of HLSL
    const uint inWidth = halfIn ? CONV_WIDTH / 2 : CONV_WIDTH;
    const uint inPlane = halfIn ? inWidth * (CONV_HEIGHT / 2) : plane;
    const int x = int(g.x * 8 + t.x);
    const int y = int(CONV_ROW_BEGIN + g.y * 8 + t.y);
    const uint o0 = g.z * 16;
    float acc[16];
    // 1.5.2: every address read is one of the buffer's whatever the conditions - the compiler may read before it
    // tests (a read past the buffer hangs the graphics card): channels past the last read the last, times 0.
    [unroll] for (uint k = 0; k < 16; ++k)
        acc[k] = weight(CONV_BIAS + min(o0 + k, CONV_OUT - 1)) * (o0 + k < CONV_OUT ? 1.0 : 0.0);
    const uint flat = t.y * 8 + t.x;
    for (uint i0 = 0; i0 < CONV_IN; i0 += 4) {
        for (uint l = flat; l < 400; l += 64) {
            const uint c = l / 100, r = l % 100;
            const uint ic = min(i0 + c, CONV_IN - 1);
            const uint inAt = ic < CONV_SPLIT ? CONV_IN_A + ic * inPlane : CONV_IN_B + (ic - CONV_SPLIT) * inPlane;
            const int lx = int(g.x * 8) + int(r % 10) - 1;
            const int ly = int(CONV_ROW_BEGIN + g.y * 8) + int(r / 10) - 1;
            const bool outside = lx < 0 || ly < 0 || lx >= int(CONV_WIDTH) || ly >= int(CONV_HEIGHT);
            uint sx = uint(lx + int(CONV_WIDTH)) % CONV_WIDTH;
            uint sy = uint(ly + int(CONV_HEIGHT)) % CONV_HEIGHT;
            if (border == 2) {
                sx = uint(clamp(lx, 0, int(CONV_WIDTH) - 1));
                sy = uint(clamp(ly, 0, int(CONV_HEIGHT) - 1));
            }
            const uint at = halfIn ? (sy / 2) * inWidth + sx / 2 : sy * CONV_WIDTH + sx;
            const float v = asfloat(U0.Load((inAt + at) * 4));
            tile[c][r / 10][r % 10] = i0 + c >= CONV_IN || (border == 1 && outside) ? 0.0 : v;
        }
        for (uint l2 = flat; l2 < 576; l2 += 64) {
            const uint k = l2 / 36, c = (l2 % 36) / 9, q = l2 % 9;
            const uint o = min(o0 + k, CONV_OUT - 1), i = min(i0 + c, CONV_IN - 1);
            const float wv = weight(CONV_WEIGHT + (o * CONV_IN + i) * 9 + q);
            wsh[k][c][q] = o0 + k < CONV_OUT && i0 + c < CONV_IN ? wv : 0.0;
        }
        GroupMemoryBarrierWithGroupSync();
        [unroll] for (uint c2 = 0; c2 < 4; ++c2) {
            float v9[9];
            [unroll] for (uint q = 0; q < 9; ++q) v9[q] = tile[c2][t.y + q / 3][t.x + q % 3];
            [unroll] for (uint k2 = 0; k2 < 16; ++k2) {
                float s = 0.0;
                [unroll] for (uint q2 = 0; q2 < 9; ++q2) s += wsh[k2][c2][q2] * v9[q2];
                acc[k2] += s;
            }
        }
        GroupMemoryBarrierWithGroupSync();
    }
    if (x < int(CONV_WIDTH) && y < int(CONV_ROW_END) && y < int(CONV_HEIGHT)) {
        [unroll] for (uint k3 = 0; k3 < 16; ++k3) {
            const uint o = o0 + k3;
            if (o < CONV_OUT) {
                const uint oc = min(o, CONV_OUT - 1);
                float a = acc[k3];
                const bool slope = CONV_PRELU != 0xFFFFFFFF;
                const float s = weight(slope ? CONV_PRELU + oc : 0);
                if (slope && a < 0.0) a *= s;
                const uint p = oc * plane + uint(y) * CONV_WIDTH + uint(x);
                const bool r1 = CONV_RES1 != 0xFFFFFFFF, r2 = CONV_RES2 != 0xFFFFFFFF;
                const float v1 = asfloat(U0.Load((r1 ? CONV_RES1 + p : 0) * 4));
                const float v2 = asfloat(U0.Load((r2 ? CONV_RES2 + p : 0) * 4));
                a += (r1 ? v1 * ((CONV_BORDER & 8) != 0 ? 0.2 : 1.0) : 0.0) + (r2 ? v2 : 0.0);
                U1.Store((CONV_OUT_AT + p) * 4, asuint(a));
            }
        }
    }
}

// The last step: pixel shuffle by 4 of the last convolution's 48 planes (U0), plus the input planes (U2: R, G, B, A)
// enlarged by nearest, clamped; alpha bilinear between texel centres and cut at one half. U1: the image, ARGB
// words, pitch words a row from word imageAt.
#define SH_WIDTH c0.x
#define SH_HEIGHT c0.y
#define SH_PITCH c0.z
#define SH_AT c0.w

[numthreads(8, 8, 1)]
void ai_shuffle(uint3 id : SV_DispatchThreadID) {
    const uint ow = SH_WIDTH * 4, oh = SH_HEIGHT * 4;
    if (id.x >= ow || id.y >= oh) return;
    const uint plane = SH_WIDTH * SH_HEIGHT;
    const uint sx = id.x / 4, sy = id.y / 4, i = id.y % 4, j = id.x % 4;
    uint rgb[3];
    [unroll] for (uint c = 0; c < 3; ++c) {
        const float n = asfloat(U0.Load(((c * 16 + i * 4 + j) * plane + sy * SH_WIDTH + sx) * 4));
        const float b = asfloat(U2.Load((c * plane + sy * SH_WIDTH + sx) * 4));
        rgb[c] = uint(saturate(n + b) * 255.0 + 0.5);
    }
    const float fx = clamp((float(id.x) + 0.5) / 4.0 - 0.5, 0.0, float(SH_WIDTH - 1));
    const float fy = clamp((float(id.y) + 0.5) / 4.0 - 0.5, 0.0, float(SH_HEIGHT - 1));
    const uint x0 = uint(fx), y0 = uint(fy);
    const uint x1 = min(x0 + 1, SH_WIDTH - 1), y1 = min(y0 + 1, SH_HEIGHT - 1);
    const float tx = fx - float(x0), ty = fy - float(y0);
    const uint ap = 3 * plane;
    const float a00 = asfloat(U2.Load((ap + y0 * SH_WIDTH + x0) * 4));
    const float a10 = asfloat(U2.Load((ap + y0 * SH_WIDTH + x1) * 4));
    const float a01 = asfloat(U2.Load((ap + y1 * SH_WIDTH + x0) * 4));
    const float a11 = asfloat(U2.Load((ap + y1 * SH_WIDTH + x1) * 4));
    const float av = (a00 * (1.0 - tx) + a10 * tx) * (1.0 - ty) + (a01 * (1.0 - tx) + a11 * tx) * ty;
    const uint a = av >= 0.5 ? 255u : 0u;
    U1.Store((SH_AT + id.y * SH_PITCH + id.x) * 4, (a << 24) | (rgb[0] << 16) | (rgb[1] << 8) | rgb[2]);
}

// 0.13.1, a texture with transparent texels: its alpha through the network as a grey picture (Real-ESRGAN's way for
// RGBA pictures; U2 holds A in the R, G and B planes), the mean of the three channels cut at one half - into the
// image's alpha, its colour kept. A thin line stays a line and a staircase becomes an edge, where the bilinear
// alpha of ai_shuffle broke lines into dots.
[numthreads(8, 8, 1)]
void ai_alpha(uint3 id : SV_DispatchThreadID) {
    const uint ow = SH_WIDTH * 4, oh = SH_HEIGHT * 4;
    if (id.x >= ow || id.y >= oh) return;
    const uint plane = SH_WIDTH * SH_HEIGHT;
    const uint sx = id.x / 4, sy = id.y / 4, i = id.y % 4, j = id.x % 4;
    float v = 0.0;
    [unroll] for (uint c = 0; c < 3; ++c) {
        const float n = asfloat(U0.Load(((c * 16 + i * 4 + j) * plane + sy * SH_WIDTH + sx) * 4));
        const float b = asfloat(U2.Load((c * plane + sy * SH_WIDTH + sx) * 4));
        v += saturate(n + b);
    }
    const uint at = (SH_AT + id.y * SH_PITCH + id.x) * 4;
    U1.Store(at, (v >= 1.5 ? 0xFF000000u : 0u) | (U1.Load(at) & 0x00FFFFFFu));
}

// 1.5 (RRDB): a tile's middle into the image - its last step's 3 planes (U0 from word PL_OUT, PL_IN_W x PL_IN_H, the
// margins PL_LEFT and PL_TOP) at PL_DX, PL_DY of the image (U1, ARGB words, pitch words a row from word PL_AT).
// PL_ALPHA 0: the colour, opaque; 1: the alpha's pass - the mean of the three cut at one half, the colour kept.
#define PL_IN_W c0.x
#define PL_IN_H c0.y
#define PL_LEFT c0.z
#define PL_TOP c0.w
#define PL_W c1.x
#define PL_H c1.y
#define PL_DX c1.z
#define PL_DY c1.w
#define PL_PITCH c2.x
#define PL_AT c2.y
#define PL_OUT c2.z
#define PL_ALPHA c2.w

[numthreads(8, 8, 1)]
void ai_place(uint3 id : SV_DispatchThreadID) {
    if (id.x >= PL_W || id.y >= PL_H) return;
    const uint plane = PL_IN_W * PL_IN_H;
    const uint src = (id.y + PL_TOP) * PL_IN_W + id.x + PL_LEFT;
    float v[3];
    [unroll] for (uint c = 0; c < 3; ++c) v[c] = saturate(asfloat(U0.Load((PL_OUT + c * plane + src) * 4)));
    const uint at = (PL_AT + (PL_DY + id.y) * PL_PITCH + PL_DX + id.x) * 4;
    if (PL_ALPHA == 0) {
        const uint r = uint(v[0] * 255.0 + 0.5), gr = uint(v[1] * 255.0 + 0.5), b = uint(v[2] * 255.0 + 0.5);
        U1.Store(at, 0xFF000000u | (r << 16) | (gr << 8) | b);
    } else {
        U1.Store(at, (v[0] + v[1] + v[2] >= 1.5 ? 0xFF000000u : 0u) | (U1.Load(at) & 0x00FFFFFFu));
    }
}

// One mip level from the one above it, both in the image (U1): the average of up to four texels, alpha again all
// or nothing so that the colour key's edge stays an edge further away.
#define MIP_SRC_W c0.x
#define MIP_SRC_H c0.y
#define MIP_SRC_PITCH c0.z
#define MIP_SRC_AT c0.w
#define MIP_DST_W c1.x
#define MIP_DST_H c1.y
#define MIP_DST_PITCH c1.z
#define MIP_DST_AT c1.w

uint4 unpack(uint v) { return uint4((v >> 16) & 255, (v >> 8) & 255, v & 255, v >> 24); }

[numthreads(8, 8, 1)]
void ai_mip(uint3 id : SV_DispatchThreadID) {
    if (id.x >= MIP_DST_W || id.y >= MIP_DST_H) return;
    uint4 s = 0;
    uint n = 0;
    [unroll] for (uint dy = 0; dy < 2; ++dy)
        [unroll] for (uint dx = 0; dx < 2; ++dx) {
            const uint x = id.x * 2 + dx, y = id.y * 2 + dy;
            if (x < MIP_SRC_W && y < MIP_SRC_H) {
                s += unpack(U1.Load((MIP_SRC_AT + y * MIP_SRC_PITCH + x) * 4));
                ++n;
            }
        }
    const uint4 m = (s + n / 2) / max(n, 1u);
    const uint a = m.w >= 128 ? 255u : 0u;
    U1.Store((MIP_DST_AT + id.y * MIP_DST_PITCH + id.x) * 4, (a << 24) | (m.x << 16) | (m.y << 8) | m.z);
}

// 3.0.28-beta.50: a sprite's frame as the game has it, every level of its place in the enlarged cache at once - made by
// the processor before, tens of megabytes of a map's first picture. One thread a texel of the frame (t0, PLAIN_W a
// row), all it becomes: PLAIN_SCALE x PLAIN_SCALE of it, half as many a level on (its alpha cut there), past its own
// size the average of four. The steps are ai::plainTexel's, held to the processor's by the tests.
#define PLAIN_W c0.x
#define PLAIN_H c0.y
#define PLAIN_SCALE c0.z
#define PLAIN_LEVELS c0.w
#define PLAIN_AT c1       // each level's start, in texels
#define PLAIN_PITCH c2    // ... and row
#define PLAIN_LAST_W c3.x  // the last level's size
#define PLAIN_LAST_H c3.y

uint plainCut(uint c) { return (c & 0x00FFFFFFu) | ((c >> 31) != 0u ? 0xFF000000u : 0u); }

[numthreads(8, 8, 1)]
void ai_plain(uint3 id : SV_DispatchThreadID) {
    if (id.x >= PLAIN_W || id.y >= PLAIN_H) return;
    const uint c = W.Load((id.y * PLAIN_W + id.x) * 4);
    uint l = 0;
    [loop] for (; l < PLAIN_LEVELS && (PLAIN_SCALE >> l) != 0u; ++l) {
        const uint f = PLAIN_SCALE >> l, v = l != 0u ? plainCut(c) : c;
        const uint at = PLAIN_AT[l], pitch = PLAIN_PITCH[l];
        [loop] for (uint dy = 0; dy < f; ++dy)
            [loop] for (uint dx = 0; dx < f; ++dx)
                U1.Store((at + (id.y * f + dy) * pitch + id.x * f + dx) * 4, v);
    }
    const uint2 p = id.xy >> 1;
    if (l >= PLAIN_LEVELS || ((id.x | id.y) & 1u) != 0u || p.x >= PLAIN_LAST_W || p.y >= PLAIN_LAST_H) return;
    uint4 s = 0;
    uint n = 0;
    [unroll] for (uint qy = 0; qy < 2; ++qy)
        [unroll] for (uint qx = 0; qx < 2; ++qx)
            if (id.x + qx < PLAIN_W && id.y + qy < PLAIN_H) {
                s += unpack(plainCut(W.Load(((id.y + qy) * PLAIN_W + id.x + qx) * 4)));
                ++n;
            }
    const uint4 m = (s + n / 2) / max(n, 1u);
    U1.Store((PLAIN_AT[l] + p.y * PLAIN_PITCH[l] + p.x) * 4,
             (m.w >= 128u ? 0xFF000000u : 0u) | (m.x << 16) | (m.y << 8) | m.z);
}

// 3.0.28-beta.7 ([ai] compress): one level of a picture with nothing see-through (U1) as BC7's blocks (U2), a quarter
// of its memory - mode 6: two ends of 7 bits a channel and a low bit each (1: the alpha whole, exactly), sixteen steps
// between them. The ends along the colours' main axis, then by the least squares of the steps chosen, twice at most.
#define BC_BLOCKS_W c1.x
#define BC_BLOCKS_H c1.y
#define BC_DST_PITCH c1.z
#define BC_DST_AT c1.w

static const float kStep[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};

uint3 bcEnd(float3 e) { return uint3(clamp(floor((e - 1.0) * 0.5 + 0.5), 0.0, 127.0)); }

float bcSteps(float3 px[16], uint3 a, uint3 b, out uint steps[16]) {
    const float3 from = float3(a * 2 + 1), way = float3(b * 2 + 1) - from;
    const float len = dot(way, way);
    float err = 0.0;
    [unroll] for (uint i = 0; i < 16; ++i) {
        const float t = len > 0.0 ? dot(px[i] - from, way) / len : 0.0;
        steps[i] = uint(clamp(t * 15.0 + 0.5, 0.0, 15.0));
        const float w = kStep[steps[i]];
        const float3 off = floor(((64.0 - w) * from + w * (from + way) + 32.0) / 64.0) - px[i];
        err += dot(off, off);
    }
    return err;
}

[numthreads(8, 8, 1)]
void ai_bc7(uint3 id : SV_DispatchThreadID) {
    if (id.x >= BC_BLOCKS_W || id.y >= BC_BLOCKS_H) return;
    float3 px[16];
    float3 mean = 0.0, lo = 255.0, hi = 0.0;
    uint i;
    [unroll] for (i = 0; i < 16; ++i) {
        const uint x = min(id.x * 4 + i % 4, MIP_SRC_W - 1), y = min(id.y * 4 + i / 4, MIP_SRC_H - 1);
        px[i] = float3(unpack(U1.Load((MIP_SRC_AT + y * MIP_SRC_PITCH + x) * 4)).xyz);
        mean += px[i] / 16.0;
        lo = min(lo, px[i]);
        hi = max(hi, px[i]);
    }
    float3 c0r = 0.0, c1r = 0.0, c2r = 0.0;  // how the channels go together
    [unroll] for (i = 0; i < 16; ++i) {
        const float3 d = px[i] - mean;
        c0r += d.x * d;
        c1r += d.y * d;
        c2r += d.z * d;
    }
    const float3 most = c0r.x >= c1r.y && c0r.x >= c2r.z ? c0r : c1r.y >= c2r.z ? c1r : c2r;
    float3 axis = float3(most.x < 0.0 ? lo.x - hi.x : hi.x - lo.x, most.y < 0.0 ? lo.y - hi.y : hi.y - lo.y,
                         most.z < 0.0 ? lo.z - hi.z : hi.z - lo.z);
    [unroll] for (uint turn = 0; turn < 4; ++turn) {
        const float3 n = float3(dot(c0r, axis), dot(c1r, axis), dot(c2r, axis));
        const float big = max(abs(n.x), max(abs(n.y), abs(n.z)));
        if (big > 0.0) axis = n / big;
    }
    const float l2 = dot(axis, axis);
    float t0 = 1e9, t1 = -1e9;
    [unroll] for (i = 0; i < 16; ++i) {
        const float t = l2 > 0.0 ? dot(px[i] - mean, axis) / l2 : 0.0;
        t0 = min(t0, t);
        t1 = max(t1, t);
    }
    uint3 a = bcEnd(clamp(mean + axis * t0, 0.0, 255.0)), b = bcEnd(clamp(mean + axis * t1, 0.0, 255.0));
    uint steps[16];
    float err = bcSteps(px, a, b, steps);
    [unroll] for (uint again = 0; again < 2; ++again) {
        float aa = 0.0, ab = 0.0, bb = 0.0;
        float3 x3 = 0.0, y3 = 0.0;
        [unroll] for (i = 0; i < 16; ++i) {
            const float w = kStep[steps[i]] / 64.0, u = 1.0 - w;
            aa += u * u;
            ab += u * w;
            bb += w * w;
            x3 += u * px[i];
            y3 += w * px[i];
        }
        const float det = aa * bb - ab * ab;
        if (abs(det) > 1e-4) {
            const uint3 na = bcEnd(clamp((x3 * bb - y3 * ab) / det, 0.0, 255.0));
            const uint3 nb = bcEnd(clamp((y3 * aa - x3 * ab) / det, 0.0, 255.0));
            uint tried[16];
            const float off = bcSteps(px, na, nb, tried);
            if (off < err) {
                err = off;
                a = na;
                b = nb;
                steps = tried;
            }
        }
    }
    if (steps[0] >= 8) {  // the first step's top bit is not kept: always 0
        const uint3 swapped = a;
        a = b;
        b = swapped;
        [unroll] for (i = 0; i < 16; ++i) steps[i] = 15 - steps[i];
    }
    uint4 block;
    block.x = 64u | (a.x << 7) | (b.x << 14) | (a.y << 21) | (b.y << 28);
    block.y = (b.y >> 4) | (a.z << 3) | (b.z << 10) | (127u << 17) | (127u << 24) | (1u << 31);
    block.z = 1u | (steps[0] << 1);
    block.w = steps[8];
    [unroll] for (i = 1; i < 8; ++i) {
        block.z |= steps[i] << (4 * i);
        block.w |= steps[i + 8] << (4 * i);
    }
    U2.Store4((BC_DST_AT + id.y * BC_DST_PITCH + id.x * 4) * 4, block);
}
)HLSL";
}

}  // namespace uagfx::gpu
