#include "core/voice_lang.hpp"

namespace uagfx::voicelang {

std::string pick(float uk, float ru, float en, const std::string& lean) {
    const std::string best = uk >= ru && uk >= en ? "uk" : ru >= en ? "ru" : "en";
    if (best == "en" || (lean != "uk" && lean != "ru") || best == lean) return best;
    const float own = lean == "uk" ? uk : ru, other = lean == "uk" ? ru : uk;
    return own * kLean >= other ? lean : best;
}

std::string withLean(const std::string& code, const std::string& lean) {
    if (code != "auto" || (lean != "uk" && lean != "ru")) return code;
    return code + ":" + lean;
}

void split(const std::string& word, std::string& language, std::string& lean) {
    const size_t colon = word.find(':');
    language = word.substr(0, colon);
    lean = colon == std::string::npos ? "" : word.substr(colon + 1);
    if (lean != "uk" && lean != "ru") lean.clear();
}

}  // namespace uagfx::voicelang
