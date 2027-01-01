#pragma once
#include <cstdint>

#include "core/horizon.hpp"

// 3.0.22-beta.11: the invented land on the horizon (since 3.0.24-beta.58 of the maps the world sheet has none of:
// core/real_horizon_twin). Panorama space: the map's middle at 0, x and z along the world's ground, y UP (the world's y
// points down: the ray is turned once, at the start).
namespace uagfx::horizon {

uint32_t hash2(int x, int y, uint32_t seed);  // an integer hash
struct Noise {
    float v = 0, dx = 0, dz = 0;  // value noise in [-1, 1] and its derivatives
};
Noise noised(float x, float z, uint32_t seed);
float fbm(float x, float z, int octaves, uint32_t seed);
float eroded(float x, float z, int octaves, uint32_t seed);  // derivative-damped fbm: smooth valleys, sharp ridges

constexpr float kLandRise = 1400.0f;  // past the map's edge the land rises from 0 to whole over this
constexpr float kRoof = 0.30f;        // no land higher than this share of its distance (under kRiseHigh)
// 3.0.22-beta.16 (R-PTSZNW «горы в небе»): the snow line at least this share of the roof that far off - far peaks
// capped with snow, not white to their feet
constexpr float kSnowShare = 0.62f;
// The snow line at (x, z): the climate's, or kSnowShare of the roof there, the higher
float snowLineAt(const Climate& c, float x, float z);
float heightAt(const Climate& c, float mapRadius, float x, float z);  // units up; 0 within mapRadius; < 0 the sea
struct Vec3 {
    float x = 0, y = 0, z = 0;
};
Vec3 normalAt(const Climate& c, float mapRadius, float x, float z, float eps);
// upness: the normal's up part (1 flat, 0 a wall)
Rgb albedoAt(const Climate& c, float x, float z, float height, float upness);

// A ray from the eye over the map's middle (dir unit, y up), from the map's edge out: a hit, or the least angular
// clearance's coverage (the skyline's soft edge over pixelAngle) with the place it passed closest
struct Hit {
    bool hit = false;
    float distance = 0, height = 0, coverage = 0;
    float x = 0, z = 0;
};
Hit march(const Climate& c, float mapRadius, float eyeHeight, float dirX, float dirUp, float dirZ, int steps,
          float pixelAngle);
// The sun's soft shadow at a point of the land (1 lit, 0 in shadow); steps 0: 1
float shadowAt(const Climate& c, float mapRadius, Vec3 at, Vec3 normal, Vec3 toSun, int steps);
// How much of the haze's colour lies over land this far and this high (0..1)
float hazeOf(const Climate& c, float distance, float height);
// 3.0.22-beta.13: the sea's sheen along a way `rise` up - the sky in it at a grazing look, whole at the horizon (the
// bake's haze toward the horizon's colour at least this on the sea, as the world's own water's)
float seaShine(float rise);
// A hit on the sea itself (Land::Sea under the islands' beaches, the albedoAt's sea)
inline bool onSea(const Climate& c, float height) { return c.land == Land::Sea && height < 0.5f; }

}  // namespace uagfx::horizon
