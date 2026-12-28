#include "win/ground_thin.hpp"

#include <windows.h>

#include <cstdint>
#include <cstring>

#include "core/exe_hot.hpp"
#include "core/ground_cell.hpp"
#include "core/ground_thin.hpp"
#include "win/context.hpp"
#include "win/entry_hook.hpp"
#include "win/log.hpp"
#include "win/view3d.hpp"

namespace uagfx::win::groundthin {
namespace {

// uaRO.exe's ground cell (FUN_004E5E20, thiscall on the ground: the view matrix, the cell's face - four corners 0x20
// bytes apart, each its place first -, a flag; ret 0xC; FUN_004E5D?? calls it for a cell's top and its two walls), its
// first 9 bytes (push ebp; mov ebp, esp; sub esp, 0xBC)
constexpr uint32_t kCell = 0x4E5E20;
constexpr uint8_t kCellBytes[9] = {0x55, 0x8B, 0xEC, 0x81, 0xEC, 0xBC, 0x00, 0x00, 0x00};
using CellFn = void(__attribute__((thiscall)) *)(uint32_t ground, uint32_t matrix, uint32_t cell, int flag);
uintptr_t g_cell = 0;
bool g_on = false;
// the renderer's word, once a camera build
uint32_t g_askedAt = 0xFFFFFFFFu;
bool g_lately = false;
uint64_t g_worked = 0, g_left = 0;
DWORD g_toldAt = 0;
bool g_firstTold = false;
// 3.0.28-beta.21
bool g_ours = false, g_oursTold = false;
uint64_t g_drawn = 0, g_off = 0, g_odd = 0;

template <class T>
T at(uint32_t address) {
    T v;
    std::memcpy(&v, reinterpret_cast<const void*>(uintptr_t(address)), sizeof v);
    return v;
}

// A face of the game's own list: its vertices first, its textures after
uint32_t* newFace(uint32_t renderer, uint32_t how) {
    return reinterpret_cast<uint32_t*(__attribute__((thiscall)) *)(uint32_t)>(uintptr_t(how))(renderer);
}

void addFace(uint32_t renderer, uint32_t how, uint32_t* face, uint32_t flags) {
    reinterpret_cast<void(__attribute__((thiscall)) *)(uint32_t, uint32_t*, uint32_t)>(uintptr_t(how))(renderer, face,
                                                                                                     flags);
}

// The cell by ours, into the lists the game puts it into; false: the game's own is to work it out
bool oursCell(uint32_t matrix, uint32_t cell, int flag) {
    using namespace groundcell;
    const uint32_t renderer = at<uint32_t>(kRenderer);
    if (!renderer || !matrix) return false;
    static float knownNear = -1.0f, knownFar = -1.0f, k = 1.0f;  // the game's thread's alone
    const float nearZ = at<float>(exehot::kNear), farZ = at<float>(exehot::kFar);
    if (nearZ != knownNear || farZ != knownFar)
        knownNear = nearZ, knownFar = farZ, k = exehot::depthScale(nearZ, farZ);
    View v;
    v.f0 = at<float>(renderer), v.f1 = at<float>(renderer + 4);
    v.cx = at<int32_t>(renderer + 0x2C), v.cy = at<int32_t>(renderer + 0x30);
    v.nearZ = nearZ, v.k = k;
    v.width = at<int32_t>(renderer + kWidth), v.height = at<int32_t>(renderer + kHeight);
    for (uint32_t c = 0; c < 3; ++c) v.light[c] = at<float>(kFactors + 4 * c);
    v.always = at<uint32_t>(kAlways) != 0;
    const auto* face = reinterpret_cast<const uint8_t*>(uintptr_t(cell));
    uint32_t vertices[32];
    const Seen seen = workOut(v, face, reinterpret_cast<const float*>(uintptr_t(matrix)), (flag & 0xFF) != 0, vertices);
    if (seen == Seen::Odd) {
        ++g_odd;
        return false;
    }
    if (seen == Seen::Off) {
        ++g_off;
        return true;
    }
    ++g_drawn;
    const uint32_t texture = at<uint32_t>(cell + kTexture), light = at<uint32_t>(cell + kLight);
    const bool lights = at<uint32_t>(kLights) != 0;
    if (lights && at<uint8_t>(kOneDraw)) {
        uint32_t* f = newFace(renderer, kNewPair);
        withBoth(vertices, face, reinterpret_cast<uint32_t*>(uintptr_t(f[0])));
        f[4] = texture, f[5] = light;
        addFace(renderer, kAddPair, f, 0);
        return true;
    }
    if (lights) {
        uint32_t* f = newFace(renderer, kNewFace);
        withLight(vertices, face, reinterpret_cast<uint32_t*>(uintptr_t(f[0])));
        f[2] = light;
        addFace(renderer, kAddFace, f, 0x1000);
    }
    uint32_t* f = newFace(renderer, kNewFace);
    std::memcpy(reinterpret_cast<void*>(uintptr_t(f[0])), vertices, sizeof vertices);
    f[2] = texture;
    addFace(renderer, kAddFace, f, 0x800);
    return true;
}

__attribute__((force_align_arg_pointer)) void __attribute__((thiscall)) cellHook(uint32_t ground, uint32_t matrix,
                                                                                uint32_t cell, int flag) {
    if (g_on && cell && view3dwin::active()) {
        const uint32_t build = view3dwin::builds();
        if (build != g_askedAt) {
            g_askedAt = build;
            const gpu::Renderer* r = Context::get().renderer;
            g_lately = r && r->ownGroundLately();
        }
        float depth = 0.0f;
        // the game reads the same corners right after: they are there
        const float* at = reinterpret_cast<const float*>(uintptr_t(cell));
        if (g_lately && view3dwin::viewDepthOf(at, depth) && !ground_thin::workedOut(depth, cell, build)) {
            ++g_left;
            return;
        }
    }
    ++g_worked;
    if (g_ours && cell && oursCell(matrix, cell, flag)) return;
    reinterpret_cast<CellFn>(g_cell)(ground, matrix, cell, flag);
}

}  // namespace

bool install() {
    if (g_cell) return true;
    if (!hookEntryBytes(kCell, kCellBytes, sizeof kCellBytes, reinterpret_cast<const void*>(&cellHook), g_cell)) {
        LOG_INFO("3D view: the game's ground cell is not where this build of uaRO.exe has it - every one worked out");
        return false;
    }
    LOG_INFO("3D view: the game's ground cells hooked (uaRO.exe 0x%X) - the far ones fewer while the own ground is "
             "drawn in their place", kCell);
    return true;
}

void setOn(bool on) { g_on = on; }

void setOurs(bool on) { g_ours = on; }

void frame() {
    const DWORD now = GetTickCount();
    if (!g_oursTold && g_drawn + g_off > 100000) {
        g_oursTold = true;
        LOG_INFO("speed: uaRO.exe's ground cells (0x%X) ours - %llu drawn, %llu off the screen, %llu left to its own",
                 kCell, (unsigned long long)g_drawn, (unsigned long long)g_off, (unsigned long long)g_odd);
    }
    if (!g_left || (g_firstTold && now - g_toldAt < 30000)) return;
    const uint64_t all = g_worked + g_left;
    LOG_INFO("3D view: the game's ground cells - %llu of %llu worked out (%.0f %%), the far ones past %.0f one frame "
             "in %u: the renderer's own ground drawn in their place", (unsigned long long)g_worked,
             (unsigned long long)all, all ? 100.0 * double(g_worked) / double(all) : 100.0,
             double(ground_thin::kNearDepth), ground_thin::kEvery);
    g_firstTold = true;
    g_toldAt = now;
    g_worked = g_left = 0;
}

}  // namespace uagfx::win::groundthin
