#include "voice/listen.hpp"

#include <algorithm>

namespace uagfx::voice {

void Listener::take(const voicecut::Phrase& p, std::vector<std::vector<float>>& phrases) {
    const uint64_t end = base_ + kept_.size();
    const uint64_t from = std::max(p.from, base_), to = std::min(p.to, end);
    if (to > from) phrases.emplace_back(kept_.begin() + long(from - base_), kept_.begin() + long(to - base_));
}

bool Listener::feed(const float* samples, size_t n, std::vector<std::vector<float>>& phrases, bool& began) {
    began = false;
    loose_.insert(loose_.end(), samples, samples + n);
    const size_t whole = loose_.size() - loose_.size() % voicecut::kWindow;
    if (whole == 0) return true;
    if (!r_.speech(loose_.data(), whole, probabilities_)) return false;
    kept_.insert(kept_.end(), loose_.begin(), loose_.begin() + long(whole));
    loose_.erase(loose_.begin(), loose_.begin() + long(whole));
    for (const float p : probabilities_) {
        const bool was = cut_.speaking;
        voicecut::Phrase ph;
        if (cut_.push(p, ph)) take(ph, phrases);
        if (!was && cut_.speaking) began = true;
    }
    // the samples a phrase may still want: from the phrase under way's start, else the margin before a next one
    const uint64_t windows = cut_.speaking ? cut_.start : cut_.windows > 16 ? cut_.windows - 16 : 0;
    const uint64_t keepFrom = windows * voicecut::kWindow;
    if (keepFrom > base_ + voicecut::kRate) {  // dropped a second at a time
        const uint64_t drop = std::min<uint64_t>(keepFrom - base_, kept_.size());
        kept_.erase(kept_.begin(), kept_.begin() + long(drop));
        base_ += drop;
    }
    return true;
}

void Listener::flush(std::vector<std::vector<float>>& phrases) {
    voicecut::Phrase ph;
    if (cut_.flush(ph)) take(ph, phrases);
    r_.resetSpeech();
    // the next stream goes on counting from here: nothing kept joins a phrase across the pause
    base_ += kept_.size() + loose_.size();
    kept_.clear();
    loose_.clear();
    cut_.windows = base_ / voicecut::kWindow;
    cut_.lastEnd = cut_.windows;
    base_ = cut_.windows * voicecut::kWindow;
}

}  // namespace uagfx::voice
