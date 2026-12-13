#pragma once
#include <string>

namespace uagfx::voicetext {

// 3.0.26-beta.16 (the owner 13.12: «А» - Whisper on the player's PC): a phrase's words as Whisper wrote them -> the
// words for the chat: sounds in brackets or between stars gone («[музыка]», «(смех)», «*cough*», «♪»), spaces single;
// "" for one of Whisper's made-up lines on silence or music (its training's subtitle credits: «Продолжение следует»,
// «Субтитры сделал DimaTorzok», «Дякую за перегляд», «Thanks for watching») or one word said over and over
std::string clean(const std::string& utf8);

}  // namespace uagfx::voicetext
