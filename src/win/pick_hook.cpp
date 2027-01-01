#include "win/pick_hook.hpp"

#include <windows.h>

#include <cstdint>
#include <cstring>

#include "core/ground_pick.hpp"
#include "win/arrival.hpp"
#include "win/log.hpp"
#include "win/map_start.hpp"
#include "win/qpc.hpp"

namespace uagfx::win {
namespace {

// uaRO.exe's: the ground pick (the game mode in ECX, the cell's x and y written when one is found; a bool in AL),
// the mouse's ray (the camera in ECX: the mouse, the eye, the view's matrix, the ray written) and one cell's test
// (the ground in ECX: the distance along the ray in ST0, 999999 for none).
using PickFn = unsigned char(__attribute__((thiscall)) *)(uint32_t mode, int* x, int* y);
using RayFn = void(__attribute__((thiscall)) *)(uint32_t camera, int mx, int my, uint32_t eye, uint32_t matrix,
                                                float* ray);
using CellFn = float(__attribute__((thiscall)) *)(uint32_t ground, float* ray, int x, int y);
constexpr uint32_t kPick = 0x564A20, kRay = 0x410CA0, kCell = 0x42A9A0;
constexpr uint32_t kCall = 0x56650F;                    // the pick's one call (FUN_005664d0)
constexpr uint32_t kCamera = 0x6EE3D8, kMouseX = 0x6EE704, kMouseY = 0x6EE708;
constexpr uint32_t kWorld = 0xC4, kView = 0xC8;         // the game mode's
constexpr uint32_t kTree = 0x68, kLeafGround = 0x6C;    // the world's map tree (5 levels), a leaf's ground
constexpr uint32_t kWidth = 0x110, kHeight = 0x114, kSize = 0x118, kCells = 0x120;  // the ground's

// The bytes the pick and its call are made of in the build this knows: its own reads of the tree and the ground.
struct Known {
    uint32_t at;
    const char* bytes;
    size_t size;
};
const Known kKnown[] = {
    {0x56650D, "\x8B\xCB\xE8\x0C\xE5\xFF\xFF\x84\xC0", 9},           // mov ecx,ebx; call pick; test al,al
    {0x564A48, "\x8B\x86\xC8\x00\x00\x00", 6},                       // the view
    {0x564A71, "\x8B\x0D\xD8\xE3\x6E\x00\xE8\x24\xC2\xEA\xFF", 11},  // the camera; call the ray
    {0x564A7C, "\x8B\x96\xC4\x00\x00\x00\x8D\x45\xD0\x83\xC2\x68", 12},
    {0x564AAD, "\x8B\x7B\x74\x8B\x43\x7C\x8B\x53\x6C", 9},           // a leaf's cells and ground
    {0x564ABD, "\x8B\x73\x70\x8B\x43\x78", 6},
    {0x564AD0, "\xE8\xCB\x5E\xEC\xFF", 5},                           // call the cell's test
    {0x42AAF7, "\xC2\x0C\x00", 3},
    {0x4ED4CE, "\x8D\x79\x04\x8B\x17", 5},                       // the tree's children: a node's four from +4
    {0x4ED5B8, "\x83\xF8\x05", 3},                                   // its leaves five levels down
};

pick::Trust g_trust;
bool g_on = false;
int64_t g_theirs = 0, g_ours = 0;  // the ticks both took while checked on the map
// 3.0.2-beta.13: the picks, those checked and the game's own ticks on them - all of the game's (pickCounts)
unsigned g_picks = 0, g_checked = 0;
int64_t g_theirsAll = 0;

uint32_t at(uint32_t address) { return *reinterpret_cast<volatile const uint32_t*>(uintptr_t(address)); }

int64_t ticks() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

// The map's ground, as the tree's leaves hold it (the first one's): 0 while there is none.
uint32_t groundOf(uint32_t world) {
    uint32_t node = world + kTree;
    for (int level = 0; level < 5 && node; ++level) node = at(node + 4);
    return node ? at(node + kLeafGround) : 0;
}

int g_lastX = 0, g_lastY = 0;  // 3.0.11-beta.144: the last cell found, when
ULONGLONG g_lastAt = 0;
// 3.0.27-beta.16 (idea 22): the last pick that found none - its ray, when; kept while win/edge_walk wants it
bool g_missWanted = false;
PickMiss g_miss;
ULONGLONG g_missAt = 0;

// The ray of a pick that found no cell, the walk map's (the world's +0x40, as view3d's groundNow) size and cell
void noteMiss(uint32_t mode) {
    const uint32_t world = at(mode + kWorld), view = at(mode + kView), camera = at(kCamera);
    const uint32_t ground = world ? at(world + 0x40) : 0;
    if (!view || !camera || !ground) return;
    const int w = int(at(ground + kWidth)), h = int(at(ground + kHeight)), size = int(at(ground + kSize));
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192 || size <= 0) return;
    reinterpret_cast<RayFn>(uintptr_t(kRay))(camera, int(at(kMouseX)), int(at(kMouseY)), view + 0x7C, view + 0xC4,
                                             g_miss.ray);
    g_miss.w = w, g_miss.h = h, g_miss.size = float(size), g_miss.ground = ground;
    g_missAt = GetTickCount64();
}

unsigned char pickWhere(uint32_t mode, int* x, int* y) {
    const auto original = reinterpret_cast<PickFn>(uintptr_t(kPick));
    ++g_picks;
    if (!g_on) return original(mode, x, y);
    const uint32_t world = at(mode + kWorld), view = at(mode + kView), camera = at(kCamera);
    const uint32_t ground = world && view && camera ? groundOf(world) : 0;
    if (!ground) return original(mode, x, y);
    const int w = int(at(ground + kWidth)), h = int(at(ground + kHeight)), size = int(at(ground + kSize));
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192 || size <= 0 || !at(ground + kCells)) return original(mode, x, y);
    // Another map - 3.0.2-beta.15: or the same one entered again, its ground in the same memory
    if (g_trust.on(pick::mapKey(ground, at(ground + kCells), w, h, mapStarts()))) g_ours = g_theirs = 0;
    const pick::Trust::Ask ask = g_trust.ask();
    if (ask == pick::Trust::Ask::Nobody) return 0;  // 3.0.2-beta.13: the game's own is none then, at 7.6 ms a time
    if (ask == pick::Trust::Ask::Game) return original(mode, x, y);
    const bool checking = ask == pick::Trust::Ask::Both;
    const int64_t start = checking ? ticks() : 0;
    float ray[6] = {};
    reinterpret_cast<RayFn>(uintptr_t(kRay))(camera, int(at(kMouseX)), int(at(kMouseY)), view + 0x7C, view + 0xC4,
                                             ray);
    const auto cell = reinterpret_cast<CellFn>(uintptr_t(kCell));
    int cx = 0, cy = 0;
    float distance = 0;
    const bool hit = pick::walk(ray, w, h, float(size), [&](int i, int j) { return cell(ground, ray, i, j); }, cx, cy,
                                distance, 0.0f);  // 0.90.1: in front of the eye, as the game's pieces of the map
    if (!checking) {
        if (hit) {
            *x = cx;
            *y = cy;
        }
        return hit ? 1 : 0;
    }
    // Checked. 3.0.27-beta.69: the walk's answer is the one used where it is the same or the better one
    const int64_t middle = ticks();
    int gx = *x, gy = *y;
    const bool theirs = original(mode, &gx, &gy) != 0;
    const int64_t ended = ticks();
    ++g_checked;
    g_theirsAll += ended - middle;
    const float their = theirs ? cell(ground, ray, gx, gy) : pick::kNone;
    const pick::Verdict verdict = pick::compare(hit, distance, theirs, their);
    const bool right = verdict != pick::Verdict::Differ;
    if (!g_trust.trusted()) {  // the map's first checks: both timed
        g_ours += middle - start;
        g_theirs += ended - middle;
    }
    if (g_trust.result(right)) {
        const double n = pick::Trust::kAgree * qpc::perMs();
        LOG_INFO("pick: the cell under the mouse found the fast way on this map (%dx%d cells) - %.3f ms a time, the "
                 "game's own %.3f ms", w, h, double(g_ours) / n, double(g_theirs) / n);
        g_ours = g_theirs = 0;
    }
    static int better = 0;  // told three times a run
    if (!right || (verdict == pick::Verdict::OursBetter && better++ < 3)) {
        const char* next = right ? "the fast one kept, the better of the two"
                           : g_trust.off() ? "the game's own cell under the mouse from now on" : "checked anew";
        LOG_INFO("pick: %s - the fast one was %s (%d, %d) at %.1f, the game's %s (%d, %d) at %.1f on a map of %dx%d "
                 "cells", next, hit ? "at" : "none", cx, cy, double(hit ? distance : 0.0f), theirs ? "at" : "none",
                 gx, gy, double(theirs ? their : 0.0f), w, h);
    }
    if (right ? hit : theirs) {
        *x = right ? cx : gx;
        *y = right ? cy : gy;
        return 1;
    }
    return 0;
}

// The game's pick (its one call goes here): the cell found kept for lastPick, and told to the portals' guard - the
// game looks at the mouse's button after it
unsigned char __attribute__((thiscall)) pickCell(uint32_t mode, int* x, int* y) {
    const unsigned char found = pickWhere(mode, x, y);
    if (found) {
        g_lastX = *x;
        g_lastY = *y;
        g_lastAt = GetTickCount64();
        g_missAt = 0;
        arrivalwin::picked(mode, *x, *y);  // 3.0.29-beta.68: the button held through a portal
    } else if (g_missWanted && mode) {
        noteMiss(mode);
    }
    return found;
}

}  // namespace

bool lastPick(int& x, int& y) {
    if (!g_lastAt || GetTickCount64() - g_lastAt > 150) return false;
    x = g_lastX;
    y = g_lastY;
    return true;
}

void wantMisses(bool on) {
    g_missWanted = on;
    if (!on) g_missAt = 0;
}

bool lastMiss(PickMiss& out) {
    if (!g_missWanted || !g_missAt || GetTickCount64() - g_missAt > 150) return false;
    out = g_miss;
    return true;
}

void pickCounts(unsigned& picks, unsigned& checked, double& theirsMs) {
    picks = g_picks;
    checked = g_checked;
    theirsMs = qpc::msOf(LONGLONG(g_theirsAll));
}

bool installPickHook(bool on) {
    static int done = -1;  // once: 1 hooked, 0 not
    if (done >= 0) return done == 1;
    done = 0;
    if (!on) {
        LOG_INFO("pick: the game's own cell under the mouse ([debug] fast_pick = 0)");
        return false;
    }
    for (const Known& k : kKnown) {
        uint8_t bytes[16] = {};
        SIZE_T got = 0;
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(k.at)), bytes, k.size,
                               &got) ||
            got != k.size || std::memcmp(bytes, k.bytes, k.size) != 0) {
            LOG_INFO("pick: the game's own cell under the mouse - its code is not where this build of uaRO.exe has it "
                     "(0x%X)", k.at);
            return false;
        }
    }
    auto* rel = reinterpret_cast<uint8_t*>(uintptr_t(kCall + 1));
    DWORD old = 0;
    if (!VirtualProtect(rel, 4, PAGE_EXECUTE_READWRITE, &old)) {
        LOG_INFO("pick: the game's own cell under the mouse - its code cannot be changed (error %lu)", GetLastError());
        return false;
    }
    const int32_t to = int32_t(reinterpret_cast<uintptr_t>(&pickCell) - (uintptr_t(kCall) + 5));
    std::memcpy(rel, &to, sizeof to);
    DWORD unused = 0;
    VirtualProtect(rel, 4, old, &unused);
    FlushInstructionCache(GetCurrentProcess(), rel, 4);
    g_on = true;
    done = 1;
    LOG_INFO("pick: the cell under the mouse found along its ray (uaRO.exe 0x%X), checked against the game's own on "
             "each map first", kPick);
    return true;
}

}  // namespace uagfx::win
