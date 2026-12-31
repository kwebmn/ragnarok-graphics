#include "win/part_marks.hpp"

#include "win/qpc.hpp"

namespace uagfx::win {

partclock::Clock& partTimes() {
    static partclock::Clock times;
    return times;
}

void partsBegin() { partTimes().begin(qpc::nowMs()); }
void partMark(std::string_view name) { partTimes().mark(name, qpc::nowMs()); }

}  // namespace uagfx::win
