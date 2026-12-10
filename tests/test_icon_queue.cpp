// 3.0.25-beta.28 (R-WVP27C «дуже довго почалось прогружати склад»; the tester's log 10.12: «client tables: 123 icons
// read over 12.0 s ... (put off to the next frames 1542 times) - 289.5 ms of reading»): an icon put off by the read
// budget waited for its window to ask again - the windows read their lists every 200-500 ms, so 1-2 icons came a read;
// now the ones put off wait in a queue and are read ahead a few a frame within the same budget
#include <string>
#include <vector>

#include "core/icon_queue.hpp"
#include "core/read_budget.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(icon_queue_reads_ahead_within_the_budget) {
    iconqueue::Queue q;
    for (int i = 0; i < 100; ++i) q.put("icon" + std::to_string(i));
    q.put("icon0");  // once
    CHECK_EQ(q.size(), size_t(100));
    CHECK(q.has("icon7") && !q.has("icon100"));
    readbudget::Budget budget(4.0, 16.0);
    double now = 0;
    int frames = 0;
    std::vector<std::string> order;
    while (q.size() > 0 && frames < 2000) {
        q.pump([&] { return budget.allowed(now); },
               [&](const std::string& file) {
                   order.push_back(file);
                   now += 2.0;  // a read of 2 ms
                   budget.spend(2.0);
               });
        now = ++frames * 16.7;  // the next frame
    }
    CHECK(frames <= 55);  // two a frame - 50 frames, under a second (was 1-2 at each of the window's reads)
    CHECK_EQ(order.size(), size_t(100));
    CHECK(!order.empty() && order.front() == "icon0" && order.back() == "icon99");  // as they were asked
    CHECK(!q.has("icon0"));
    q.put("icon0");  // read again later (another look of the icons): queued anew
    CHECK_EQ(q.size(), size_t(1));
}

TEST(icon_queue_waits_while_the_budget_is_spent) {
    iconqueue::Queue q;
    q.put("a");
    q.put("b");
    int calls = 0;
    const int read = q.pump([] { return false; }, [&](const std::string&) { ++calls; });  // the budget spent
    CHECK_EQ(read, 0);
    CHECK_EQ(calls, 0);
    CHECK_EQ(q.size(), size_t(2));
    CHECK_EQ(q.pump([] { return true; }, [&](const std::string&) { ++calls; }), 2);
    CHECK_EQ(calls, 2);
    CHECK_EQ(q.size(), size_t(0));
}
