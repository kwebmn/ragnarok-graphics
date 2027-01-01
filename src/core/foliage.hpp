#pragma once
#include <cstdint>

namespace uagfx::foliage {

// 0.64: the leaves the wind sways ([effects] foliage): a texture of the world that is mostly green and has holes
// (leaves cut out by the colour key or alpha) - not a fence, a banner or a wall. 0xAARRGGBB pixels, alpha 0 a hole.
bool leafy(const uint32_t* argb, int width, int height);
// 2.6.19: whether a texture's whole picture is a tree's leaves - leafy(), but never a page of the game's sprite cache
// (`spriteCache`): it holds the characters', monsters' and items' frames (the Pyramids' green Poporings came out
// leaves and shed them).
bool leafyTexture(const uint32_t* argb, int width, int height, bool spriteCache);
// 3.0.29-beta.19 (the survey 30.12, 13 and 14): a crown leafy() does not know by its colour - palms, cherries, autumn
// and snowed trees - by its picture's outline. The anime world alone draws them as leaves
bool crownPicture(const uint32_t* argb, int width, int height);
// 3.0.29-beta.22 (the survey 30.12, 25: Splendide's pods, Eclage's leaves as large as houses painted as whole crowns):
// one leaf or a few, by how long its outline is for its size - under kBigLeaf a leaf, a crown's 12.4 and more (the 72
// green pictures of 54 maps' models looked at)
constexpr float kBigLeaf = 12.2f;
constexpr int kCrownHoles = 24;  // per cent of holes at the least: under it a page of planks and leaves (Eclage)
float outlineOf(const uint32_t* argb, int width, int height);
// Whether the anime world draws a picture as leaves: a crown by its green or by its outline, no single leaf
bool animeLeaves(const uint32_t* argb, int width, int height, bool leafy, bool spriteCache);
// 3.0.20-beta.61: how much of a picture is holes (alpha under a half), in percent - the models' dump tells it of a
// texture whose face is not in the picture (a place on a hole is no proof of a face not drawn)
int holesPercent(const uint32_t* argb, int width, int height);

// 2.7.30: the swing at a tree's top at foliage_strength 100 % (game pixels) - 1.2 until 2.7.29, a pixel or two of the
// picture (the tester in Payon's forest: «Листя на вітрі не вижу»)
constexpr float kSwing = 4.0f;
// 3.0.20-beta.48 (the owner's «делай 1-9», 6; the audit's question 4): the swing is the game's pixels, sized for the
// top view - every tree some kUsualDepth from its narrow lens (kUsualFov degrees). From the eyes' level a tree at 30
// and a tree at 800 swung as many pixels: the far crowns tossed about. The swing of a tree `depth` from the eye under
// a lens of `fov` degrees - as far in the world as the top view's; at most kMostSwing times its pixels (a crown at
// the eye, a depth of nothing). The renderers take it in the 3D view alone: the top view's as it ever was
constexpr float kUsualDepth = 350.0f, kUsualFov = 15.0f, kMostSwing = 3.0f;
float swingAt(float swing, float depth, float fov);
// 3.0.20-beta.51 (the owner's «делай 1-9», 4 - denser crowns in the 3D view): a crown's leaves drawn kCrownCopies
// times more, each turned about the crown's middle's upright line and a little smaller (the shaders' leafTurn,
// leafTurned); 3.0.20-beta.73: and once more stood up on the line from the trunk (leafStood)
constexpr int kCrownCopies = 2;
// 3.0.24-beta.128 (R-SJR7U5 «трава в воздухе»: plates of leaves over a bush on Payon's ridge against the sky): only a
// crown raised on its trunk gets the stood copies - its leaves' bottom (`leavesBottomY`, the leafy boxes' greatest y,
// y down) kStoodLeastLift over the node's own (`nodeBottomY`, all its boxes'); a bush's leaves lie on the ground, and
// stood up they rose over its top
constexpr float kStoodLeastLift = 6.0f;
bool crownRaised(float leavesBottomY, float nodeBottomY);

}  // namespace uagfx::foliage
