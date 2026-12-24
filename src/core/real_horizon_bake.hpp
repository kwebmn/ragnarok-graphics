#pragma once
// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 5): the real horizon's bake - a map's
// neighbours on the world sheet read from the game's files (their ground, models and water), each set where the sheet
// puts it at this map's level, the landmarks raised by distance, drawn into the strip from over this map's middle; the
// land under the gaps between them in this map's own colour. The files are read on the caller's thread one at a time,
// kGroup neighbours parsed and built at once through `run`, drawn in their order. No Windows here: the files come
// through `read`.
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/real_horizon.hpp"
#include "core/real_horizon_raster.hpp"
#include "core/world_map.hpp"

namespace uagfx::realhz {

// A file of the game's as it names it ("data\\prontera.gnd"); false: not there
using ReadFile = std::function<bool(const std::string& entry, std::vector<uint8_t>& out)>;

struct BakeAsk {
    std::string map;    // as the game names it
    float k = 4.0f;     // the landmarks' raise ([view3d] far_landmarks)
    int w = 0, h = 0;   // the strip's texels
    float haze = 0.0f;  // the climate's (horizon::Climate::haze)
    // 3.0.24-beta.61 (the near ring): world units past this map within which its neighbours are drawn in 3D - their
    // land and models left out of the strip (0: none drawn so)
    float nearCut = 0.0f;
    // 3.0.27-beta.48 ([view3d] world_sea): the gaps between the maps and the land past them the open sea where the
    // world map's painting has it (worldmap::openSea) - past the lands' maps (nearring::pastMaps)
    bool worldSea = true;
    // 3.0.27-beta.58 (with nearCut): what the land drawn in 3D past this map's edges shows where it ends, by the way
    // round (outskirts::Options::end) - the strip nearer than that goes on with it; empty: as the maps say
    std::vector<uint8_t> end;
};

struct BakeStats {
    int neighbours = 0, read = 0;  // on the sheet near it; read and drawn
    bool stopped = false;
    double readMs = 0, buildMs = 0, drawMs = 0, wallMs = 0;  // buildMs: the builders' own time, the reads left out
};

// The eye over this map's middle: the level one stands at on it (standingLevel) less this (up is -y)
constexpr float kEyeOver = 30.0f;
// 3.0.27-beta.47: the sea over the land under the gaps
constexpr float kSeaOver = 2.0f;
// The land under the gaps: from here out to kLandFar cells (under the strip's lowest rows: 3.0.24-beta.59 from 50,
// 3.0.27-beta.59 from 18)
constexpr float kLandNear = 18.0f, kLandFar = 2400.0f;
// 3.0.27-beta.59: how much of the strip's rise under the drawn land's end a coast goes away by the whole of seaSeen's
// widening in - in the rows down to horizon::kRiseLow for an eye kEyeOver over a sea 4200 off, and on as quickly
constexpr float kCoastRise = 0.043f;
// its bends: how much of the way it has gone away by they are at the most, how many in each e times nearer
constexpr float kCoastBend = 0.3f, kCoastBends = 1.5f;
// 3.0.24-beta.59: a neighbour's models this near this map's own place left out (world units)
constexpr float kNearMargin = 200.0f;
// The neighbours built at once (their triangles held till drawn)
constexpr size_t kGroup = 4;

// False: off the sheet, this map's ground not read, none of its neighbours read, or stopped (`stop`, asked between
// neighbours from any thread; null: never)
bool bake(const worldmap::Sheet& sheet, const BakeAsk& ask, const ReadFile& read, const std::function<bool()>& stop,
          const ParallelFor& run, Strip& out, BakeStats& stats);

}  // namespace uagfx::realhz
