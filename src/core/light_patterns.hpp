#pragma once
// The patches of light the shaders lay over the world, worked out as shaders.cpp has them (the same numbers): their
// look tried and tested here. x and z the world's, t seconds. No Windows here.

namespace uagfx::light_patterns {

// shaders.cpp's hash12, valueNoise
float hash(float x, float y);
float valueNoise(float x, float y);

// 3.0.27-beta.52 (TestHD 22.12 by night from over alb2trea and ra_fild02: the moon's beams a lattice of light tiles on
// the land and the sea to the horizon): the moonlight through the gaps in the clouds in the 3D view - patches drawn
// out the same slanting way as night_ps's moonBeam, but by a noise: none like another; 0 between them, 1 in the
// middle of one, about as much light in all
float moonGlade(float x, float z, float t);
// How much of it lies `distance` off: whole about the character, none far off - a haze of spots there
float moonGladeShare(float distance);

// 3.0.27-beta.52 (yuno_fild11's pond, TestHD 22.12: the light on its bed a lattice of dots - the four waves of
// causticAt repeat every 35): the light the waves focus on a shallow bed - a moving net of bright lines, brighter at
// its knots: six waves going ways a golden turn apart, the lines where they or their quarter turns cancel out.
// `pixel` the world units a pixel spans there: past two of them its mean alone (kBedLightMean) - its lines are thinner
float bedLight(float x, float z, float t, float pixel);
constexpr float kBedLightMean = 0.4f;

}  // namespace uagfx::light_patterns
