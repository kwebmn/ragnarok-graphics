#include "core/game_camera.hpp"

#include <atomic>
#include <cmath>
#include <cstring>

namespace uagfx::camera {

std::optional<float> mapStartTurn(bool building, bool ownCamera, int ownYaw) {
    if (ownCamera) return float(ownYaw);
    if (building) return kBuildingStartYaw;
    return std::nullopt;
}

bool knownConstants(const float v[5]) {
    return v[0] == kPi && v[1] == kFar && v[2] == kNear && v[3] == kFov && v[4] == kFov;
}

bool raiseToWater(float centre, float half, float waterTop, float& outCentre, float& outHalf) {
    const float top = centre - std::fabs(half), bottom = centre + std::fabs(half);
    if (!(top > waterTop)) return false;
    outCentre = (waterTop + bottom) * 0.5f;
    outHalf = (bottom - waterTop) * 0.5f;
    return true;
}

namespace {
std::atomic<float> g_fov{kFov};  // 3.0.19-beta.6: the 3D view's
}  // namespace

void setFov(float degrees) {
    g_fov.store(std::isfinite(degrees) && degrees > 1.0f && degrees < 170.0f ? degrees : kFov,
                std::memory_order_relaxed);
}

float fovNow() { return g_fov.load(std::memory_order_relaxed); }

bool wideView() { return fovNow() > kFov + 0.5f; }

namespace {
std::atomic<float> g_sight{kFar};  // 3.0.19-beta.24
}  // namespace

namespace {
std::atomic<bool> g_grassKnown{false};  // 3.0.24-beta.127
std::atomic<float> g_grassX{0.0f}, g_grassZ{0.0f};
}  // namespace

void setGrassCentre(bool known, float x, float z) {
    const bool ok = known && std::isfinite(x) && std::isfinite(z);
    g_grassX.store(ok ? x : 0.0f, std::memory_order_relaxed);
    g_grassZ.store(ok ? z : 0.0f, std::memory_order_relaxed);
    g_grassKnown.store(ok, std::memory_order_relaxed);
}

bool grassCentre(float& x, float& z) {
    if (!g_grassKnown.load(std::memory_order_relaxed)) return false;
    x = g_grassX.load(std::memory_order_relaxed);
    z = g_grassZ.load(std::memory_order_relaxed);
    return true;
}

namespace {
std::atomic<bool> g_characterKnown{false};  // 3.0.27-beta.45
std::atomic<float> g_character[3] = {0.0f, 0.0f, 0.0f};
}  // namespace

void setCharacter(bool known, const float at[3]) {
    const bool ok = known && std::isfinite(at[0]) && std::isfinite(at[1]) && std::isfinite(at[2]);
    for (int k = 0; k < 3; ++k) g_character[k].store(ok ? at[k] : 0.0f, std::memory_order_relaxed);
    g_characterKnown.store(ok, std::memory_order_relaxed);
}

bool character(float out[3]) {
    if (!g_characterKnown.load(std::memory_order_relaxed)) return false;
    for (int k = 0; k < 3; ++k) out[k] = g_character[k].load(std::memory_order_relaxed);
    return true;
}

bool characterPlace(const float viewToWorld[12], float targetZ, float out[3]) {
    if (character(out)) return true;
    if (!(targetZ > 0.0f)) return false;
    targetPoint(viewToWorld, targetZ, out);
    return true;
}

void setSight(float units) {
    g_sight.store(std::isfinite(units) && units > kNear && units <= kFar ? units : kFar, std::memory_order_relaxed);
}

float sightNow() { return g_sight.load(std::memory_order_relaxed); }

namespace {
std::atomic<float> g_groundFactors[3] = {1.0f, 1.0f, 1.0f};  // 3.0.20-beta.80
}  // namespace

void setGroundFactors(const float rgb[3]) {
    for (int k = 0; k < 3; ++k)
        g_groundFactors[k].store(std::isfinite(rgb[k]) && rgb[k] >= 0.0f && rgb[k] <= 4.0f ? rgb[k] : 1.0f,
                                 std::memory_order_relaxed);
}

void groundFactors(float out[3]) {
    for (int k = 0; k < 3; ++k) out[k] = g_groundFactors[k].load(std::memory_order_relaxed);
}

SetSizeFields setSizeFields(float fovDegrees, int width, int height) {
    SetSizeFields s;
    if (width <= 0 || height <= 0) return s;
    const int halfW = width / 2;
    const int halfH = height / 2;
    // SetSize: tan(pi * fov / 360) in the FPU, then a float per step; the slopes tan((90 - fov / 2) * pi / 180)
    const double t = std::tan(double(kPi) * double(fovDegrees) * double(1.0f / 360.0f));
    const float aspect = float(height) / float(width);
    s.f0 = aspect * float(double(halfW) / t);
    s.f1 = float(double(halfH) / t);
    const double slope = std::tan((90.0 - double(fovDegrees) * 0.5) * double(kPi) * double(1.0f / 180.0f));
    s.slopeH = aspect * float(slope);
    s.slopeV = float(slope);
    return s;
}

Projection projectionFor(int width, int height) {
    Projection p;
    if (width <= 0 || height <= 0) return p;
    const SetSizeFields s = setSizeFields(fovNow(), width, height);
    p.f0 = s.f0;
    p.f1 = s.f1;
    p.cx = float(width / 2);
    p.cy = float(height / 2);
    return p;
}

bool plausibleView(const float m[12]) {
    for (int i = 0; i < 12; ++i)
        if (!std::isfinite(m[i]) || std::fabs(m[i]) > 1e7f) return false;
    for (int r = 0; r < 3; ++r) {
        const float* a = m + 3 * r;
        if (std::fabs(a[0] * a[0] + a[1] * a[1] + a[2] * a[2] - 1.0f) > 1e-3f) return false;
        for (int s = r + 1; s < 3; ++s) {
            const float* b = m + 3 * s;
            if (std::fabs(a[0] * b[0] + a[1] * b[1] + a[2] * b[2]) > 1e-3f) return false;
        }
    }
    return true;
}

void affine4(const float m[12], float out[16]) {
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 3; ++c) out[4 * r + c] = m[3 * r + c];
        out[4 * r + 3] = r == 3 ? 1.0f : 0.0f;
    }
}

void multiply4(const float a[16], const float b[16], float out[16]) {
    float t[16];
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) {
            double s = 0;
            for (int k = 0; k < 4; ++k) s += double(a[4 * r + k]) * double(b[4 * k + c]);
            t[4 * r + c] = float(s);
        }
    std::memcpy(out, t, sizeof t);
}

bool inverse4(const float m[16], float out[16]) {
    double a[4][8];
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 8; ++c) a[r][c] = c < 4 ? double(m[4 * r + c]) : (c - 4 == r ? 1.0 : 0.0);
    for (int c = 0; c < 4; ++c) {
        int pivot = c;
        for (int r = c + 1; r < 4; ++r)
            if (std::fabs(a[r][c]) > std::fabs(a[pivot][c])) pivot = r;
        if (std::fabs(a[pivot][c]) < 1e-12) return false;
        if (pivot != c)
            for (int k = 0; k < 8; ++k) std::swap(a[c][k], a[pivot][k]);
        const double d = a[c][c];
        for (int k = 0; k < 8; ++k) a[c][k] /= d;
        for (int r = 0; r < 4; ++r) {
            if (r == c) continue;
            const double f = a[r][c];
            if (f != 0)
                for (int k = 0; k < 8; ++k) a[r][k] -= f * a[c][k];
        }
    }
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) out[4 * r + c] = float(a[r][c + 4]);
    return true;
}

void reprojection(const float cur[12], const float prev[12], float out[12]) {
    float c[16], p[16], ic[16], r[16];
    affine4(cur, c);
    affine4(prev, p);
    if (!inverse4(c, ic)) {  // not a camera: no motion
        static const float identity[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
        std::memcpy(out, identity, sizeof identity);
        return;
    }
    multiply4(ic, p, r);
    for (int row = 0; row < 4; ++row)
        for (int col = 0; col < 3; ++col) out[3 * row + col] = r[4 * row + col];
}

RemixSpace remixSpaceFor(const float m[12]) {
    RemixSpace s;
    // How far down the screen a step along the game's +y goes; about 0 when the camera looks straight down.
    const float down = m[4];
    const float fy = down < -0.05f ? 1.0f : -1.0f;
    // Remix's view space (x right, y up, z forward) is left-handed, and its world should be too: the view a
    // rotation. The y turns of the world and of the view cancel; a game view that mirrors (det < 0), or a world
    // whose y is kept, needs one more turn - of x.
    const float det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) +
                      m[2] * (m[3] * m[7] - m[4] * m[6]);
    s.flip[0] = det < 0.0f ? fy : -fy;
    s.flip[1] = fy;
    s.flip[2] = 1.0f;
    return s;
}

bool remixPoint(const Projection& p, const float iv[16], const RemixSpace& s, float sx, float sy, float rhw,
                float out[3]) {
    if (!(rhw > 0.0f) || p.f0 == 0.0f || p.f1 == 0.0f) return false;
    const float zc = 1.0f / rhw;
    if (!(zc >= p.nearZ * 0.5f && zc <= p.farZ * 4.0f)) return false;
    const float xc = (sx - p.cx) * zc / p.f0;  // ProjectVertex backwards
    const float yc = (sy - p.cy) * zc / p.f1;
    for (int k = 0; k < 3; ++k) out[k] = s.flip[k] * (xc * iv[k] + yc * iv[4 + k] + zc * iv[8 + k] + iv[12 + k]);
    return true;
}

void remixView(const float view[12], const RemixSpace& s, float out[16]) {
    affine4(view, out);
    for (int r = 0; r < 3; ++r)  // a point of Remix's world back to the game's first (each flip is its own inverse)
        for (int c = 0; c < 4; ++c) out[4 * r + c] *= s.flip[r];
    for (int r = 0; r < 4; ++r) out[4 * r + 1] = -out[4 * r + 1];  // then the view's y up
}

void remixProjection(const Projection& p, int width, int height, float out[16]) {
    viewToClip(p, width, height, out);
    for (int c = 0; c < 4; ++c) out[4 + c] = -out[4 + c];  // the view's y is up now: the picture stays as it was
}

void viewToClip(const Projection& p, int width, int height, float out[16]) {
    const float hw = float(width) * 0.5f;
    const float hh = float(height) * 0.5f;
    const float q = p.farZ / (p.farZ - p.nearZ);
    const float m[16] = {p.f0 / hw,         0.0f,                0.0f,         0.0f,  //
                         0.0f,              -p.f1 / hh,          0.0f,         0.0f,  //
                         (p.cx - hw) / hw,  -(p.cy - hh) / hh,   q,            1.0f,  //
                         0.0f,              0.0f,                -p.nearZ * q, 0.0f};
    std::memcpy(out, m, sizeof m);
}

float tiltRoom(const std::string& token) { return token == "ground" ? 45.0f : token == "lower" ? 55.0f : 70.0f; }

}  // namespace uagfx::camera
