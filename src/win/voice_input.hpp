#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/voice_line.hpp"

namespace uagfx::win::voice {

// 3.0.26-beta.14 (the owner 13.12: the chat's microphone, «вариант Б»): Windows' own speech recogniser
// (Windows.Media.SpeechRecognition - Windows 10 and later; the dictation is online: Windows' «Online speech
// recognition» on) on a thread of its own, one phrase after another until stopped; nothing but its words comes out.
// Asked and read on the game's thread; a new start stops the one before (its thread ends by itself a moment later)
void start(const std::string& language);  // "" Windows' own speech language; else a tag («ru-RU»)
void stop();
// The MCP's check: the recogniser made and its dictation asked for, as start does, then stopped - nothing listened to
// (the log's «voice:» lines say what Windows answered)
void probe(const std::string& language);
voiceline::State state();
voiceline::Problem problem();
uint32_t problemCode();      // the code behind a problem (an HRESULT, or a recognition's status)
std::string languageName();  // the language it listens in, as that language names itself («русский»); "" not yet
std::string languageAsked();  // what the last start asked for, by its tag, or the one Windows has when none was asked
std::vector<std::string> takePhrases();  // heard since the last call, the oldest first (UTF-8)

}  // namespace uagfx::win::voice
