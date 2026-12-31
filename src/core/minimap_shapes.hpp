#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "core/window_panel.hpp"

// 3.0.29-beta.45: the shapes the maps' marks, the layers' signs and the way's pin are painted with, and their colours
// (core/minimap_draw, core/minimap_proto)
namespace uagfx::minimap::shapes {

constexpr uint32_t kWhite = 0xFFFFFF, kBlack = 0x000000, kDark = 0x0B0E14;
constexpr uint32_t kKafra = 0xE86AA8;  // the concept's «K»
// 3.0.11-beta.201: a guild mate's; 3.0.11-beta.222 (the tester: «з відсилкою на оригінал і старим кольором»): the
// game's own pink for them (its mode's message 0xB8 files the mark 0xFFA6D2), not the NPCs' green
constexpr uint32_t kGuildRing = 0xFFA6D2;
constexpr uint32_t kPortal = 0x23285A, kPortalRing = 0x8E9BFF;
// 3.0.11-beta.187 (the tester took the fan for the character's sight): the camera's fan a neutral light, the arrow
// alone blue
constexpr uint32_t kArrow = 0x4FA3FF, kCone = 0xDDE6F2;
constexpr uint32_t kMemberRing = 0x7FD3FF, kDeadRing = 0xFF5A4E;  // 3.0.11-beta.83: the party's (as the chat's)

// A smooth line `width` wide and a ring - each pixel's coverage by its distance (inside `clip`)
void segment(panel::Picture& p, const panel::Box& clip, float x0, float y0, float x1, float y1, float width,
             uint32_t rgb, float a);
void ring(panel::Picture& p, float cx, float cy, float r, float width, uint32_t rgb, float a);
// Triangles filled as one shape: each pixel the most any of them covers it
void triangles(panel::Picture& p, const std::vector<std::array<float, 6>>& tris, uint32_t rgb, float a);
// 3.0.11-beta.83: a premultiplied picture inside a circle round (cx, cy), over what is there
void faceIn(panel::Picture& out, const panel::Picture& pic, float cx, float cy, float r);
// 3.0.11-beta.219: a guild mate's mark - a violet triangle pointing up round (x, y), `r` its middle to a side's end
void guildSign(panel::Picture& out, float x, float y, float r, float s);
// The way's next move: a gold pin standing on (x, y)
void pin(panel::Picture& p, float x, float y, float size);

}  // namespace uagfx::minimap::shapes
