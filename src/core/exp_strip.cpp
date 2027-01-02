#include "core/exp_strip.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::expstrip {
namespace {

int whole(float px, int least) { return std::max(least, int(std::lround(px))); }

}  // namespace

float scaleOf(ExpBarsLook look, float part, float points, int percent) {
    const float more = look == ExpBarsLook::Thin ? 1.0f : std::clamp(points / 900.0f, 1.0f, 1.6f);
    return std::max(0.5f, part) * more * float(std::clamp(percent, kLeastSize, kMostSize)) / 100.0f;
}

Strip stripOf(ExpBarsLook look, const charblock::Data& d, int targetWidth, float scale) {
    Strip s;
    s.scale = scale;
    s.words = look != ExpBarsLook::Thin;
    const auto bar = [&](bool job) {
        Bar b;
        b.job = job;
        b.last = (job ? d.jobNext : d.baseNext) == 0;
        b.fill = b.last ? 1.0f : std::clamp(job ? d.jobExp : d.baseExp, 0.0f, 1.0f);
        b.w = float(targetWidth);
        return b;
    };
    if (!s.words) {  // as it was: 2.5 of the concept's pixels each, 1 between them and round them
        s.height = whole(8 * scale, 5);
        for (const bool job : {false, true}) {
            Bar b = bar(job);
            b.h = (float(s.height) - 3 * scale) / 2;
            b.y = scale + (job ? scale + b.h : 0);
            s.bars.push_back(b);
        }
        return s;
    }
    for (const bool job : {false, true})
        if ((job ? d.jobNext : d.baseNext) != 0 && (job ? d.jobExp : d.baseExp) >= 0) s.bars.push_back(bar(job));
    const int edge = whole(1.5f * scale, 1), high = whole(17 * scale, 9), between = whole(2 * scale, 2);
    const bool across = look == ExpBarsLook::Row && s.bars.size() == 2;
    for (size_t i = 0; i < s.bars.size(); ++i) {
        Bar& b = s.bars[i];
        b.h = float(high);
        b.y = float(edge + (across ? 0 : int(i) * (high + edge)));
        if (!across) continue;
        const int half = (targetWidth - between) / 2;
        b.x = i ? float(half + between) : 0.0f;
        b.w = i ? float(targetWidth - half - between) : float(half);
    }
    const int rows = across ? 1 : int(s.bars.size());
    s.height = rows * (high + edge) + edge;
    return s;
}

Spot endOf(const Strip& s, bool job, int targetWidth, int targetHeight) {
    const Bar* at = nullptr;
    for (const Bar& b : s.bars)
        if (!at || b.job == job) at = &b;
    if (!at) return Spot{float(targetWidth) / 2, float(targetHeight)};
    const float edge = std::min(26 * s.scale, float(targetWidth) / 2);
    return Spot{std::clamp(at->x + at->fill * at->w, edge, float(targetWidth) - edge),
                float(targetHeight - s.height) + at->y + at->h / 2};
}

int pointed(const Strip& s, float x, float y, int targetHeight, bool covered) {
    const float top = float(targetHeight - s.height), over = s.words ? 2 * s.scale : 14 * s.scale - float(s.height);
    if (covered || s.bars.empty() || y < top - over) return -1;
    for (size_t i = s.bars.size(); i-- > 0;)  // the last one whose top left is before the pointer
        if (x >= s.bars[i].x && y >= top + s.bars[i].y - s.scale) return int(i);
    return 0;
}

Words wordsIn(float room, const charblock::ExpWords& e, float scale, const Measure& width) {
    const float pad = 10 * scale, gap = 14 * scale, end = room - pad;
    const auto wide = [&](const std::string& t, float px) { return t.empty() ? 0.0f : width(t, px * scale, true); };
    Words w;
    w.level = {e.name + " " + e.level, pad};
    w.pct = {e.pct, pad + wide(w.level.text, kWord) + 8 * scale};
    float taken = w.pct.x + wide(e.pct, kBig);
    if (const float gain = wide(e.gain, kWord); gain > 0 && taken + gap + gain <= end) {
        w.gain = {e.gain, taken + gap};
        taken += gap + gain;
    }
    float free = end;  // where the right end's words begin
    for (const std::string& left : {e.time.empty() ? std::string() : e.toLevel + " \xC2\xB7 " + e.time, e.toLevel}) {
        const float need = wide(left, kWord);
        if (need <= 0 || taken + gap + need > end) continue;
        free = end - need;
        w.left = {left, free};
        break;
    }
    const float numbers = wide(e.numbers, kWord), at = (room - numbers) / 2;
    if (numbers > 0 && at >= taken + gap && at + numbers + gap <= free) w.numbers = {e.numbers, at};
    return w;
}

}  // namespace uagfx::expstrip
