// 3.0.27-beta.70 (F167): one piece of work shared out among several threads (core/parallel.hpp)
#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <set>
#include <vector>

#include "core/parallel.hpp"
#include "several_threads.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(parallel_each_piece_once) {
    std::vector<size_t> order;
    parallel::all(nullptr, 5, [&](size_t k) { order.push_back(k); });
    CHECK(order == (std::vector<size_t>{0, 1, 2, 3, 4}));  // no helpers: the caller, one after another
    for (const parallel::For& run : {backwards(), parallel::For(hostPool(4))}) {
        std::vector<std::atomic<int>> done(1000);
        parallel::all(run, done.size(), [&](size_t k) { ++done[k]; });
        CHECK(std::all_of(done.begin(), done.end(), [](const std::atomic<int>& n) { return n == 1; }));
    }
    int rounds = 0, done = 0;  // for one piece alone, or none, nobody else is called
    parallel::all(backwards(&rounds), 1, [&](size_t k) { done += k == 0 ? 1 : 100; });
    parallel::all(backwards(&rounds), 0, [&](size_t) { done += 100; });
    CHECK(rounds == 0 && done == 1);
}

TEST(parallel_in_runs_of_so_many) {
    for (const size_t each : {size_t(1), size_t(3), size_t(10), size_t(11), size_t(0)}) {  // (none: one)
        std::vector<int> done(10, 0);
        size_t runs = 0, longest = 0;
        parallel::inRuns(backwards(), done.size(), each, [&](size_t from, size_t to) {
            for (size_t k = from; k < to; ++k) ++done[k];
            ++runs, longest = std::max(longest, to - from);
        });
        CHECK(done == std::vector<int>(10, 1));
        const size_t of = std::max<size_t>(each, 1);
        CHECK(longest == std::min(of, done.size()) && runs == (10 + of - 1) / of);
    }
    parallel::inRuns(backwards(), 0, 4, [](size_t, size_t) { CHECK(false); });
}

// made by any of them, taken by the caller in their order - never more there than a round, one without helpers
TEST(parallel_made_by_any_taken_in_their_order) {
    for (const bool helpers : {false, true}) {
        std::vector<size_t> taken;
        std::atomic<int> there{0};
        int most = 0;
        parallel::inOrder<std::unique_ptr<size_t>>(
            helpers ? parallel::For(hostPool(3)) : parallel::For{}, 23, 5,
            [&](size_t k) {
                ++there;
                return std::make_unique<size_t>(k * k);
            },
            [&](size_t k, std::unique_ptr<size_t>&& its) {
                most = std::max(most, int(there));
                CHECK(its && *its == k * k);
                taken.push_back(k);
                --there;
            });
        CHECK(taken.size() == 23 && std::is_sorted(taken.begin(), taken.end()));
        CHECK_EQ(most, helpers ? 5 : 1);
    }
}

TEST(parallel_a_thing_lent_to_one_at_a_time) {
    static int made, gone;
    made = gone = 0;
    struct Desk {
        Desk() { ++made; }
        ~Desk() { ++gone; }
    };
    {
        parallel::Lent<Desk> desks;
        std::unique_ptr<Desk> a = desks.take(), b = desks.take();
        CHECK(a && b && a != b && made == 2);
        Desk* const first = a.get();
        desks.giveBack(std::move(a));
        CHECK(gone == 0);
        const std::unique_ptr<Desk> again = desks.take();
        CHECK(again.get() == first && made == 2);  // that one, no third
        desks.giveBack(std::move(b));
        std::vector<std::unique_ptr<Desk>> many;  // more of them than are kept: the rest let go
        for (int k = 0; k < 20; ++k) many.push_back(desks.take());
        for (std::unique_ptr<Desk>& one : many) desks.giveBack(std::move(one));
        CHECK(gone > 0 && gone < made - 1);
    }
    CHECK_EQ(gone, made);
}

// half of the processor's threads with the one that has them; two threads have none to spare
TEST(parallel_helpers_by_the_processors_threads) {
    for (const int threads : {0, 1, 2, 3}) CHECK_EQ(parallel::helpersOf(threads), 0);
    CHECK_EQ(parallel::helpersOf(4), 1);
    CHECK_EQ(parallel::helpersOf(8), 3);
    CHECK_EQ(parallel::helpersOf(12), 5);
    for (const int threads : {16, 32, 128}) CHECK_EQ(parallel::helpersOf(threads), parallel::kMostHelpers);
}
