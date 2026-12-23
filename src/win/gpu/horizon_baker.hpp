#pragma once
// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 5; the owner 28.11: «то что игрок описал, но
// для каждой карты и местности отдельно», «устраивает если 1-2 сек»): the 3D view's real horizon baked on a thread of
// its own, off the renderer's frames - the map's neighbours on the world sheet (core/real_horizon_bake) read as the
// game reads them (gamefiles::Reader), kept in uaro-graphics\cache\horizon\<map>.hz for the next visit; a map off
// the sheet (or none of its neighbours read): its climate's invented land on the CPU (core/real_horizon_twin). The
// strip turned into the game's axes (realhz::mirror) and taken by the renderer, which uploads it into the panorama's
// two textures.
#include <windows.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/ground_heights.hpp"
#include "core/horizon.hpp"
#include "core/map_axes.hpp"
#include "core/rsw.hpp"

namespace uagfx::gpu {

class HorizonBaker {
public:
    struct Ask {
        std::string map, gameDir, region;  // region: horizon::climateRegion's
        float k = 4.0f;                    // [view3d] far_landmarks
        int w = 0, h = 0;                  // the card's level (horizon::levelForCard)
        float mapRadius = 0.0f;            // the climate's land lies past it
        int axisX = 1, axisZ = 1;          // map::Axes' signs (1 while not known)
        float nearCut = 0.0f;              // 3.0.24-beta.61: the near ring drawn in 3D this far past the map
        bool worldSea = true;              // 3.0.27-beta.48: [view3d] world_sea, the horizon's too
        std::vector<uint8_t> end;          // 3.0.27-beta.58: realhz::BakeAsk::end (with nearCut)
        bool operator==(const Ask& o) const;
        bool operator!=(const Ask& o) const { return !(*this == o); }
        std::string text() const;  // all of it (realhz::Show's key)
    };
    struct Result {
        Ask ask;
        int w = 0, h = 0;
        std::vector<uint8_t> land, light;  // RGBA8 rows: the panorama's two layers
        bool real = false;                 // its neighbours'; false: its climate's
    };
    HorizonBaker();
    ~HorizonBaker();
    HorizonBaker(const HorizonBaker&) = delete;
    HorizonBaker& operator=(const HorizonBaker&) = delete;
    // Another ask than the last: the bake under way stops between neighbours, this one starts
    void ask(const Ask& a);
    // The last ask's strip once it is done - once
    bool take(Result& out);
    // The next ask baked again even when it is the last one (the device lost its textures: read from the cache)
    void again() { asked_ = false; }

private:
    struct Shared;
    static DWORD WINAPI threadMain(void* self);
    void loop();
    std::unique_ptr<Shared> shared_;
    HANDLE thread_ = nullptr;
    Ask last_;
    bool asked_ = false;
};

// The ask for a map now (both renderers' horizonFrame): its climate's region (the ocean's in the sea: its world's
// water over most of its outline), the strip of the card's level, the map's size, the axes found (1 while not known)
HorizonBaker::Ask horizonAsk(const std::string& map, const std::string& gameDir, int farLandmarks, bool worldSea,
                             const horizon::Level& level, const ground_heights::Ground& g, const map::Axes& axes,
                             const rsw::World* world, float nearCut = 0.0f,
                             const std::vector<uint8_t>* end = nullptr);

}  // namespace uagfx::gpu
