#pragma once
#include <string>

#include "core/config.hpp"

namespace uagfx::gpu {

// Part 3: the renderer in the 64-bit process uaro-render64.exe ([renderer] bridge = 1).
struct BridgeOptions {
    std::string hostExe;             // uaro-render64.exe
    std::string gameDir;             // its log, uaro-render64.log, goes there
    std::string present = "auto";    // auto: the game's window, else a composition surface; window; composition
    bool dpiScale = true;            // composition: scaled for Windows scaling of a DPI-unaware game window
    std::string dlss = "off";        // off, dlaa, quality, balanced, performance, ultra, custom (2.4.2)
    bool dlssWait = false;           // 3.0.27-beta.95: [quality] dlss_wait
    int dlssScale = 75;              // 2.4.2: custom - % of the screen, or width x height when written (0: by %)
    int dlssWidth = 0;
    int dlssHeight = 0;
    std::string dlssModel = "auto";  // 2.4.2: DLSS's network - auto, k, j, l or m
    int frameGeneration = 0;          // 2-4: DLSS frame generation, 0 none
    bool reflex = true;               // 2.5.26: [frames] reflex - NVIDIA Reflex with DLSS
    bool dlssJitterInverted = false;  // test switches ([quality] dlss_jitter, dlss_motion)
    bool dlssMotionInverted = false;
    AiSettings ai;                    // AI textures ([ai])
    int logLevel = 1;                // LogLevel
    int logSlot = 1;                 // 3.0.3-beta.1: the game's log's slot - uaro-render64.exe's log takes it too
    std::string gpu;                 // 0.50.2: [renderer] gpu, "" the fast card
    std::string shaderCache;  // its shaders' file
    bool stateCache = true;   // [debug] state_cache, merge_draws
    bool mergeDraws = true;
    bool shaderVariants = true;  // 2.5.16: [debug] shader_variants
    bool recordScene = false;    // 3.0.17-beta.7: [debug] record_scene (core/scene_record.hpp)
};

}  // namespace uagfx::gpu
