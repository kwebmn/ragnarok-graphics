// 3.0.26-beta.16: voice-bench FILE.wav [language] [threads] - uaro-voice's way through a WAV file (16 kHz mono 16-bit)
// on the host: Silero, the phrases, Whisper, the words kept or dropped, the time each took. Never shipped.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "core/voice_text.hpp"
#include "voice/listen.hpp"
#include "voice/recognizer.hpp"

using namespace uagfx;

static void err(const char* l) { std::fprintf(stderr, "whisper: %s", l); }

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "voice-bench MODEL VAD FILE.wav [language] [threads]\n");
        return 2;
    }
    const std::string language = argc > 4 ? argv[4] : "auto";
    const int threads = argc > 5 ? std::atoi(argv[5]) : 4;
    voice::quietLogs(err);
    FILE* f = std::fopen(argv[3], "rb");
    if (!f) return 3;
    std::vector<char> bytes;
    char buf[65536];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
    std::fclose(f);
    if (bytes.size() < 44) return 4;
    std::vector<float> pcm((bytes.size() - 44) / 2);
    for (size_t i = 0; i < pcm.size(); ++i) {
        short s;
        std::memcpy(&s, &bytes[44 + i * 2], 2);
        pcm[i] = float(s) / 32768.f;
    }
    voice::Recognizer r;
    std::string error;
    const auto t0 = std::chrono::steady_clock::now();
    if (!r.load(argv[1], argv[2], threads, error)) {
        std::fprintf(stderr, "load: %s\n", error.c_str());
        return 5;
    }
    const auto t1 = std::chrono::steady_clock::now();
    std::printf("loaded in %d ms\n", int(std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count()));
    voice::Listener l(r);
    long vadUs = 0;
    for (size_t at = 0; at < pcm.size(); at += 1600) {  // 100 ms a time, as the microphone gives them
        const size_t n = std::min<size_t>(1600, pcm.size() - at);
        std::vector<std::vector<float>> phrases;
        bool began = false;
        const auto a = std::chrono::steady_clock::now();
        l.feed(pcm.data() + at, n, phrases, began);
        vadUs += long(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - a)
                          .count());
        if (at + n >= pcm.size()) l.flush(phrases);
        for (const std::vector<float>& p : phrases) {
            voice::Heard h;
            if (!r.hear(p.data(), p.size(), language, h, error)) {
                std::printf("  FAILED %s\n", error.c_str());
                continue;
            }
            const std::string kept = voicetext::clean(h.text);
            std::printf("[%5.1f s] %4.1f s phrase, %s (uk %.2f ru %.2f en %.2f), %d ms, no speech %.2f: %s%s\n",
                        double(at) / 16000.0, double(p.size()) / 16000.0, h.language.c_str(), double(h.uk),
                        double(h.ru), double(h.en), h.ms, double(h.noSpeech), kept.empty() ? "(dropped) " : "",
                        h.text.c_str());
        }
    }
    std::printf("Silero: %.1f ms for %.1f s of sound\n", double(vadUs) / 1000.0, double(pcm.size()) / 16000.0);
}
