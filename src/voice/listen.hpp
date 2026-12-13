#pragma once
#include <cstdint>
#include <vector>

#include "core/voice_cut.hpp"
#include "voice/recognizer.hpp"

namespace uagfx::voice {

// 3.0.26-beta.16: the microphone's samples as they come (16 kHz, -1..1) -> the phrases' samples: Silero's probability
// for each whole window, core/voice_cut's phrases, the stream's last seconds kept for them
class Listener {
public:
    explicit Listener(Recognizer& r) : r_(r) {}
    // Samples in; the phrases that ended (their samples) out; `began` - a phrase began in them
    bool feed(const float* samples, size_t n, std::vector<std::vector<float>>& phrases, bool& began);
    // The stream stops (paused): the phrase so far, when long enough; Silero's memory forgotten
    void flush(std::vector<std::vector<float>>& phrases);
    // Phrases begun that came to nothing so far (core/voice_cut faded)
    int faded() const { return cut_.faded; }

private:
    void take(const voicecut::Phrase& p, std::vector<std::vector<float>>& phrases);
    Recognizer& r_;
    voicecut::Cutter cut_;
    std::vector<float> loose_;  // samples short of a whole window
    std::vector<float> kept_;   // the stream's samples from `base_` on
    uint64_t base_ = 0;
    std::vector<float> probabilities_;
};

}  // namespace uagfx::voice
