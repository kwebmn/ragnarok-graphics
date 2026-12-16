#pragma once
#include <array>
#include <cstdint>

namespace uagfx::smoothcam {

// 3.0.27-beta.11 (RO Classic+ idea 19, «плавная камера»; the owner 16.12 «можно сделать все»): [interface]
// smooth_camera - the turn, the tilt and the zoom glide softer to where the mouse, the wheel or the keys send them, the
// same at any frame rate. The game eases them itself (FUN_004faca0: a tenth of the way a frame - quick at a high
// frame rate, slow at a low one); here its share of the way comes from the time since its last call, kTauMs the time
// constant (some 95 % of the way in 0.9 s). The camera's following the character stays the game's.
constexpr double kTauMs = 300.0;
constexpr float kGameShare = 0.1f;  // the game's own: a tenth a frame
// The share of the way a frame `dtMs` long goes: 1 - e^(-dt/tau); the game's tenth when the time is not known
float share(double dtMs, double tauMs = kTauMs);

// The game's ease (uaRO.exe): FUN_004faca0, its one call in the view's frame (FUN_004fa640 at 0x4fa662) and its three
// shares of the way for the turn, the tilt and the distance - fmul dword ptr [0x69c5fc], the exe's 0.1 (used in 70
// places: never changed itself, the three fmuls pointed at the driver's own share)
constexpr uint32_t kEaseFn = 0x4FACA0, kEaseCall = 0x4FA662;
constexpr uint32_t kShareSites[3] = {0x4FAD41, 0x4FADA2, 0x4FADB4};
constexpr uint32_t kGameTenth = 0x69C5FC;
std::array<uint8_t, 6> fmulAt(uint32_t address);            // fmul dword ptr [address]
std::array<uint8_t, 5> callTo(uint32_t from, uint32_t to);  // call rel32 placed at `from`

}  // namespace uagfx::smoothcam
