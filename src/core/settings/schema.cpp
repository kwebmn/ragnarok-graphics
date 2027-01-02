#include "core/settings/schema.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

#include "core/ai/groups.hpp"
#include "core/closed_windows.hpp"
#include "core/config.hpp"
#include "core/effect_groups.hpp"
#include "core/key_binds.hpp"
#include "core/settings/field_of.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_theme.hpp"

namespace uagfx::settings {

Text pageName(Page p) {
    switch (p) {
        case Page::Render: return Text::PageRender;
        case Page::Screen: return Text::PageScreen;
        case Page::Quality: return Text::PageQuality;
        case Page::Smoothing: return Text::PageSmoothing;
        case Page::Effects: return Text::PageEffects;
        case Page::Ai: return Text::PageAi;
        case Page::AiCache: return Text::PageAiCache;
        case Page::Pack: return Text::PagePack;
        case Page::Frames: return Text::PageFrames;
        case Page::Sound: return Text::PageSound;
        case Page::Pad: return Text::PagePad;
        case Page::Game: return Text::PageGame;
        case Page::Chat: return Text::PageChat;
        case Page::Diagnostics: return Text::PageDiagnostics;
        case Page::Debug: return Text::PageDebug;
        case Page::Launcher: return Text::ViewPlay;
        case Page::Interface: return Text::InterfaceHeading;  // 3.0.11-beta.3
        case Page::Service: break;
    }
    return Text::PageService;
}

// 3.0.18-beta.125: a window key's choices - none, or Ctrl and a letter the game leaves free (closedwin::kFreeLetters)
const std::vector<const char*> kKeyTokens = {"off", "b", "d", "g", "h", "i", "j", "k", "l", "n", "u", "y"};
const std::vector<Text> kKeyChoices = {Text::KeyOff,   Text::KeyCtrlB, Text::KeyCtrlD, Text::KeyCtrlG,
                                       Text::KeyCtrlH, Text::KeyCtrlI, Text::KeyCtrlJ, Text::KeyCtrlK,
                                       Text::KeyCtrlL, Text::KeyCtrlN, Text::KeyCtrlU, Text::KeyCtrlY};

namespace {

bool numberIn(const std::string& word, int least, int most, int& out) {
    char* end = nullptr;
    const long n = std::strtol(word.c_str(), &end, 10);
    if (end == word.c_str() || *end != '\0' || n < least || n > most) return false;
    out = int(n);
    return true;
}

// The values with rules of their own (Field::Take and Give), before the lists that name them.
// [keys]: a walk mode's key by its place on the keyboard (`which`: keybinds::Bind)
bool takeKey(Config& c, int which, const std::string& low, const std::string&) {
    const unsigned scan = keybinds::scanOf(low);
    if (scan) c.keys.scan[which] = scan;
    return scan != 0;
}
std::string giveKey(const Config& c, int which) { return keybinds::tokenOf(c.keys.scan[which]); }

// [debug] log: the log's level has one more below, the errors alone
bool takeLog(Config& c, int, const std::string& low, const std::string&) {
    if (low != "normal" && low != "verbose") return false;
    c.logLevel = low == "verbose" ? LogLevel::Debug : LogLevel::Info;
    return true;
}
std::string giveLog(const Config& c, int) { return c.logLevel == LogLevel::Debug ? "verbose" : "normal"; }

// [interface] colour_<role>: an own colour by its role; accent_colour: «#RRGGBB», black too; «auto»: none
bool takeColour(Config& c, int which, const std::string& low, const std::string&) {
    c.uiColours[size_t(which)] = themecolours::parse(low);
    return true;
}
std::string giveColour(const Config& c, int which) {
    const uint32_t colour = c.uiColours[size_t(which)];
    return colour ? themecolours::hexOf(colour) : "auto";
}
bool takeAccent(Config& c, int, const std::string& low, const std::string&) {
    c.uiAccentColour = uitheme::accentOf("own", low) || low == "#000000" ? low : std::string();
    return true;
}
std::string giveAccent(const Config& c, int) { return c.uiAccentColour.empty() ? "auto" : c.uiAccentColour; }

// [display] window_width, window_height: the game's own (0) or a real side
bool takeSide(Config& c, int which, const std::string& low, const std::string&) {
    int n = 0;
    if (!numberIn(low, 0, 16384, n) || (n > 0 && n < 320)) return false;
    (which ? c.windowHeight : c.windowWidth) = n;
    return true;
}
std::string giveSide(const Config& c, int which) { return std::to_string(which ? c.windowHeight : c.windowWidth); }

// [stats] id: this installation's, 8 to 32 hexadecimal digits; none yet
bool takeStatsId(Config& c, int, const std::string& low, const std::string&) {
    const bool digits = low.find_first_not_of("0123456789abcdef") == std::string::npos;
    if (!low.empty() && (!digits || low.size() < 8 || low.size() > 32)) return false;
    c.statsId = low;
    return true;
}
std::string giveStatsId(const Config& c, int) { return c.statsId; }

// Words of an old file for what has another word now
struct OldWord {
    const char* key;
    const char* was;
    const char* now;
};
constexpr OldWord kOldWords[] = {
    {"theme", "standard", "dark"},  // 3.0.24-beta.19: two themes of the four
    {"theme", "classic", "dark"},
    {"theme", "contrast", "dark"},
    {"msaa", "1", "0"},  // a factor of one: none
    {"anisotropy", "1", "0"},
};

// A word of a choice kept as a number: the number it begins with («2x» 2, «48000»), else its place in the list
int numberOf(const IniSetting& s, size_t at) {
    const char* word = s.tokens[at];
    return *word >= '0' && *word <= '9' ? std::atoi(word) : int(at);
}

// The place of a word among the setting's own; tokens.size(): not one of them
size_t placeOf(const IniSetting& s, const std::string& word) {
    size_t i = 0;
    while (i < s.tokens.size() && word != s.tokens[i]) ++i;
    return i;
}

}  // namespace

const std::vector<IniSetting>& iniSettings() {
    using C = Config;  // each row's field (settings/field.hpp)
    using E = EffectSettings;
    using A = AiSettings;
    using N = NotifySettings;
    using S = SoundSettings;
    // 3.0.24-beta.55 (item 12): a walk mode key's choice - core/key_binds' tokens, their names in kWalkKeyNames' order
    const std::vector<const char*> kWalkKeyTokens(std::begin(keybinds::kTokens), std::end(keybinds::kTokens));
    const std::vector<Text> kWalkKeyNames{Text::KeyGrave, Text::KeySpace, Text::KeyTab, Text::KeyQ, Text::KeyE,
                                          Text::KeyR,     Text::KeyF,     Text::KeyC,   Text::KeyG, Text::KeyT,
                                          Text::KeyZ,     Text::KeyX,     Text::KeyV,   Text::KeyB};
#define KEY_BIND(name, label, bind)                                                                                    \
    {"keys",        name,  Page::Interface, Control::Choice, 0, 0, 0, kWalkKeyTokens, \
     kWalkKeyNames, label, Text::KeysHint,  "",              {takeKey, giveKey, int(keybinds::Bind::bind)}}
    // 3.0.13-beta.3: the chat's colours (core/chat_panel chatColour)
    const std::vector<const char*> kChatColours{"default", "blue", "green", "yellow",
                                                "orange",  "pink", "violet", "white"};
    const std::vector<Text> kChatColourNames{Text::ChatColourDefault, Text::ChatColourBlue,   Text::ChatColourGreen,
                                             Text::ChatColourYellow,  Text::ChatColourOrange, Text::ChatColourPink,
                                             Text::ChatColourViolet,  Text::ChatColourWhite};
    static const std::vector<IniSetting> list{
        {"renderer", "api", Page::Render, Control::Choice, 0, 0, 0, {"d3d12", "d3d11", "auto", "system"},
         {Text::RenderApiD3d12, Text::RenderApiD3d11, Text::RenderApiAuto, Text::RenderApiSystem}, Text::RenderApi,
         Text::RenderApiHint, "", &C::api, kNextStart},
        // 0.50.2: a card's name as the Renderer page lists them, or auto (a list of its own there, not a text field)
        {"renderer", "gpu", Page::Render, Control::Line, 0, 0, 0, {}, {}, Text::RenderGpu, Text::RenderGpuHint, "",
         &C::gpu, kNextStart},
        // 0.51: the Diagnostics page's own check box
        {"report", "auto", Page::Diagnostics, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ReportAuto,
         Text::ReportAutoHint, "", &C::reportAuto, kNextStart},
        // 3.0.20-beta.60: a lost connection's trail to the developers by itself (core/net_trail.hpp)
        {"report", "disconnects", Page::Diagnostics, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ReportDisconnects,
         Text::ReportDisconnectsHint, "", &C::reportDisconnects},
        {"stats", "send", Page::Diagnostics, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::StatsSend,
         Text::StatsSendHint, "", &C::statsSend},  // 2.2.1
        // 2.9: uaRO Pad inside the driver, on by default; the Main page shows it too
        {"pad", "enabled", Page::Pad, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::PadEnabled, Text::PadEnabledHint,
         "", &C::padEnabled, kNextStart},
        // 2.11: a direct start of uaRO.exe opens the launcher «Гра» unless this is ticked
        {"launcher", "direct_start", Page::Launcher, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::LauncherDirect,
         Text::LauncherDirectHint, "", &C::directStart, kNextStart},
        // 3.0.1-beta.5: our own libraries in place of the game's old ones (core/client_libs.hpp), «Сервіс»
        // 3.0.22-beta.44 (the owner 21.11: «да» - R-6W84UK 2767 MB free with it, 266 without): uaRO.exe large
        // address aware
        {"client", "exe_4gb", Page::Service, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ClientExe4gb,
         Text::ClientExe4gbHint, "", &C::clientExe4gb, kNextStart},
        {"client", "cps", Page::Service, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ClientCps, Text::ClientCpsHint,
         "", &C::clientCps, kNextStart},
        {"client", "bink", Page::Service, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ClientBink,
         Text::ClientBinkHint, "", &C::clientBink, kNextStart},
        {"client", "ijl", Page::Service, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ClientIjl, Text::ClientIjlHint,
         "", &C::clientIjl, kNextStart},  // 3.0.1-beta.6
        {"client", "mss", Page::Service, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ClientMss, Text::ClientMssHint,
         "", &C::clientMss, kNextStart},  // 3.0.1-beta.7
        {"client", "roext", Page::Service, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ClientRoext,
         Text::ClientRoextHint, "",
         &C::clientRoext, kNextStart},  // 3.0.1-beta.8: ROExt's work in the driver; its own rows on «Гра й чат»
        {"client", "updates", Page::Service, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ClientUpdates,
         Text::ClientUpdatesHint, "",
         &C::clientUpdates, kNextStart},  // 3.0.2-beta.5: the client's graphics updates (updates\)
        {"display", "window_lock", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::RoextLock,
         Text::RoextLockHint, "", &gamewindow::Settings::lock, kNextStart},
        {"display", "window_on_top", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::RoextOnTop,
         Text::RoextOnTopHint, "", &gamewindow::Settings::onTop, kNextStart},
        {"roext", "mouse_buttons", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::RoextMouse,
         Text::RoextMouseHint, "", &roext::Settings::mouseButtons, kNextStart},
        {"roext", "alt_f4", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::RoextAltF4, Text::RoextAltF4Hint,
         "", &roext::Settings::altF4, kNextStart},
        {"roext", "minimize_key", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::RoextMinimize,
         Text::RoextMinimizeHint, "", &roext::Settings::minimizeKey, kNextStart},
        {"roext", "free_cpu", Page::Game, Control::Slider, 0, 1000, 1, {}, {}, Text::RoextFreeCpu,
         Text::RoextFreeCpuHint, "ms", &roext::Settings::freeCpu, kNextStart},
        {"roext", "code_page", Page::Game, Control::Number, -1, 65535, 1, {}, {}, Text::RoextCodePage,
         Text::RoextCodePageHint, "", &roext::Settings::codePage, kNextStart},
        {"display", "window_x", Page::Game, Control::Number, -100000, 100000, 1, {}, {}, Text::RoextWindowX,
         Text::RoextWindowPlaceHint, "", &gamewindow::Settings::x, kNextStart},
        {"display", "window_y", Page::Game, Control::Number, -100000, 100000, 1, {}, {}, Text::RoextWindowY,
         Text::RoextWindowPlaceHint, "", &gamewindow::Settings::y, kNextStart},
        // 3.0.3-beta.2: several game windows at once
        {"windows", "title_name", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::WindowsTitleName,
         Text::WindowsTitleNameHint, "", &C::windowTitleName},
        {"windows", "remember_place", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::WindowsRememberPlace,
         Text::WindowsRememberPlaceHint, "", &C::windowRememberPlace},
        {"windows", "start_count", Page::Game, Control::Slider, 1, 8, 1, {}, {}, Text::WindowsStartCount,
         Text::WindowsStartCountHint, "", &C::windowStartCount},  // 3.0.4-beta.4: a set of game windows by «Грати»
        {"windows", "switch_keys", Page::Game, Control::Choice, 0, 0, 0, {"all", "back", "off"},
         {Text::WindowsKeysAll, Text::WindowsKeysBack, Text::WindowsKeysOff}, Text::WindowsKeys,
         Text::WindowsKeysHint, "", &C::windowKeys},  // 3.0.3-beta.6: the keys that switch the game windows
        // 3.0.11-beta.1: the new interface's minimap prototype (stage 1) - off unless asked for
        {"interface", "minimap", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceMinimap,
         Text::InterfaceMinimapHint, "", &C::newMinimap, kNotInClassic},
        // 3.0.11-beta.6: its hints from the game's reference - each its own switch
        {"interface", "minimap_npcs", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceMinimapNpcs, Text::InterfaceMinimapNpcsHint, "", &C::minimapNpcs},
        {"interface", "minimap_warps", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceMinimapWarps, Text::InterfaceMinimapWarpsHint, "", &C::minimapWarps},
        // 3.0.11-beta.123: the server's position fixes of 1-3 cells glided to
        {"interface", "smooth_fixes", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceSmoothFixes, Text::InterfaceSmoothFixesHint, "", &C::smoothFixes, kNotInClassic},
        // 3.0.11-beta.130: the own walk at the click (an experiment, off)
        {"interface", "predict_walk", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfacePredictWalk, Text::InterfacePredictWalkHint, "", &C::predictWalk, kNotInClassic},
        // 3.0.11-beta.122: the round trip to the map server on the minimap's bar
        {"interface", "net_badge", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceNetBadge,
         Text::InterfaceNetBadgeHint, "", &C::netBadge},
        // 3.0.11-beta.120: the maps' picture - the game's own or drawn from the walkable cells
        {"interface", "minimap_style", Page::Interface, Control::Choice, 0, 0, 0, {"picture", "scheme"},
         {Text::MinimapStylePicture, Text::MinimapStyleScheme}, Text::InterfaceMinimapStyle,
         Text::InterfaceMinimapStyleHint, "", &C::minimapStyle},
        // 3.0.11-beta.119: the Kafras and the party, layers of their own (switched on the maps too)
        {"interface", "minimap_kafra", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceMinimapKafra, Text::InterfaceMinimapKafraHint, "", &C::minimapKafra},
        {"interface", "minimap_party", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceMinimapParty, Text::InterfaceMinimapPartyHint, "", &C::minimapParty},
        // 3.0.11-beta.187: the camera's fan round the arrow
        {"interface", "minimap_view", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceMinimapView, Text::InterfaceMinimapViewHint, "", &C::minimapView},
        // 3.0.11-beta.222: the marks as the game drew them
        {"interface", "minimap_classic", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},
         Text::InterfaceMinimapClassic, Text::InterfaceMinimapClassicHint, "", &C::minimapClassic},
        // 3.0.11-beta.236: the experience's bars at the screen's bottom
        {"interface", "exp_bars", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceExpBars,
         Text::InterfaceExpBarsHint, "", &C::expBars, kNotInClassic},
        // 3.0.29-beta.78: with words in them, or the thin lines they were; their size
        {"interface", "exp_bars_look", Page::Interface, Control::Choice, 0, 0, 0, {"thin", "row", "two"},
         {Text::InterfaceExpStripThin, Text::InterfaceExpStripRow, Text::InterfaceExpStripTwo}, Text::InterfaceExpStrip,
         Text::InterfaceExpStripHint, "", &C::expBarsLook, kNotInClassic},
        {"interface", "exp_bars_size", Page::Interface, Control::Slider, 70, 160, 10, {}, {},
         Text::InterfaceExpStripSize, Text::InterfaceExpStripSizeHint, " %", &C::expBarsSize, kClamp},
        {"interface", "long_chat", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.13-beta.12
         Text::InterfaceLongChat, Text::InterfaceLongChatHint, "", &C::longChat},
        {"interface", "chat_own_line", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.26-beta.3
         Text::InterfaceChatOwnLine, Text::InterfaceChatOwnLineHint, "", &C::chatOwnLine},
        {"interface", "chat_look", Page::Interface, Control::Choice, 0, 0, 0, {"classic", "modern"},  // .26-beta.5
         {Text::ChatLookClassic, Text::ChatLookModern}, Text::InterfaceChatLook, Text::InterfaceChatLookHint, "",
         &C::chatLook},
        {"interface", "chat_mention", Page::Interface, Control::Choice, 0, 0, 2, {"0", "1", "2"},  // .26-beta.6
         {Text::ChatMentionOff, Text::ChatMentionMark, Text::ChatMentionChime}, Text::InterfaceChatMention,
         Text::InterfaceChatMentionHint, "", &C::chatMention},
        {"interface", "chat_times", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},
         Text::InterfaceChatTimes, Text::InterfaceChatTimesHint, "", &C::chatTimes},
        {"interface", "chat_person_tabs", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceChatPersonTabs, Text::InterfaceChatPersonTabsHint, "", &C::chatPersonTabs},
        {"interface", "chat_events_one_row", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},  // .26-beta.8
         Text::InterfaceChatEventsOneRow, Text::InterfaceChatEventsOneRowHint, "", &C::chatEventsOneRow},
        {"interface", "chat_log", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},  // 3.0.13-beta.3
         Text::InterfaceChatLog, Text::InterfaceChatLogHint, "", &C::chatLog},
        {"interface", "skill_jokes", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.13-beta.8
         Text::InterfaceSkillJokes, Text::InterfaceSkillJokesHint, "", &C::skillJokes},
        {"interface", "swear_filter", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.13-beta.9
         Text::InterfaceSwearFilter, Text::InterfaceSwearFilterHint, "", &C::swearFilter},
        {"interface", "chat_party", Page::Interface, Control::Choice, 0, 0, 0, kChatColours, kChatColourNames,
         Text::InterfaceChatColourParty, Text::InterfaceChatColourHint, "", &C::chatParty},  // 3.0.13-beta.3
        {"interface", "chat_guild", Page::Interface, Control::Choice, 0, 0, 0, kChatColours, kChatColourNames,
         Text::InterfaceChatColourGuild, Text::InterfaceChatColourHint, "", &C::chatGuild},  // 3.0.13-beta.3
        {"interface", "chat_own", Page::Interface, Control::Choice, 0, 0, 0, kChatColours, kChatColourNames,
         Text::InterfaceChatColourOwn, Text::InterfaceChatColourHint, "", &C::chatOwn},  // 3.0.13-beta.3
        {"interface", "chat_others", Page::Interface, Control::Choice, 0, 0, 0, kChatColours, kChatColourNames,
         Text::InterfaceChatColourOthers, Text::InterfaceChatColourHint, "", &C::chatOthers},  // 3.0.13-beta.3
        // 3.0.11-beta.240: the chat's fade when idle
        {"interface", "chat_fade", Page::Interface, Control::Choice, 0, 0, 0, {"12", "30", "0"},
         {Text::InterfaceChatFade12, Text::InterfaceChatFade30, Text::InterfaceChatFadeNever}, Text::InterfaceChatFade,
         Text::InterfaceChatFadeHint, "", &C::chatFade},
        // 3.0.11-beta.237: a kill's experience over the monster
        {"interface", "exp_gain", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceExpGain,
         Text::InterfaceExpGainHint, "", &C::expGain, kNotInClassic},
        {"interface", "exp_gain_look", Page::Interface, Control::Choice, 0, 0, 0, {"words", "heal", "damage", "bar"},
         {Text::InterfaceExpLookWords, Text::InterfaceExpLookHeal, Text::InterfaceExpLookDamage,
          Text::InterfaceExpLookBar},
         Text::InterfaceExpLook, Text::InterfaceExpLookHint, "", &C::expGainLook, kNotInClassic},  // 3.0.29-beta.62
        // 3.0.29-beta.76: what is behind its numbers, their size
        {"interface", "exp_gain_back", Page::Interface, Control::Choice, 0, 0, 0,
         {"none", "stars", "star", "rays", "ribbon"},
         {Text::InterfaceExpBackNone, Text::InterfaceExpBackStars, Text::InterfaceExpBackStar,
          Text::InterfaceExpBackRays, Text::InterfaceExpBackRibbon},
         Text::InterfaceExpBack, Text::InterfaceExpBackHint, "", &C::expGainBack, kNotInClassic},
        {"interface", "exp_gain_size", Page::Interface, Control::Slider, 50, 200, 10, {}, {}, Text::InterfaceExpSize,
         Text::InterfaceExpSizeHint, " %", &C::expGainSize, kClamp},
        {"interface", "map_title", Page::Interface, Control::Choice, 0, 0, 0, {"off", "ribbon", "letters", "plate"},
         {Text::InterfaceMapTitleOff, Text::InterfaceMapTitleRibbon, Text::InterfaceMapTitleLetters,
          Text::InterfaceMapTitlePlate},
         Text::InterfaceMapTitle, Text::InterfaceMapTitleHint, "", &C::mapTitle, kNotInClassic},  // 3.0.29-beta.62
        {"interface", "minimap_mobs", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceMinimapMobs, Text::InterfaceMinimapMobsHint, "", &C::minimapMobs},
        // 3.0.11-beta.72: the maps' pictures four times bigger when the game has them
        {"interface", "minimap_hd", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceMinimapHd, Text::InterfaceMinimapHdHint, "", &C::minimapHd},
        // 3.0.11-beta.74: the panels' icons from the AI texture pack
        {"interface", "pack_icons", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfacePackIcons, Text::InterfacePackIconsHint, "", &C::packIcons},
        // 3.0.11-beta.77: the parts kept where they are
        // 3.0.11-beta.78: each character's own hotkeys bar
        {"interface", "hotbar_per_character", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceHotbarOwn, Text::InterfaceHotbarOwnHint, "", &C::hotbarPerCharacter},
        // 3.0.11-beta.125: the ammo left over the hotbar
        {"interface", "hotbar_ammo", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceHotbarAmmo, Text::InterfaceHotbarAmmoHint, "", &C::hotbarAmmo},
        // 3.0.16-beta.8: the gems, stones and spheres the bar's skills spend
        {"interface", "hotbar_supplies", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceHotbarSupplies, Text::InterfaceHotbarSuppliesHint, "", &C::hotbarSupplies},
        // 3.0.27-beta.15 (RO Classic+ idea 12): up to 4 bars, 40 cells, each its shape; the gear sets' chips
        {"interface", "hotbar_next", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},
         Text::InterfaceHotbarNext, Text::InterfaceHotbarNextHint, "", &C::hotbarNext, kNotInClassic},
        {"interface", "hotbar_next_shape", Page::Interface, Control::Choice, 0, 0, 0, {"row", "column", "block"},
         {Text::HotbarShapeRow, Text::HotbarShapeColumn, Text::HotbarShapeBlock}, Text::InterfaceHotbarNextShape,
         Text::InterfaceHotbarShapeHint, "", &C::hotbarNextShape},
        {"interface", "hotbar_third", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},
         Text::InterfaceHotbarThird, Text::InterfaceHotbarThirdHint, "", &C::hotbarThird, kNotInClassic},
        {"interface", "hotbar_third_shape", Page::Interface, Control::Choice, 0, 0, 0, {"row", "column", "block"},
         {Text::HotbarShapeRow, Text::HotbarShapeColumn, Text::HotbarShapeBlock}, Text::InterfaceHotbarThirdShape,
         Text::InterfaceHotbarShapeHint, "", &C::hotbarThirdShape},
        {"interface", "hotbar_own", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},
         Text::InterfaceHotbarCells, Text::InterfaceHotbarCellsHint, "", &C::hotbarOwn, kNotInClassic},
        {"interface", "hotbar_own_shape", Page::Interface, Control::Choice, 0, 0, 0, {"row", "column", "block"},
         {Text::HotbarShapeRow, Text::HotbarShapeColumn, Text::HotbarShapeBlock}, Text::InterfaceHotbarCellsShape,
         Text::InterfaceHotbarShapeHint, "", &C::hotbarOwnShape},
        {"interface", "hotbar_sets", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},
         Text::InterfaceHotbarSets, Text::InterfaceHotbarSetsHint, "", &C::hotbarSets, kNotInClassic},
        {"interface", "edge_walk", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},
         Text::InterfaceEdgeWalk, Text::InterfaceEdgeWalkHint, "",
         &C::edgeWalk, kNotInClassic},  // 3.0.27-beta.16 (RO Classic+ idea 22)
        // 3.0.16-beta.13: what a skill lacks, the combo's window, broken gear, the pet's hunger
        {"interface", "skill_needs", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceSkillNeeds, Text::InterfaceSkillNeedsHint, "", &C::skillNeeds},
        {"interface", "combo_window", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceComboWindow, Text::InterfaceComboWindowHint, "", &C::comboWindow},
        {"interface", "broken_gear", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceBrokenGear, Text::InterfaceBrokenGearHint, "", &C::brokenGear},
        {"interface", "pet_hunger", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfacePetHunger, Text::InterfacePetHungerHint, "", &C::petHunger},
        {"interface", "ground_timers", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceGroundTimers, Text::InterfaceGroundTimersHint, "",
         &C::groundTimers, kNotInClassic},  // 3.0.16-beta.21
        // 3.0.11-beta.129: the chime at 10 arrows left and at none
        {"interface", "ammo_sound", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceAmmoSound, Text::InterfaceAmmoSoundHint, "", &C::ammoSound, kNotInClassic},
        {"interface", "item_words", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.28-beta.31
         Text::InterfaceItemWords, Text::InterfaceItemWordsHint, "", &C::itemWords},
        {"interface", "element_colours", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // .144
         Text::InterfaceElementColours, Text::InterfaceElementColoursHint, "", &C::elementColours},
        {"interface", "pad_hints", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.11-beta.86
         Text::InterfacePadHints, Text::InterfacePadHintsHint, "", &C::padHints, kNotInClassic},
        {"interface", "target_ring", Page::Interface, Control::Choice, 0, 0, 0, {"off", "pad", "always"},  // .87
         {Text::InterfaceTargetRingOff, Text::InterfaceTargetRingPad, Text::InterfaceTargetRingAlways},
         Text::InterfaceTargetRing, Text::InterfaceTargetRingHint, "", &C::targetRing, kNotInClassic},
        {"interface", "mob_hp", Page::Interface, Control::Choice, 0, 0, 0, {"off", "target", "wounded", "all"},  // .95
         {Text::InterfaceMobHpOff, Text::InterfaceMobHpTarget, Text::InterfaceMobHpWounded, Text::InterfaceMobHpAll},
         Text::InterfaceMobHp, Text::InterfaceMobHpHint, "", &C::mobHp, kNotInClassic},
        {"interface", "mob_hp_percent", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.11-beta.293
         Text::InterfaceMobHpPercent, Text::InterfaceMobHpPercentHint, "", &C::mobHpPercent},
        {"interface", "screen_shake", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.13-beta.8
         Text::InterfaceScreenShake, Text::InterfaceScreenShakeHint, "", &C::screenShake},
        {"interface", "follow", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.13-beta.11
         Text::InterfaceFollow, Text::InterfaceFollowHint, "", &C::follow, kNotInClassic},
        {"interface", "esc_cutin", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.13-beta.10
         Text::InterfaceEscCutin, Text::InterfaceEscCutinHint, "", &C::escCutin, kNotInClassic},
        {"interface", "quick_teleport", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},  // 3.0.13-beta.7
         Text::InterfaceQuickTeleport, Text::InterfaceQuickTeleportHint, "", &C::quickTeleport, kNotInClassic},
        {"interface", "who_hits", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},  // 3.0.13-beta.13
         Text::InterfaceWhoHits, Text::InterfaceWhoHitsHint, "", &C::whoHits, kNotInClassic},
        {"interface", "far_bars", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.20-beta.84
         Text::InterfaceFarBars, Text::InterfaceFarBarsHint, "", &C::farBars, kNotInClassic},
        {"interface", "boss_bars", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},  // 3.0.13-beta.3
         Text::InterfaceBossBars, Text::InterfaceBossBarsHint, "", &C::bossBars, kNotInClassic},
        {"interface", "pad_tiles", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.11-beta.90
         Text::InterfacePadTiles, Text::InterfacePadTilesHint, "", &C::padTiles, kNotInClassic},
        {"interface", "pad_walk", Page::Interface, Control::Choice, 0, 0, 0, {"mouse", "arrow"},  // 3.0.11-beta.88
         {Text::InterfacePadWalkMouse, Text::InterfacePadWalkArrow}, Text::InterfacePadWalk, Text::InterfacePadWalkHint,
         "", &C::padWalk},
        // 3.0.11-beta.103: the look of the stick's arrow - the doc's variants
        // 3.0.18-beta.125 (the concept «Ігровий інтерфейс»: «Клавіші»): our windows' Ctrl
        // letters
        {"interface", "key_hunt", Page::Interface, Control::Choice, 0, 0, 0, kKeyTokens, kKeyChoices,
         Text::InterfaceKeyHunt, Text::InterfaceKeyHint, "", {&C::ownKeys, int(closedwin::Own::Hunt)}},
        {"interface", "key_mvp", Page::Interface, Control::Choice, 0, 0, 0, kKeyTokens, kKeyChoices,
         Text::InterfaceKeyMvp, Text::InterfaceKeyHint, "", {&C::ownKeys, int(closedwin::Own::Mvp)}},
        {"interface", "key_tracker", Page::Interface, Control::Choice, 0, 0, 0, kKeyTokens, kKeyChoices,
         Text::InterfaceKeyTracker, Text::InterfaceKeyHint, "", {&C::ownKeys, int(closedwin::Own::Tracker)}},
        {"interface", "key_party", Page::Interface, Control::Choice, 0, 0, 0, kKeyTokens, kKeyChoices,
         Text::InterfaceKeyParty, Text::InterfaceKeyHint, "", {&C::ownKeys, int(closedwin::Own::Party)}},
        {"interface", "key_recap", Page::Interface, Control::Choice, 0, 0, 0, kKeyTokens, kKeyChoices,
         Text::InterfaceKeyRecap, Text::InterfaceKeyHint, "", {&C::ownKeys, int(closedwin::Own::Recap)}},
        {"interface", "key_collection", Page::Interface, Control::Choice, 0, 0, 0, kKeyTokens, kKeyChoices,
         Text::InterfaceKeyCollection, Text::InterfaceKeyHint, "",
         {&C::ownKeys, int(closedwin::Own::Collection)}},  // 3.0.25-beta.22
        {"interface", "key_quests", Page::Interface, Control::Choice, 0, 0, 0, kKeyTokens, kKeyChoices,
         Text::InterfaceKeyQuests, Text::InterfaceKeyHint, "",
         {&C::ownKeys, int(closedwin::Own::Quests)}},  // 3.0.27-beta.92
        {"interface", "arrows_walk", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.18-beta.207
         Text::InterfaceArrowsWalk, Text::InterfaceArrowsWalkHint, "", &C::arrowsWalk, kNotInClassic},
        {"interface", "walk_mode", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},  // 3.0.18-beta.208
         Text::InterfaceWalkMode, Text::InterfaceWalkModeHint, "", &C::walkMode, kNotInClassic},
        {"interface", "space_action", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.18-beta.209
         Text::InterfaceSpaceAction, Text::InterfaceSpaceActionHint, "", &C::spaceAction, kNotInClassic},
        // 3.0.24-beta.55 (item 12): [keys] - the walk mode's keys (core/key_binds: the tokens, their scan codes)
        KEY_BIND("walk_toggle", Text::KeysToggle, Toggle), KEY_BIND("attack", Text::KeysAttack, Attack),
        KEY_BIND("pick_up", Text::KeysPickup, Pickup), KEY_BIND("talk", Text::KeysTalk, Talk),
        KEY_BIND("sit", Text::KeysSit, Sit), KEY_BIND("target", Text::KeysTarget, Target),
        KEY_BIND("camera_left", Text::KeysCameraLeft, CameraLeft),
        KEY_BIND("camera_right", Text::KeysCameraRight, CameraRight),
        KEY_BIND("friend", Text::KeysFriend, Friend),  // 3.0.27-beta.11 (RO Classic+ idea 10)
        {"interface", "control_hints", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.21-beta.13
         Text::InterfaceKeyHints, Text::InterfaceKeyHintsHint, "", &C::keyHints, kNotInClassic},
        {"interface", "walk_arrow", Page::Interface, Control::Choice, 0, 0, 0,
         {"chevrons", "slim", "concept", "ring", "dots", "cell", "off"},
         {Text::WalkArrowChevrons, Text::WalkArrowSlim, Text::WalkArrowConcept, Text::WalkArrowRing,
          Text::WalkArrowDots, Text::WalkArrowCell, Text::WalkArrowOff},
         Text::InterfaceWalkArrow, Text::InterfaceWalkArrowHint, "", &C::walkArrow},
        // 3.0.11-beta.198: the cursor's look - the game's, the interface's dark or light
        {"interface", "cursor", Page::Interface, Control::Choice, 0, 0, 0, {"game", "dark", "light"},
         {Text::CursorGame, Text::CursorDark, Text::CursorLight}, Text::InterfaceCursor, Text::InterfaceCursorHint, "",
         &C::cursorLook, kNotInClassic},
        {"interface", "cursor_now", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceCursorNow, Text::InterfaceCursorNowHint, "", &C::cursorNow},  // 3.0.28-beta.23
        {"interface", "walk_mark", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},  // 3.0.11-beta.105
         Text::InterfaceWalkMark, Text::InterfaceWalkMarkHint, "", &C::walkMark, kNotInClassic},
        // 3.0.11-beta.33: the way followed on the ground - footprints, a strip or none
        {"interface", "minimap_way", Page::Interface, Control::Choice, 0, 0, 0, {"steps", "line", "off"},
         {Text::InterfaceMinimapWaySteps, Text::InterfaceMinimapWayLine, Text::InterfaceMinimapWayOff},
         Text::InterfaceMinimapWay, Text::InterfaceMinimapWayHint, "", &C::minimapWay},
        // 3.0.11-beta.35: the buffs - the game's own icons, the driver's column, its row
        {"interface", "buffs", Page::Interface, Control::Choice, 0, 0, 0, {"off", "column", "row"},
         {Text::InterfaceBuffsOff, Text::InterfaceBuffsColumn, Text::InterfaceBuffsRow}, Text::InterfaceBuffs,
         Text::InterfaceBuffsHint, "", &C::buffs, kWithInterface},
        // 3.0.11-beta.63: what the column does not hold - under «ще N» or in a second column
        {"interface", "buffs_overflow", Page::Interface, Control::Choice, 0, 0, 0, {"more", "column"},
         {Text::InterfaceBuffsOverflowMore, Text::InterfaceBuffsOverflowColumn}, Text::InterfaceBuffsOverflow,
         Text::InterfaceBuffsOverflowHint, "", &C::buffsOverflow},
        // 3.0.11-beta.42: the windows
        {"interface", "items", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceItems,
         Text::InterfaceItemsHint, "", &C::itemsWindow, kWithInterface},
        // 3.0.11-beta.186: the line on a thing picked up, in place of the game's box
        {"interface", "item_toast", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceItemToast,
         Text::InterfaceItemToastHint, "", &C::itemToast, kNotInClassic},
        {"interface", "status", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceStatus,
         Text::InterfaceStatusHint, "", &C::statusWindow, kWithInterface},
        {"interface", "skills", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceSkills,
         Text::InterfaceSkillsHint, "", &C::skillsWindow, kWithInterface},  // 3.0.11-beta.96
        {"interface", "equip", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceEquip,
         Text::InterfaceEquipHint, "", &C::equipWindow, kWithInterface},  // 3.0.11-beta.97
        {"interface", "npc_talk", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceNpc,
         Text::InterfaceNpcHint, "", &C::npcWindow, kWithInterface},  // 3.0.11-beta.98
        {"interface", "npc_remember", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceNpcRemember, Text::InterfaceNpcRememberHint, "", &C::npcRemember},  // 3.0.11-beta.255
        {"interface", "portraits", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfacePortraits, Text::InterfacePortraitsHint, "", &C::portraits},  // 3.0.11-beta.273
        {"interface", "char_carousel", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceCarousel, Text::InterfaceCarouselHint, "", &C::charCarousel},  // 3.0.11-beta.275
        {"interface", "delay_ring", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceDelayRing, Text::InterfaceDelayRingHint, "", &C::delayRing, kNotInClassic},  // 3.0.11-beta.276
        {"interface", "death_recap", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceDeathRecap, Text::InterfaceDeathRecapHint, "",
         &C::deathRecap, kNotInClassic},  // 3.0.11-beta.277
        {"interface", "hunt_panel", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},
         Text::InterfaceHunt, Text::InterfaceHuntHint, "", &C::huntPanel, kNotInClassic},  // 3.0.11-beta.278
        {"interface", "mob_card", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceMobCard, Text::InterfaceMobCardHint, "", &C::mobCard, kNotInClassic},  // 3.0.11-beta.279
        {"interface", "mvp_timers", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceMvp, Text::InterfaceMvpHint, "", &C::mvpTimers, kNotInClassic},  // 3.0.11-beta.280
        {"interface", "potion_warn", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfacePotionWarn, Text::InterfacePotionWarnHint, "",
         &C::potionWarn, kNotInClassic},  // 3.0.11-beta.281
        {"interface", "party_alarm", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfacePartyAlarm, Text::InterfacePartyAlarmHint, "",
         &C::partyAlarm, kNotInClassic},  // 3.0.11-beta.282
        {"interface", "drop_names", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceDropNames, Text::InterfaceDropNamesHint, "", &C::dropNames, kNotInClassic},  // 3.0.11-beta.283
        {"interface", "drop_highlight", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceDropHighlight, Text::InterfaceDropHighlightHint, "",
         &C::dropHighlight, kNotInClassic},  // 3.0.11-beta.283
        {"interface", "layout_per_char", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},
         Text::InterfaceLayoutPerChar, Text::InterfaceLayoutPerCharHint, "", &C::layoutPerChar},  // 3.0.11-beta.288
        // 3.0.27-beta.14 (RO Classic+ idea 11): the layout's grid, the parts not shown framed, its file; the
        // controller's own layout and size
        {"interface", "layout_grid", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceLayoutGrid, Text::InterfaceLayoutGridHint, "", &C::layoutGrid, kNotInClassic},
        {"interface", "layout_grid_step", Page::Interface, Control::Slider, 8, 64, 8, {}, {},
         Text::InterfaceLayoutGridStep, Text::InterfaceLayoutGridStepHint, " px", &C::layoutGridStep},
        {"interface", "layout_placeholders", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceLayoutPlaceholders, Text::InterfaceLayoutPlaceholdersHint, "",
         &C::layoutPlaceholders, kNotInClassic},
        {"interface", "layout_file", Page::Interface, Control::Line, 0, 0, 0, {}, {}, Text::InterfaceLayoutFile,
         Text::InterfaceLayoutFileHint, "", &C::layoutFile},
        {"interface", "pad_layout", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfacePadLayout, Text::InterfacePadLayoutHint, "", &C::padLayout, kNotInClassic},
        {"interface", "pad_bigger", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfacePadBigger, Text::InterfacePadBiggerHint, "", &C::padBigger, kNotInClassic},
        {"interface", "homun_ai", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceHomunAi, Text::InterfaceHomunAiHint, "", &C::homunAi},  // 3.0.11-beta.290
        {"interface", "homun_aggressive", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},
         Text::InterfaceHomunAggressive, Text::InterfaceHomunAggressiveHint, "", &C::homunAggressive},
        {"interface", "homun_defend", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceHomunDefend, Text::InterfaceHomunDefendHint, "", &C::homunDefend},
        {"interface", "homun_skills", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceHomunSkills, Text::InterfaceHomunSkillsHint, "", &C::homunSkills},
        {"interface", "shop", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceShop,
         Text::InterfaceShopHint, "", &C::shopWindow, kWithInterface},  // 3.0.11-beta.100
        {"interface", "storage", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceStorage,
         Text::InterfaceStorageHint, "", &C::storageWindow, kWithInterface},  // 3.0.11-beta.115
        {"interface", "trade", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceTrade,
         Text::InterfaceTradeHint, "", &C::tradeWindow, kWithInterface},  // 3.0.11-beta.116
        {"interface", "menu", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceMenu,
         Text::InterfaceMenuHint, "", &C::menuWindow, kWithInterface},  // 3.0.11-beta.140
        {"interface", "cards", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceCards,
         Text::InterfaceCardsHint, "", &C::cardWindows, kWithInterface},  // 3.0.11-beta.149
        {"interface", "asks", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceAsks,
         Text::InterfaceAsksHint, "", &C::askWindows, kWithInterface},  // 3.0.11-beta.150
        {"interface", "messages", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceMessages,
         Text::InterfaceMessagesHint, "", &C::messageBoxes, kWithInterface},  // 3.0.11-beta.151
        {"interface", "login", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceLogin,
         Text::InterfaceLoginHint, "", &C::loginWindow, kWithInterface},  // 3.0.11-beta.151
        {"interface", "login_status", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceLoginStatus, Text::InterfaceLoginStatusHint, "", &C::loginStatus},  // 3.0.11-beta.173
        {"interface", "login_news", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceLoginNews,
         Text::InterfaceLoginNewsHint, "", &C::loginNews},  // 3.0.11-beta.174
        {"interface", "login_view", Page::Interface, Control::Choice, 0, 0, 1, {"classic", "shelf", "continue"},
         {Text::LoginViewClassic, Text::LoginViewShelf, Text::LoginViewContinue}, Text::InterfaceLoginView,
         Text::InterfaceLoginViewHint, "", &C::loginView},  // 3.0.11-beta.177
        {"interface", "char_select", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceCharSelect, Text::InterfaceCharSelectHint, "",
         &C::charSelectWindow, kWithInterface},  // 3.0.11-beta.152
        {"interface", "char_make", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceCharMake, Text::InterfaceCharMakeHint, "",
         &C::charMakeWindow, kWithInterface},  // 3.0.11-beta.153
        {"interface", "cart", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceCart,
         Text::InterfaceCartHint, "", &C::cartWindow, kWithInterface},  // 3.0.11-beta.154
        {"interface", "counts", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceCounts,
         Text::InterfaceCountsHint, "", &C::countWindow, kWithInterface},  // 3.0.11-beta.155
        {"interface", "vending", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceVending,
         Text::InterfaceVendingHint, "", &C::vendWindow, kWithInterface},  // 3.0.11-beta.156
        {"interface", "picks", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfacePicks,
         Text::InterfacePicksHint, "", &C::pickWindows, kWithInterface},  // 3.0.11-beta.157
        {"interface", "party_setup", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfacePartySetup, Text::InterfacePartySetupHint, "",
         &C::partySetupWindow, kWithInterface},  // 3.0.11-beta.158
        {"interface", "pet", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfacePet,
         Text::InterfacePetHint, "", &C::petWindow, kWithInterface},  // 3.0.11-beta.159
        {"interface", "homun", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceHomun,
         Text::InterfaceHomunHint, "", &C::homunWindow, kWithInterface},  // 3.0.11-beta.160
        {"interface", "merc", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceMerc,
         Text::InterfaceMercHint, "", &C::mercWindow, kWithInterface},  // 3.0.11-beta.161
        // 3.0.11-beta.162; 3.0.21-beta.7: «Налаштування» for every look - its switch a diagnostic, its key new
        {"interface", "settings_window", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceOptions, Text::InterfaceOptionsHint, "", &C::optionsWindow, kNotInClassic},
        {"interface", "social", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceSocial,
         Text::InterfaceSocialHint, "", &C::socialWindow, kWithInterface},  // 3.0.11-beta.163
        {"interface", "servers", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceServers,
         Text::InterfaceServersHint, "", &C::serverWindow, kWithInterface},  // 3.0.11-beta.164
        {"interface", "guild", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceGuild,
         Text::InterfaceGuildHint, "", &C::guildWindow, kWithInterface},  // 3.0.11-beta.165
        {"interface", "my_shop", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceMyShop,
         Text::InterfaceMyShopHint, "", &C::myShopWindow, kWithInterface},  // 3.0.11-beta.166
        {"interface", "vend_setup", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceVendSetup, Text::InterfaceVendSetupHint, "",
         &C::vendSetupWindow, kNotInClassic},  // 3.0.16-beta.33
        {"interface", "sale_chime", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceSaleChime, Text::InterfaceSaleChimeHint, "", &C::saleChime},
        {"interface", "whisper_setup", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceWhisperSetup, Text::InterfaceWhisperSetupHint, "",
         &C::whisperSetupWindow, kWithInterface},  // 3.0.11-beta.168
        {"interface", "macros", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceMacros,
         Text::InterfaceMacrosHint, "", &C::macroWindow, kWithInterface},  // 3.0.11-beta.169
        {"interface", "tips", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceTips,
         Text::InterfaceTipsHint, "", &C::tipWindow, kWithInterface},  // 3.0.11-beta.204
        {"interface", "loading_bar", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceLoadingBar, Text::InterfaceLoadingBarHint, "",
         &C::loadingBar, kWithInterface},  // 3.0.18-beta.180
        {"interface", "emotes", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceEmotes,
         Text::InterfaceEmotesHint, "", &C::emoteWindow, kWithInterface},  // 3.0.11-beta.205
        {"interface", "commands", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceCommands,
         Text::InterfaceCommandsHint, "", &C::commandWindow, kWithInterface},  // 3.0.11-beta.206
        {"interface", "chat_rooms", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceChatRooms, Text::InterfaceChatRoomsHint, "",
         &C::chatRoomWindows, kWithInterface},  // 3.0.11-beta.207
        {"interface", "detail_console", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceDetailConsole, Text::InterfaceDetailConsoleHint, "",
         &C::detailConsole, kWithInterface},  // 3.0.11-beta.209
        {"interface", "popups", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfacePopups,
         Text::InterfacePopupsHint, "", &C::popupMenus, kWithInterface},  // 3.0.11-beta.211
        {"interface", "whispers", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceWhispers,
         Text::InterfaceWhispersHint, "", &C::whisperWindows, kWithInterface},  // 3.0.11-beta.212
        {"interface", "skill_cells", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceSkillCells, Text::InterfaceSkillCellsHint, "",
         &C::skillCells, kNotInClassic},  // 3.0.11-beta.142
        {"interface", "mouse_cell", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceMouseCell, Text::InterfaceMouseCellHint, "", &C::mouseCell, kNotInClassic},  // 3.0.16-beta.7
        {"interface", "wall_cell", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceWallCell, Text::InterfaceWallCellHint, "", &C::wallCell, kNotInClassic},  // 3.0.25-beta.3
        {"interface", "seamless_maps", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceSeamlessMaps, Text::InterfaceSeamlessMapsHint, "",
         &C::seamlessMaps, kNotInClassic},  // 3.0.25-beta.21
        {"interface", "kill_counts", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceKillCounts, Text::InterfaceKillCountsHint, "",
         &C::killCounts, kNotInClassic},  // 3.0.25-beta.22
        {"interface", "collection", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceCollection, Text::InterfaceCollectionHint, "",
         &C::collection, kNotInClassic},  // 3.0.25-beta.22
        {"interface", "quests", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceQuests, Text::InterfaceQuestsHint, "", &C::quests, kNotInClassic},  // 3.0.27-beta.92
        {"interface", "refine_chance", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceRefineChance, Text::InterfaceRefineChanceHint, "",
         &C::refineChance, kNotInClassic},  // 3.0.25-beta.23
        {"interface", "gear_bonuses", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceGearBonuses, Text::InterfaceGearBonusesHint, "",
         &C::gearBonuses, kNotInClassic},  // 3.0.27-beta.13 (idea 18)
        {"interface", "taming_chance", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceTamingChance, Text::InterfaceTamingChanceHint, "",
         &C::tamingChance, kNotInClassic},  // 3.0.25-beta.23
        {"interface", "pharmacy_chance", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfacePharmacyChance, Text::InterfacePharmacyChanceHint, "",
         &C::pharmacyChance, kNotInClassic},  // 3.0.25-beta.23
        {"interface", "smart_cast", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceSmartCast, Text::InterfaceSmartCastHint, "", &C::smartCast, kNotInClassic},  // 3.0.25-beta.24
        {"interface", "target_skip_taken", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceTargetSkipTaken, Text::InterfaceTargetSkipTakenHint, "",
         &C::targetSkipTaken, kNotInClassic},  // 3.0.27-beta.10 (#291)
        {"interface", "target_skip_plants", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceTargetSkipPlants, Text::InterfaceTargetSkipPlantsHint, "",
         &C::targetSkipPlants, kNotInClassic},  // 3.0.27-beta.10 (#291)
        {"interface", "target_bosses_first", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceTargetBossesFirst, Text::InterfaceTargetBossesFirstHint, "",
         &C::targetBossesFirst, kNotInClassic},  // 3.0.27-beta.10 (#291)
        {"interface", "heal_lowest", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceHealLowest, Text::InterfaceHealLowestHint, "",
         &C::healLowest, kNotInClassic},  // 3.0.27-beta.10 (#291)
        {"interface", "target_skip_passive", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceTargetSkipPassive, Text::InterfaceTargetSkipPassiveHint, "",
         &C::targetSkipPassive, kNotInClassic},  // 3.0.27-beta.11 (idea 10)
        {"interface", "target_after_kill", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceTargetAfterKill, Text::InterfaceTargetAfterKillHint, "",
         &C::targetAfterKill, kNotInClassic},  // 3.0.27-beta.11 (idea 10)
        {"interface", "hp_bars", Page::Interface, Control::Choice, 0, 0, 0, {"game", "clean", "gold", "smooth"},
         {Text::InterfaceHpBarsGame, Text::InterfaceHpBarsClean, Text::InterfaceHpBarsGold,
          Text::InterfaceHpBarsSmooth},
         Text::InterfaceHpBars, Text::InterfaceHpBarsHint, "", &C::hpBars, kNotInClassic},  // 3.0.29-beta.62
        {"interface", "head_bar_self", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceHeadBarSelf, Text::InterfaceHeadBarSelfHint, "",
         &C::headBarSelf, kNotInClassic},  // 3.0.27-beta.12 (idea 8)
        {"interface", "head_bars_party", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceHeadBarsParty, Text::InterfaceHeadBarsPartyHint, "",
         &C::headBarsParty, kNotInClassic},  // 3.0.27-beta.12 (idea 8)
        {"interface", "head_bar_numbers", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceHeadBarNumbers, Text::InterfaceHeadBarNumbersHint, "",
         &C::headBarNumbers, kNotInClassic},  // 3.0.27-beta.12 (idea 8)
        {"interface", "head_bar_ticks", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceHeadBarTicks, Text::InterfaceHeadBarTicksHint, "",
         &C::headBarTicks, kNotInClassic},  // 3.0.27-beta.12 (idea 8)
        {"interface", "head_bar_hide_full", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceHeadBarHideFull, Text::InterfaceHeadBarHideFullHint, "",
         &C::headBarHideFull, kNotInClassic},  // 3.0.27-beta.12 (idea 8)
        {"interface", "target_of_target", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceTargetOfTarget, Text::InterfaceTargetOfTargetHint, "",
         &C::targetOfTarget, kNotInClassic},  // 3.0.27-beta.12 (idea 17)
        {"interface", "boss_frame", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceBossFrame, Text::InterfaceBossFrameHint, "",
         &C::bossFrame, kNotInClassic},  // 3.0.27-beta.12 (idea 17)
        {"interface", "short_numbers", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceShortNumbers, Text::InterfaceShortNumbersHint, "",
         &C::shortNumbers, kNotInClassic},  // 3.0.27-beta.12 (idea 15)
        {"interface", "party_frames", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfacePartyFrames, Text::InterfacePartyFramesHint, "",
         &C::partyFrames, kNotInClassic},  // 3.0.27-beta.13 (idea 16)
        {"interface", "miss_hidden", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceMissHidden, Text::InterfaceMissHiddenHint, "",
         &C::missHidden, kNotInClassic},  // 3.0.27-beta.12 (idea 15)
        {"interface", "number_opacity", Page::Interface, Control::Slider, 30, 100, 10, {}, {},
         Text::InterfaceNumberOpacity, Text::InterfaceNumberOpacityHint, " %",
         &C::numberOpacity, kClamp},  // 3.0.27-beta.12 (idea 15)
        {"interface", "number_motion", Page::Interface, Control::Choice, 0, 0, 0, {"game", "up", "side", "scatter"},
         {Text::InterfaceNumberMotionGame, Text::InterfaceNumberMotionUp, Text::InterfaceNumberMotionSide,
          Text::InterfaceNumberMotionScatter},
         Text::InterfaceNumberMotion, Text::InterfaceNumberMotionHint, "",
         &C::numberMotion, kNotInClassic},  // 3.0.27-beta.12 (idea 15)
        {"interface", "party_marks", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfacePartyMarks, Text::InterfacePartyMarksHint, "",
         &C::partyMarks, kNotInClassic},  // 3.0.27-beta.10 (#292)
        {"interface", "names_monsters", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceNamesMonsters, Text::InterfaceNamesMonstersHint, "",
         &C::namesMonsters, kNotInClassic},  // 3.0.27-beta.11 (idea 9)
        {"interface", "names_npcs", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceNamesNpcs, Text::InterfaceNamesNpcsHint, "", &C::namesNpcs, kNotInClassic},
        {"interface", "names_players", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceNamesPlayers, Text::InterfaceNamesPlayersHint, "", &C::namesPlayers, kNotInClassic},
        {"interface", "names_pets", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceNamesPets, Text::InterfaceNamesPetsHint, "", &C::namesPets, kNotInClassic},
        {"interface", "corner_clock", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceCornerClock, Text::InterfaceCornerClockHint, "",
         &C::cornerClock, kNotInClassic},  // 3.0.27-beta.11 (idea 14)
        {"interface", "server_position", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceServerPosition, Text::InterfaceServerPositionHint, "",
         &C::serverPosition, kNotInClassic},  // 3.0.27-beta.11 (idea 20)
        {"interface", "party_buffs", Page::Interface, Control::Choice, 0, 0, 0, {"all", "mine", "off"},  // .25-beta.24
         {Text::InterfacePartyBuffsAll, Text::InterfacePartyBuffsMine, Text::InterfacePartyBuffsOff},
         Text::InterfacePartyBuffs, Text::InterfacePartyBuffsHint, "", &C::partyBuffs},
        {"interface", "signs", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceSigns,
         Text::InterfaceSignsHint, "", &C::worldSigns, kNotInClassic},  // 3.0.16-beta.7
        {"interface", "ground_counts", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceGroundCounts, Text::InterfaceGroundCountsHint, "",
         &C::groundCounts, kNotInClassic},  // 3.0.11-beta.143
        // 3.0.11-beta.54: the new interface's size
        {"interface", "size", Page::Interface, Control::Choice, 50, 150, 0, {"auto", "70", "85", "100", "115", "130"},
         {Text::InterfaceSizeAuto, Text::InterfaceSize70, Text::InterfaceSize85, Text::InterfaceSize100,
          Text::InterfaceSize115, Text::InterfaceSize130},
         Text::InterfaceSize, Text::InterfaceSizeHint, "", &C::uiSize, kClamp},
        // 3.0.11-beta.67: the reading windows' text
        {"interface", "text_size", Page::Interface, Control::Choice, 80, 150, 0,
         {"80", "90", "100", "115", "130", "150"},
         {Text::InterfaceText80, Text::InterfaceText90, Text::InterfaceSize100, Text::InterfaceSize115,
          Text::InterfaceSize130, Text::InterfaceText150},
         Text::InterfaceTextSize, Text::InterfaceTextSizeHint, "", &C::textSize, kClamp},
        // 3.0.15-beta.9: «Речі», the storage and the cart smaller
        {"interface", "item_windows", Page::Interface, Control::Choice, 60, 100, 0, {"70", "85", "100"},
         {Text::InterfaceSize70, Text::InterfaceSize85, Text::InterfaceSize100}, Text::InterfaceItemWindows,
         Text::InterfaceItemWindowsHint, "", &C::itemWindows, kClamp},
        // 3.0.11-beta.50: the screen's edges red at low HP
        {"interface", "low_hp_edge", Page::Interface, Control::Slider, 0, 100, 10, {}, {}, Text::InterfaceLowHpEdge,
         Text::InterfaceLowHpEdgeHint, " %", &C::lowHpEdge, kClamp | kNotInClassic},
        // 3.0.11-beta.49: the world dimmed under the windows
        // 3.0.11-beta.48: the cast's label over the hero
        {"interface", "cast", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceCast,
         Text::InterfaceCastHint, "", &C::castLabel, kWithInterface},
        // 3.0.27-beta.9 (#293, RO Classic+'s cast bars for all): the monsters' and the bosses' casts over them
        {"interface", "monster_casts", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceMonsterCasts, Text::InterfaceMonsterCastsHint, "", &C::monsterCasts, kNotInClassic},
        // 3.0.11-beta.47: the new interface's grounds
        {"interface", "panel_opacity", Page::Interface, Control::Slider, 50, 100, 5, {}, {},
         Text::InterfacePanelOpacity, Text::InterfacePanelOpacityHint, " %", &C::hudOpacity, kClamp},
        {"interface", "window_opacity", Page::Interface, Control::Slider, 80, 100, 5, {}, {},
         Text::InterfaceWindowOpacity, Text::InterfaceWindowOpacityHint, " %", &C::windowOpacity, kClamp},
        // 3.0.11-beta.46: the new interface's motion
        {"interface", "animations", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceAnimations,
         Text::InterfaceAnimationsHint, "", &C::animations},
        // 3.0.18-beta.7: the RmlUi spike's card (win/uaui)
        // 3.0.18-beta.13: uaUI's theme; 3.0.24-beta.19 (the design
        // 2026-11-27-item-windows-redesign): dark or light for the whole interface, a tone per group, the accent
        {"interface", "theme", Page::Interface, Control::Choice, 0, 0, 0, {"dark", "light"},
         {Text::InterfaceThemeDark, Text::InterfaceThemeLight}, Text::InterfaceTheme, Text::InterfaceThemeHint, "",
         &C::uiTheme},
        {"interface", "accent", Page::Interface, Control::Choice, 0, 0, 0,
         {"auto", "gold", "blue", "green", "red", "own"},
         {Text::InterfaceAccentAuto, Text::InterfaceAccentGold, Text::InterfaceAccentBlue, Text::InterfaceAccentGreen,
          Text::InterfaceAccentRed, Text::InterfaceAccentOwn},
         Text::InterfaceAccent, Text::InterfaceAccentHint, "", &C::uiAccent},
        // 3.0.27-beta.14 (RO Classic+ idea 13): the own colours by their roles; the role Alt+O's palette paints (its
        // colour_<role> keys written by that palette, no row each); the theme's file last saved or taken
        {"interface", "own_colours", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceOwnColours, Text::InterfaceOwnColoursHint, "", &C::ownColours, kNotInClassic},
        {"interface", "colour_role", Page::Interface, Control::Choice, 0, 0, 0,
         {"ground", "cells", "insets", "highlight", "edges", "text", "muted", "hp", "sp", "danger", "good", "info"},
         {Text::ColourRoleGround, Text::ColourRoleCells, Text::ColourRoleInsets, Text::ColourRoleHighlight,
          Text::ColourRoleEdges, Text::ColourRoleText, Text::ColourRoleMuted, Text::ColourRoleHp, Text::ColourRoleSp,
          Text::ColourRoleDanger, Text::ColourRoleGood, Text::ColourRoleInfo},
         Text::InterfaceColourRole, Text::InterfaceColourRoleHint, "", &C::colourRole},
        {"interface", "theme_file", Page::Interface, Control::Line, 0, 0, 0, {}, {}, Text::InterfaceThemeFile,
         Text::InterfaceThemeFileHint, "", &C::themeFile},
        {"interface", "theme_hud", Page::Interface, Control::Choice, 0, 0, 0, {"same", "dark", "light"},
         {Text::InterfaceThemeSame, Text::InterfaceThemeDark, Text::InterfaceThemeLight}, Text::InterfaceGroupHud,
         Text::InterfaceThemeGroupHint, "", {&C::uiGroups, int(uitheme::Group::Hud)}},
        {"interface", "theme_chat", Page::Interface, Control::Choice, 0, 0, 0, {"same", "dark", "light"},
         {Text::InterfaceThemeSame, Text::InterfaceThemeDark, Text::InterfaceThemeLight}, Text::InterfaceGroupChat,
         Text::InterfaceThemeGroupHint, "", {&C::uiGroups, int(uitheme::Group::Chat)}},
        {"interface", "theme_items", Page::Interface, Control::Choice, 0, 0, 0, {"same", "dark", "light"},
         {Text::InterfaceThemeSame, Text::InterfaceThemeDark, Text::InterfaceThemeLight}, Text::InterfaceGroupItems,
         Text::InterfaceThemeGroupHint, "", {&C::uiGroups, int(uitheme::Group::Items)}},
        {"interface", "theme_trade", Page::Interface, Control::Choice, 0, 0, 0, {"same", "dark", "light"},
         {Text::InterfaceThemeSame, Text::InterfaceThemeDark, Text::InterfaceThemeLight}, Text::InterfaceGroupTrade,
         Text::InterfaceThemeGroupHint, "", {&C::uiGroups, int(uitheme::Group::Trade)}},
        {"interface", "theme_windows", Page::Interface, Control::Choice, 0, 0, 0, {"same", "dark", "light"},
         {Text::InterfaceThemeSame, Text::InterfaceThemeDark, Text::InterfaceThemeLight},
         Text::InterfaceGroupWindows, Text::InterfaceThemeGroupHint, "", {&C::uiGroups, int(uitheme::Group::Windows)}},
        {"interface", "theme_settings", Page::Interface, Control::Choice, 0, 0, 0, {"same", "dark", "light"},
         {Text::InterfaceThemeSame, Text::InterfaceThemeDark, Text::InterfaceThemeLight},
         Text::InterfaceGroupSettings, Text::InterfaceThemeGroupHint, "",
         {&C::uiGroups, int(uitheme::Group::Settings)}},
        // 3.0.18-beta.58
        {"interface", "uaui_motion", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},
         Text::InterfaceUauiMotion, Text::InterfaceUauiMotionHint, "", &C::uauiMotion},
        // 3.0.18-beta.61
        {"interface", "uaui_effects", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {},
         Text::InterfaceUauiEffects, Text::InterfaceUauiEffectsHint, "", &C::uauiEffects},
        // 3.0.18-beta.11: uaUI's components' window
        {"interface", "uaui_showcase", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceUauiShowcase, Text::InterfaceUauiShowcaseHint, "", &C::uauiShowcase},
        // 3.0.11-beta.41: the chat
        {"interface", "chat", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceChat,
         Text::InterfaceChatHint, "", &C::chat, kWithInterface},
        // 3.0.11-beta.40: the hotkeys' bar
        {"interface", "hotbar", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceHotbar,
         Text::InterfaceHotbarHint, "", &C::hotbar, kWithInterface},
        // 3.0.11-beta.70: the tracker - the pinned quests, way and items
        {"interface", "tracker", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceTracker,
         Text::InterfaceTrackerHint, "", &C::tracker, kWithInterface},
        // 3.0.11-beta.39: the party's panel
        {"interface", "party", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceParty,
         Text::InterfacePartyHint, "", &C::partyPanel, kWithInterface},
        // 3.0.11-beta.38: the target's card
        {"interface", "target", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceTarget,
         Text::InterfaceTargetHint, "", &C::targetCard, kWithInterface},
        // 3.0.11-beta.36: the character block - the game's own window, with bars, with rings
        {"interface", "character", Page::Interface, Control::Choice, 0, 0, 0, {"off", "bars", "rings"},
         {Text::InterfaceCharacterOff, Text::InterfaceCharacterBars, Text::InterfaceCharacterRings},
         Text::InterfaceCharacter, Text::InterfaceCharacterHint, "", &C::character, kWithInterface},
        // 3.0.21-beta.12: the 3D view's two icons in the character block's second row
        {"interface", "view3d_buttons", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceView3dButtons, Text::InterfaceView3dButtonsHint, "", &C::view3dButtons, kNotInClassic},
        // 3.0.27-beta.86: a new level's buttons beside the block in place of the game's «UP» pictures
        {"interface", "level_marks", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceLevelMarks, Text::InterfaceLevelMarksHint, "", &C::levelMarks, kNotInClassic},
        // 3.0.29-beta.90: the block folded to its circle
        {"interface", "circle_look", Page::Interface, Control::Choice, 0, 0, 0, {"plain", "orb", "arcs", "glass"},
         {Text::InterfaceCirclePlain, Text::InterfaceCircleOrb, Text::InterfaceCircleArcs, Text::InterfaceCircleGlass},
         Text::InterfaceCircle, Text::InterfaceCircleHint, "", &C::circleLook, kNotInClassic},
        {"interface", "circle_inside", Page::Interface, Control::Choice, 0, 0, 0, {"hero", "art"},
         {Text::InterfaceCircleHero, Text::InterfaceCircleArt}, Text::InterfaceCircleInside,
         Text::InterfaceCircleInsideHint, "", &C::circleInside, kNotInClassic},
        {"interface", "circle_hat", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceCircleHat, Text::InterfaceCircleHatHint, "", &C::circleHat, kNotInClassic},
        {"interface", "circle_numbers", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceCircleNumbers, Text::InterfaceCircleNumbersHint, "", &C::circleNumbers, kNotInClassic},
        // 3.0.27-beta.89: «Что дальше», the newcomer's card
        {"interface", "next_step", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::InterfaceNextStep, Text::InterfaceNextStepHint, "", &C::nextStep, kNotInClassic},
        // 3.0.11-beta.7: «Довідник» - Ctrl+F in the game
        {"interface", "reference", Page::Interface, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::InterfaceReference,
         Text::InterfaceReferenceHint, "", &C::referenceWindow, kNotInClassic},
        // 3.0.24-beta.2: Alt+O's «Просто / Повністю»
        {"interface", "settings_full", Page::Interface, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::SimpleFull,
         Text::SimpleFullHint, "", &C::settingsFull},
        // 3.0.3-beta.8: the game windows' panel in the game's picture - a section of its own («Панель вікон»)
        {"panel", "show", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::WindowsPanel,
         Text::WindowsPanelHint, "", &C::panelShow, kNotInClassic},
        {"panel", "layout", Page::Game, Control::Choice, 0, 0, 0, {"row", "column", "icons"},  // 3.0.3-beta.11: icons
         {Text::WindowsPanelRow, Text::WindowsPanelColumn, Text::WindowsPanelIcons}, Text::WindowsPanelLayout,
         Text::WindowsPanelLayoutHint, "", &C::panelLayout},
        {"panel", "size", Page::Game, Control::Slider, 50, 150, 5, {}, {}, Text::WindowsPanelSize,  // 3.0.21-beta.15
         Text::WindowsPanelSizeHint, " %", &C::panelSize, kClamp},
        {"panel", "opacity", Page::Game, Control::Slider, 40, 100, 10, {}, {}, Text::PanelOpacity,
         Text::PanelOpacityHint, " %", &C::panelOpacity, kClamp},
        // 3.0.4-beta.5: the camera - building maps as free as outdoors (a section of its own, «Камера»)
        {"camera", "indoor", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::CameraIndoor,
         Text::CameraIndoorHint, "", &C::cameraIndoor, kNotInClassic},
        // 3.0.4-beta.17: the camera no further out than the character is drawn (R-35N5QN)
        {"camera", "zoom_limit", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::CameraZoomLimit,
         Text::CameraZoomLimitHint, "", &C::cameraZoomLimit, kNotInClassic},
        // 3.0.11-beta.184 (R-ANMTEJ): the camera's zoom and tilt kept between the games
        {"camera", "remember", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::CameraRemember,
         Text::CameraRememberHint, "", &C::cameraRemember},
        // 3.0.13-beta.5 (the owner's pick 15 of «50 идей»): how near the horizon Shift tilts the camera
        {"camera", "tilt", Page::Game, Control::Choice, 0, 0, 0, {"game", "lower", "ground"},
         {Text::CameraTiltGame, Text::CameraTiltLower, Text::CameraTiltGround}, Text::CameraTilt,
         Text::CameraTiltHint, "", &C::cameraTilt},
        {"camera", "smooth", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::CameraSmooth,
         Text::CameraSmoothHint, "", &C::cameraSmooth, kNotInClassic},  // 3.0.27-beta.11 (RO Classic+ idea 19)
        {"camera", "even", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::CameraEven, Text::CameraEvenHint,
         "", &C::cameraEven},  // 3.0.28-beta.5
        {"camera", "portal_behind", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::CameraPortalBehind,
         Text::CameraPortalBehindHint, "", &C::portalBehind, kNotInClassic},  // 3.0.29-beta.67
        // 3.0.19-beta.10: the 3D view (Ctrl+Shift+V) - a section of its own, «3D-режим»
        {"view3d", "fov_first", Page::Game, Control::Slider, 50, 100, 5, {}, {}, Text::View3dFovFirst,
         Text::View3dFovFirstHint, "°", &C::view3dFovFirst, kClamp},
        {"view3d", "fov_behind", Page::Game, Control::Slider, 40, 90, 5, {}, {}, Text::View3dFovBehind,
         Text::View3dFovBehindHint, "°", &C::view3dFovBehind, kClamp},
        {"view3d", "mouse", Page::Game, Control::Slider, 25, 300, 25, {}, {}, Text::View3dMouse, Text::View3dMouseHint,
         " %", &C::view3dMouse, kClamp},
        // 3.0.19-beta.24: how far the 3D view sees (the game culls its world there; the haze whole)
        {"view3d", "distance", Page::Game, Control::Slider, 800, 1500, 100, {}, {}, Text::View3dDistance,
         Text::View3dDistanceHint, "", &C::view3dDistance, kClamp},
        // 3.0.19-beta.32 (the concept's decision 4): a dungeon's vault from its relief mirrored up
        {"view3d", "vault", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dVault,
         Text::View3dVaultHint, "", &E::caveVault},
        // 3.0.20-beta.52 (the owner's «делай 1-9», 5): a ceiling in the houses and the castles' halls
        {"view3d", "ceiling", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dCeiling,
         Text::View3dCeilingHint, "", &E::ceiling3d},
        // 3.0.20-beta.57 (R-J3GKD9): a house's other rooms hidden
        {"view3d", "one_room", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dOneRoom,
         Text::View3dOneRoomHint, "", &E::oneRoom3d},
        // 3.0.20-beta.54 (5, part 2): the map's own rock on a dungeon's vault
        {"view3d", "vault_rock", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dVaultRock,
         Text::View3dVaultRockHint, "", &E::vaultRock},
        // 3.0.24-beta.11 (core/cave_look): Comodo's cave - the rift, the crystals, the grotto
        {"view3d", "cave_rift", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dCaveRift,
         Text::View3dCaveRiftHint, "", &E::caveRift},
        {"view3d", "cave_crystals", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dCaveCrystals,
         Text::View3dCaveCrystalsHint, "", &E::caveCrystals},
        {"view3d", "cave_grotto", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dCaveGrotto,
         Text::View3dCaveGrottoHint, "", &E::caveGrotto},
        // 3.0.20-beta.56 (R-2BX4BG): the gaps of the models made for the view from above closed
        {"view3d", "close_gaps", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dCloseGaps,
         Text::View3dCloseGapsHint, "", &E::closeGaps},
        // 3.0.20-beta.70 (the owner's picks 1 and 2 of the camera's options)
        {"view3d", "camera_walls", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dCameraWalls,
         Text::View3dCameraWallsHint, "", &E::cameraWalls3d},
        {"view3d", "near_fade", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dNearFade,
         Text::View3dNearFadeHint, "", &E::nearFade3d},
        // 3.0.20-beta.71 (the owner's pick (a) of the interiors' options): a house's black blocks as its walls
        {"view3d", "room_walls", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dRoomWalls,
         Text::View3dRoomWallsHint, "", &E::roomWalls3d},
        // 3.0.20-beta.72 (the owner: the horizon wants details): far ranges along it
        {"view3d", "ranges", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dRanges,
         Text::View3dRangesHint, "", &E::skyRanges},
        // 3.0.22-beta.11 (the owner: «панорамы горизонта ... нарисовал это на видеокарте»): the region's land
        {"view3d", "panorama", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dPanorama,
         Text::View3dPanoramaHint, "", &E::skyPanorama},
        // 3.0.24-beta.58 (the owner 28.11: «K = 4, с подьемом»): the real horizon's far towns and castles raised by
        // distance (core realhz::raiseOf's k; 0 or 1: none) - the strip baked anew, its key holds it
        {"view3d", "far_landmarks", Page::Game, Control::Choice, 0, 4, 1, {"0", "2", "3", "4"},
         {Text::FarLandmarksOff, Text::FarLandmarks2, Text::FarLandmarks3, Text::FarLandmarks4},
         Text::View3dFarLandmarks, Text::View3dFarLandmarksHint, "", &E::farLandmarks},
        // 3.0.24-beta.62 (the owner: «всем»): the neighbouring maps in 3D past the map's edge (core/near_ring)
        {"view3d", "near_maps", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dNearMaps,
         Text::View3dNearMapsHint, "", &E::nearMaps},
        {"view3d", "near_maps_normal", Page::Game, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::View3dNearMapsNormal,
         Text::View3dNearMapsNormalHint, "", &E::nearMapsNormal},  // 3.0.27-beta.16 (RO Classic+ idea 21)
        {"view3d", "near_maps_light", Page::Game, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::View3dNearMapsLight,
         Text::View3dNearMapsLightHint, "", &C::nearMapsLight},  // 3.0.27-beta.95 (F175)
        {"view3d", "edge_land", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dEdgeLand,
         Text::View3dEdgeLandHint, "", &E::edgeLand},  // 3.0.27-beta.96 (F223)
        // 3.0.27-beta.69: the next map's world read while the player walks to its portal (core/next_map)
        {"view3d", "next_map_ahead", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dNextMapAhead,
         Text::View3dNextMapAheadHint, "", &E::nextMapAhead},
        // 3.0.24-beta.74 (the owner: «чтобы их было видно на каждой карте»): the airships in the sky (core/airships)
        {"view3d", "airships", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dAirships,
         Text::View3dAirshipsHint, "", &E::airships},
        // 3.0.24-beta.131 (the owner: «в море корабли плавать должны, а в озерах лодки»): core/vessels
        {"view3d", "sea_ships", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dSeaShips,
         Text::View3dSeaShipsHint, "", &E::seaShips},
        {"view3d", "lake_boats", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dLakeBoats,
         Text::View3dLakeBoatsHint, "", &E::lakeBoats},
        // 3.0.24-beta.78 (the owner: «дымку надо убрать»): the far land under the horizon, the haze off by it
        {"view3d", "world_bend", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dWorldBend,
         Text::View3dWorldBendHint, "", &E::worldBend},
        {"view3d", "haze", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dHaze,
         Text::View3dHazeHint, "", &E::view3dHaze},
        // 3.0.24-beta.79 (the owner: «стыки между картами ... некрасиво»): the neighbours' borders by the seams eased
        {"view3d", "ease_seams", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dEaseSeams,
         Text::View3dEaseSeamsHint, "", &E::easeSeams},
        // 3.0.27-beta.8 (the owner 16.12 «а»: RO Classic+'s seam table): the neighbours placed by their portals
        {"view3d", "seams_by_portals", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dSeamsByPortals,
         Text::View3dSeamsByPortalsHint, "", &E::seamsByPortals},
        // 3.0.24-beta.159 (R-SC9HX6 «два Геффена»): a field's painted copy of the town beside it hidden, the town shown
        {"view3d", "real_towns", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dRealTowns,
         Text::View3dRealTownsHint, "", &E::realTowns},
        // 3.0.24-beta.80 (the owner: «посмотри на нарисованную карту мира»): the next maps, the world map's sea
        {"view3d", "far_maps", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dFarMaps,
         Text::View3dFarMapsHint, "", &E::farMaps},
        // 3.0.24-beta.155 (R-PE6GJP): the next maps' land in their own pictures, small
        {"view3d", "far_textures", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dFarTextures,
         Text::View3dFarTexturesHint, "", &E::farTextures},
        {"view3d", "world_sea", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dWorldSea,
         Text::View3dWorldSeaHint, "", &E::worldSea},
        // 3.0.24-beta.129: the map's water ours, one flat sea with its neighbours'
        {"view3d", "one_sea", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dOneSea,
         Text::View3dOneSeaHint, "", &E::oneSea},
        // 3.0.24-beta.96: a check - one part of the 3D world left out (the debug page)
        {"view3d", "hide_part", Page::Debug, Control::Choice, 0, 6, 1, {"0", "1", "2", "3", "4", "5", "6"},
         {Text::HidePartNone, Text::HidePartRing, Text::HidePartOutskirts, Text::HidePartTheirWater,
          Text::HidePartOurWater, Text::HidePartFrame, Text::HidePartFarModels},
         Text::View3dHidePart, Text::View3dHidePartHint, "", &E::hidePart},
        // 3.0.19-beta.33 (the owner: «я так траву в 3д и не увидел»): the grass as blades in the world
        {"view3d", "grass", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dGrass,
         Text::View3dGrassHint, "", &E::grass3d},
        // 3.0.19-beta.40 (the owner's «делаем все по порядку»): the weather as particles in the world
        {"view3d", "weather", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dWeather,
         Text::View3dWeatherHint, "", &E::weather3d},
        // 3.0.20-beta.49 (the owner's «делай 1-9», 3): the 3D sky's parts, each its own switch
        {"view3d", "stars", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dStars,
         Text::View3dStarsHint, "", &E::skyStars},
        {"view3d", "moon", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dMoon,
         Text::View3dMoonHint, "", &E::skyMoon},
        {"view3d", "dawn", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dDawn,
         Text::View3dDawnHint, "", &E::skyDawn},
        // 3.0.20-beta.50 (the owner's «делай 1-9», 2): real shadows, off at first (a trial till 3.0.26-beta.31)
        {"view3d", "shadows", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dShadows,
         Text::View3dShadowsHint, "", &E::sunShadows3d},
        // 3.0.20-beta.51 (the owner's «делай 1-9», 4): fuller crowns, off at first
        {"view3d", "dense_crowns", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dDenseCrowns,
         Text::View3dDenseCrownsHint, "", &E::denseCrowns},
        // 3.0.20-beta.73 (the owner: the trees are primitive from the eyes' level): a body for the crowns, a trial
        {"view3d", "crown_volume", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dCrownVolume,
         Text::View3dCrownVolumeHint, "", &E::crownVolume},
        // 3.0.19-beta.36 (the concept's threat's arc): a red arc on the side one out of sight hits from
        {"view3d", "threat", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dThreat,
         Text::View3dThreatHint, "", &C::view3dThreat},
        // 3.0.24-beta.116 (the 3D combat concept: «уголки или кольцо… выбор в настройках»): the crosshair's look
        {"view3d", "crosshair", Page::Game, Control::Choice, 0, 0, 0, {"corners", "ring"},
         {Text::View3dCrosshairCorners, Text::View3dCrosshairRing}, Text::View3dCrosshair, Text::View3dCrosshairHint,
         "", &C::view3dCrosshair},
        // 3.0.24-beta.118 (the 3D combat concept, piles «как справа»): monsters in one cell drawn apart, on
        {"view3d", "fan", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dFan, Text::View3dFanHint,
         "", &C::view3dFan},
        // 3.0.19-beta.36 (the owner: «автонаводка на мобов раздражает»): the crosshair's pull, off
        {"view3d", "aim_pull", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dAimPull,
         Text::View3dAimPullHint, "", &C::view3dAimPull},
        // 3.0.19-beta.39 (the owner's «делаем все по порядку»): standing, the character turned where the camera looks
        {"view3d", "face", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dFace, Text::View3dFaceHint,
         "", &C::view3dFace},
        // 3.0.19-beta.54 (the owner: «может персонажа по центру поставить в 3д?»): behind, the camera over the shoulder
        {"view3d", "shoulder", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dShoulder,
         Text::View3dShoulderHint, "", &C::view3dShoulder},
        // 3.0.20-beta.4 (stage 2b of «Модели нашим рендером»): the game's still models by the renderer
        {"view3d", "own_models", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dOwnModels,
         Text::View3dOwnModelsHint, "", &C::view3dOwnModels},
        // 3.0.19-beta.42 (the owner's «делаем все по порядку»: the speed): the game's far ground cells less often
        {"view3d", "fast_ground", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dFastGround,
         Text::View3dFastGroundHint, "", &C::view3dFastGround},
        // 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 1 - the cinema camera): the free camera's speed and smoothness
        {"view3d", "free_speed", Page::Game, Control::Slider, 10, 300, 10, {}, {}, Text::View3dFreeSpeed,
         Text::View3dFreeSpeedHint, " %", &C::view3dFreeSpeed, kClamp},
        {"view3d", "free_smooth", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dFreeSmooth,
         Text::View3dFreeSmoothHint, "", &C::view3dFreeSmooth},
        // 3.0.24-beta.127: the view behind and from the eyes following the mouse evenly
        {"view3d", "mouse_smooth", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::View3dMouseSmooth,
         Text::View3dMouseSmoothHint, "", &C::view3dMouseSmooth},
        // 3.0.4-beta.6: the time left on the buff icons
        {"buffs", "timers", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::BuffTimers,
         Text::BuffTimersHint, "", &C::buffTimers, kNotInClassic},
        {"buffs", "eaten", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::BuffEaten,  // 3.0.29-beta.1
         Text::BuffEatenHint, "", &C::buffEaten},
        // 3.0.4-beta.3: notifications while the game is behind other windows - a section of its own («Сповіщення»)
        {"notify", "on", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyOn, Text::NotifyOnHint, "",
         &N::on},
        {"notify", "whisper", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyWhisper,
         Text::NotifyKindHint, "", &N::whisper},
        {"notify", "party", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyParty,
         Text::NotifyKindHint, "", &N::party},
        {"notify", "trade", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyTrade,
         Text::NotifyKindHint, "", &N::trade},
        {"notify", "guild", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyGuild,
         Text::NotifyKindHint, "", &N::guild},
        {"notify", "friend", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyFriend,
         Text::NotifyKindHint, "", &N::friendAsk},
        {"notify", "death", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyDeath,
         Text::NotifyKindHint, "", &N::death},
        // 3.0.7-beta.6 (the user chose 1, 5, 6, 7, 8, 9, 10 «и чтобы это в конфигураторе настраивалось»)
        {"notify", "attack", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyAttack,
         Text::NotifyAttackHint, "", &N::attack},
        // 3.0.7-beta.7 (the user: «надо сделать чтобы когда хп и сп восстановились»)
        {"notify", "recovered", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyRecovered,
         Text::NotifyRecoveredHint, "", &N::recovered},
        {"notify", "recovered_percent", Page::Game, Control::Slider, kRecoveredLeast, kRecoveredMost, 5, {}, {},
         Text::NotifyRecoveredPercent, Text::NotifyRecoveredPercentHint, " %", &N::recoveredPercent, kClamp},
        {"notify", "buff_ending", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyBuffEnding,
         Text::NotifyBuffEndingHint, "", &N::buffEnding},
        {"notify", "buff_seconds", Page::Game, Control::Slider, kBuffSecondsLeast, kBuffSecondsMost, 1, {}, {},
         Text::NotifyBuffSeconds, Text::NotifyBuffSecondsHint, " s", &N::buffSeconds, kClamp},
        {"notify", "party_death", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyPartyDeath,
         Text::NotifyPartyDeathHint, "", &N::partyDeath},
        {"notify", "party_low_hp", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyPartyLowHp,
         Text::NotifyPartyLowHpHint, "", &N::partyLowHp},
        {"notify", "party_hp", Page::Game, Control::Slider, kPartyHpLeast, kPartyHpMost, 5, {}, {},
         Text::NotifyPartyHp, Text::NotifyPartyHpHint, " %", &N::partyHp, kClamp},
        {"notify", "party_chat", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyPartyChat,
         Text::NotifyChatHint, "", &N::partyChat},
        {"notify", "guild_chat", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyGuildChat,
         Text::NotifyChatHint, "", &N::guildChat},
        {"notify", "mention", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyMention,
         Text::NotifyMentionHint, "", &N::mention},
        {"notify", "disconnect", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyDisconnect,
         Text::NotifyDisconnectHint, "", &N::disconnect},
        {"notify", "sound", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifySound,
         Text::NotifySoundHint, "", &N::sound},
        // 3.0.9-beta.4: the developer answered a report
        {"notify", "report_answer", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::NotifyAnswer,
         Text::NotifyAnswerHint, "", &N::reportAnswer},
        {"renderer", "bridge", Page::Render, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::RenderBridge,
         Text::RenderBridgeHint, "", &C::bridge, kNextStart},
        // 2.12: Direct3D 11 without the risky parts, also by itself after two failed starts (core/safe_mode)
        // 3.0.19-beta.9 (R-T8FGMM): a laptop's two cards - the frames through the one the screen hangs off
        {"renderer", "cross_present", Page::Render, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::RenderCrossPresent,
         Text::RenderCrossPresentHint, "", &C::crossPresent},
        // 3.0.27-beta.9 (#290, RO Classic+'s gpuprio.c): the 64-bit renderer first at the card, the game in front
        {"renderer", "gpu_priority", Page::Render, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::RenderGpuPriority,
         Text::RenderGpuPriorityHint, "", &C::gpuPriority},
        {"renderer", "safe_mode", Page::Render, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::RenderSafeMode,
         Text::RenderSafeModeHint, "", &C::safeMode, kNextStart},
        {"renderer", "remix", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::RenderRemix,
         Text::RenderRemixHint, "", &C::remix, kNextStart},
        {"quality", "super_light", Page::Quality, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::QualitySuperLight,
         Text::QualitySuperLightHint, "", &C::superLight},  // 2.5.20: first - over the rest of the page
        {"display", "high_resolution", Page::Quality, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::QualityHighRes,
         Text::QualityHighResHint, "", &C::highResolution},
        {"quality", "render_scale", Page::Quality, Control::Slider, 50, 200, 10, {}, {}, Text::QualityRenderScale,
         Text::QualityRenderScaleHint, " %", &C::renderScale},
        {"quality", "finer", Page::Quality, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::QualityFiner,
         Text::QualityFinerHint, "", &C::finer},  // 3.0.28-beta.3
        {"quality", "world_scale", Page::Quality, Control::Slider, 50, 100, 5, {}, {}, Text::QualityWorldScale,
         Text::QualityWorldScaleHint, " %", &C::worldScale},  // 2.5.16
        {"quality", "full_colour", Page::Quality, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::QualityFullColour,
         Text::QualityFullColourHint, "", &C::fullColour},  // 2.5.18
        {"quality", "batch_ground", Page::Quality, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::QualityBatchGround,
         Text::QualityBatchGroundHint, "", &C::batchGround},  // 3.0.19-beta.50
        {"quality", "sharpen", Page::Quality, Control::Slider, 0, 100, 5, {}, {}, Text::QualitySharpen,
         Text::QualitySharpenHint, "", &C::sharpen},
        {"display", "ui_filter", Page::Quality, Control::Choice, 0, 0, 0, {"sharp", "smooth"},
         {Text::UiSharp, Text::UiSmooth}, Text::QualityUiFilter, Text::QualityUiFilterHint, "", &C::uiFilter},
        {"display", "hdr", Page::Quality, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::QualityHdr,
         Text::QualityHdrHint, "", &C::hdr, kNextStart},
        // 3.0.26-beta.20 (R-WCCPRM): how much brighter than white the brightest places go in HDR
        {"display", "hdr_highlights", Page::Quality, Control::Slider, 0, 100, 10, {}, {}, Text::QualityHdrHighlights,
         Text::QualityHdrHighlightsHint, " %", &C::hdrHighlights},
        {"display", "ui_native", Page::Quality, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::QualityUiNative,
         Text::QualityUiNativeHint, "", &C::uiNative, kNextStart},
        {"display", "crisp_text", Page::Quality, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::QualityCrispText,
         Text::QualityCrispTextHint, "", &C::crispText},
        {"display", "crisp_numbers", Page::Quality, Control::Check, 0, 1, 1, {"0", "1"}, {},  // 3.0.18-beta.178
         Text::QualityCrispNumbers, Text::QualityCrispNumbersHint, "", &C::crispNumbers},
        {"display", "number_style", Page::Quality, Control::Choice, 0, 0, 0, {"game", "bold", "gold"},  // .25-beta.25
         {Text::QualityNumberStyleGame, Text::QualityNumberStyleBold, Text::QualityNumberStyleGold},
         Text::QualityNumberStyle, Text::QualityNumberStyleHint, "", &C::numberStyle, kNotInClassic},
        {"display", "window_art", Page::Quality, Control::Choice, 0, 0, 0, {"xbr", "ai", "pixels"},
         {Text::WindowArtXbr, Text::WindowArtAi, Text::WindowArtPixels}, Text::QualityWindowArt,
         Text::QualityWindowArtHint, "", &C::windowArt},
        {"display", "dpi_aware", Page::Quality, Control::Choice, 0, 0, 0, {"auto", "1", "0"},  // 3.0.22-beta.6
         {Text::DpiAwareAuto, Text::DpiAwareOn, Text::DpiAwareOff}, Text::QualityDpiAware, Text::QualityDpiAwareHint,
         "", &C::dpiAware, kNextStart},
        {"quality", "dlss", Page::Smoothing, Control::Choice, 0, 0, 0,
         {"off", "dlaa", "quality", "balanced", "performance", "ultra", "custom"},
         {Text::SmoothOff, Text::DlssDlaa, Text::DlssQuality, Text::DlssBalanced, Text::DlssPerformance,
          Text::DlssUltra, Text::DlssCustom},
         Text::SmoothDlss, Text::SmoothDlssHint, "", &C::dlss, kNextStart},
        // 2.4.2: DLSS at the player's own size and its network
        {"quality", "dlss_scale", Page::Smoothing, Control::Slider, 33, 100, 1, {}, {}, Text::DlssScale,
         Text::DlssScaleHint, " %", &C::dlssScale, kNextStart},
        {"quality", "dlss_width", Page::Smoothing, Control::Number, 0, 16384, 1, {}, {}, Text::DlssWidth,
         Text::DlssSizeHint, "", &C::dlssWidth, kNextStart},
        {"quality", "dlss_height", Page::Smoothing, Control::Number, 0, 16384, 1, {}, {}, Text::DlssHeight,
         Text::DlssSizeHint, "", &C::dlssHeight, kNextStart},
        {"quality", "dlss_model", Page::Smoothing, Control::Choice, 0, 0, 0, {"auto", "k", "j", "l", "m"},
         {Text::DlssModelAuto, Text::DlssModelK, Text::DlssModelJ, Text::DlssModelL, Text::DlssModelM},
         Text::DlssModel, Text::DlssModelHint, "", &C::dlssModel, kNextStart},
        {"quality", "dlss_wait", Page::Smoothing, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::DlssWait,
         Text::DlssWaitHint, "", &C::dlssWait, kNextStart},  // 3.0.27-beta.95 (F174)
        {"quality", "taa", Page::Smoothing, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::SmoothTaa,
         Text::SmoothTaaHint, "", &C::taa},
        {"quality", "msaa", Page::Smoothing, Control::Choice, 0, 0, 0, {"0", "2", "4", "8"},
         {Text::SmoothOff, Text::Factor2, Text::Factor4, Text::Factor8}, Text::SmoothMsaa, Text::SmoothMsaaHint, "",
         &C::msaa},
        {"quality", "alpha_to_coverage", Page::Smoothing, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::SmoothA2c,
         Text::SmoothA2cHint, "", &C::alphaToCoverage},
        {"quality", "anisotropy", Page::Smoothing, Control::Choice, 0, 0, 0, {"0", "2", "4", "8", "16"},
         {Text::SmoothOff, Text::Factor2, Text::Factor4, Text::Factor8, Text::Factor16}, Text::SmoothAniso,
         Text::SmoothAnisoHint, "", &C::anisotropy},
        {"effects", "smooth_light", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSmoothLight,
         Text::FxSmoothLightHint, "", &E::smoothLight},
        {"effects", "torch", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxTorch, Text::FxTorchHint,
         "", &E::torch},
        {"effects", "torch_flame", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxTorchFlame,
         Text::FxTorchFlameHint, "", &E::torchFlame},
        {"effects", "torch_brightness", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxTorchBrightness,
         Text::FxTorchBrightnessHint, " %", &E::torchBrightness},
        {"effects", "torch_glow", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxTorchGlow,
         Text::FxTorchGlowHint, " %", &E::torchGlow},
        {"effects", "torch_light", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxTorchLight,
         Text::FxTorchLightHint, " %", &E::torchLight},
        {"effects", "torch_flicker", Page::Effects, Control::Slider, 0, 100, 10, {}, {}, Text::FxTorchFlicker,
         Text::FxTorchFlickerHint, " %", &E::torchFlicker},
        // 3.0.16-beta.16: the torches' and the lamps' shadows (core/point_shadows.hpp)
        {"effects", "torch_shadows", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxTorchShadows,
         Text::FxTorchShadowsHint, "", &E::torchShadows},
        {"effects", "torch_shadows_strength", Page::Effects, Control::Slider, 0, 100, 10, {}, {},
         Text::FxTorchShadowsStrength, Text::FxTorchShadowsStrengthHint, " %", &E::torchShadowsStrength},
        {"effects", "torch_leaf_light", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxTorchLeafLight, Text::FxTorchLeafLightHint, "", &E::torchLeafLight},  // 3.0.16-beta.30
        {"effects", "smoke", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSmoke, Text::FxSmokeHint,
         "", &E::smoke},
        {"effects", "smoke_density", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxSmokeDensity,
         Text::FxSmokeDensityHint, " %", &E::smokeDensity},
        {"effects", "lamps", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxLamps, Text::FxLampsHint,
         "", &E::lamps},
        {"effects", "lamps_light", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxLampsLight,
         Text::FxLampsLightHint, " %", &E::lampsLight},
        {"effects", "ao", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxAo, Text::FxAoHint, "",
         &E::ao},
        {"effects", "ao_strength", Page::Effects, Control::Slider, 0, 100, 10, {}, {}, Text::FxAoStrength,
         Text::FxAoStrengthHint, " %", &E::aoStrength},
        {"effects", "ao_size", Page::Effects, Control::Slider, 0, 100, 10, {}, {}, Text::FxAoSize, Text::FxAoSizeHint,
         " %", &E::aoSize},
        {"effects", "glow", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGlow, Text::FxGlowHint,
         "", &E::glow},
        {"effects", "glow_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxGlowStrength,
         Text::FxGlowStrengthHint, " %", &E::glowStrength},
        {"effects", "glow_size", Page::Effects, Control::Slider, 0, 100, 10, {}, {}, Text::FxGlowSize,
         Text::FxGlowSizeHint, " %", &E::glowSize},
        {"effects", "glow_light", Page::Effects, Control::Slider, 0, 100, 10, {}, {}, Text::FxGlowLight,
         Text::FxGlowLightHint, " %", &E::glowLight},
        {"effects", "fire_light", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxFireLight,
         Text::FxFireLightHint, "", &E::fireLight},
        {"effects", "fire_light_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxFireLightStrength, Text::FxFireLightStrengthHint, " %", &E::fireLightStrength},
        {"effects", "skill_colours", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSkillColours,
         Text::FxSkillColoursHint, "", &E::skillColours},
        {"effects", "light_orbs", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxLightOrbs,
         Text::FxLightOrbsHint, "", &E::lightOrbs},  // 2.7.25: a part of fire_light
        {"effects", "aura", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxAura, Text::FxAuraHint,
         "", &E::aura},
        {"effects", "crowd_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxCrowdEffects,
         Text::FxCrowdEffectsHint, "", &E::crowdEffects},  // 3.0.13-beta.20
        {"effects", "mage_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxMage,
         Text::FxMageHint, "", &E::mageEffects},  // 3.0.15-beta.11
        {"effects", "mage_casting", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMageCasting,
         Text::FxMageCastingHint, "", &E::mageCasting},
        {"effects", "mage_fire", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMageFire,
         Text::FxMageFireHint, "", &E::mageFire},
        {"effects", "mage_water", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMageWater,
         Text::FxMageWaterHint, "", &E::mageWater},
        {"effects", "mage_wind", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMageWind,
         Text::FxMageWindHint, "", &E::mageWind},
        {"effects", "mage_earth", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMageEarth,
         Text::FxMageEarthHint, "", &E::mageEarth},
        {"effects", "mage_spirit", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMageSpirit,
         Text::FxMageSpiritHint, "", &E::mageSpirit},
        {"effects", "mage_soft", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMageSoft,
         Text::FxMageSoftHint, "", &E::mageSoft},  // 3.0.16-beta.27
        {"effects", "crisp_storm_gust", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxCrispStormGust, Text::FxCrispStormGustHint, "", &E::crispStormGust},  // 3.0.18-beta.181
        {"effects", "sword_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxSword,
         Text::FxSwordHint, "", &E::swordEffects},  // 3.0.15-beta.12
        {"effects", "acolyte_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxAcolyte,
         Text::FxAcolyteHint, "", &E::acolyteEffects},  // 3.0.15-beta.12
        {"effects", "archer_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxArcher,
         Text::FxArcherHint, "", &E::archerEffects},  // 3.0.15-beta.12
        {"effects", "thief_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxThief,
         Text::FxThiefHint, "", &E::thiefEffects},  // 3.0.15-beta.12
        {"effects", "merchant_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxMerchant,
         Text::FxMerchantHint, "", &E::merchantEffects},  // 3.0.15-beta.12
        {"effects", "other_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxOther,
         Text::FxOtherHint, "", &E::otherEffects},  // 3.0.15-beta.12
        {"effects", "hit_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxHit,
         Text::FxHitHint, "", &E::hitEffects},  // 3.0.16-beta.1
        {"effects", "item_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxItem,
         Text::FxItemHint, "", &E::itemEffects},  // 3.0.16-beta.1
        {"effects", "status_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxStatus,
         Text::FxStatusHint, "", &E::statusEffects},  // 3.0.16-beta.1
        {"effects", "travel_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxTravel,
         Text::FxTravelHint, "", &E::travelEffects},  // 3.0.16-beta.1
        {"effects", "monster_effects", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxMonster,
         Text::FxMonsterHint, "", &E::monsterEffects},  // 3.0.16-beta.1
        {"effects", "silhouette", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxSilhouette,
         Text::FxSilhouetteHint, "", &E::silhouette},  // 3.0.13-beta.30
        {"effects", "aura_portals", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxAuraPortals,
         Text::FxAuraPortalsHint, "", &E::auraPortals},  // 3.0.13-beta.15
        {"effects", "aura_brightness", Page::Effects, Control::Slider, 0, 100, 10, {}, {}, Text::FxAuraBrightness,
         Text::FxAuraBrightnessHint, " %", &E::auraBrightness},
        {"effects", "skills_soft", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSkillsSoft,
         Text::FxSkillsSoftHint, "", &E::skillsSoft},
        {"effects", "skill_brightness", Page::Effects, Control::Slider, 0, 100, 5, {}, {}, Text::FxSkillBrightness,
         Text::FxSkillBrightnessHint, " %", &E::skillBrightness},
        {"effects", "fireflies", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxFireflies,
         Text::FxFirefliesHint, "", &E::fireflies},
        {"effects", "fireflies_brightness", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxFirefliesBrightness, Text::FxFirefliesBrightnessHint, " %", &E::firefliesBrightness},
        {"effects", "firefly_dots", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxFireflyDots,
         Text::FxFireflyDotsHint, "", &E::fireflyDots},  // 3.0.7-beta.3: a part of fireflies
        {"effects", "map_glows", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMapGlows,
         Text::FxMapGlowsHint, "", &E::mapGlows},
        {"effects", "map_glows_brightness", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxMapGlowsBrightness, Text::FxMapGlowsBrightnessHint, " %", &E::mapGlowsBrightness},
        {"effects", "map_glow_orbs", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMapGlowOrbs,
         Text::FxMapGlowOrbsHint, "", &E::mapGlowOrbs},  // 3.0.7-beta.1: a part of map_glows
        {"effects", "rays", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxRays, Text::FxRaysHint,
         "", &E::rays},
        {"effects", "rays_brightness", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxRaysBrightness,
         Text::FxRaysBrightnessHint, " %", &E::raysBrightness},
        {"effects", "lava", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxLava, Text::FxLavaHint,
         "", &E::lava},
        {"effects", "lava_brightness", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxLavaBrightness,
         Text::FxLavaBrightnessHint, " %", &E::lavaBrightness},
        {"effects", "actor_shadows", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxActorShadows,
         Text::FxActorShadowsHint, "", &E::actorShadows},
        {"effects", "actor_shadows_strength", Page::Effects, Control::Slider, 0, 100, 5, {}, {},
         Text::FxActorShadowsStrength, Text::FxActorShadowsStrengthHint, " %", &E::actorShadowsStrength},
        {"effects", "actor_shadows_spot", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxActorShadowsSpot, Text::FxActorShadowsSpotHint, "", &E::actorShadowsSpot},  // 2.6.15
        {"effects", "heat", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxHeat, Text::FxHeatHint,
         "", &E::heat},
        {"effects", "heat_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxHeatStrength,
         Text::FxHeatStrengthHint, " %", &E::heatStrength},
        {"effects", "portals", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxPortals,
         Text::FxPortalsHint, "", &E::portals},
        {"effects", "portals_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxPortalsStrength,
         Text::FxPortalsStrengthHint, " %", &E::portalsStrength},
        {"effects", "portal_new", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxPortalNew,
         Text::FxPortalNewHint, "", &E::portalNew},  // 2.7.48: a part of portals
        {"effects", "weather", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxWeather,
         Text::FxWeatherHint, "", &E::weather},
        {"effects", "weather_amount", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxWeatherAmount,
         Text::FxWeatherAmountHint, " %", &E::weatherAmount},
        {"effects", "anime", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxAnime, Text::FxAnimeHint,
         "", &E::anime},  // 3.0.29-beta.4
        {"effects", "anime_drawn", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxAnimeDrawn,
         Text::FxAnimeDrawnHint, "", &E::animeDrawn},  // 3.0.29-beta.8
        {"effects", "anime_hand", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxAnimeHand,
         Text::FxAnimeHandHint, "", &E::animeHand},  // 3.0.29-beta.13
        {"effects", "anime_paving", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxAnimePaving,
         Text::FxAnimePavingHint, "", &E::animePaving},
        {"effects", "anime_water", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxAnimeWater,
         Text::FxAnimeWaterHint, "", &E::animeWater},  // 3.0.29-beta.10
        {"effects", "anime_leaves", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxAnimeLeaves,
         Text::FxAnimeLeavesHint, "", &E::animeLeaves},
        {"effects", "anime_lines", Page::Effects, Control::Slider, 0, 100, 10, {}, {}, Text::FxAnimeLines,
         Text::FxAnimeLinesHint, " %", &E::animeLines},
        {"effects", "grade", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGrade, Text::FxGradeHint,
         "", &E::grade},
        {"effects", "grade_saturation", Page::Effects, Control::Slider, 0, 200, 5, {}, {}, Text::FxGradeSaturation,
         Text::FxGradeSaturationHint, " %", &E::gradeSaturation},
        {"effects", "grade_contrast", Page::Effects, Control::Slider, 50, 150, 2, {}, {}, Text::FxGradeContrast,
         Text::FxGradeContrastHint, " %", &E::gradeContrast},
        {"effects", "grade_brightness", Page::Effects, Control::Slider, 50, 150, 2, {}, {}, Text::FxGradeBrightness,
         Text::FxGradeBrightnessHint, " %", &E::gradeBrightness},
        {"effects", "grade_warmth", Page::Effects, Control::Slider, 0, 100, 5, {}, {}, Text::FxGradeWarmth,
         Text::FxGradeWarmthHint, " %", &E::gradeWarmth},
        {"effects", "grade_vignette", Page::Effects, Control::Slider, 0, 100, 5, {}, {}, Text::FxGradeVignette,
         Text::FxGradeVignetteHint, " %", &E::gradeVignette},
        {"effects", "foliage", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxFoliage,
         Text::FxFoliageHint, "", &E::foliage},
        {"effects", "foliage_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxFoliageStrength,
         Text::FxFoliageStrengthHint, " %", &E::foliageStrength},
        {"effects", "soft_particles", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSoftParticles,
         Text::FxSoftParticlesHint, "", &E::softParticles},
        {"effects", "rim_light", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxRimLight,
         Text::FxRimLightHint, "", &E::rimLight},
        {"effects", "rim_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxRimStrength,
         Text::FxRimStrengthHint, " %", &E::rimStrength},
        {"effects", "motes", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMotes,
         Text::FxMotesHint, "", &E::motes},
        {"effects", "motes_amount", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxMotesAmount,
         Text::FxMotesAmountHint, " %", &E::motesAmount},
        {"effects", "relief", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxRelief,
         Text::FxReliefHint, "", &E::relief},
        {"effects", "relief_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxReliefStrength,
         Text::FxReliefStrengthHint, " %", &E::reliefStrength},
        {"effects", "floor_reflections", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxFloorReflections, Text::FxFloorReflectionsHint, "", &E::floorReflections},
        {"effects", "floor_reflect_strength", Page::Effects, Control::Slider, 0, 100, 5, {}, {},
         Text::FxFloorReflectStrength, Text::FxFloorReflectStrengthHint, " %", &E::floorReflectStrength},
        {"effects", "shafts", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxShafts,
         Text::FxShaftsHint, "", &E::shafts},
        {"effects", "shafts_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxShaftsStrength,
         Text::FxShaftsStrengthHint, " %", &E::shaftsStrength},
        {"effects", "shafts_lamps", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxShaftsLamps,
         Text::FxShaftsLampsHint, "", &E::shaftsLamps},  // 3.0.7-beta.5: a part of shafts
        {"effects", "day_cycle", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxDayCycle,
         Text::FxDayCycleHint, "", &E::dayCycle},
        {"effects", "hallucination_wave", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxHallucinationWave, Text::FxHallucinationWaveHint, "", &E::hallucinationWave},  // 3.0.16-beta.37
        {"effects", "bloom", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxBloom,
         Text::FxBloomHint, "", &E::bloom},
        {"effects", "bloom_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxBloomStrength,
         Text::FxBloomStrengthHint, " %", &E::bloomStrength},
        {"effects", "region_looks", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxRegionLooks,
         Text::FxRegionLooksHint, "", &E::regionLooks},
        {"effects", "region_looks_strength", Page::Effects, Control::Slider, 0, 100, 10, {}, {},
         Text::FxRegionLooksStrength, Text::FxRegionLooksStrengthHint, " %", &E::regionLooksStrength},
        {"effects", "footprints", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxFootprints,
         Text::FxFootprintsHint, "", &E::footprints},
        {"effects", "storms", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxStorms,
         Text::FxStormsHint, "", &E::storms},
        {"effects", "grass", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGrass,
         Text::FxGrassHint, "", &E::grass},
        {"effects", "grass_amount", Page::Effects, Control::Slider, 0, 100, 5, {}, {}, Text::FxGrassAmount,
         Text::FxGrassAmountHint, " %", &E::grassAmount},
        {"effects", "skill_sparks", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSkillSparks,
         Text::FxSkillSparksHint, "", &E::skillSparks},
        {"effects", "skill_sparks_amount", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxSkillSparksAmount, Text::FxSkillSparksAmountHint, " %", &E::skillSparksAmount},
        {"effects", "map_fade", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMapFade,
         Text::FxMapFadeHint, "", &E::mapFade},
        {"effects", "no_game_fog", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxNoGameFog,
         Text::FxNoGameFogHint, "", &E::noGameFog},  // 2.6.10
        {"effects", "no_server_night", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxNoServerNight,
         Text::FxNoServerNightHint, "", &E::noServerNight},  // 2.6.13
        {"effects", "fix_negative", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxFixNegative,
         Text::FxFixNegativeHint, "", &E::fixNegative},  // 3.0.18-beta.229
        {"effects", "fix_glow_square", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxFixGlowSquare,
         Text::FxFixGlowSquareHint, "", &E::fixGlowSquare},  // 3.0.24-beta.146
        {"effects", "fix_assumptio_glow", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxFixAssumptioGlow, Text::FxFixAssumptioGlowHint, "", &E::fixAssumptioGlow},  // 3.0.26-beta.24
        {"effects", "fix_shields", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxFixShields,
         Text::FxFixShieldsHint, "", &E::fixShields},  // 3.0.29-beta.70
        {"effects", "moon_light", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMoonLight,
         Text::FxMoonLightHint, "", &E::moonLight},  // 2.7.18
        {"effects", "moon_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxMoonStrength,
         Text::FxMoonStrengthHint, " %", &E::moonStrength},
        {"effects", "fireflies_light", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxFirefliesLight,
         Text::FxFirefliesLightHint, "", &E::firefliesLight},  // 2.7.18: a part of night_fireflies
        {"effects", "moon_beams", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMoonBeams,
         Text::FxMoonBeamsHint, "", &E::moonBeams},  // 2.7.20: a part of moon_light
        {"effects", "round_light", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxRoundLight,
         Text::FxRoundLightHint, "", &E::roundLight},
        {"effects", "ripples", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxRipples,
         Text::FxRipplesHint, "", &E::ripples},
        {"effects", "glint", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGlint,
         Text::FxGlintHint, "", &E::glint},
        {"effects", "hit_flash", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxHitFlash,
         Text::FxHitFlashHint, "", &E::hitFlash},
        {"effects", "death_flash", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxDeathFlash,
         Text::FxDeathFlashHint, "", &E::deathFlash},  // 3.0.16-beta.7
        // 3.0.16-beta.13: the body's tints (.14: the afterimages gone - the owner: «убери»)
        {"effects", "body_tints", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxBodyTints,
         Text::FxBodyTintsHint, "", &E::bodyTints},
        {"effects", "body_stamp", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxBodyStamp,
         Text::FxBodyStampHint, "", &E::bodyStamp},  // 3.0.16-beta.25
        {"effects", "sharp_sprites", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSharpSprites,
         Text::FxSharpSpritesHint, "", &E::sharpSprites},  // 3.0.16-beta.29
        {"effects", "wet_ground", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxWetGround,
         Text::FxWetGroundHint, "", &E::wetGround},
        {"effects", "tree_volume", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxTreeVolume,
         Text::FxTreeVolumeHint, "", &E::treeVolume},
        {"effects", "leaf_light", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxLeafLight,
         Text::FxLeafLightHint, "", &E::leafLight},
        {"effects", "tree_tints", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxTreeTints,
         Text::FxTreeTintsHint, "", &E::treeTints},
        {"effects", "flowers", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxFlowers,
         Text::FxFlowersHint, "", &E::flowers},
        {"effects", "dew", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxDew,
         Text::FxDewHint, "", &E::dew},
        {"effects", "morning_fog", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMorningFog,
         Text::FxMorningFogHint, "", &E::morningFog},
        {"effects", "sand_drift", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSandDrift,
         Text::FxSandDriftHint, "", &E::sandDrift},
        // 3.0.25-beta.3 (Reddit 9.12, the owner «бери все»): the paths trodden between a map's warps, two boxes
        {"effects", "trodden_paths", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxTroddenPaths,
         Text::FxTroddenPathsHint, "", &E::troddenPaths},
        {"effects", "trodden_grass", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxTroddenGrass,
         Text::FxTroddenGrassHint, "", &E::troddenGrass},
        {"effects", "wet_walls", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxWetWalls,
         Text::FxWetWallsHint, "", &E::wetWalls},
        {"effects", "swamp", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSwamp,
         Text::FxSwampHint, "", &E::swamp},
        {"effects", "butterflies", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxButterflies,
         Text::FxButterfliesHint, "", &E::butterflies},
        {"effects", "night_fireflies", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxNightFireflies, Text::FxNightFirefliesHint, "", &E::nightFireflies},  // 2.6.11
        {"effects", "leaf_fall", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxLeafFall,
         Text::FxLeafFallHint, "", &E::leafFall},
        {"effects", "embers", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxEmbers,
         Text::FxEmbersHint, "", &E::embers},
        {"effects", "splashes", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSplashes,
         Text::FxSplashesHint, "", &E::splashes},
        {"effects", "cave_drips", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxCaveDrips,
         Text::FxCaveDripsHint, "", &E::caveDrips},
        {"effects", "underwater", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxUnderwater,
         Text::FxUnderwaterHint, "", &E::underwater},
        // 2.2: the set for the card, the groups and their strength (core/effect_groups.hpp)
        {"effects", "preset", Page::Effects, Control::Choice, 0, 0, 0,
         {"auto", "off", "weak", "medium", "strong", "custom"},
         {Text::FxPresetAuto, Text::FxPresetOff, Text::FxPresetWeak, Text::FxPresetMedium, Text::FxPresetStrong,
          Text::FxPresetCustom},
         Text::FxPreset, Text::FxPresetHint, "", &E::preset},
        // 2.6.22: the groups by what the eye is on (core/effect_groups.hpp), a strength where they have one
        {"effects", "group_time", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupTime,
         Text::FxGroupTimeHint, "", {&E::groups, effect_groups::Time}},
        {"effects", "group_weather", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupWeather,
         Text::FxGroupWeatherHint, "", {&E::groups, effect_groups::Weather}},
        {"effects", "group_weather_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxGroupStrength, Text::FxGroupStrengthHint, " %", {&E::groupStrength, effect_groups::Weather}},
        {"effects", "group_characters", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupCharacters,
         Text::FxGroupCharactersHint, "", {&E::groups, effect_groups::Characters}},
        {"effects", "group_characters_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxGroupStrength, Text::FxGroupStrengthHint, " %", {&E::groupStrength, effect_groups::Characters}},
        {"effects", "group_skill_effects", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxGroupSkillEffects, Text::FxGroupSkillEffectsHint, "", {&E::groups, effect_groups::SkillEffects}},
        {"effects", "group_skill_effects_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxGroupStrength, Text::FxGroupStrengthHint, " %", {&E::groupStrength, effect_groups::SkillEffects}},
        {"effects", "group_fire", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupFire,
         Text::FxGroupFireHint, "", {&E::groups, effect_groups::Fire}},
        {"effects", "group_fire_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxGroupStrength, Text::FxGroupStrengthHint, " %", {&E::groupStrength, effect_groups::Fire}},
        {"effects", "group_lights", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupLights,
         Text::FxGroupLightsHint, "", {&E::groups, effect_groups::Lights}},
        {"effects", "group_lights_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxGroupStrength, Text::FxGroupStrengthHint, " %", {&E::groupStrength, effect_groups::Lights}},
        {"effects", "group_ground", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupGround,
         Text::FxGroupGroundHint, "", {&E::groups, effect_groups::Ground}},
        {"effects", "group_ground_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxGroupStrength, Text::FxGroupStrengthHint, " %", {&E::groupStrength, effect_groups::Ground}},
        {"effects", "group_plants", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupPlants,
         Text::FxGroupPlantsHint, "", {&E::groups, effect_groups::Plants}},
        {"effects", "group_plants_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxGroupStrength, Text::FxGroupStrengthHint, " %", {&E::groupStrength, effect_groups::Plants}},
        {"effects", "group_waters", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupWaters,
         Text::FxGroupWatersHint, "", {&E::groups, effect_groups::Waters}},
        {"effects", "group_waters_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxGroupStrength, Text::FxGroupStrengthHint, " %", {&E::groupStrength, effect_groups::Waters}},
        {"effects", "group_creatures", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupCreatures,
         Text::FxGroupCreaturesHint, "", {&E::groups, effect_groups::Creatures}},
        {"effects", "group_caves", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupCaves,
         Text::FxGroupCavesHint, "", {&E::groups, effect_groups::Caves}},
        {"effects", "group_sky", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupSky,
         Text::FxGroupSkyHint, "", {&E::groups, effect_groups::Sky}},
        {"effects", "group_sky_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxGroupStrength, Text::FxGroupStrengthHint, " %", {&E::groupStrength, effect_groups::Sky}},
        {"effects", "group_screen", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupScreen,
         Text::FxGroupScreenHint, "", {&E::groups, effect_groups::Screen}},
        {"effects", "group_screen_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxGroupStrength, Text::FxGroupStrengthHint, " %", {&E::groupStrength, effect_groups::Screen}},
        {"effects", "group_game_fixes", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroupGameFixes,
         Text::FxGroupGameFixesHint, "", {&E::groups, effect_groups::GameFixes}},
        {"effects", "tier", Page::Effects, Control::Choice, 0, 0, 0, {"auto", "classic", "remaster"},
         {Text::FxTierAuto, Text::FxTierClassic, Text::FxTierRemaster}, Text::FxTier, Text::FxTierHint, "", &E::tier},
        // 2.6.11: the time of day for all that goes by the hour (core/daylight.hpp Clock)
        {"effects", "clock", Page::Effects, Control::Choice, 0, 0, 0,
         {"auto", "server", "dawn", "morning", "day", "sunset", "night", "deep_night"},  // 2.6.19, 2.7.16
         {Text::FxClockAuto, Text::FxClockServer, Text::FxClockDawn, Text::FxClockMorning, Text::FxClockDay,
          Text::FxClockSunset, Text::FxClockNight, Text::FxClockDeepNight},
         Text::FxClock, Text::FxClockHint, "", &E::clock},
        // 3.0.18-beta.183: every class's skills - the game's own, the game's sharp, redrawn, redrawn soft
        {"effects", "skill_looks", Page::Effects, Control::Choice, 0, 0, 0, {"original", "improved", "redrawn", "soft"},
         {Text::FxSkillLooksOriginal, Text::FxSkillLooksImproved, Text::FxSkillLooksRedrawn, Text::FxSkillLooksSoft},
         Text::FxSkillLooks, Text::FxSkillLooksHint, "", &E::skillLooks},
        // 2.6.22: the season for all that goes by the year (core/seasons.hpp Choice)
        {"effects", "season", Page::Effects, Control::Choice, 0, 0, 0, {"auto", "spring", "summer", "autumn", "winter"},
         {Text::FxSeasonAuto, Text::FxSeasonSpring, Text::FxSeasonSummer, Text::FxSeasonAutumn, Text::FxSeasonWinter},
         Text::FxSeason, Text::FxSeasonHint, "", &E::season},
        // 3.0.25-beta.6: the holiday (core/holiday.hpp) - its days by the calendar, always, never
        {"effects", "holiday", Page::Effects, Control::Choice, 0, 0, 0, {"auto", "always", "never"},
         {Text::FxHolidayAuto, Text::FxHolidayAlways, Text::FxHolidayNever}, Text::FxHoliday, Text::FxHolidayHint,
         "", &E::holiday},
        // 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 2, 3): Ctrl+Shift+T's minutes a second; the year's change
        // seconds
        {"effects", "timelapse_speed", Page::Effects, Control::Slider, 1, 60, 1, {}, {}, Text::FxTimelapseSpeed,
         Text::FxTimelapseSpeedHint, "", &E::timelapseSpeed},
        {"effects", "season_fade", Page::Effects, Control::Slider, 0, 120, 5, {}, {}, Text::FxSeasonFade,
         Text::FxSeasonFadeHint, " s", &E::seasonFade},
        // 2.6.22: the weather for all that goes by it (core/weather.hpp Choice)
        {"effects", "weather_kind", Page::Effects, Control::Choice, 0, 0, 0,
         {"auto", "clear", "rain", "snow", "leaves", "sand"},
         {Text::FxWeatherKindAuto, Text::FxWeatherKindClear, Text::FxWeatherKindRain, Text::FxWeatherKindSnow,
          Text::FxWeatherKindLeaves, Text::FxWeatherKindSand},
         Text::FxWeatherKind, Text::FxWeatherKindHint, "", &E::weatherKind},
        {"effects", "materials", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxMaterials,
         Text::FxMaterialsHint, "", &E::materials},
        {"effects", "materials_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {}, Text::FxMaterialsStrength,
         Text::FxMaterialsStrengthHint, " %", &E::materialsStrength},
        {"effects", "ground_seams", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxGroundSeams,
         Text::FxGroundSeamsHint, "", &E::groundSeams},
        {"effects", "smooth_hills", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSmoothHills,
         Text::FxSmoothHillsHint, "", &E::smoothHills},
        {"effects", "smooth_hills_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxSmoothHillsStrength, Text::FxSmoothHillsStrengthHint, " %", &E::smoothHillsStrength},
        {"effects", "own_ground", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxOwnGround,
         Text::FxOwnGroundHint, "", &E::ownGround},  // 3.0.4-beta.10: the own world's prototype
        {"effects", "own_far_models", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxOwnFarModels,
         Text::FxOwnFarModelsHint, "", &E::ownFarModels},  // 3.0.4-beta.14: a part of own_ground
        {"effects", "own_ground_card", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxOwnGroundCard,
         Text::FxOwnGroundCardHint, "", &E::ownGroundCard},  // 3.0.20-beta.23: a part of own_ground
        {"effects", "leaves_card", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxLeavesCard,
         Text::FxLeavesCardHint, "", &E::leavesCard},  // 3.0.20-beta.34: the leaves of «Моделі нашим рендером»
        {"effects", "world_reflections", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxWorldReflections, Text::FxWorldReflectionsHint, "", &E::worldReflections},
        {"effects", "sprite_light", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSpriteLight,
         Text::FxSpriteLightHint, "", &E::spriteLight},
        {"effects", "sprite_light_strength", Page::Effects, Control::Slider, 0, 200, 10, {}, {},
         Text::FxSpriteLightStrength, Text::FxSpriteLightStrengthHint, " %", &E::spriteLightStrength},
        {"effects", "seasons", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasons,
         Text::FxSeasonsHint, "", &E::seasons},
        {"effects", "rain_wet", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxRainWet,
         Text::FxRainWetHint, "", &E::rainWet},
        {"effects", "night_windows", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxNightWindows,
         Text::FxNightWindowsHint, "", &E::nightWindows},
        {"effects", "shared_wind", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSharedWind,
         Text::FxSharedWindHint, "", &E::sharedWind},
        {"effects", "lit_dust", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxLitDust,
         Text::FxLitDustHint, "", &E::litDust},
        // 2.4: the parts of the effects, each a box under its effect (the water's foam, glints, ...)
        {"effects", "water_foam", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxWaterFoam,
         Text::FxWaterFoamHint, "", &E::waterFoam},
        {"effects", "water_glints", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxWaterGlints,
         Text::FxWaterGlintsHint, "", &E::waterGlints},
        {"effects", "caustics", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxCaustics,
         Text::FxCausticsHint, "", &E::caustics},
        {"effects", "waterfalls", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxWaterfalls,
         Text::FxWaterfallsHint, "", &E::waterfalls},
        {"effects", "step_dust", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxStepDust,
         Text::FxStepDustHint, "", &E::stepDust},
        // 3.0.25-beta.42 (the owner 11.12, the footprints page's 2: «так норм»): each its own print by its gait
        {"effects", "footprints_by_gait", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxFootprintsByGait, Text::FxFootprintsByGaitHint, "", &E::footprintsByGait},
        {"effects", "season_snow", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonSnow,
         Text::FxSeasonSnowHint, "", &E::seasonSnow},
        {"effects", "season_grass", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonGrass,
         Text::FxSeasonGrassHint, "", &E::seasonGrass},
        // 3.0.25-beta.4 (the owner 9.12 «делай все, все нравится»): the winter's roads, paths and trees
        {"effects", "season_roads", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonRoads,
         Text::FxSeasonRoadsHint, "", &E::seasonRoads},
        {"effects", "season_paths", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonPaths,
         Text::FxSeasonPathsHint, "", &E::seasonPaths},
        {"effects", "season_tree_snow", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxSeasonTreeSnow, Text::FxSeasonTreeSnowHint, "", &E::seasonTreeSnow},
        // 3.0.25-beta.5 (the owner 9.12 «делай все»): the winter's air, water and day
        {"effects", "season_snowfall", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonSnowfall,
         Text::FxSeasonSnowfallHint, "", &E::seasonSnowfall},
        // 3.0.25-beta.15 (the owner 10.12, the winter page's 5 «сразу»): the light snow between the snowfalls
        {"effects", "season_flurries", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxSeasonFlurries, Text::FxSeasonFlurriesHint, "", &E::seasonFlurries},
        {"effects", "season_drifts", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonDrifts,
         Text::FxSeasonDriftsHint, "", &E::seasonDrifts},
        {"effects", "season_blizzard", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonBlizzard,
         Text::FxSeasonBlizzardHint, "", &E::seasonBlizzard},
        {"effects", "season_ice", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonIce,
         Text::FxSeasonIceHint, "", &E::seasonIce},
        {"effects", "season_falls", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonFalls,
         Text::FxSeasonFallsHint, "", &E::seasonFalls},
        {"effects", "season_sea", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonSea,
         Text::FxSeasonSeaHint, "", &E::seasonSea},
        {"effects", "season_sky", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonSky,
         Text::FxSeasonSkyHint, "", &E::seasonSky},
        {"effects", "season_short_day", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonShortDay,
         Text::FxSeasonShortDayHint, "", &E::seasonShortDay},
        {"effects", "season_cool", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonCool,
         Text::FxSeasonCoolHint, "", &E::seasonCool},
        // 3.0.25-beta.15 (the owner 10.12, the winter page's 6 «сразу»): Lutie's winter light
        {"effects", "season_light", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonLight,
         Text::FxSeasonLightHint, "", &E::seasonLight},
        // 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 20-25): the towns' winter, its
        // sounds and the holiday's parts
        {"effects", "season_roofs", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonRoofs,
         Text::FxSeasonRoofsHint, "", &E::seasonRoofs},
        {"effects", "season_windows", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonWindows,
         Text::FxSeasonWindowsHint, "", &E::seasonWindows},
        {"effects", "season_wind", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonWind,
         Text::FxSeasonWindHint, "", &E::seasonWind},
        {"effects", "season_crunch", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonCrunch,
         Text::FxSeasonCrunchHint, "", &E::seasonCrunch},
        {"effects", "holiday_garlands", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxHolidayGarlands, Text::FxHolidayGarlandsHint, "", &E::holidayGarlands},
        {"effects", "holiday_tree", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxHolidayTree,
         Text::FxHolidayTreeHint, "", &E::holidayTree},
        {"effects", "holiday_fireworks", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxHolidayFireworks, Text::FxHolidayFireworksHint, "", &E::holidayFireworks},
        // 3.0.25-beta.21 (RO Classic+ 9): the snowmen round the tree, Lutie's tune in Prontera - off by default
        {"effects", "holiday_snowmen", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxHolidaySnowmen,
         Text::FxHolidaySnowmenHint, "", &E::holidaySnowmen},
        {"effects", "holiday_music", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxHolidayMusic,
         Text::FxHolidayMusicHint, "", &E::holidayMusic},
        // 3.0.25-beta.46 (the owner 12.12, the Christmas ideas' 4): the tree in five more towns - off by default
        {"effects", "holiday_town_trees", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxHolidayTownTrees, Text::FxHolidayTownTreesHint, "", &E::holidayTownTrees},
        // 3.0.25-beta.46 (the Christmas ideas' 5): the first star on Christmas Eve - off by default
        {"effects", "holiday_star", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxHolidayStar,
         Text::FxHolidayStarHint, "", &E::holidayStar},
        // 3.0.25-beta.46 (the Christmas ideas' 6): the Santa hats - off by default
        {"effects", "holiday_hats", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxHolidayHats,
         Text::FxHolidayHatsHint, "", &E::holidayHats},
        // 3.0.25-beta.46 (the Christmas ideas' 1): Santa's sleigh in the 3D view's night sky - off by default
        {"effects", "holiday_sleigh", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxHolidaySleigh,
         Text::FxHolidaySleighHint, "", &E::holidaySleigh},
        {"effects", "holiday_sleigh_trail", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxHolidaySleighTrail, Text::FxHolidaySleighTrailHint, "", &E::holidaySleighTrail},
        {"effects", "holiday_sleigh_bells", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxHolidaySleighBells, Text::FxHolidaySleighBellsHint, "", &E::holidaySleighBells},
        // 3.0.25-beta.7 (the seasons page's 10, 11, 26-28): spring, the bright autumn, the winter's interface
        {"effects", "season_blossom", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonBlossom,
         Text::FxSeasonBlossomHint, "", &E::seasonBlossom},
        {"effects", "season_autumn", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxBrightAutumn,
         Text::FxBrightAutumnHint, "", &E::seasonAutumn},
        {"effects", "season_ui", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonUi,
         Text::FxSeasonUiHint, "", &E::seasonUi},
        {"effects", "season_login", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonLogin,
         Text::FxSeasonLoginHint, "", &E::seasonLogin},
        {"effects", "season_minimap", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonMinimap,
         Text::FxSeasonMinimapHint, "", &E::seasonMinimap},
        // 3.0.25-beta.13 (the owner 9.12 «Зимние мелочи (по умолчанию выключены)»): off until chosen; 3.0.25-beta.15
        // (the owner 10.12 «да»): on by default, on once for everyone (settings::winterBitsOnce)
        {"effects", "season_icicles", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonIcicles,
         Text::FxSeasonIciclesHint, "", &E::seasonIcicles},
        {"effects", "season_breath", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonBreath,
         Text::FxSeasonBreathHint, "", &E::seasonBreath},
        // 3.0.26-beta.19 (the owner 14.12, Assumptio unseen on the snow): its glow in gold there; on by default since
        // 3.0.26-beta.23 (the owner's «давай»)
        {"effects", "season_halo", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonHalo,
         Text::FxSeasonHaloHint, "", &E::seasonHalo},
        // 3.0.25-beta.14 (the owner 9.12 «1 делай»): the game's own sakura (data\etcinfo.txt's) in its land's spring
        // alone - on as the seasons' other boxes (core/game_weather)
        {"effects", "season_sakura", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSeasonSakura,
         Text::FxSeasonSakuraHint, "", &E::seasonSakura},
        // 3.0.25-beta.35 (the owner 11.12 on the drifts page): the winter's drifts (core/snowdrifts) - off until chosen
        {"effects", "season_snowdrifts", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxSeasonSnowdrifts, Text::FxSeasonSnowdriftsHint, "", &E::seasonSnowdrifts},
        {"effects", "season_drift_posts", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxSeasonDriftPosts, Text::FxSeasonDriftPostsHint, "", &E::seasonDriftPosts},
        {"effects", "season_snow_ripples", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxSeasonSnowRipples, Text::FxSeasonSnowRipplesHint, "", &E::seasonSnowRipples},
        // 3.0.25-beta.44 (the owner 11.12 «1»): the ripples over the packed roads and paths too
        {"effects", "season_road_ripples", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxSeasonRoadRipples, Text::FxSeasonRoadRipplesHint, "", &E::seasonRoadRipples},
        {"effects", "season_drift_height", Page::Effects, Control::Slider, 25, 200, 25, {}, {},
         Text::FxSeasonDriftHeight, Text::FxSeasonDriftHeightHint, " %", &E::seasonDriftHeight},
        {"effects", "season_road_snow", Page::Effects, Control::Choice, 0, 0, 0, {"as_now", "sunk", "banks"},
         {Text::FxRoadSnowAsNow, Text::FxRoadSnowSunk, Text::FxRoadSnowBanks}, Text::FxSeasonRoadSnow,
         Text::FxSeasonRoadSnowHint, "", &E::seasonRoadSnow},
        // 3.0.29-beta.65 (the owner 1.01, /docs/snow-tone/)
        {"effects", "season_snow_tone", Page::Effects, Control::Choice, 0, 0, 0,
         {"by_look", "soft", "bluish", "warm", "white"},
         {Text::FxSnowToneByLook, Text::FxSnowToneSoft, Text::FxSnowToneBluish, Text::FxSnowToneWarm,
          Text::FxSnowToneWhite},
         Text::FxSeasonSnowTone, Text::FxSeasonSnowToneHint, "", &E::seasonSnowTone},
        {"effects", "pollen", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxPollen,
         Text::FxPollenHint, "", &E::pollen},
        {"effects", "indoor_dust", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxIndoorDust,
         Text::FxIndoorDustHint, "", &E::indoorDust},
        {"effects", "rain_splashes", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxRainSplashes,
         Text::FxRainSplashesHint, "", &E::rainSplashes},
        {"effects", "overcast", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxOvercast,
         Text::FxOvercastHint, "", &E::overcast},  // 3.0.29-beta.18
        {"effects", "thin_dungeon_fog", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {},
         Text::FxThinDungeonFog, Text::FxThinDungeonFogHint, "", &E::thinDungeonFog},  // 3.0.29-beta.18
        {"effects", "sandstorm", Page::Effects, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FxSandstorm,  // .23
         Text::FxSandstormHint, "", &E::sandstorm},
        {"effects", "desert_heat", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxDesertHeat,
         Text::FxDesertHeatHint, "", &E::desertHeat},
        {"effects", "sky_rays", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxSkyRays,
         Text::FxSkyRaysHint, "", &E::skyRays},
        {"effects", "tree_seasons", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxTreeSeasons,
         Text::FxTreeSeasonsHint, "", &E::treeSeasons},
        {"effects", "dragonflies", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxDragonflies,
         Text::FxDragonfliesHint, "", &E::dragonflies},
        {"effects", "night_strength", Page::Effects, Control::Slider, 0, 100, 5, {}, {}, Text::FxNightStrength,
         Text::FxNightStrengthHint, " %", &E::nightStrength},
        {"effects", "water", Page::Effects, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FxWater, Text::FxWaterHint,
         "", &E::water},
        {"effects", "water_waves", Page::Effects, Control::Slider, 0, 100, 10, {}, {}, Text::FxWaterWaves,
         Text::FxWaterWavesHint, " %", &E::waterWaves},
        {"effects", "water_reflections", Page::Effects, Control::Slider, 0, 100, 10, {}, {},
         Text::FxWaterReflections, Text::FxWaterReflectionsHint, " %", &E::waterReflections},
        {"effects", "water_clarity", Page::Effects, Control::Slider, 0, 100, 10, {}, {}, Text::FxWaterClarity,
         Text::FxWaterClarityHint, " %", &E::waterClarity},
        {"ai", "enabled", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiEnable, Text::AiEnableHint, "",
         &A::enabled, kAiKind},
        {"ai", "ground", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiGround, Text::AiGroundHint, "",
         &A::ground, kAiKind},
        {"ai", "objects", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiObjects, Text::AiObjectsHint,
         "", &A::objects, kAiKind},
        {"ai", "monsters", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiSprites, Text::AiSpritesHint,
         "", &A::monsters, kAiKind},
        {"ai", "players", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiPlayers, Text::AiPlayersHint, "",
         &A::players, kAiKind},
        {"ai", "npcs", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiNpcs, Text::AiNpcsHint, "",
         &A::npcs, kAiKind},
        {"ai", "items", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiItems, Text::AiItemsHint, "",
         &A::items, kAiKind},
        {"ai", "dyes", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiDyes, Text::AiDyesHint, "",
         &A::dyes, kAiKind},
        {"ai", "effects", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiEffects, Text::AiEffectsHint,
         "", &A::effects, kAiKind},
        {"ai", "icons", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiIcons, Text::AiIconsHint, "",
         &A::icons, kAiKind},
        {"ai", "ui_pieces", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiUiPieces, Text::AiUiPiecesHint,
         "", &A::uiPieces, kNextStart},
        {"ai", "model", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiModelWorld, Text::AiModelWorldHint, "", &A::model, kNextStart},
        {"ai", "sprite_model", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiModelSprites, Text::AiModelSpritesHint, "", &A::spriteModel, kNextStart},
        // 1.6.3: small pictures by a model of their own
        {"ai", "small_pictures", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiSmall, Text::AiSmallHint,
         "", &A::smallPictures, kNextStart},
        {"ai", "small_side", Page::Ai, Control::Number, 16, 256, 1, {}, {}, Text::AiSmallSide, Text::AiSmallHint, "",
         &A::smallSide, kNextStart},
        {"ai", "small_model", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi}, Text::AiSmallModel,
         Text::AiSmallHint, "", &A::smallModel, kNextStart},
        // 1.6: a model for each group of pictures; 2.5.28: 38 of them (core/ai/groups.hpp)
        {"ai", "model_ground_town", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupGroundTown, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::GroundTown)}, kNextStart},
        {"ai", "model_ground_field", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupGroundField, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::GroundField)}, kNextStart},
        {"ai", "model_ground_dungeon", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupGroundDungeon, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::GroundDungeon)}, kNextStart},
        {"ai", "model_ground_indoor", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupGroundIndoor, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::GroundIndoor)}, kNextStart},
        {"ai", "model_ground_other", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupGroundOther, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::GroundOther)}, kNextStart},
        {"ai", "model_buildings_town", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupBuildingsTown, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::BuildingsTown)}, kNextStart},
        {"ai", "model_models_field", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupModelsField, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::ModelsField)}, kNextStart},
        {"ai", "model_models_dungeon", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupModelsDungeon, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::ModelsDungeon)}, kNextStart},
        {"ai", "model_furniture", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupFurniture, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::Furniture)}, kNextStart},
        {"ai", "model_models_other", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupModelsOther, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::ModelsOther)}, kNextStart},
        {"ai", "model_trees", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupTrees, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Trees)}, kNextStart},
        {"ai", "model_plants", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupPlants, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Plants)}, kNextStart},
        {"ai", "model_water", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupWater, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Water)}, kNextStart},
        {"ai", "model_bodies", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupBodies, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Bodies)}, kNextStart},
        {"ai", "model_mounted", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupMounted, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Mounted)}, kNextStart},
        {"ai", "model_heads", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupHeads, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Heads)}, kNextStart},
        {"ai", "model_weapons", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupWeapons, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Weapons)}, kNextStart},
        {"ai", "model_shields", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupShields, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Shields)}, kNextStart},
        {"ai", "model_headgear", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupHeadgear, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::Headgear)}, kNextStart},
        {"ai", "model_garments", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupGarments, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::Garments)}, kNextStart},
        {"ai", "model_monsters", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupMonsters, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::Monsters)}, kNextStart},
        {"ai", "model_bosses", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupBosses, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Bosses)}, kNextStart},
        {"ai", "model_homunculi", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupHomunculi, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::Homunculi)}, kNextStart},
        {"ai", "model_npcs", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupNpcs, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Npcs)}, kNextStart},
        {"ai", "model_items_ground", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupItems, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::ItemsGround)}, kNextStart},
        {"ai", "model_item_icons", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupItemIcons, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::ItemIcons)}, kNextStart},
        {"ai", "model_item_pictures", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupItemPictures, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::ItemPictures)}, kNextStart},
        {"ai", "model_card_pictures", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupCardPictures, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::CardPictures)}, kNextStart},
        {"ai", "model_skill_animations", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupSkillAnimations, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::SkillAnimations)}, kNextStart},
        {"ai", "model_effect_sprites", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupEffectSprites, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::EffectSprites)}, kNextStart},
        {"ai", "model_emotions", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupEmotions, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::Emotions)}, kNextStart},
        {"ai", "model_cursor", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupCursor, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Cursor)}, kNextStart},
        {"ai", "model_windows", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupWindows, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Windows)}, kNextStart},
        {"ai", "model_menu_icons", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupMenuIcons, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::MenuIcons)}, kNextStart},
        {"ai", "model_portraits", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupPortraits, Text::AiGroupModelHint, "",
         {&A::models, int(ai::Group::Portraits)}, kNextStart},
        {"ai", "model_maps", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupMaps, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Maps)}, kNextStart},
        {"ai", "model_loading", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupLoading, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Loading)}, kNextStart},
        {"ai", "model_login", Page::Ai, Control::Choice, 0, 0, 0, {"general", "anime", "anime6b", "gameai"},
         {Text::AiModelGeneral, Text::AiModelAnime, Text::AiModelAnime6b, Text::AiModelGameAi},
         Text::AiGroupLogin, Text::AiGroupModelHint, "", {&A::models, int(ai::Group::Login)}, kNextStart},
        {"ai", "denoise", Page::Ai, Control::Slider, 0, 100, 5, {}, {}, Text::AiDenoise, Text::AiDenoiseHint, " %",
         &A::denoise, kNextStart},
        {"ai", "scale", Page::Ai, Control::Choice, 0, 0, 0, {"4", "2"}, {Text::AiScale4, Text::AiScale2},
         Text::AiScale, Text::AiScaleHint, "", &A::scale, kNextStart},
        {"ai", "budget", Page::Ai, Control::Number, 1, 20, 1, {}, {}, Text::AiBudget, Text::AiBudgetHint, "",
         &A::budget, kNextStart},
        {"ai", "min_size", Page::Ai, Control::Number, 16, 1024, 1, {}, {}, Text::AiSizes, Text::AiSizesHint, "",
         &A::minSize, kNextStart},
        {"ai", "max_size", Page::Ai, Control::Number, 16, 1024, 1, {}, {}, Text::AiSizes, Text::AiSizesHint, "",
         &A::maxSize, kNextStart},
        {"ai", "compress", Page::Ai, Control::Choice, 0, 0, 0, {"auto", "on", "off"},
         {Text::AiCompressAuto, Text::AiCompressOn, Text::AiCompressOff}, Text::AiCompress, Text::AiCompressHint, "",
         &A::compress, kNextStart},
        {"ai", "ahead", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiAhead, Text::AiAheadHint, "",
         &A::ahead, kNextStart},
        {"ai", "generate", Page::Ai, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::AiGenerate, Text::AiGenerateHint,
         "", &A::generate, kNextStart},
        {"frames", "vsync", Page::Frames, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FramesVsync,
         Text::FramesVsyncHint, "", &C::vsync},
        {"frames", "frame_generation", Page::Frames, Control::Choice, 0, 0, 0, {"off", "2x", "3x", "4x"},
         {Text::SmoothOff, Text::Factor2, Text::Times3, Text::Factor4}, Text::FramesGeneration,
         Text::FramesGenerationHint, "", &C::frameGeneration, kNextStart},
        {"frames", "reflex", Page::Frames, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FramesReflex,
         Text::FramesReflexHint, "", &C::reflex, kNextStart},  // 2.5.26
        {"frames", "reflex_yield", Page::Frames, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FramesReflexYield,
         Text::FramesReflexYieldHint, "", &C::reflexYield},  // 3.0.28-beta.18
        {"frames", "fast_cells", Page::Frames, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FramesFastCells,
         Text::FramesFastCellsHint, "", &C::fastCells},  // 3.0.28-beta.21
        {"frames", "third_list", Page::Frames, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FramesThirdList,
         Text::FramesThirdListHint, "", &C::thirdList},  // 3.0.28-beta.23
        {"frames", "fps_counter", Page::Frames, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FramesFpsCounter,
         Text::FramesFpsCounterHint, "", &C::fpsCounter},
        {"frames", "fps_limit", Page::Frames, Control::Number, 0, 1000, 1, {}, {}, Text::FramesFpsLimit,
         Text::FramesFpsLimitHint, "", &C::fpsLimit},
        {"frames", "by_screen", Page::Frames, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FramesByScreen,
         Text::FramesByScreenHint, "", &C::framesByScreen},  // 3.0.28-beta.3
        {"frames", "save_power", Page::Frames, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FramesSavePower,
         Text::FramesSavePowerHint, "", &C::savePower},
        {"frames", "battery_saver", Page::Frames, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FramesBattery,
         Text::FramesBatteryHint, "", &C::batterySaver},  // 2.5.20
        {"windows", "others_light", Page::Frames, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::WindowsOthersLight,
         Text::WindowsOthersLightHint, "", &C::windowOthersLight},  // 3.0.3-beta.3: several game windows
        {"frames", "battery_fps", Page::Frames, Control::Slider, 15, 60, 5, {}, {}, Text::FramesBatteryFps,
         Text::FramesBatteryFpsHint, "", &C::batteryFps},
        {"frames", "keep_effects", Page::Frames, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FramesKeepEffects,
         Text::FramesKeepEffectsHint, "", &C::keepEffects},  // 3.0.23-beta.2
        {"frames", "keep_world", Page::Frames, Control::Check, 0, 1, 0, {"0", "1"}, {}, Text::FramesKeepWorld,
         Text::FramesKeepWorldHint, "", &C::keepWorld},  // 3.0.28-beta.1
        {"frames", "keep_fps", Page::Frames, Control::Number, 0, 240, 1, {}, {}, Text::FramesKeepFps,
         Text::FramesKeepFpsHint, "", &C::keepFps},
        {"frames", "light_skills", Page::Frames, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FramesLightSkills,
         Text::FramesLightSkillsHint, "", &C::lightSkills},  // 3.0.18-beta.186
        {"frames", "allow_tearing", Page::Frames, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::FramesTearing,
         Text::FramesTearingHint, "", &C::allowTearing, kNextStart},
        // 0.91: the game's sound through the driver
        {"sound", "rate", Page::Sound, Control::Choice, 0, 0, 0, {"0", "44100", "48000"},
         {Text::GfxSoundRateGame, Text::GfxSoundRate44, Text::GfxSoundRate48}, Text::GfxSoundRate,
         Text::GfxSoundRateHint, "", &S::rate, kNextStart},
        {"sound", "voices", Page::Sound, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::GfxSoundVoices,
         Text::GfxSoundVoicesHint, "", &S::voices, kNextStart},
        {"sound", "background", Page::Sound, Control::Slider, 0, 100, 5, {}, {}, Text::GfxSoundBackground,
         Text::GfxSoundBackgroundHint, "%", &S::background, kNextStart},
        {"windows", "others_music", Page::Sound, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::WindowsOthersMusic,
         Text::WindowsOthersMusicHint, "", &C::windowOthersMusic},  // 3.0.3-beta.3: several game windows
        {"windows", "others_sounds", Page::Sound, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::WindowsOthersSounds,
         Text::WindowsOthersSoundsHint, "", &C::windowOthersSounds},  // 3.0.3-beta.9
        {"sound", "limiter", Page::Sound, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::GfxSoundLimiter,
         Text::GfxSoundLimiterHint, "", &S::limiter, kNextStart},
        {"sound", "stereo", Page::Sound, Control::Slider, 0, 100, 5, {}, {}, Text::GfxSoundStereo,
         Text::GfxSoundStereoHint, "%", &S::stereo, kNextStart},  // 0.92
        {"sound", "stereo_flip", Page::Sound, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::GfxSoundStereoFlip,
         Text::GfxSoundStereoFlipHint, "", &S::stereoFlip, kNextStart},  // 3.0.11-beta.301: it was in the file alone
        {"sound", "steal", Page::Sound, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::GfxSoundSteal,
         Text::GfxSoundStealHint, "", &S::steal, kNextStart},
        {"sound", "crossfade", Page::Sound, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::GfxSoundCrossfade,
         Text::GfxSoundCrossfadeHint, "", &S::crossfade, kNextStart},
        {"sound", "engine", Page::Sound, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::GfxSoundEngine,
         Text::GfxSoundEngineHint, "", &S::engine, kNextStart},  // 1.1
        {"sound", "reverb", Page::Sound, Control::Slider, 0, 100, 5, {}, {}, Text::GfxSoundReverb,
         Text::GfxSoundReverbHint, "%", &S::reverb, kNextStart},
        {"sound", "headphones", Page::Sound, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::GfxSoundHeadphones,
         Text::GfxSoundHeadphonesHint, "", &S::headphones, kNextStart},  // 1.2
        {"sound", "duck", Page::Sound, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::GfxSoundDuck,
         Text::GfxSoundDuckHint, "", &S::duck, kNextStart},  // 1.3
        // 3.0.4-beta.7: the maps' own sounds
        {"sound", "ambience", Page::Sound, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::GfxSoundAmbience,
         Text::GfxSoundAmbienceHint, "", &S::ambience},
        {"sound", "ambience_volume", Page::Sound, Control::Slider, 0, 100, 5, {}, {}, Text::GfxSoundAmbienceVolume,
         Text::GfxSoundAmbienceVolumeHint, "%", &S::ambienceVolume},
        // 3.0.4-beta.1: the output device - the page's own list of Windows' devices (app/page_settings.cpp)
        {"sound", "output", Page::Sound, Control::Line, 0, 0, 0, {}, {}, Text::SoundOutput, Text::SoundOutputHint,
         "", &S::output},
        // 2.6: the Debug page - the log, the profiler and X-ray from the Diagnostics page, then the test switches
        // the ini alone held before
        {"connection", "patient_entry", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ConnPatientEntry,
         Text::ConnPatientEntryHint, "", &ConnectionSettings::patientEntry},  // 2.6.17
        {"connection", "entry_pause", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ConnEntryPause,
         Text::ConnEntryPauseHint, "", &ConnectionSettings::entryPause},
        {"connection", "auto_relogin", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ConnectionAutoRelogin,
         Text::ConnectionAutoReloginHint, "", &ConnectionSettings::autoRelogin},  // 3.0.22-beta.3
        {"connection", "patient_link", Page::Game, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::ConnPatientLink,
         Text::ConnPatientLinkHint, "", &ConnectionSettings::patientLink},  // 3.0.27-beta.9 (#289)
        {"debug", "log", Page::Debug, Control::Check, 0, 1, 1, {"normal", "verbose"}, {}, Text::DiagVerboseLog,
         Text::DiagVerboseLogHint, "", {takeLog, giveLog}},
        {"debug", "profile", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DiagProfile,
         Text::DiagProfileHint, "", &C::profile},
        {"debug", "xray", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DiagXray,
         Text::DiagXrayHint, "", &C::xray},  // 2.3
        {"debug", "seams_view", Page::Debug, Control::Choice, 0, 0, 0, {"0", "1", "2"},  // 2.7.8
         {Text::DebugSeamsOff, Text::DebugSeamsColour, Text::DebugSeamsOnTop}, Text::DebugSeams,
         Text::DebugSeamsHint, "", &C::seamsView},
        {"debug", "weak_card", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugWeakCard,
         Text::DebugWeakCardHint, "", &C::weakCard, kNextStart},  // 3.0.4-beta.35
        {"quality", "dlss_jitter", Page::Debug, Control::Check, 0, 1, 1, {"normal", "inverted"}, {},
         Text::DebugDlssJitter, Text::DebugDlssJitterHint, "", &C::dlssJitterInverted, kNextStart},
        {"quality", "dlss_motion", Page::Debug, Control::Check, 0, 1, 1, {"normal", "inverted"}, {},
         Text::DebugDlssMotion, Text::DebugDlssMotionHint, "", &C::dlssMotionInverted, kNextStart},
        {"renderer", "bridge_present", Page::Debug, Control::Choice, 0, 0, 0, {"auto", "window", "composition"},
         {Text::DebugPresentAuto, Text::DebugPresentWindow, Text::DebugPresentComposition}, Text::DebugPresent,
         Text::DebugPresentHint, "", &C::bridgePresent, kNextStart},
        {"renderer", "bridge_dpi_scale", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugDpiScale,
         Text::DebugDpiScaleHint, "", &C::bridgeDpiScale, kNextStart},
        {"debug", "shader_variants", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugVariants,
         Text::DebugVariantsHint, "", &C::shaderVariants, kNextStart},
        {"debug", "record_scene", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugRecordScene,
         Text::DebugRecordSceneHint, "", &C::recordScene, kNextStart},  // 3.0.17-beta.7
        {"debug", "record_effects", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugRecordEffects,
         Text::DebugRecordEffectsHint, "", &C::recordEffects},  // 3.0.28-beta.39
        {"debug", "state_cache", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugStateCache,
         Text::DebugStateCacheHint, "", &C::stateCache, kNextStart},
        {"debug", "merge_draws", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugMergeDraws,
         Text::DebugMergeDrawsHint, "", &C::mergeDraws, kNextStart},
        {"debug", "fast_pick", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugFastPick,
         Text::DebugFastPickHint, "", &C::fastPick, kNextStart},
        {"debug", "fast_ftol", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugFastFtol,
         Text::DebugFastFtolHint, "", &C::fastFtol, kNextStart},
        {"debug", "text_sizes", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugTextSizes,
         Text::DebugTextSizesHint, "", &C::textSizes},  // 3.0.28-beta.37
        {"debug", "fast_textures", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugFastTextures,
         Text::DebugFastTexturesHint, "", &C::fastTextures, kNextStart},
        {"debug", "quick_acks", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugQuickAcks,
         Text::DebugQuickAcksHint, "", &C::quickAcks},  // 3.0.11-beta.128
        {"debug", "login_mark", Page::Debug, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::DebugLoginMark,
         Text::DebugLoginMarkHint, "", &C::loginMark},  // 3.0.24-beta.139
        // 3.0.22-beta.32 (the owner 20.11: «пускай будет мсп у всех»): the MCP server for an AI helper
        {"mcp", "enabled", Page::Diagnostics, Control::Check, 0, 1, 1, {"0", "1"}, {}, Text::McpEnabled,
         Text::McpEnabledHint, "", &C::mcpEnabled},
        {"mcp", "port", Page::Diagnostics, Control::Number, 1024, 65535, 1, {}, {}, Text::McpPort, Text::McpPortHint,
         "", &C::mcpPort},
    };
    return list;
}

const std::vector<IniSetting>& hiddenKeys() {
    using C = Config;
    const auto key = [](const char* section, const char* name, Control control, int min, int max,
                        std::vector<const char*> tokens, Field field, int marks = 0) {
        IniSetting s{};
        s.section = section;
        s.key = name;
        s.page = kNoPage;
        s.control = control;
        s.min = min;
        s.max = max;
        s.tokens = std::move(tokens);
        s.field = field;
        s.marks = uint8_t(marks);
        return s;
    };
    const auto flag = [&key](const char* section, const char* name, Field field, int marks = 0) {
        return key(section, name, Control::Check, 0, 1, {"0", "1"}, field, marks);
    };
    static const std::vector<IniSetting> list = [&] {
        std::vector<IniSetting> v{
            // the game's window: the Screen page writes them from its own plan (spec §5.3)
            key("display", "mode", Control::Choice, 0, 0, {"auto", "window", "borderless"}, &C::mode, kNextStart),
            key("display", "monitor", Control::Number, 0, 16, {}, &C::monitor, kNextStart),
            key("display", "window_width", Control::Number, 0, 16384, {}, {takeSide, giveSide, 0}, kNextStart),
            key("display", "window_height", Control::Number, 0, 16384, {}, {takeSide, giveSide, 1}, kNextStart),
            key("display", "game_width", Control::Number, 0, 100000, {}, &gamewindow::Settings::width, kNextStart),
            key("display", "game_height", Control::Number, 0, 100000, {}, &gamewindow::Settings::height, kNextStart),
            flag("renderer", "bridge_wine", &C::bridgeWine, kNextStart),  // 3.0.4-beta.8
            key("utility", "language", Control::Choice, 0, 0, {"uk", "ru", "en"}, &C::language),
            key("utility", "mode", Control::Choice, 0, 0, {"player", "developer"}, &C::developer, kQuiet),  // 2.15
            key("stats", "id", Control::Line, 0, 0, {}, {takeStatsId, giveStatsId}, kQuiet),
            flag("interface", "lock_parts", &C::lockLayout),  // 3.0.11-beta.77; 3.0.18-beta.119: by hand only
            key("interface", "accent_colour", Control::Line, 0, 0, {}, {takeAccent, giveAccent}),
            // the game windows' panel as it was left: hidden (Ctrl+Alt+0), dragged
            flag("panel", "hidden", &C::panelHidden),
            key("panel", "place", Control::Line, 0, 0, {}, &C::panelPlace),
        };
        static std::vector<std::string> names;  // the keys' own words below, kept for as long as the list
        names.reserve(themecolours::kRoles + size_t(ai::kFamilies) + 2 * size_t(kOldEffectGroups));
        const auto named = [](std::string name) {
            names.push_back(std::move(name));
            return names.back().c_str();
        };
        for (int r = 0; r < int(themecolours::kRoles); ++r)  // 3.0.27-beta.14 (idea 13): the own colours
            v.push_back(key("interface", named(std::string("colour_") + themecolours::keyOf(themecolours::Role(r))),
                            Control::Line, 0, 0, {}, {takeColour, giveColour, r}));
        for (int f = 0; f < ai::kFamilies; ++f) {  // 2.5.28: a family's model ([ai] model_world ...), a file of before
            const char* const word = ai::familyName(ai::Family(f));
            ai::Group g;
            if (!ai::parseGroup(word, g))
                v.push_back(key("ai", named(std::string("model_") + word), Control::Choice, 0, 0,
                                {"general", "anime", "anime6b", "gameai"}, {&AiSettings::familyModels, f}, kNextStart));
        }
        for (int g = 0; g < kOldEffectGroups; ++g) {  // 2.6.22: the ten groups before, held until written out
            const std::string word = std::string("group_") + effect_groups::oldGroupWord(g);
            v.push_back(flag("effects", named(word), {&EffectSettings::legacyGroups, g}, kQuiet));
            v.push_back(key("effects", named(word + "_strength"), Control::Slider, 0, 200, {},
                            {&EffectSettings::legacyStrength, g}, kQuiet));
        }
        return v;
    }();
    return list;
}

const std::vector<const IniSetting*>& everyKey() {
    static const std::vector<const IniSetting*> list = [] {
        std::vector<const IniSetting*> v;
        v.reserve(iniSettings().size() + hiddenKeys().size());
        for (const IniSetting& s : iniSettings()) v.push_back(&s);
        for (const IniSetting& s : hiddenKeys()) v.push_back(&s);
        return v;
    }();
    return list;
}

const std::vector<const IniSetting*>& effectKeys() {
    static const std::vector<const IniSetting*> list = [] {
        std::vector<const IniSetting*> v;
        for (const IniSetting* s : everyKey())
            if (s->field.ofEffects()) v.push_back(s);
        return v;
    }();
    return list;
}

int indexOf(const std::string& sectionKey) {
    static const std::unordered_map<std::string, int> index = [] {
        std::unordered_map<std::string, int> m;
        for (size_t i = 0; i < everyKey().size(); ++i) m.emplace(settings::sectionKey(*everyKey()[i]), int(i));
        return m;
    }();
    const auto it = index.find(sectionKey);
    return it == index.end() ? -1 : it->second;
}

const IniSetting* findKey(const std::string& sectionKey) {
    const int at = indexOf(sectionKey);
    return at < 0 ? nullptr : everyKey()[size_t(at)];
}

const IniSetting* findSetting(const std::string& sectionKey) {
    const IniSetting* s = findKey(sectionKey);
    return s && s->page != kNoPage ? s : nullptr;
}

std::string sectionKey(const IniSetting& s) { return std::string(s.section) + "." + s.key; }

bool takeWord(const IniSetting& s, const std::string& low, const std::string& raw, Config& c) {
    const Field& f = s.field;
    if (f.kind() == Field::Kind::Own) return f.take(c, low, raw);
    if (s.control == Control::Line) {  // as written: a card's name, a file's
        f.word(c) = low == "auto" ? std::string() : raw;
        return true;
    }
    size_t at = placeOf(s, low);
    for (const OldWord& w : kOldWords)
        if (at == s.tokens.size() && low == w.was && std::strcmp(s.key, w.key) == 0) at = placeOf(s, w.now);
    if (at == s.tokens.size() && (low == "on" || low == "true")) at = placeOf(s, "1");
    if (at == s.tokens.size() && (low == "off" || low == "false")) at = placeOf(s, "0");
    if (at < s.tokens.size()) {
        switch (f.kind()) {
            case Field::Kind::Word: f.word(c) = s.tokens[at]; break;
            case Field::Kind::Letter: f.set(c, at ? std::toupper(static_cast<unsigned char>(*s.tokens[at])) : 0); break;
            case Field::Kind::Choice: f.set(c, int(at)); break;
            default: f.set(c, numberOf(s, at)); break;
        }
        return true;
    }
    if (f.kind() != Field::Kind::Number || s.min >= s.max) return false;
    int n = 0;
    const bool clamp = (s.marks & kClamp) != 0;
    if (!numberIn(low, clamp ? -100000 : s.min, clamp ? 100000 : s.max, n)) return false;
    f.set(c, std::clamp(n, s.min, s.max));
    return true;
}

std::string tokenOf(const IniSetting& s, const Config& c) {
    const Field& f = s.field;
    switch (f.kind()) {
        case Field::Kind::None: return "";
        case Field::Kind::Own: return f.give(c);
        case Field::Kind::Word: {
            if (!f.word(c).empty()) return f.word(c);
            // nothing said: «auto» for a line; a group of the AI pictures shows the model it comes out with
            const int group = f.placeIn(&AiSettings::models);
            return group >= 0 ? c.ai.modelFor(ai::Group(group)) : s.control == Control::Line ? "auto" : "";
        }
        case Field::Kind::Letter: {
            const int letter = f.value(c);
            return letter ? std::string(1, char(std::tolower(letter))) : s.tokens[0];
        }
        case Field::Kind::Choice: {
            const size_t at = size_t(f.value(c));
            return at < s.tokens.size() ? s.tokens[at] : s.tokens[0];
        }
        default: break;
    }
    const int v = f.value(c);
    for (size_t i = 0; i < s.tokens.size(); ++i)
        if (numberOf(s, i) == v) return s.tokens[i];
    return std::to_string(v);
}

const char* choiceToken(const char* sectionKey, int value) {
    const IniSetting* s = findKey(sectionKey);
    return s && size_t(value) < s->tokens.size() ? s->tokens[size_t(value)] : "";
}

bool validToken(const IniSetting& s, const std::string& token) {
    if (s.control == Control::Line)  // 0.50.2: a graphics card's name - one line, no comment or section in it
        return !token.empty() && token.find_first_of("\r\n;[") == std::string::npos;
    if (s.control == Control::Slider || s.control == Control::Number) {
        char* end = nullptr;
        const long n = std::strtol(token.c_str(), &end, 10);
        return !token.empty() && *end == '\0' && n >= s.min && n <= s.max;
    }
    return std::any_of(s.tokens.begin(), s.tokens.end(), [&](const char* t) { return token == t; });
}

std::string choiceWord(Lang l, const IniSetting& s, size_t at, int cardLevel) {
    if (at >= s.choices.size()) return at < s.tokens.size() ? s.tokens[at] : "";
    if (s.choices[at] != Text::FxPresetAuto) return tr(l, s.choices[at]);
    return fmt(tr(l, Text::FxPresetAuto), {tr(l, effectsSetText(std::max(1, cardLevel)))});  // none is chosen by hand
}

}  // namespace uagfx::settings
