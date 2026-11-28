#pragma once
// 3.0.24-beta.58: the host tests' ParallelFor for core/real_horizon_* (Windows gives its own pool) - `threads` of
// std::thread taking the jobs in turn
#include <atomic>
#include <thread>
#include <vector>

#include "core/real_horizon_raster.hpp"

inline uagfx::realhz::ParallelFor hostPool(int threads) {
    return [threads](size_t count, const std::function<void(size_t)>& body) {
        std::atomic<size_t> next{0};
        std::vector<std::thread> pool;
        for (int t = 0; t < threads; ++t)
            pool.emplace_back([&] {
                for (size_t i = next++; i < count; i = next++) body(i);
            });
        for (std::thread& t : pool) t.join();
    };
}
