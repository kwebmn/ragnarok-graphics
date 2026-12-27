#include "core/own_ground.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <cstdio>
#include <cstdlib>

#include "core/outskirts.hpp"

namespace uagfx::own_ground {

bool viewOf(const float viewToWorld[12], View& out) {
    const float* m = viewToWorld;
    const float a = m[0], b = m[1], c = m[2], d = m[3], e = m[4], g = m[5], h = m[6], i = m[7], k = m[8];
    const float det = a * (e * k - g * i) - b * (d * k - g * h) + c * (d * i - e * h);
    if (std::fabs(det) < 1e-8f) return false;
    const float r[9] = {(e * k - g * i) / det, (c * i - b * k) / det, (b * g - c * e) / det,
                        (g * h - d * k) / det, (a * k - c * h) / det, (c * d - a * g) / det,
                        (d * i - e * h) / det, (b * h - a * i) / det, (a * e - b * d) / det};
    std::copy(r, r + 9, out.r);
    std::copy(m + 9, m + 12, out.eye);
    return true;
}

namespace {

constexpr float kBelowOne = 0.99999994f;  // the largest float under 1

// 3.0.4-beta.15: depthOf from the depth's inverse - one division a vertex, not four (R-N6FC5V: 7.7 ms a frame)
float depthFromInverse(const camera::Projection& p, float zd, float inv) {
    const float a = p.farZ / (p.farZ - p.nearZ), b = p.farZ * p.nearZ / (p.farZ - p.nearZ);
    const float split = p.farZ - kSqueeze;
    if (zd <= split) return a - b * inv;
    const float at = a - b / split;
    return std::min(at + (1.0f - at) * (1.0f - split * inv), kBelowOne);
}

}  // namespace

float depthOf(const camera::Projection& p, float zd) {
    const float z = std::max(zd, p.nearZ);
    return depthFromInverse(p, z, 1.0f / z);
}

float viewDepthOf(const camera::Projection& p, float depth) {
    const float split = p.farZ - kSqueeze;
    const float at = (p.farZ - p.farZ * p.nearZ / split) / (p.farZ - p.nearZ);
    if (depth <= at) return p.farZ * p.nearZ / (p.farZ - depth * (p.farZ - p.nearZ));
    return split / std::max(1.0f - (depth - at) / (1.0f - at), 0.0001f);
}

bool place(const View& v, const camera::Projection& p, const map::Axes& axes, const float file[3], Tl2& out) {
    const float w[3] = {file[0] * float(axes.x), file[1] * float(axes.y), file[2] * float(axes.z)};
    float c[3];
    toView(v, w, c);
    return placeView(p, c, out);
}

bool gridCorner(const float pos[3], float zoom, int width, int height, int& gx, int& gy) {
    if (zoom <= 0.0f || width <= 0 || height <= 0) return false;
    const float cx = pos[0] / zoom + float(width) * 0.5f, cy = pos[2] / zoom + float(height) * 0.5f;
    const float rx = std::round(cx), ry = std::round(cy);
    if (std::fabs(cx - rx) > 0.05f || std::fabs(cy - ry) > 0.05f) return false;
    const int x = int(rx), y = int(ry);
    if (x < 0 || y < 0 || x > width || y > height) return false;
    gx = x, gy = y;
    return true;
}

bool outlineCorner(const float pos[3], float zoom, int width, int height, int& gx, int& gy) {
    int x = 0, y = 0;
    if (!gridCorner(pos, zoom, width, height, x, y)) return false;
    if (x != 0 && y != 0 && x != width && y != height) return false;  // inside
    gx = x, gy = y;
    return true;
}

bool placeView(const camera::Projection& p, const float c[3], Tl2& out) {
    if (c[2] <= p.nearZ) return false;
    const float inv = 1.0f / c[2];
    out.x = c[0] * inv * p.f0 + p.cx;
    out.y = c[1] * inv * p.f1 + p.cy;
    out.z = depthFromInverse(p, c[2], inv);
    out.rhw = inv;
    return true;
}

int pastDepth(const float zd[3], float from, float out[4][3]) {
    int n = 0;
    for (int i = 0; i < 3; ++i) {
        const int j = (i + 1) % 3;
        const bool here = zd[i] >= from, next = zd[j] >= from;
        if (here) {
            for (int k = 0; k < 3; ++k) out[n][k] = k == i ? 1.0f : 0.0f;
            ++n;
        }
        if (here != next) {  // the edge crosses the plane
            const float t = (from - zd[i]) / (zd[j] - zd[i]);
            for (int k = 0; k < 3; ++k) out[n][k] = (k == i ? 1.0f - t : 0.0f) + (k == j ? t : 0.0f);
            ++n;
        }
    }
    return n;
}

int nearDepth(const float zd[3], float to, float out[4][3]) {
    const float turned[3] = {-zd[0], -zd[1], -zd[2]};  // this side of `to`: the far side of its depths turned round
    return pastDepth(turned, -to, out);
}

int cutByDepths(const float zd[3], const float* cuts, int count, DepthPiece out[kMostDepthPieces]) {
    count = std::clamp(count, 0, kMostDepthCuts);
    // what is left of the triangle past the cuts so far: a convex shape among the shares
    float rest[kMostPieceCorners][3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    int left = 3, made = 0;
    const auto depthOf = [&](const float* s) { return s[0] * zd[0] + s[1] * zd[1] + s[2] * zd[2]; };
    for (int band = 0; band <= count && left >= 3; ++band) {
        DepthPiece& piece = out[made];
        piece.band = band;
        piece.corners = 0;
        if (band == count) {  // past the last cut: all that is left
            for (int i = 0; i < left; ++i) std::copy(rest[i], rest[i] + 3, piece.share[piece.corners++]);
            ++made;
            break;
        }
        const float cut = cuts[band];
        float past[kMostPieceCorners][3];
        int pastN = 0;
        for (int i = 0; i < left; ++i) {
            const int j = (i + 1) % left;
            const float zi = depthOf(rest[i]), zj = depthOf(rest[j]);
            const bool here = zi <= cut, next = zj <= cut;  // this side of the cut: the piece's
            if (here && piece.corners < kMostPieceCorners)
                std::copy(rest[i], rest[i] + 3, piece.share[piece.corners++]);
            if (!here && pastN < kMostPieceCorners) std::copy(rest[i], rest[i] + 3, past[pastN++]);
            if (here != next) {  // the edge crosses it: a corner of both
                const float t = (cut - zi) / (zj - zi);
                float mid[3];
                for (int k = 0; k < 3; ++k) mid[k] = rest[i][k] + (rest[j][k] - rest[i][k]) * t;
                if (piece.corners < kMostPieceCorners) std::copy(mid, mid + 3, piece.share[piece.corners++]);
                if (pastN < kMostPieceCorners) std::copy(mid, mid + 3, past[pastN++]);
            }
        }
        if (piece.corners >= 3) ++made;
        left = pastN;
        for (int i = 0; i < pastN; ++i) std::copy(past[i], past[i] + 3, rest[i]);
    }
    return made;
}

int pastCuts(float start, float squeeze, float out[2]) {
    out[0] = start;
    if (squeeze <= start) return 1;
    out[1] = squeeze;
    return 2;
}

bool boxInView(const View& v, const camera::Projection& p, int width, int height, const float lo[3], const float hi[3],
               float most, float& nearest, float* farthest) {
    // 3.0.4-beta.12: by the view's planes - through the eye and the screen's edges, the near one, `most` - which hold
    // for corners behind the eye too: all eight outside one of them, none of it shows
    const float l = -p.cx / p.f0, r = (float(width) - p.cx) / p.f0, t = -p.cy / p.f1, b = (float(height) - p.cy) / p.f1;
    int out[6] = {0, 0, 0, 0, 0, 0};
    nearest = 1e30f;
    if (farthest) *farthest = -1e30f;
    for (int k = 0; k < 8; ++k) {
        const float w[3] = {k & 1 ? hi[0] : lo[0], k & 2 ? hi[1] : lo[1], k & 4 ? hi[2] : lo[2]};
        float c[3];
        toView(v, w, c);
        nearest = std::min(nearest, std::max(c[2], 0.0f));
        if (farthest) *farthest = std::max(*farthest, c[2]);
        out[0] += c[2] <= p.nearZ;
        out[1] += c[2] > most;
        out[2] += c[0] < l * c[2];
        out[3] += c[0] > r * c[2];
        out[4] += c[1] < t * c[2];
        out[5] += c[1] > b * c[2];
    }
    for (int n : out)
        if (n == 8) return false;
    return true;
}

Screen screenOf(const camera::Projection& p, int width, int height) {
    Screen s;
    s.left = (-1.0f - p.cx) / p.f0, s.right = (float(width) + 1.0f - p.cx) / p.f0;
    s.top = (-1.0f - p.cy) / p.f1, s.bottom = (float(height) + 1.0f - p.cy) / p.f1;
    return s;
}
bool offScreen(const Screen& s, const float c[3][3]) {
    const auto all = [&c](int axis, float side, bool under) {
        for (int k = 0; k < 3; ++k)
            if (under ? c[k][axis] >= side * c[k][2] : c[k][axis] <= side * c[k][2]) return false;
        return true;
    };
    return all(0, s.left, true) || all(0, s.right, false) || all(1, s.top, true) || all(1, s.bottom, false);
}

std::vector<SeaBlock> seaBlocksOf(std::vector<float>& frame, float side) {
    std::vector<SeaBlock> out;
    const size_t n = frame.size() / 9;
    if (!n || !(side > 0.0f)) return out;
    float x0 = frame[0], z0 = frame[2];
    for (size_t k = 0; k < n * 9; k += 3) x0 = std::min(x0, frame[k]), z0 = std::min(z0, frame[k + 2]);
    std::vector<std::array<int, 3>> order(n);  // each triangle's square by its middle, row and column, then its number
    for (size_t t = 0; t < n; ++t) {
        const float* f = &frame[t * 9];
        const float x = (f[0] + f[3] + f[6]) / 3.0f, z = (f[2] + f[5] + f[8]) / 3.0f;
        order[t] = {int((z - z0) / side), int((x - x0) / side), int(t)};
    }
    std::sort(order.begin(), order.end());
    std::vector<float> put;
    put.reserve(n * 9);
    for (size_t k = 0; k < n; ++k) {
        const float* f = &frame[size_t(order[k][2]) * 9];
        if (!k || order[k][0] != order[k - 1][0] || order[k][1] != order[k - 1][1]) {
            out.emplace_back();
            out.back().first = uint32_t(k);
            for (int a = 0; a < 3; ++a) out.back().lo[a] = out.back().hi[a] = f[a];
        }
        SeaBlock& b = out.back();
        ++b.count;
        for (int c = 0; c < 9; ++c) {
            b.lo[c % 3] = std::min(b.lo[c % 3], f[c]);
            b.hi[c % 3] = std::max(b.hi[c % 3], f[c]);
        }
        put.insert(put.end(), f, f + 9);
    }
    frame.swap(put);
    return out;
}

void Shading::reset(int width, int height, float zoom) {
    width_ = std::max(width, 0);
    height_ = std::max(height, 0);
    zoom_ = zoom > 0.0f ? zoom : 1.0f;
    corners_.assign(size_t(width_ + 1) * size_t(height_ + 1), 0u);
    drawn_.assign(corners_.size(), 0u);
    game_.clear();  // 3.0.27-beta.47: told again (setFile); the factors go on
    land_.clear();
    state_.assign(corners_.size(), 0);
    fileSeen_ = fileAlike_ = 0;
    fileApart_.clear();
    std::fill(sum_, sum_ + 4, 0);
    seen_ = 0;
    changed_.clear();
    filler_.clear();  // 3.0.27-beta.45
    fillerChanged_.clear();
    landShown_ = false;
    tooMany_ = false;
    toldMean_ = 0xFFFFFFFFu;
    beginFrame();
    fit();
}

void Shading::setFile(std::vector<uint32_t> game, std::vector<uint32_t> land) {
    if (corners_.empty() || game.size() != corners_.size() || land.size() != corners_.size()) return;
    game_ = std::move(game);
    land_ = std::move(land);
    for (size_t at = 0; at < corners_.size(); ++at) drawn_[at] = settled(at);
}

void Shading::setFactors(const float factors[3]) {
    if (std::equal(factors, factors + 3, factors_)) return;
    std::copy(factors, factors + 3, factors_);
    if (land_.empty()) return;
    for (size_t at = 0; at < corners_.size(); ++at) {
        // one drawn by these already (the game's draws a picture ahead of them): the file's again
        if (corners_[at] && !(state_[at] & kFiled) && alike(land_, at, corners_[at])) state_[at] |= kFiled;
        drawn_[at] = settled(at);
    }
}

bool Shading::alike(const std::vector<uint32_t>& file, size_t at, uint32_t colour) const {
    return channelsApart(byFactors(file[at], factors_), colour) <= kAlike;
}

bool Shading::told(const std::vector<uint32_t>& file, size_t at, uint32_t colour) {
    const bool filed = alike(file, at, colour);
    if (state_[at] & kTold) return filed;
    state_[at] |= kTold;
    ++fileSeen_;
    fileAlike_ += filed ? 1 : 0;
    if (!filed && fileApart_.empty()) {
        char text[96];
        std::snprintf(text, sizeof text, "%u,%u: the game's %08x, the file's %08x", unsigned(at % size_t(width_ + 1)),
                      unsigned(at / size_t(width_ + 1)), unsigned(colour), unsigned(byFactors(file[at], factors_)));
        fileApart_ = text;
    }
    return filed;
}

uint32_t Shading::settled(size_t at) const {
    const bool filed = !land_.empty();
    if (corners_[at] && !(state_[at] & kFiled)) return corners_[at];
    if (corners_[at] || landShown_) return filed ? byFactors(land_[at], factors_) : 0u;
    if (at < filler_.size() && filler_[at] && !(state_[at] & kFillerFiled)) return filler_[at];  // the game's own there
    return filed ? byFactors(game_[at], factors_) : 0u;
}

uint32_t Shading::cornerAt(size_t at, uint32_t mean) const {
    return at < drawn_.size() && drawn_[at] ? drawn_[at] : mean;
}

size_t Shading::cornerOf(float x, float z) const {
    const int i = int(std::lround(x / zoom_ + float(width_) / 2.0f));
    const int j = int(std::lround(z / zoom_ + float(height_) / 2.0f));
    if (i < 0 || j < 0 || i > width_ || j > height_) return corners_.size();
    return size_t(j) * size_t(width_ + 1) + size_t(i);
}

void Shading::note(float x, float z, uint32_t diffuse, bool own) {
    const size_t at = cornerOf(x, z);
    if (at >= corners_.size() || !diffuse) return;
    if (!own && !land_.empty()) return;  // 3.0.27-beta.47: by the file's; another cell's at a step - in another light
    if (!land_.empty() && game_[at] != land_[at]) {  // 3.0.27-beta.62 (F151)
        told(game_, at, diffuse);
        noteFiller(x, z, diffuse, own);
        return;
    }
    uint32_t& c = corners_[at];
    if (c == diffuse || (c && !own)) return;
    for (int k = 0; k < 4; ++k) {
        if (c) sum_[k] -= (c >> (k * 8)) & 0xFF;
        sum_[k] += (diffuse >> (k * 8)) & 0xFF;
    }
    seen_ += c ? 0 : 1;
    const uint32_t before = drawn_[at];
    c = diffuse;
    if (!land_.empty()) {
        const bool filed = told(land_, at, diffuse);
        state_[at] = uint8_t(filed ? state_[at] | kFiled : state_[at] & ~kFiled);
    }
    drawn_[at] = settled(at);
    if (drawn_[at] == before) return;  // 3.0.27-beta.47: drawn so already, by the file
    if (changed_.size() < 65536)
        changed_.push_back(uint32_t(at));
    else
        tooMany_ = true;
}

void Shading::noteFiller(float x, float z, uint32_t diffuse, bool own) {
    const size_t at = cornerOf(x, z);
    if (at >= corners_.size() || !diffuse) return;
    if (filler_.empty()) filler_.assign(corners_.size(), 0u);
    uint32_t& c = filler_[at];
    if (c == diffuse || (c && !own)) return;
    c = diffuse;
    if (!game_.empty() && alike(game_, at, diffuse))
        state_[at] |= kFillerFiled;
    else
        state_[at] &= uint8_t(~kFillerFiled);
    const uint32_t before = drawn_[at];
    drawn_[at] = settled(at);
    if (drawn_[at] == before) return;  // none of it drawn, or drawn so already
    if (fillerChanged_.size() < 65536)
        fillerChanged_.push_back(uint32_t(at));
    else
        tooMany_ = true;
}

void Shading::setLandShown(bool shown) {
    if (shown == landShown_) return;
    landShown_ = shown;
    fillerChanged_.clear();
    for (size_t at = 0; at < corners_.size(); ++at) {
        if (corners_[at]) continue;
        const uint32_t before = drawn_[at];
        drawn_[at] = settled(at);
        if (drawn_[at] != before) fillerChanged_.push_back(uint32_t(at));
    }
}

bool Shading::taken(float x, float z) const {
    const size_t at = cornerOf(x, z);
    return at >= corners_.size() || corners_[at] != 0 || (at < filler_.size() && filler_[at] != 0);
}

uint32_t Shading::mean() const {
    if (!seen_) return 0xFFFFFFFFu;
    uint32_t m = 0;
    for (int k = 0; k < 4; ++k) m |= uint32_t((sum_[k] + seen_ / 2) / seen_) << (k * 8);
    return m;
}

void Shading::takeChanged(std::vector<uint32_t>& corners, bool& mean, std::vector<uint32_t>& dark) {
    corners.swap(changed_);
    changed_.clear();
    dark.swap(fillerChanged_);
    fillerChanged_.clear();
    const uint32_t now = this->mean();
    bool moved = tooMany_;
    for (int k = 0; k < 32 && land_.empty(); k += 8)  // 3.0.27-beta.47: the file told - none takes the mean
        moved = moved || std::abs(int((now >> k) & 0xFF) - int((toldMean_ >> k) & 0xFF)) > 4;
    if (moved) toldMean_ = now;
    tooMany_ = false;
    mean = moved;
}

float loneReach(int width, int height, float zoom) {
    if (width <= 0 || height <= 0 || !(zoom > 0.0f)) return 0.0f;
    const float side = float(std::max(width, height)) * zoom;
    return std::min({2.0f * side, side + float(outskirts::kRing) * zoom, kMostDepth});
}

float aloneReach(int width, int height, float zoom) {
    if (width <= 0 || height <= 0 || !(zoom > 0.0f)) return 0.0f;
    const float half = float(std::max(width, height)) * zoom * 0.5f;
    return std::max(half, std::min(half + float(outskirts::kRing) * zoom, kMostDepth - half));
}

Bend bendFor(const float eyeFile[3], float groundFile, float from, float horizon) {
    Bend b;
    for (int k = 0; k < 3; ++k) b.eye[k] = eyeFile[k];
    b.from = std::max(from, 0.0f);
    const float room = horizon * horizon - b.from * b.from;
    if (!(horizon > b.from + 1.0f) || !(room > 0.0f)) return b;
    const float height = std::clamp(groundFile - eyeFile[1], kBendLeast, kBendMost);  // up is -y
    // the horizon where the eye's line touches the land: d = sqrt(from^2 + h / k) (the rise's (y(d) - h) / d at its
    // most, y(d) = -k (d - from)^2)
    b.k = height / room;
    b.horizon = horizon;
    return b;
}

float bendDip(const Bend& b) {
    if (b.k <= 0.0f || !(b.horizon > b.from)) return 0.0f;
    // the line to the horizon's land: (h + k (H - from)^2) / H with h = k (H^2 - from^2), so 2 k (H - from)
    const float x = 2.0f * b.k * (b.horizon - b.from);
    return x / std::sqrt(1.0f + x * x);
}

bool meetsSea(const Bend& b, const float eye[3], float level, const float half[2], const float dir[3]) {
    const float over = level - eye[1];  // up is -y
    if (!(over > 0.0f) || !(dir[1] > 0.0f)) return false;
    const float flat = std::max(std::sqrt(dir[0] * dir[0] + dir[2] * dir[2]), 1e-6f * dir[1]);
    float end = std::numeric_limits<float>::infinity();  // the frame's along the way
    for (int k = 0; k < 2; ++k) {
        const float d = dir[k * 2] / flat, at = eye[k * 2];
        if (std::fabs(d) > 1e-6f)
            end = std::min(end, ((d > 0.0f ? half[k] : -half[k]) - at) / d);
        else if (std::fabs(at) > half[k])
            return false;
    }
    // the way goes under the bent sea before its horizon, or not at all: what the sea lies under the eye over how far
    // it is falls up to there
    if (b.k > 0.0f) end = std::min(end, std::sqrt(b.from * b.from + over / b.k));
    if (!(end > 0.0f) || !std::isfinite(end)) return end > 0.0f;  // (straight down, no bend)
    const float past = std::max(end - b.from, 0.0f);
    return dir[1] / flat * end > over + b.k * past * past;
}

namespace {
// where a point of a frame's end lies along it: a side a unit, round from the east corner of its -z end by the east
float alongRim(const float half[2], float x, float z) {
    const float u = x / std::max(half[0], 1.0f), v = z / std::max(half[1], 1.0f);
    if (std::fabs(u) >= std::fabs(v)) return u > 0.0f ? 0.5f + 0.5f * v / u : 2.5f + 0.5f * v / u;
    return v > 0.0f ? 1.5f - 0.5f * u / v : 3.5f - 0.5f * u / v;
}
}  // namespace

SeaRim seaRimOf(const std::vector<float>& frame) {
    SeaRim rim;
    for (size_t k = 0; k + 3 <= frame.size(); k += 3) {
        rim.half[0] = std::max(rim.half[0], std::fabs(frame[k]));
        rim.half[1] = std::max(rim.half[1], std::fabs(frame[k + 2]));
    }
    for (size_t k = 0; k + 3 <= frame.size(); k += 3)
        if (std::fabs(frame[k]) >= rim.half[0] - 0.01f || std::fabs(frame[k + 2]) >= rim.half[1] - 0.01f)
            rim.levels.emplace_back(alongRim(rim.half, frame[k], frame[k + 2]), frame[k + 1]);
    std::sort(rim.levels.begin(), rim.levels.end());
    rim.levels.erase(std::unique(rim.levels.begin(), rim.levels.end()), rim.levels.end());
    return rim;
}

float seaAhead(const SeaRim& rim, const float eye[3], const float dir[3], float ours) {
    if (rim.levels.empty()) return ours;
    float end = std::numeric_limits<float>::infinity();
    for (int k = 0; k < 2; ++k)
        if (const float d = dir[k * 2]; std::fabs(d) > 1e-6f)
            end = std::min(end, ((d > 0.0f ? rim.half[k] : -rim.half[k]) - eye[k * 2]) / d);
    if (!(end > 0.0f) || !std::isfinite(end)) return ours;
    const float at = alongRim(rim.half, eye[0] + dir[0] * end, eye[2] + dir[2] * end);
    const auto next = std::lower_bound(rim.levels.begin(), rim.levels.end(), std::make_pair(at, -1e30f));
    const auto& b = next == rim.levels.end() ? rim.levels.front() : *next;  // round past the last to the first
    const auto& a = next == rim.levels.begin() ? rim.levels.back() : *(next - 1);
    const float wide = b.first - a.first + (b.first < a.first ? 4.0f : 0.0f);
    const float in = at - a.first + (at < a.first ? 4.0f : 0.0f);
    return wide > 1e-6f ? a.second + (b.second - a.second) * std::clamp(in / wide, 0.0f, 1.0f) : b.second;
}

void seaAcross(const SeaRim& rim, const float toWorld[12], float left, float right, float ours, float out[3]) {
    // up or down the view to the horizon's row; straight down none: the picture's middle row
    const float up = std::fabs(toWorld[4]) > 0.2f ? -toWorld[7] / toWorld[4] : 0.0f;
    const float at[3] = {left, 0.5f * (left + right), right};
    for (int k = 0; k < 3; ++k) {
        float dir[3];
        for (int a = 0; a < 3; ++a) dir[a] = at[k] * toWorld[a] + up * toWorld[3 + a] + toWorld[6 + a];
        out[k] = seaAhead(rim, toWorld + 9, dir, ours);
    }
}

float unbentHeight(float y, float distance, float from, float k) {
    const float past = std::max(distance - from, 0.0f);
    return y - k * past * past;
}

float bendDrop(const Bend& b, float x, float z) {
    if (b.k <= 0.0f) return 0.0f;
    const float dx = x - b.eye[0], dz = z - b.eye[2];
    const float past = std::sqrt(dx * dx + dz * dz) - b.from;
    return past > 0.0f ? b.k * past * past : 0.0f;
}

void bendPlace(const Bend& b, float f[3]) { f[1] += bendDrop(b, f[0], f[2]); }

void bendBox(const Bend& b, float lo[3], float hi[3]) {
    if (b.k <= 0.0f) return;
    float most = 0.0f;
    for (const float x : {lo[0], hi[0]})
        for (const float z : {lo[2], hi[2]}) most = std::max(most, bendDrop(b, x, z));
    hi[1] += most;  // down along +y
}

bool fillerAt(const std::vector<uint8_t>& filler, int width, int height, float zoom, float x, float z) {
    if (filler.empty() || width <= 0 || height <= 0 || zoom <= 0.0f || filler.size() < size_t(width) * size_t(height))
        return false;
    const float fx = x / zoom + float(width) / 2.0f, fz = z / zoom + float(height) / 2.0f;
    if (!(fx >= 0.0f) || !(fz >= 0.0f)) return false;
    const int i = int(fx), j = int(fz);
    return i < width && j < height && filler[size_t(j) * size_t(width) + size_t(i)] == 1;
}

Colours coloursOf(const std::vector<uint8_t>& filler, int width, int height, float zoom, bool ofFiller, float x,
                  float z) {
    if (width <= 0 || height <= 0 || !(zoom > 0.0f)) return Colours::None;
    const float fx = x / zoom + float(width) / 2.0f, fz = z / zoom + float(height) / 2.0f;
    if (!std::isfinite(fx) || !std::isfinite(fz)) return Colours::None;
    const long i = std::lround(fx), j = std::lround(fz);  // the corner, as Shading::note finds it
    if (i < 0 || j < 0 || i > width || j > height) return Colours::None;
    if (filler.size() < size_t(width) * size_t(height)) return Colours::Land;
    const bool owned = i < width && j < height;  // else no cell: no ground
    const uint8_t kind = owned ? filler[size_t(j) * size_t(width) + size_t(i)] : outskirts::kNoGround;
    if (kind == outskirts::kHole) return ofFiller ? Colours::Filler : Colours::Land;
    if (kind) return Colours::Filler;
    return ofFiller ? Colours::None : Colours::Land;
}

bool bandFace(const std::vector<uint8_t>& band, int width, int height, float zoom, const float lo[2], const float hi[2]) {
    if (band.empty() || zoom <= 0.0f) return false;
    const float cx = (lo[0] + hi[0]) * 0.5f, cz = (lo[1] + hi[1]) * 0.5f, half = zoom * 0.5f;
    if (hi[0] - lo[0] < 1.0f)  // upright along z: the cells west and east of it
        return fillerAt(band, width, height, zoom, cx - half, cz) || fillerAt(band, width, height, zoom, cx + half, cz);
    if (hi[1] - lo[1] < 1.0f)  // upright along x: the cells south and north of it
        return fillerAt(band, width, height, zoom, cx, cz - half) || fillerAt(band, width, height, zoom, cx, cz + half);
    return fillerAt(band, width, height, zoom, cx, cz);
}

size_t cornersLeftOut(const std::vector<uint32_t>& faces, size_t from, uint32_t count, size_t stride,
                      std::vector<uint8_t>& out) {
    out.assign(count, 0);
    if (faces.empty() || !count || !stride) return 0;
    const size_t span = 4 * stride, end = from + size_t(count) * stride;
    // the first face reaching into the draw: one begun up to three corners before it too
    auto it = std::lower_bound(faces.begin(), faces.end(), from >= span - stride ? from - (span - stride) : 0,
                               [](uint32_t f, size_t v) { return size_t(f) < v; });
    size_t made = 0;
    for (; it != faces.end() && size_t(*it) < end; ++it)
        for (size_t c = 0; c < 4; ++c) {
            const size_t at = size_t(*it) + c * stride;
            if (at < from || at >= end || (at - from) % stride) continue;
            uint8_t& o = out[(at - from) / stride];
            made += o ? 0 : 1;
            o = 1;
        }
    return made;
}

uint32_t Shading::cornerOr(int i, int j, uint32_t none) const {
    i = std::clamp(i, 0, width_);
    j = std::clamp(j, 0, height_);
    return corners_.empty() ? none : cornerAt(size_t(j) * size_t(width_ + 1) + size_t(i), none);
}

uint32_t Shading::diffuseAt(float x, float z) const {
    const uint32_t mean = this->mean();
    const float fx = x / zoom_ + float(width_) / 2.0f, fz = z / zoom_ + float(height_) / 2.0f;
    const int i = int(std::floor(fx)), j = int(std::floor(fz));
    const float tx = std::clamp(fx - float(i), 0.0f, 1.0f), tz = std::clamp(fz - float(j), 0.0f, 1.0f);
    const uint32_t c00 = cornerOr(i, j, mean), c10 = cornerOr(i + 1, j, mean), c01 = cornerOr(i, j + 1, mean),
                   c11 = cornerOr(i + 1, j + 1, mean);
    uint32_t out = 0;
    for (int k = 0; k < 32; k += 8) {
        const float a = float((c00 >> k) & 0xFF) + (float((c10 >> k) & 0xFF) - float((c00 >> k) & 0xFF)) * tx;
        const float b = float((c01 >> k) & 0xFF) + (float((c11 >> k) & 0xFF) - float((c01 >> k) & 0xFF)) * tx;
        out |= uint32_t(std::clamp(a + (b - a) * tz, 0.0f, 255.0f) + 0.5f) << k;  // lround: a library call
    }
    return out;
}

uint32_t Shading::landColour(uint32_t corner) const {
    if (corner < corners_.size() && corners_[corner]) return drawn_[corner];
    return corner < land_.size() ? byFactors(land_[corner], factors_) : mean();
}

int channelsApart(uint32_t a, uint32_t b) {
    int most = 0;
    for (int shift = 0; shift <= 16; shift += 8)
        most = std::max(most, std::abs(int((a >> shift) & 255u) - int((b >> shift) & 255u)));
    return most;
}

void Shading::beginFrame() {
    n_ = sz_ = sa_ = szz_ = sza_ = 0.0;
    fogged_ = false;
}

void Shading::fog(float zd, uint32_t specular) {
    const double a = double(specular >> 24);
    n_ += 1.0;
    sz_ += zd;
    sa_ += a;
    szz_ += double(zd) * zd;
    sza_ += double(zd) * a;
    fogged_ = fogged_ || a < 255.0;
    specularRgb_ = specular & 0xFFFFFFu;
}

void FogSums::add(float zd, uint32_t specular) {
    const double a = double(specular >> 24);
    n += 1.0;
    sz += zd;
    sa += a;
    szz += double(zd) * zd;
    sza += double(zd) * a;
    fogged = fogged || a < 255.0;
    any = true;
    lastRgb = specular & 0xFFFFFFu;
}

void Shading::fogOf(const FogSums& part) {
    if (!part.any) return;
    n_ += part.n;
    sz_ += part.sz;
    sa_ += part.sa;
    szz_ += part.szz;
    sza_ += part.sza;
    fogged_ = fogged_ || part.fogged;
    specularRgb_ = part.lastRgb;
}

void Shading::fit() {
    fogA_ = 255.0f;
    fogB_ = 0.0f;
    if (!fogged_ || n_ < 2.0) return;
    const double d = n_ * szz_ - sz_ * sz_;
    if (std::fabs(d) < 1e-9) {
        fogA_ = float(sa_ / n_);  // one depth: its alpha
        return;
    }
    const double b = (n_ * sza_ - sz_ * sa_) / d;
    fogA_ = float((sa_ - b * sz_) / n_);
    fogB_ = float(b);
}

uint32_t Shading::specularAt(float zd) const {
    const int a = std::clamp(int(std::lround(fogA_ + fogB_ * zd)), 0, 255);
    return uint32_t(a) << 24 | specularRgb_;
}

Room roomFor(uint64_t free, uint64_t models, uint64_t fine) {
    if (free >= kKeepFree) return Room::Whole;
    if (free + models >= kKeepFree) return Room::NoModels;
    if (free + models + fine >= kKeepFree) return Room::Coarse;
    return Room::None;
}

std::vector<float> cornerNormals(const gnd::Ground& g, const std::vector<uint8_t>* gone) {
    const int w = std::max(g.width, 0), h = std::max(g.height, 0);
    std::vector<float> n(size_t(w + 1) * size_t(h + 1) * 3, 0.0f);
    const float zoom = g.zoom > 0.0f ? g.zoom : 1.0f;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t at = size_t(y) * size_t(w) + size_t(x);
            const gnd::Cell& c = g.cells[at];
            if (c.top < 0 || (gone && at < gone->size() && (*gone)[at])) continue;
            const float dx = ((c.h[1] - c.h[0]) + (c.h[3] - c.h[2])) / (2.0f * zoom);
            const float dz = ((c.h[2] - c.h[0]) + (c.h[3] - c.h[1])) / (2.0f * zoom);
            for (int k = 0; k < 4; ++k) {
                float* p = &n[(size_t(y + (k >> 1)) * size_t(w + 1) + size_t(x + (k & 1))) * 3];
                p[0] += dx, p[1] -= 1.0f, p[2] += dz;
            }
        }
    for (size_t k = 0; k + 2 < n.size(); k += 3) {
        const float l = std::sqrt(n[k] * n[k] + n[k + 1] * n[k + 1] + n[k + 2] * n[k + 2]);
        if (l < 1e-6f) {
            n[k] = n[k + 2] = 0.0f, n[k + 1] = -1.0f;  // no cell round it: flat
            continue;
        }
        n[k] /= l, n[k + 1] /= l, n[k + 2] /= l;
    }
    return n;
}

Relief::Relief(const float toSun[3], float ambient, float strength) {
    const float l = std::sqrt(toSun[0] * toSun[0] + toSun[1] * toSun[1] + toSun[2] * toSun[2]);
    if (l < 1e-6f) return;
    for (int k = 0; k < 3; ++k) way_[k] = toSun[k] / l;
    const float flat = std::max(ambient + (1.0f - ambient) * std::max(-way_[1], 0.0f), 1e-3f);
    base_ = ambient / flat, by_ = (1.0f - ambient) / flat, strength_ = strength;
}

float Relief::at(const float n[3]) const {
    const float lit = std::max(n[0] * way_[0] + n[1] * way_[1] + n[2] * way_[2], 0.0f);
    return 1.0f + (std::clamp(base_ + by_ * lit, 0.6f, 1.4f) - 1.0f) * strength_;
}

float reliefLight(const float n[3], const float toSun[3], float ambient, float strength) {
    return Relief(toSun, ambient, strength).at(n);
}

uint32_t lighted(uint32_t argb, float light) {
    uint32_t c = argb & 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8)
        c |= uint32_t(std::clamp(int(float((argb >> shift) & 0xFFu) * light + 0.5f), 0, 255)) << shift;
    return c;
}

std::vector<float> cornerLights(const std::vector<float>& normals, const float toSun[3], float ambient,
                                float strength) {
    std::vector<float> out(normals.size() / 3);
    const Relief relief(toSun, ambient, strength);
    for (size_t k = 0; k < out.size(); ++k) out[k] = relief.at(&normals[k * 3]);
    return out;
}

float lightAt(const std::vector<float>& lights, int width, int height, float zoom, float x, float z) {
    if (width <= 0 || height <= 0 || zoom <= 0.0f || lights.size() < size_t(width + 1) * size_t(height + 1))
        return 1.0f;
    const float gx = std::clamp(x / zoom + float(width) / 2.0f, 0.0f, float(width));
    const float gz = std::clamp(z / zoom + float(height) / 2.0f, 0.0f, float(height));
    const int x0 = std::min(int(gx), width - 1), z0 = std::min(int(gz), height - 1);
    const float fx = gx - float(x0), fz = gz - float(z0);
    const size_t row = size_t(width + 1), at = size_t(z0) * row + size_t(x0);
    const float top = lights[at] + (lights[at + 1] - lights[at]) * fx;
    const float bottom = lights[at + row] + (lights[at + row + 1] - lights[at + row]) * fx;
    return top + (bottom - top) * fz;
}

void WallCheck::reset(int width, int height, float zoom) {
    width_ = std::max(width, 0), height_ = std::max(height, 0), zoom_ = zoom > 0.0f ? zoom : 1.0f;
    checked_.assign(size_t(width_) * size_t(height_) * 2, 0);
    seen_ = alike_ = 0;
    firstApart_.clear();
}

uint32_t byFactors(uint32_t argb, const float factors[3]) {
    uint32_t out = argb & 0xFF000000u;
    for (int k = 0; k < 3; ++k) {  // red, green, blue
        const int shift = 16 - 8 * k;
        const float v = float((argb >> shift) & 0xFFu) * std::max(factors[k], 0.0f);
        out |= uint32_t(std::min(v, 255.0f)) << shift;
    }
    return out;
}

void WallCheck::note(const float lo[2], const float hi[2], uint32_t diffuse, const std::vector<uint32_t>& light,
                     const uint32_t* corners, int count, const float* factors) {
    if (light.size() != checked_.size()) return;
    const bool right = hi[0] - lo[0] < 1.0f;  // upright along z: a right side, its x a cell's edge
    const float mx = (lo[0] + hi[0]) * 0.5f / zoom_ + float(width_) / 2.0f;
    const float mz = (lo[1] + hi[1]) * 0.5f / zoom_ + float(height_) / 2.0f;
    const int x = right ? int(std::lround(mx)) - 1 : int(std::floor(mx));
    const int y = right ? int(std::floor(mz)) : int(std::lround(mz)) - 1;
    if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
    const size_t k = (size_t(y) * size_t(width_) + size_t(x)) * 2 + (right ? 0 : 1);
    const uint32_t ours = factors && light[k] ? byFactors(light[k], factors) : light[k];
    if (!light[k] || checked_[k]) return;
    checked_[k] = 1;
    ++seen_;
    bool close = true;
    for (int c = 0; c < 24; c += 8)
        close = close && std::abs(int((ours >> c) & 0xFF) - int((diffuse >> c) & 0xFF)) <= 2;
    if (close) {
        ++alike_;
    } else if (firstApart_.empty()) {
        char text[96];
        std::snprintf(text, sizeof text, "%d,%d %s: the game's %08x, ours %08x", x, y,
                      right ? "right side" : "far side", diffuse, ours);
        firstApart_ = text;
        if (corners && count > 0) {
            firstApart_ += "; its corners";
            for (int i = 0; i < std::min(count, 4); ++i) {
                std::snprintf(text, sizeof text, " %08x", corners[i]);
                firstApart_ += text;
            }
        }
    }
}

}  // namespace uagfx::own_ground
