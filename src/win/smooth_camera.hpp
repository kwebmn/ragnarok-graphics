#pragma once

namespace uagfx::win::smoothcamwin {

// 3.0.27-beta.11 (RO Classic+ idea 19, «плавная камера»): [camera] smooth - the game's camera ease (core/smooth_camera:
// FUN_004faca0, a tenth of the way a frame) given its share of the way by the time since its last call. Its one call
// and its three shares (the turn, the tilt, the distance) changed once, the first time it is on (the bytes this
// build's, else nothing is touched); off after that - the game's tenth again. On the game's thread.
// 3.0.28-beta.5: even - [camera] even, its following the character by the time too (core/smooth_camera)
void set(bool on, bool even);

}  // namespace uagfx::win::smoothcamwin
