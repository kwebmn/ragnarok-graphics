#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// 3.0.29-beta.46: a grid's places taken one after another, row by row and back again, each to the mean of those beside
// it as they are by then (Gauss-Seidel sweeps) - the land past a map settles so, a hundred times over. A place waits
// for the one before it and the one over it alone, so those of a slant line (x + y the same) for none of each other:
// taken slant line by slant line the numbers are the very same, and the processor has several of them on at once
namespace uagfx::slant {

enum Near : uint32_t { kWest = 1, kEast = 2, kNorth = 4, kSouth = 8, kAllFour = 15 };

class Sweeps {
public:
    Sweeps(int width, int height) : row_(width), many_(size_t(width > 0 && height > 0 ? width + height - 1 : 0)) {}
    void reserve(size_t places) { taken_.reserve(places); }
    // this place is taken (each once), the others stay as they are: those beside it that count, what is kept of its
    // difference from them. None near: it stays too
    void take(int x, int y, uint32_t near, float kept = 0.0f) {
        if (!near) return;
        const uint32_t beside = (near & 1) + (near >> 1 & 1) + (near >> 2 & 1) + (near >> 3 & 1);
        const uint32_t line = uint32_t(x) + uint32_t(y);
        ++many_[line];
        taken_.push_back({uint32_t(y) * uint32_t(row_) + uint32_t(x), near, float(beside), kept, line});
    }
    // v: a value a place, row by row
    void toMeans(std::vector<float>& v, int toAndFro) {
        sweep(toAndFro, [&](const Place& p) { v[p.at] = meanAt(v.data(), p); });
    }
    // each `over` times its way to that mean: past it, there in far fewer sweeps (successive over-relaxation)
    void pastMeans(std::vector<float>& v, int toAndFro, float over) {
        sweep(toAndFro, [&](const Place& p) { v[p.at] += over * (meanAt(v.data(), p) - v[p.at]); });
    }

private:
    struct Place {
        uint32_t at, near;
        float beside, kept;
        uint32_t line;
    };
    float meanAt(const float* v, const Place& p) const {
        const float* const o = v + p.at;
        if (p.near == kAllFour) return (p.kept + o[-1] + o[1] + o[-row_] + o[row_]) / 4.0f;
        float sum = p.kept;
        if (p.near & kWest) sum += o[-1];
        if (p.near & kEast) sum += o[1];
        if (p.near & kNorth) sum += o[-row_];
        if (p.near & kSouth) sum += o[row_];
        return sum / p.beside;
    }
    template <class Step>
    void sweep(int toAndFro, const Step& step) {
        inLines();
        for (int k = 0; k < toAndFro; ++k) {
            for (const Place& p : taken_) step(p);
            for (size_t at = taken_.size(); at-- > 0;) step(taken_[at]);
        }
    }
    void inLines() {
        std::vector<uint32_t> next(many_.size(), 0);
        for (size_t line = 1; line < many_.size(); ++line) next[line] = next[line - 1] + many_[line - 1];
        std::vector<Place> of(taken_.size());
        for (const Place& p : taken_) of[next[p.line]++] = p;
        taken_.swap(of);
    }
    ptrdiff_t row_ = 0;
    std::vector<uint32_t> many_;  // a line's places
    std::vector<Place> taken_;
};

}  // namespace uagfx::slant
