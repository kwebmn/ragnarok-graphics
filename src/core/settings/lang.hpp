#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace uagfx::settings {

// The settings app speaks English, Ukrainian and Russian (stage 2 spec §6); the report and the log stay English.
enum class Lang : uint8_t { En, Uk, Ru };
constexpr int kLangCount = 3;

std::optional<Lang> parseLang(const std::string& token);  // "en", "uk", "ru", any case
const char* langToken(Lang l);                            // [utility] language
const char* langName(Lang l);                             // in its own language
// The language of Windows' menus (GetUserDefaultUILanguage): Ukrainian or Russian, else English.
// 0.48: the language the settings app starts in - the one chosen in it, else English (until 0.47 the language of
// Windows).
Lang startLang(std::optional<Lang> chosen);
// 2.10: the language of the update's, the setup's and the removal's windows - the app's choice, else Windows' (its
// primary language id: 0x22 Ukrainian, 0x19 Russian), else English: most players never opened the settings app.
Lang windowLang(std::optional<Lang> chosen, unsigned primaryLanguage);

// 3.0.29-beta.60 (the code audit's task 17): a text by its number - their list is core/settings/strings.hpp, for the
// sources that name one: a new text there rebuilt 672 of the 1844, most of them for the language alone.
enum class Text : uint16_t;

const char* tr(Lang l, Text t);  // UTF-8
// 3.0.11-beta.58 (the autopilot): a set of the effects' ladder by its level - 0 «Без ефектів», 1 «Низькі», 2
// «Середні», 3 «Високі» (out of it: the nearest)
Text effectsSetText(int level);
// "{1}", "{2}", ... replaced by the arguments.
std::string fmt(const std::string& pattern, const std::vector<std::string>& args);

}  // namespace uagfx::settings
