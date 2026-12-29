#include "core/recheck.hpp"

namespace uagfx::recheck {
namespace {

constexpr long long kMinute = 60 * 1000;

}  // namespace

bool updateDue(Why why, long long since, bool failed, bool game) {
    if (game) return false;
    if (why == Why::Timer) return since >= (failed ? 5 : 60) * kMinute;
    return since >= (failed ? 1 : 10) * kMinute;
}

bool siteDue(Why why, long long since, bool minimised) {
    return !minimised && since >= (why == Why::Timer ? 5 : 1) * kMinute;
}

}  // namespace uagfx::recheck
