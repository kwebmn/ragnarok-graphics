#include "core/exp_count.hpp"

namespace uagfx::expcount {
namespace {

constexpr uint16_t kBaseExp = 1, kJobExp = 2;        // 0x00b1's types
constexpr uint16_t kBaseLevel = 11, kJobLevel = 55;  // 0x00b0's
constexpr uint64_t kLevelMs = 1000;  // the server tells a new level and the experience over it in one go (uAthena pc.c)

}  // namespace

void Counter::packet(packets::Event& e, const charstatus::Status& own, uint64_t ms) {
    if (const auto* s = std::get_if<packets::Status>(&e)) {
        if (s->type != kBaseLevel && s->type != kJobLevel) return;
        const bool job = s->type == kJobLevel;
        level_[job] = Level{int(s->value) - (job ? own.jobLevel : own.baseLevel), job ? own.jobNext : own.baseNext, ms};
    } else if (auto* x = std::get_if<packets::StatusLong>(&e)) {
        if ((x->type != kBaseExp && x->type != kJobExp) || own.baseLevel <= 0) return;
        const bool job = x->type == kJobExp;
        long long more = (long long)x->value - (long long)uint32_t(job ? own.jobExp : own.baseExp);
        Level& l = level_[job];
        if (l.up && ms - l.ms < kLevelMs) more = l.up == 1 && l.need > 0 ? more + l.need : 0;
        l = Level{};
        x->gained = more > 0 ? uint32_t(more) : 0;
    }
}

}  // namespace uagfx::expcount
