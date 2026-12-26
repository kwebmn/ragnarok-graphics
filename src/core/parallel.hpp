#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

// 3.0.27-beta.70 (F167): one piece of work shared out among several threads. Who has helpers gives a For - body(0) to
// body(count - 1) run by them and by the caller, in any order, back when all of them are done; an empty one is no
// helpers at all: the caller alone, in order. What a body throws is thrown on by the caller, the rest of them left
namespace uagfx::parallel {

using For = std::function<void(size_t count, const std::function<void(size_t)>& body)>;

inline void all(const For& run, size_t count, const std::function<void(size_t)>& body) {
    if (run && count > 1) return run(count, body);
    for (size_t k = 0; k < count; ++k) body(k);
}

// the same by runs of `each` one after another, the last of them shorter: body(from, to)
inline void inRuns(const For& run, size_t count, size_t each,
                   const std::function<void(size_t from, size_t to)>& body) {
    const size_t of = std::max<size_t>(each, 1);
    all(run, (count + of - 1) / of, [&](size_t k) { body(k * of, std::min((k + 1) * of, count)); });
}

// things made by any of them, taken by the caller alone in their order: `round` of them made at a time, no more kept -
// one without helpers
template <typename T>
void inOrder(const For& run, size_t count, size_t round, const std::function<T(size_t)>& make,
             const std::function<void(size_t, T&&)>& take) {
    const size_t of = run ? std::max<size_t>(round, 1) : 1;
    for (size_t from = 0; from < count; from += of) {
        std::vector<T> made(std::min(of, count - from));
        all(run, made.size(), [&](size_t k) { made[k] = make(from + k); });
        for (size_t k = 0; k < made.size(); ++k) take(from + k, std::move(made[k]));
    }
}

// what a piece of work is done on, lent to whoever is at one: another made only where all of them are lent out
template <typename T>
class Lent {
public:
    Lent() = default;
    ~Lent() {
        for (std::atomic<T*>& at : back_) delete at.load(std::memory_order_acquire);
    }
    Lent(const Lent&) = delete;
    Lent& operator=(const Lent&) = delete;
    std::unique_ptr<T> take() {
        for (std::atomic<T*>& at : back_)
            if (T* its = at.exchange(nullptr, std::memory_order_acq_rel)) return std::unique_ptr<T>(its);
        return std::make_unique<T>();
    }
    void giveBack(std::unique_ptr<T> its) {
        for (std::atomic<T*>& at : back_) {
            T* none = nullptr;
            if (at.compare_exchange_strong(none, its.get(), std::memory_order_acq_rel)) {
                its.release();
                return;
            }
        }
    }

private:
    std::array<std::atomic<T*>, 8> back_{};
};

// how many helpers a thread that works in the background may have on a processor of so many threads: half of them with
// itself, none of four's but one, kMostHelpers at the most (what reads memory all the time gains nothing from more)
constexpr int kMostHelpers = 5;
constexpr int helpersOf(int threads) { return std::clamp(threads / 2 - 1, 0, kMostHelpers); }

}  // namespace uagfx::parallel
