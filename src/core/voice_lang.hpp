#pragma once
#include <string>

namespace uagfx::voicelang {

// 3.0.26-beta.17 (the chat's microphone, «auto»): Whisper's probabilities of the three languages -> the phrase's
// language. Ukrainian and Russian are near: a short Ukrainian phrase may come out likelier Russian (measured 13.12 on
// LibriVox's readings: uk 0.30 / ru 0.63, 0.11 / 0.76), a Russian one was 7 times likelier or more. So between the two
// the game's own language (`lean`: its interface's, "uk" or "ru"; "" or "en" none) stands unless the other one is
// kLean times likelier; English is taken as found
constexpr float kLean = 3.0f;
std::string pick(float uk, float ru, float en, const std::string& lean);
// The lean in the language's word: "auto" + ":uk" or ":ru" (the helper's --language and the game's «language» order);
// a chosen language ("uk", "ru", "en") takes none
std::string withLean(const std::string& code, const std::string& lean);
// Back: "auto:uk" -> "auto" and "uk"; an unknown lean -> none
void split(const std::string& word, std::string& language, std::string& lean);

}  // namespace uagfx::voicelang
