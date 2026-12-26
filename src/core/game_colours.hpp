#pragma once
#include <cstdint>

namespace uagfx::gamecolour {

// 3.0.27-beta.85 (F205, seen live 26.12: what the other says in a whisper's window dark grey on our dark card, one's
// own words dark green): a colour the game writes in on its own white window (0xRRGGBB), for a window of ours whose
// ground is `ground` and whose words are `plain`:
// - black and nearly black is the game's plain word (what the other says is #222222): `plain`;
// - a colour that is read on the ground as it is stays the game's own;
// - another is the same colour lighter (on a light ground: darker), till it is read with ease - its hue kept (OKLab;
//   mixed with white a blue went violet, a red pale).
uint32_t onGround(uint32_t rgb, uint32_t ground, uint32_t plain);

}  // namespace uagfx::gamecolour
