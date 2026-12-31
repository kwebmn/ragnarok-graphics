#pragma once
#include <map>
#include <string>
#include <vector>

#include "core/settings/ini_edit.hpp"
#include "core/settings/presets.hpp"

namespace uagfx::settings {

// 0.50: the settings app's "Set up for this computer" - a client handed to other players (old Radeons, laptops) gets
// what its graphics card can carry: one press, then the game.
struct Machine {
    bool windows10 = false;  // Direct3D 12 needs it
    bool d3d12 = false;      // a Direct3D 12 device was made on the main adapter
    bool d3d11 = false;
    unsigned d3d11Level = 0;  // D3D_FEATURE_LEVEL (0xb000 is 11_0)
    unsigned vendor = 0;      // PCI: 0x10de NVIDIA, 0x1002 AMD, 0x8086 Intel, 0x1414 Microsoft's software adapter
    unsigned long long vramMb = 0;  // dedicated video memory
    bool vramCapped = false;  // 0.51.1: DXGI's 3072 MB for a 32-bit program and no better number: at least that
    std::string adapter;
    int screenWidth = 0, screenHeight = 0;  // the main monitor's pixels
    bool pack = false;                      // uaro-textures.zip next to uaRO.exe
    bool hdr = false;                       // 1.3.3: the main monitor shows HDR now (Windows' HDR on)
    bool integrated = false;  // 2.12: the main adapter shares the computer's memory (integrated graphics)
    // 3.0.24-beta.38: an AMD APU by its name (apuByName) - its BIOS may give it 2 GB or more «of its own»
    bool apu = false;
    bool battery = false;     // 2.12: a laptop's battery is there
};

enum class Tier {
    NoDriver,  // no graphics driver (Windows' basic display adapter) or no Direct3D 11: the game's own look only
    Old,       // Direct3D 11 without 12 (Radeon HD 5000/6000, GeForce 400-600 on old drivers)
    Low,       // Direct3D 12 with less than 4 GB (integrated graphics, small cards)
    Middle,    // Direct3D 12, 4 to 8 GB
    High,      // Direct3D 12, 8 GB or more
    // 2.12: integrated graphics with Direct3D 12 - weak (Intel HD/UHD, Radeon Vega 3-8): the super-light mode; strong
    // (Iris Xe, Arc in Core Ultra, Radeon 680M/780M/880M/890M): the low set with 2x MSAA
    IntegratedWeak,
    IntegratedStrong
};

struct AutoSetup {
    Tier tier = Tier::NoDriver;
    Preset preset = Preset::Plain;
    std::vector<IniEdit> edits;  // the preset's and the rest, every one of uaro-graphics.ini
    bool ai = false;             // the AI textures on (the pack is there and the card carries them)
    bool aiWorld = false;        // the ground's, the objects' and the effects' too (not only sprites and icons)
    // 1.3.3: the interface's size on the Screen page - a whole number of times the game's pixels (the crispest),
    // the game at about 1000 lines or more: 100 % up to 1440p, 200 % at 4K
    int ui = 100;
    std::string dlss;  // 1.3.3: NVIDIA RTX - "dlaa" up to 2560x1440, "quality" above; "" untouched
    bool soundEngine = false;  // Windows 10 and later: the sound placed around the player
};

AutoSetup autoSetup(const Machine& m);
// 2.12: integrated by its memory - a little of its own (1 GB or less) and more of the computer's; strong by its name.
bool integratedByMemory(unsigned long long dedicatedMb, unsigned long long sharedMb);
bool strongIntegrated(const std::string& adapter);
// 3.0.24-beta.38 (the laptop's run: «AMD Radeon(TM) 610M» showed 2022 MB of its own - the BIOS's 2 GB - and passed for
// a card of its own; with 4 GB such an APU was a middle card, «Баланс» with 4x MSAA): AMD's integrated graphics by
// name - «Radeon(TM) Graphics», «Vega N Graphics», «Radeon(TM) 610M» ... «890M», «8060S» (no RX, HD, R7 or Pro model)
bool apuByName(const std::string& adapter);

// 2.12: the app's start - a fresh install (the app never ran: no language, no statistics' answer) is set up for its
// card at once; a used one's card and screen are only recorded ([utility] machine); a changed one is asked about.
enum class FirstStart { Nothing, Apply, Ask, Record };
std::string machineKey(const Machine& m);  // "adapter|vramMb|WxH"
// 3.0.11-beta.60 (the autopilot): `playedHere` - the driver's log is in this folder; another machine recorded where no
// game was played yet is an installed client copied with its packer's settings: set up silently, not asked
FirstStart firstStart(bool usedBefore, const std::string& kept, const std::string& now, bool playedHere);
// 3.0.9-beta.7 (the owner, R-3FS6YX «розмазує модель чара»): the world whole for everyone - a [quality] world_scale
// under 100 (the old cards' 75 % of the automatic setup since 2.5.16) back to 100 once, with [utility]
// world_scale_reset marking it done, so that a share the player picks after it stays. The edits for a file's keys
// (readIni); none once marked. The driver at the game's start and the settings app when it opens.
std::vector<IniEdit> worldScaleReset(const std::map<std::string, std::string>& ini);
// 3.0.24-beta.148 (the owner 5.12: «сделай так чтобы в настройках новый интерфейс по дефолту были новые интерфейсы»,
// «Да, с пакетами», «Включить всем один раз»): the windows of things (kItemWindows) with their own packets
// (kItemPackets) on for every install once - [utility] item_windows_on = 1 the mark; a player of the game's own
// interface ([interface] minimap = 0) the mark alone; a window turned off after the mark stays off. In place of
// 3.0.24-beta.1's «the game's own for everyone» (item_windows_off) and 3.0.24-beta.47's «back» (item_windows_back)
extern const char* const kItemWindows[11];
extern const char* const kItemPackets[8];
std::vector<IniEdit> itemWindowsOn(const std::map<std::string, std::string>& ini);
// 3.0.24-beta.46 (the audit 28.11, the owner's «да»): windows opaque by default - [interface] window_opacity at the
// old default 90 to 100 and [utility] windows_opaque = 1, once (a player's own value other than 90 stays)
std::vector<IniEdit> windowsOpaqueOnce(const std::map<std::string, std::string>& ini);
// 3.0.25-beta.15 (the owner 10.12, the winter page's 9 «Сосульки и пар — включить по умолчанию на зиму?» - «да»):
// [effects] season_icicles and season_breath on once for every install ([utility] winter_bits_on = 1 the mark) - a
// day after 3.0.25-beta.13 had them off by default; turned off after the mark, they stay off
std::vector<IniEdit> winterBitsOnce(const std::map<std::string, std::string>& ini);
// 3.0.26-beta.23 (the owner 14.12: «давай» - Assumptio in gold on the winter's snow on by default): [effects]
// season_halo on once for every install ([utility] season_halo_on = 1 the mark) - 3.0.26-beta.19 to .22 had it off
// by default; turned off after the mark, it stays off
std::vector<IniEdit> seasonHaloOnce(const std::map<std::string, std::string>& ini);
// 3.0.29-beta.47 (the audit's task 9): [renderer] bridge on once for every install ([utility] bridge_on = 1 the mark) -
// the picture drawn by the 64-bit renderer beside the game, not on the game's own thread. Measured 31.12 with DLSS and
// the HD textures off: 168 frames a second -> 235 in Aldebaran, 67 -> 107 in Prontera's 3D view. A computer with no
// graphics card (Windows' basic driver) the mark alone; turned off after the mark, it stays off. Under Wine the game's
// process draws all the same (core/platform)
std::vector<IniEdit> bridgeOnce(const std::map<std::string, std::string>& ini);
// 3.0.11-beta.58 (the autopilot, the owner: «делай»): an install set up before it moves over once ([utility]
// autopilot = 1) - its effects set as its card's memory gave it (1 weak, 2 medium, 3 strong) to the automatic one, and
// with the automatic set (not the super-light mode) keep_fps 0 or 45 to 60; a set the player picked stays. The driver
// at the game's start and the settings app when it opens.
std::vector<IniEdit> autopilotOnce(const std::map<std::string, std::string>& ini, int memoryLevel);

}  // namespace uagfx::settings
