#include <algorithm>
#include <string>

#include "core/config.hpp"
#include "core/settings/auto_setup.hpp"
#include "test.hpp"

using namespace uagfx::settings;

namespace {

std::string valueOf(const AutoSetup& a, const std::string& section, const std::string& key) {
    for (const IniEdit& e : a.edits)
        if (e.section == section && e.key == key) return e.value;
    return "";
}

Machine rtx5060() {  // the developer's: Windows 11, RTX 5060 Ti 16 GB, 4K
    Machine m;
    m.adapter = "NVIDIA GeForce RTX 5060 Ti";
    m.windows10 = m.d3d12 = m.d3d11 = true;
    m.d3d11Level = 0xb100;
    m.vendor = 0x10de;
    m.vramMb = 16384;
    m.screenWidth = 3840;
    m.screenHeight = 2160;
    m.pack = true;
    return m;
}

}  // namespace

TEST(auto_setup_a_strong_nvidia_card) {
    const AutoSetup a = autoSetup(rtx5060());
    CHECK(a.tier == Tier::High && a.preset == Preset::Balance);
    CHECK(valueOf(a, "renderer", "api") == "auto");
    CHECK(valueOf(a, "quality", "render_scale") == "100");  // 0.85: not drawn larger
    CHECK(valueOf(a, "quality", "msaa") == "4");
    CHECK(valueOf(a, "quality", "dlss") == "quality");  // 1.3.3: 4K - Quality
    CHECK(a.ui == 200 && valueOf(a, "sound", "engine") == "1" && valueOf(a, "display", "hdr") == "0");
    CHECK(a.ai && a.aiWorld);
    CHECK(valueOf(a, "ai", "enabled") == "1" && valueOf(a, "ai", "ground") == "1");
    CHECK(valueOf(a, "ai", "generate") == "0");
    CHECK(valueOf(a, "ai", "scale") == "4" && valueOf(a, "effects", "day_cycle").empty());  // 1.5.9
    Machine full_hd = rtx5060();
    full_hd.screenWidth = 1920;
    full_hd.screenHeight = 1080;
    CHECK(valueOf(autoSetup(full_hd), "quality", "render_scale") == "100");
    // 1.3.3: an RTX 3060 on a 1080p HDR monitor - DLAA, the interface at 100 %; 3.0.0-beta.1: HDR stays off (the
    // user: off by default, the player turns it on)
    full_hd.adapter = "NVIDIA GeForce RTX 3060";
    full_hd.vramMb = 12288;
    full_hd.hdr = true;
    const AutoSetup b = autoSetup(full_hd);
    CHECK(valueOf(b, "quality", "dlss") == "dlaa" && b.ui == 100 && valueOf(b, "display", "hdr") == "0");
    Machine gtx = full_hd;  // no RTX: no DLSS
    gtx.adapter = "NVIDIA GeForce GTX 1660";
    gtx.vramMb = 6144;
    CHECK(valueOf(autoSetup(gtx), "quality", "dlss").empty());
    CHECK(valueOf(a, "frames", "fps_limit") == "60" && valueOf(a, "frames", "save_power") == "1");
}

TEST(auto_setup_an_old_radeon_on_direct3d_11) {
    // 0.50: a Radeon HD 6570 (1 GB) on Windows 11 - no Direct3D 12, Direct3D 11 at 11_0.
    Machine m;
    m.windows10 = true;
    m.d3d11 = true;
    m.d3d11Level = 0xb000;
    m.vendor = 0x1002;
    m.vramMb = 1024;
    m.screenWidth = 1920;
    m.screenHeight = 1080;
    m.pack = true;
    const AutoSetup a = autoSetup(m);
    CHECK(a.tier == Tier::Old && a.preset == Preset::Speed);
    CHECK(valueOf(a, "effects", "actor_shadows") == "0");  // 0.90.3: costly in a crowd
    CHECK(valueOf(a, "renderer", "api") == "d3d11");
    CHECK(valueOf(a, "quality", "render_scale") == "100");
    // 3.0.9-beta.7 (the owner, R-3FS6YX: the character smeared at 75 %): the world whole on every card
    CHECK(valueOf(a, "quality", "world_scale") == "100");
    CHECK(valueOf(a, "quality", "msaa") == "0");
    CHECK(valueOf(a, "quality", "dlss") == "off" && valueOf(a, "frames", "frame_generation") == "off");
    CHECK(valueOf(a, "renderer", "bridge") == "0");
    CHECK(a.ai && a.aiWorld);  // 0.57: 1 GB and the textures compressed - the world's too
    CHECK(valueOf(a, "ai", "compress") == "auto");
    // 1.5.9: the tester's reports - x2 pictures and no day and night take a fifth of the card's frame
    CHECK(valueOf(a, "ai", "scale") == "2" && valueOf(a, "effects", "day_cycle") == "0");
    m.vramMb = 512;
    const AutoSetup small = autoSetup(m);
    CHECK(small.ai && !small.aiWorld);  // under 1 GB: sprites and icons only
    CHECK(valueOf(small, "ai", "players") == "1" && valueOf(small, "ai", "ground") == "0");
    m.vramMb = 1024;
    m.pack = false;
    CHECK(valueOf(autoSetup(m), "ai", "enabled") == "0");  // no pack: nothing to show
}

TEST(auto_setup_without_a_graphics_driver) {
    Machine m;
    m.windows10 = m.d3d12 = m.d3d11 = true;  // Windows' basic display adapter makes devices - in software
    m.d3d11Level = 0xb100;
    m.vendor = 0x1414;
    m.pack = true;
    AutoSetup a = autoSetup(m);
    CHECK(a.tier == Tier::NoDriver && a.preset == Preset::Plain);
    CHECK(!a.ai && valueOf(a, "ai", "enabled") == "0");
    CHECK(valueOf(a, "display", "high_resolution") == "0");
    Machine dx10;  // Direct3D 10 alone
    dx10.d3d11 = true;
    dx10.d3d11Level = 0xa100;
    dx10.vendor = 0x10de;
    CHECK(autoSetup(dx10).tier == Tier::NoDriver);
    CHECK(autoSetup(Machine()).tier == Tier::NoDriver);
}

TEST(auto_setup_taa_for_cards_without_dlss) {
    // 0.75: the renderer's TAA where there is no DLSS - a strong AMD card; not NVIDIA's (DLSS), not the old Radeon.
    Machine amd = rtx5060();
    amd.vendor = 0x1002;
    CHECK(valueOf(autoSetup(amd), "quality", "taa") == "1");
    CHECK(valueOf(autoSetup(rtx5060()), "quality", "taa") == "0");
    Machine old = amd;
    old.d3d12 = false;
    old.d3d11Level = 0xb000;
    old.vramMb = 1024;
    CHECK(valueOf(autoSetup(old), "quality", "taa") == "0");
}

TEST(auto_setup_keeps_the_frame_rate_on_smaller_cards) {
    // 0.76: [frames] keep_fps short of a strong card; 3.0.11-beta.58 (the autopilot): 60 on every card, the strong one
    // too, and the automatic set - judged by how the card draws (core/card_speed)
    CHECK(valueOf(autoSetup(rtx5060()), "frames", "keep_fps") == "60");
    CHECK(valueOf(autoSetup(rtx5060()), "effects", "preset") == "auto");
    Machine old = rtx5060();
    old.vendor = 0x1002;
    old.d3d12 = false;
    old.d3d11Level = 0xb000;
    old.vramMb = 1024;
    CHECK(valueOf(autoSetup(old), "frames", "keep_fps") == "60");
    CHECK(valueOf(autoSetup(old), "effects", "preset") == "auto");
    Machine middle = rtx5060();
    middle.vramMb = 6144;
    CHECK(valueOf(autoSetup(middle), "effects", "preset") == "auto");
}

namespace {

Machine integratedCard(const std::string& name) {  // a laptop's integrated graphics: Windows 11, D3D12, 1080p
    Machine m;
    m.adapter = name;
    m.windows10 = m.d3d12 = m.d3d11 = true;
    m.d3d11Level = 0xc100;
    m.vendor = 0x8086;
    m.vramMb = 128;
    m.integrated = true;
    m.battery = true;
    m.screenWidth = 1920;
    m.screenHeight = 1080;
    m.pack = true;
    return m;
}

}  // namespace

// 2.12: integrated graphics told apart (the page QjTrLqpnyyw8qKiUZQ3i24's tiers): the weak ones get the super-light
// mode, the strong ones the low set with 2x MSAA.
TEST(auto_setup_weak_integrated_is_super_light) {
    const AutoSetup a = autoSetup(integratedCard("Intel(R) UHD Graphics 620"));
    CHECK(a.tier == Tier::IntegratedWeak);
    CHECK_EQ(valueOf(a, "quality", "super_light"), std::string("1"));
    CHECK_EQ(valueOf(a, "effects", "preset"), std::string("off"));
    CHECK_EQ(valueOf(a, "quality", "msaa"), std::string("0"));
    CHECK_EQ(valueOf(a, "frames", "fps_limit"), std::string("60"));
    CHECK_EQ(valueOf(a, "frames", "battery_saver"), std::string("1"));
    CHECK_EQ(valueOf(a, "frames", "keep_fps"), std::string("0"));  // its own way to 60 frames
    CHECK(a.ai && !a.aiWorld && valueOf(a, "ai", "scale") == "2");
    CHECK_EQ(valueOf(a, "quality", "dlss"), std::string("off"));
    Machine desktop = integratedCard("AMD Radeon(TM) Vega 8 Graphics");
    desktop.vendor = 0x1002;
    desktop.battery = false;
    const AutoSetup b = autoSetup(desktop);
    CHECK(b.tier == Tier::IntegratedWeak && valueOf(b, "frames", "battery_saver") == "0");
}

TEST(auto_setup_strong_integrated_is_low_with_msaa_2) {
    for (const char* name : {"Intel(R) Iris(R) Xe Graphics", "Intel(R) Arc(TM) Graphics", "AMD Radeon 780M Graphics",
                             "AMD Radeon(TM) 680M"}) {
        const AutoSetup a = autoSetup(integratedCard(name));
        CHECK(a.tier == Tier::IntegratedStrong);
        CHECK(a.preset == Preset::Speed);
        CHECK_EQ(valueOf(a, "quality", "msaa"), std::string("2"));
        CHECK_EQ(valueOf(a, "effects", "preset"), std::string("auto"));  // 3.0.11-beta.58: the autopilot's
        CHECK_EQ(valueOf(a, "frames", "keep_fps"), std::string("60"));
        CHECK_EQ(valueOf(a, "quality", "super_light"), std::string("0"));
    }
}

TEST(integrated_by_memory_and_name) {
    CHECK(integratedByMemory(128, 8192));
    CHECK(integratedByMemory(512, 16384));
    CHECK(!integratedByMemory(4096, 8192));  // a card of its own
    CHECK(!integratedByMemory(1024, 0));      // no shared memory said: not told
    CHECK(strongIntegrated("Intel(R) Iris(R) Xe Graphics"));
    CHECK(strongIntegrated("AMD Radeon 890M Graphics"));
    CHECK(!strongIntegrated("Intel(R) Arc(TM) A770 Graphics"));  // a card of its own
    CHECK(!strongIntegrated("Intel(R) UHD Graphics 770"));
}

TEST(auto_setup_takes_the_fast_card_of_a_laptop) {
    // Optimus: the probe's main adapter is the NVIDIA one the game draws on - its own memory, not integrated
    Machine m = integratedCard("NVIDIA GeForce RTX 3060 Laptop GPU");
    m.vendor = 0x10de;
    m.vramMb = 6144;
    m.integrated = false;
    CHECK(autoSetup(m).tier == Tier::Middle);
}

// 2.12: the app's start - a fresh install set up at once, a used one only recorded, a changed card or screen asked.
TEST(first_start_decides_by_the_install_and_the_machine) {  // an install where the game was played
    CHECK(firstStart(false, "", "RTX|8192|1920x1080", true) == FirstStart::Apply);
    CHECK(firstStart(true, "", "RTX|8192|1920x1080", true) == FirstStart::Record);
    CHECK(firstStart(true, "RTX|8192|1920x1080", "RTX|8192|1920x1080", true) == FirstStart::Nothing);
    CHECK(firstStart(true, "RTX|8192|1920x1080", "RTX|8192|2560x1440", true) == FirstStart::Ask);
    CHECK(firstStart(false, "RTX|8192|1920x1080", "UHD|128|1920x1080", true) == FirstStart::Ask);
    Machine m = rtx5060();
    CHECK_EQ(machineKey(m), std::string("NVIDIA GeForce RTX 5060 Ti|16384|3840x2160"));
}

TEST(world_scale_reset_takes_the_old_share_back_once) {
    // 3.0.9-beta.7: a file of 2.5.16-3.0.9-beta.6 with the old cards' 75 % - 100 and the mark, in one write
    const std::vector<IniEdit> e = worldScaleReset(readIni("[quality]\nworld_scale = 75\n"));
    CHECK(e.size() == 2);
    CHECK(e.size() == 2 && e[0].section == "quality" && e[0].key == "world_scale" && e[0].value == "100");
    CHECK(e.size() == 2 && e[1].section == "utility" && e[1].key == "world_scale_reset" && e[1].value == "1");
    // marked: the share the player picks after it stays
    CHECK(worldScaleReset(readIni("[quality]\nworld_scale = 75\n[utility]\nworld_scale_reset = 1\n")).empty());
    // whole already, or not in the file: the mark alone (a share picked later is the player's)
    for (const char* text : {"[quality]\nworld_scale = 100\n", "[quality]\nrender_scale = 100\n", ""}) {
        const std::vector<IniEdit> m = worldScaleReset(readIni(text));
        CHECK(m.size() == 1 && m[0].section == "utility" && m[0].key == "world_scale_reset" && m[0].value == "1");
    }
    // any share under 100 the file held
    const std::vector<IniEdit> low = worldScaleReset(readIni("[quality]\nworld_scale = 50\n"));
    CHECK(low.size() == 2 && low[0].value == "100");
}

// 3.0.11-beta.58 (the autopilot): an install set up before it - its set as its card's memory gave it, keep_fps 45 or
// 0 - goes over to the automatic set and 60 frames, once; a set the player picked, the custom one and the super-light
// mode stay theirs
TEST(autopilot_once_moves_the_untouched_sets) {
    const auto valueIn = [](const std::vector<IniEdit>& e, const char* section, const char* key) {
        for (const IniEdit& x : e)
            if (x.section == section && x.key == key) return x.value;
        return std::string("-");
    };
    std::vector<IniEdit> e = autopilotOnce(readIni("[effects]\npreset = weak\n[frames]\nkeep_fps = 45\n"), 1);
    CHECK(valueIn(e, "effects", "preset") == "auto" && valueIn(e, "frames", "keep_fps") == "60");
    CHECK(valueIn(e, "utility", "autopilot") == "1");
    e = autopilotOnce(readIni("[effects]\npreset = strong\n[frames]\nkeep_fps = 0\n"), 3);
    CHECK(valueIn(e, "effects", "preset") == "auto" && valueIn(e, "frames", "keep_fps") == "60");
    e = autopilotOnce(readIni("[effects]\npreset = medium\n[frames]\nkeep_fps = 0\n"), 3);  // the player's own
    CHECK(valueIn(e, "effects", "preset") == "-" && valueIn(e, "frames", "keep_fps") == "-");
    CHECK(valueIn(e, "utility", "autopilot") == "1");
    CHECK_EQ(autopilotOnce(readIni("[effects]\npreset = custom\n"), 2).size(), size_t(1));
    CHECK_EQ(autopilotOnce(readIni("[effects]\npreset = off\n[quality]\nsuper_light = 1\n"), 1).size(), size_t(1));
    e = autopilotOnce(readIni(""), 2);  // the file's own defaults: the automatic set already
    CHECK(valueIn(e, "effects", "preset") == "-" && valueIn(e, "frames", "keep_fps") == "60");
    CHECK_EQ(autopilotOnce(readIni("[effects]\npreset = auto\n[frames]\nkeep_fps = 50\n"), 2).size(), size_t(1));
    CHECK(autopilotOnce(readIni("[effects]\npreset = weak\n[utility]\nautopilot = 1\n"), 1).empty());
}

// 3.0.11-beta.60 (the autopilot): an installed client copied with another computer's settings (its packer's machine
// recorded) where no game was played yet is set up for this one silently; one played here is asked, as before
TEST(first_start_sets_up_a_copied_install_silently) {
    CHECK(firstStart(true, "RTX|8192|1920x1080", "UHD|128|1920x1080", false) == FirstStart::Apply);
    CHECK(firstStart(false, "RTX|8192|1920x1080", "UHD|128|1920x1080", false) == FirstStart::Apply);
    CHECK(firstStart(true, "RTX|8192|1920x1080", "UHD|128|1920x1080", true) == FirstStart::Ask);
    CHECK(firstStart(true, "RTX|8192|1920x1080", "RTX|8192|1920x1080", false) == FirstStart::Nothing);
    CHECK(firstStart(false, "", "UHD|128|1920x1080", false) == FirstStart::Apply);
    CHECK(firstStart(true, "", "UHD|128|1920x1080", false) == FirstStart::Record);
}

// 3.0.24-beta.148 (the owner 5.12: «сделай так чтобы в настройках новый интерфейс по дефолту были новые интерфейсы»,
// then «Да, с пакетами» and «Включить всем один раз»): the windows of things on for every install once, with their own
// packets - .1's «the game's own for everyone» and .47's «back» gone; the game's own interface chosen ([interface]
// minimap = 0) - the mark alone; a window turned off after the mark stays off
TEST(item_windows_on_once_with_their_packets) {
    const std::vector<IniEdit> e = itemWindowsOn(
        readIni("[interface]\nitems = 0\ntrade_packets = 0\nchat = 1\n[utility]\nitem_windows_off = 1\n"));
    const auto value = [&e](const char* key) {
        for (const IniEdit& x : e)
            if (x.key == key) return x.value;
        return std::string("<none>");
    };
    for (const char* k : {"items", "equip", "storage", "trade", "cart", "shop", "vending", "counts", "picks",
                          "my_shop", "vend_setup"})
        CHECK(value(k) == "1");
    // 3.0.26-beta.31 (the owner 15.12: «ок»): their own packets built in - no switch written
    for (const char* k : {"shop_packets", "storage_packets", "cart_packets", "vend_packets", "items_packets",
                          "trade_packets", "vend_open_packets", "party_invite"})
        CHECK(value(k) == "<none>");
    CHECK_EQ(e.size(), size_t(12));
    for (size_t i = 0; i + 1 < e.size(); ++i) CHECK(e[i].section == "interface");
    CHECK(e.back().section == "utility" && e.back().key == "item_windows_on" && e.back().value == "1");
    CHECK(value("chat") == "<none>" && value("minimap") == "<none>");
    CHECK(itemWindowsOn(readIni("[interface]\nitems = 0\n[utility]\nitem_windows_on = 1\n")).empty());
    const std::vector<IniEdit> own = itemWindowsOn(readIni("[interface]\nminimap = 0\nitems = 0\n"));
    CHECK(own.size() == 1 && own[0].section == "utility" && own[0].key == "item_windows_on");
}

// 3.0.24-beta.38 (the laptop's run, AMD Radeon 610M: 2022 MB «of its own» - the BIOS's 2 GB - passed for a card of its
// own; with 4 GB such an APU was a middle card, «Баланс» with 4x MSAA, 3-5 ms of a 16-21 ms frame on the 610M): AMD's
// APUs known by their names - the strong ones the strong integrated tier (2x), the others the low tier (no MSAA)
TEST(auto_setup_amd_apus_by_name) {
    for (const char* apu : {"AMD Radeon(TM) 610M", "AMD Radeon(TM) 660M", "AMD Radeon(TM) 780M", "AMD Radeon 890M",
                            "AMD Radeon(TM) Graphics", "AMD Radeon(TM) Vega 8 Graphics",
                            "AMD Radeon(TM) RX Vega 10 Graphics", "AMD Radeon(TM) 8060S Graphics"})
        CHECK(apuByName(apu));
    for (const char* card : {"AMD Radeon RX 6500M", "AMD Radeon RX 7600S", "Radeon RX Vega 56", "AMD Radeon RX 550",
                             "AMD Radeon Pro W6600M", "NVIDIA GeForce RTX 3060 Laptop GPU", "Intel(R) UHD Graphics 620",
                             "AMD Radeon HD 6570", ""})
        CHECK(!apuByName(card));
    Machine m;
    m.windows10 = m.d3d12 = m.d3d11 = true;
    m.d3d11Level = 0xc100;
    m.vendor = 0x1002;
    m.vramMb = 2022;
    m.screenWidth = 1920;
    m.screenHeight = 1080;
    m.battery = true;
    m.adapter = "AMD Radeon(TM) 610M";
    m.apu = apuByName(m.adapter);
    AutoSetup a = autoSetup(m);
    CHECK(a.tier == Tier::Low);
    CHECK_EQ(valueOf(a, "quality", "msaa"), std::string("0"));
    CHECK_EQ(valueOf(a, "quality", "super_light"), std::string("0"));  // not the super-light mode: it holds the low set
    m.vramMb = 4096;  // a BIOS giving it 4 GB: still no middle card
    a = autoSetup(m);
    CHECK(a.tier == Tier::Low);
    CHECK_EQ(valueOf(a, "quality", "msaa"), std::string("0"));
    m.adapter = "AMD Radeon(TM) 780M";
    m.apu = apuByName(m.adapter);
    a = autoSetup(m);
    CHECK(a.tier == Tier::IntegratedStrong);
    CHECK_EQ(valueOf(a, "quality", "msaa"), std::string("2"));
    // a card of its own with 4 GB: a middle card as before («Баланс», 4x MSAA)
    m.adapter = "AMD Radeon RX 6500 XT";
    m.apu = apuByName(m.adapter);
    m.vramMb = 4096;
    a = autoSetup(m);
    CHECK(!m.apu);
    CHECK(a.tier == Tier::Middle);
    CHECK_EQ(valueOf(a, "quality", "msaa"), std::string("4"));
}

// 3.0.24-beta.46 (the audit 28.11, the owner's «да»: windows opaque by default, the main screen's panels translucent):
// [interface] window_opacity at the old default 90 goes to 100 once; another value (the player's own) stays
TEST(windows_opaque_once_from_the_old_default) {
    const std::vector<IniEdit> e = windowsOpaqueOnce(readIni("[interface]\nwindow_opacity = 90\n"));
    CHECK_EQ(e.size(), size_t(2));
    CHECK(e.size() == 2 && e[0].section == "interface" && e[0].key == "window_opacity" && e[0].value == "100");
    CHECK(e.size() == 2 && e[1].section == "utility" && e[1].key == "windows_opaque" && e[1].value == "1");
    const std::vector<IniEdit> own = windowsOpaqueOnce(readIni("[interface]\nwindow_opacity = 85\n"));
    CHECK(own.size() == 1 && own[0].key == "windows_opaque");  // the player's 85 kept, only the mark
    CHECK(windowsOpaqueOnce(readIni("[interface]\nwindow_opacity = 90\n[utility]\nwindows_opaque = 1\n")).empty());
    CHECK_EQ(uagfx::Config{}.windowOpacity, 100);  // a new install: opaque
}

// 3.0.25-beta.15 (the owner 10.12, the winter page's 9 «Сосульки и пар — включить по умолчанию на зиму?» - «да»): the
// icicles and the breath on by default, on once for every install that had them off ([utility] winter_bits_on the
// mark); turned off after the mark, they stay off
TEST(auto_setup_winter_bits_on_once) {
    const std::vector<IniEdit> e = winterBitsOnce(readIni("[effects]\nseason_icicles = 0\nseason_breath = 0\n"));
    CHECK_EQ(e.size(), size_t(3));
    CHECK(e.size() == 3 && e[0].section == "effects" && e[0].key == "season_icicles" && e[0].value == "1");
    CHECK(e.size() == 3 && e[1].section == "effects" && e[1].key == "season_breath" && e[1].value == "1");
    CHECK(e.size() == 3 && e[2].section == "utility" && e[2].key == "winter_bits_on" && e[2].value == "1");
    const std::vector<IniEdit> fresh = winterBitsOnce(readIni("[effects]\nseasons = 1\n"));
    CHECK_EQ(fresh.size(), size_t(3));  // none named: on as the new default, written once
    CHECK(winterBitsOnce(readIni("[effects]\nseason_icicles = 0\n[utility]\nwinter_bits_on = 1\n")).empty());
    uagfx::EffectSettings fx;
    CHECK(fx.seasonIcicles && fx.seasonBreath);  // a new install: on
}

// 3.0.26-beta.23 (the owner 14.12: «давай» - «Assumptio in gold on the snow» on by default; «хотя давай золотой на
// снегу», «синий не очень»): [effects] season_halo on by default, on once for every install that had it off ([utility]
// season_halo_on the mark); turned off after the mark, it stays off
TEST(auto_setup_season_halo_on_once) {
    const std::vector<IniEdit> e = seasonHaloOnce(readIni("[effects]\nseason_halo = 0\n"));
    CHECK_EQ(e.size(), size_t(2));
    CHECK(e.size() == 2 && e[0].section == "effects" && e[0].key == "season_halo" && e[0].value == "1");
    CHECK(e.size() == 2 && e[1].section == "utility" && e[1].key == "season_halo_on" && e[1].value == "1");
    CHECK_EQ(seasonHaloOnce(readIni("[effects]\nseasons = 1\n")).size(), size_t(2));  // none named: written once
    CHECK(seasonHaloOnce(readIni("[effects]\nseason_halo = 0\n[utility]\nseason_halo_on = 1\n")).empty());
    uagfx::EffectSettings fx;
    CHECK(fx.seasonHalo);  // a new install: on
}

// 3.0.29-beta.47 (the audit's task 9): the 64-bit renderer beside the game by default, on once for every install
// ([utility] bridge_on the mark); a computer with no graphics card keeps the game's own process, the mark alone; turned
// off after the mark, it stays off
TEST(auto_setup_bridge_on_once) {
    const std::vector<IniEdit> e = bridgeOnce(readIni("[renderer]\nbridge = 0\n[utility]\nmachine = NVIDIA GeForce GTX "
                                                      "970|4043|1920x1080\n"));
    CHECK(e.size() == 2 && e[0].section == "renderer" && e[0].key == "bridge" && e[0].value == "1");
    CHECK(e.size() == 2 && e[1].section == "utility" && e[1].key == "bridge_on" && e[1].value == "1");
    CHECK_EQ(bridgeOnce(readIni("[renderer]\napi = auto\n")).size(), size_t(2));  // no card written down: on
    const std::vector<IniEdit> none =
        bridgeOnce(readIni("[renderer]\nbridge = 0\n[utility]\nmachine = Microsoft Basic Render Driver|0|1024x768\n"));
    CHECK(none.size() == 1 && none[0].key == "bridge_on");
    CHECK(bridgeOnce(readIni("[renderer]\nbridge = 0\n[utility]\nbridge_on = 1\n")).empty());
    CHECK(uagfx::Config{}.bridge);  // a new install: on
}
