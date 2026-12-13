#include "core/voice_model.hpp"

namespace uagfx::voicemodel {
namespace {

// The commit that brought the models into release/voice (raw.githubusercontent.com serves a file of a commit as is)
#define UAGFX_VOICE_GITHUB "/kwebmn/ragnarok-graphics/25309b01b6b5e96644e4cb673c500f5cb75b4e23/release/voice/"
constexpr const char* kGitHub = "raw.githubusercontent.com";
constexpr const char* kHf = "huggingface.co";
constexpr uint64_t kWhisper = 190085487, kWhisperFirst = 95042744, kSilero = 885098;

}  // namespace

const std::vector<File>& files() {
    static const std::vector<File> f = {
        {"ggml-small-q5_1.bin", kWhisper, "ae85e4a935d7a567bd102fe55afc16bb595bdb618e11b2fc7591bc08120411bb",
         {{kGitHub, UAGFX_VOICE_GITHUB "ggml-small-q5_1.bin.1", 0, kWhisperFirst},
          {kGitHub, UAGFX_VOICE_GITHUB "ggml-small-q5_1.bin.2", kWhisperFirst, kWhisper - kWhisperFirst}},
         {{kHf, "/ggerganov/whisper.cpp/resolve/5359861c739e955e79d9a303bcbc70fb988958b1/ggml-small-q5_1.bin", 0,
           kWhisper}}},
        {"ggml-silero-v6.2.0.bin", kSilero, "2aa269b785eeb53a82983a20501ddf7c1d9c48e33ab63a41391ac6c9f7fb6987",
         {{kGitHub, UAGFX_VOICE_GITHUB "ggml-silero-v6.2.0.bin", 0, kSilero}},
         {{kHf, "/ggml-org/whisper-vad/resolve/9ffd54a1e1ee413ddf265af9913beaf518d1639b/ggml-silero-v6.2.0.bin", 0,
           kSilero}}},
    };
    return f;
}

uint64_t totalSize() {
    uint64_t t = 0;
    for (const File& f : files()) t += f.size;
    return t;
}

bool pieceFor(const std::vector<Piece>& list, uint64_t have, Piece& piece, uint64_t& from) {
    for (const Piece& p : list)
        if (have >= p.at && have < p.at + p.size) {
            piece = p;
            from = have - p.at;
            return true;
        }
    return false;
}

bool ready(const std::function<int64_t(const std::string& name)>& sizeOf) {
    for (const File& f : files())
        if (sizeOf(f.name) != int64_t(f.size)) return false;
    return true;
}

int percent(uint64_t done, uint64_t total) {
    if (total == 0) return 0;
    if (done >= total) return 100;
    const int p = int(done * 100 / total);
    return p > 99 ? 99 : p;
}

}  // namespace uagfx::voicemodel
