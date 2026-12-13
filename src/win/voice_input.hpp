#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/voice_line.hpp"

namespace uagfx::win::voice {

// 3.0.26-beta.16 (the owner 13.12: «А, но только если мы активируем эту опцию в настройках и там предлагаем скачать
// модель»): the chat's microphone with Whisper - uaro-voice.exe (src/voice), a 64-bit process of its own that reads
// the microphone and writes the phrases' words back (core/voice_pipe); 3.0.26-beta.14/.15's Windows recogniser gone
// (no Russian on the owner's PC). The process is in a job that ends it with the game. All on the game's thread.
void start(const std::string& language);  // "auto", "uk", "ru", "en"; the paused process goes on at once
void stop();  // paused - the microphone closed, the models kept a minute for the next start
void tick();  // each frame: its lines read; a minute paused - it ends (the models' memory back)
voiceline::State state();
voiceline::Problem problem();
uint32_t problemCode();
std::string problemDetail();
std::string heardLanguage();  // the last phrase's («uk»); "" none yet
std::vector<std::string> takePhrases();  // heard since the last call (UTF-8)
bool takeSpeech();   // a phrase began since the last call (the waiting phrase waits on)
bool takeDropped();  // a phrase came to nothing since the last call - faded or no words (the waiting one's 2 s anew)
bool silent();       // only digital silence from the microphone (until a phrase begins)

// A 64-bit Windows and the processor Whisper's build needs (AVX2, FMA, F16C, BMI2; the system keeps AVX's state) -
// asked once
bool cpuOk();
// The models (core/voice_model) whole in uaro-graphics\voice
bool modelsReady();
struct Download {
    bool running = false;
    uint64_t done = 0, total = 0;
    std::string error;  // the last one's, "" none
};
Download download();
void startDownload(bool anew = false);  // anew: the files there deleted first (they did not load)
void cancelDownload();  // what came stays: the next one goes on from it

// The MCP's check: a WAV file's phrases through Whisper, no microphone - their words and times in the log («voice:
// check»); `wav` "" (3.0.26-beta.17): uaro-voice.exe's own clip; "" started, else why not
std::string check(const std::string& wav, const std::string& language);

}  // namespace uagfx::win::voice
