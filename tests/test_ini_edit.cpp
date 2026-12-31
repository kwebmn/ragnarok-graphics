#include <fstream>
#include <sstream>

#include "core/config.hpp"
#include "core/settings/ini_edit.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::settings;

TEST(ini_edit_replaces_only_the_value) {
    const std::string text =
        "; uaRO Graphics\r\n[quality]\r\nsharpen = 50   ; 0-100\r\nrender_scale = 100\r\n";
    CHECK(applyIniEdits(text, {{"quality", "sharpen", "80"}}) ==
          "; uaRO Graphics\r\n[quality]\r\nsharpen = 80   ; 0-100\r\nrender_scale = 100\r\n");
    CHECK(applyIniEdits("[ROExt]\nWindowWidth=1600\n", {{"ROExt", "WindowWidth", "1920"}}) ==
          "[ROExt]\nWindowWidth=1920\n");
    CHECK(applyIniEdits("[frames]\nvsync = \n", {{"frames", "vsync", "1"}}) == "[frames]\nvsync = 1\n");
}

TEST(ini_edit_matches_sections_and_keys_without_case) {
    // ROExt's ini is read by Windows, which ignores case; the line keeps its own spelling.
    CHECK(applyIniEdits("[ROExt]\nwindowwidth=1600\n", {{"roext", "WindowWidth", "1920"}}) ==
          "[ROExt]\nwindowwidth=1920\n");
    CHECK(applyIniEdits("[ROExt]\nWindowLock=1\n", {{"roext", "WindowWidth", "1920"}}) ==
          "[ROExt]\nWindowLock=1\nWindowWidth = 1920\n");
}

TEST(ini_edit_adds_a_missing_key_to_its_section) {
    const std::string text = "[display]\nmode = auto\n\n[quality]\nsharpen = 50\n";
    CHECK(applyIniEdits(text, {{"display", "monitor", "1"}, {"display", "crisp_text", "0"}}) ==
          "[display]\nmode = auto\nmonitor = 1\ncrisp_text = 0\n\n[quality]\nsharpen = 50\n");
    CHECK(applyIniEdits("[display]\n\n[quality]\n", {{"display", "monitor", "1"}}) ==
          "[display]\nmonitor = 1\n\n[quality]\n");
}

TEST(ini_edit_adds_a_missing_section_at_the_end) {
    CHECK(applyIniEdits("[display]\nmode = auto\n", {{"utility", "language", "ru"}}) ==
          "[display]\nmode = auto\n\n[utility]\nlanguage = ru\n");
    CHECK(applyIniEdits("[display]\nmode = auto", {{"display", "monitor", "1"}}) ==
          "[display]\nmode = auto\nmonitor = 1\n");
    CHECK(applyIniEdits("", {{"utility", "language", "uk"}}) == "[utility]\r\nlanguage = uk\r\n");
}

TEST(ini_edit_handles_sections_repeated_by_install_bat) {
    // install.bat appends "[quality] sharpen" and "[display] crisp_text" to older files: every copy of a key changes,
    // and a new key goes into the last copy of its section.
    const std::string text =
        "[display]\r\nmode = auto\r\n[quality]\r\nrender_scale = 100\r\n\r\n[quality]\r\nsharpen = 50\r\n"
        "\r\n[display]\r\ncrisp_text = 1\r\n";
    const std::string out = applyIniEdits(text, {{"quality", "sharpen", "70"}, {"display", "monitor", "2"}});
    CHECK(out ==
          "[display]\r\nmode = auto\r\n[quality]\r\nrender_scale = 100\r\n\r\n[quality]\r\nsharpen = 70\r\n"
          "\r\n[display]\r\ncrisp_text = 1\r\nmonitor = 2\r\n");
    const Config c = parseConfig(out);
    CHECK_EQ(c.sharpen, 70);
    CHECK_EQ(c.monitor, 2);
}

TEST(ini_edit_keeps_bom_cyrillic_and_crlf) {
    const std::string text = "\xEF\xBB\xBF; Настройки\r\n[utility]\r\nlanguage = en ; язык\r\n";
    CHECK(applyIniEdits(text, {{"utility", "language", "ru"}}) ==
          "\xEF\xBB\xBF; Настройки\r\n[utility]\r\nlanguage = ru ; язык\r\n");
}

TEST(ini_edit_reads_lines_the_way_the_parser_does) {
    // The same key in another section, a commented-out key, a section header with spaces and a comment.
    const std::string text = "[ quality ] ; q\nsharpen = 10\n; sharpen = 99\n[frames]\nsharpen = 0\n";
    CHECK(applyIniEdits(text, {{"quality", "sharpen", "20"}}) ==
          "[ quality ] ; q\nsharpen = 20\n; sharpen = 99\n[frames]\nsharpen = 0\n");
}

TEST(ini_read_gives_the_values_parse_config_uses) {
    const auto v = readIni(
        "\xEF\xBB\xBF[Display]\r\nMode = Window ; note\r\n[quality]\r\nsharpen = 10\r\n[quality]\r\nsharpen = 30\r\n"
        "; render_scale = 200\r\nbroken line\r\n[ROExt]\r\nWindowWidth=1600\r\n");
    CHECK(v.at("display.mode") == "Window");
    CHECK(v.at("quality.sharpen") == "30");  // the last copy, as parseConfig
    CHECK(v.count("quality.render_scale") == 0);
    CHECK(v.at("roext.windowwidth") == "1600");
}

namespace {

std::string shippedIni() {
    std::ifstream f(std::string(UAGFX_SOURCE_DIR) + "/dist/uaro-graphics.ini", std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

}  // namespace

TEST(ini_edit_changes_the_shipped_file_in_place) {
    const std::string text = shippedIni();
    CHECK(!text.empty());
    const std::string out = applyIniEdits(text, {{"quality", "sharpen", "90"}, {"display", "crisp_text", "0"}});
    const Config c = parseConfig(out);
    CHECK_EQ(c.sharpen, 90);
    CHECK(!c.crispText);
    CHECK_EQ(out.size(), text.size());  // "50" -> "90", "1" -> "0": the same length, nothing added
}

TEST(ini_edit_takes_a_key_out) {
    // 2.6.22: the old groups' lines taken out once they are written into the effects - every copy, comment and all
    const std::string text = "[effects]\r\ngroup_nature = 0 ; old\r\ngrass = 1\r\n[x]\r\ngroup_nature = 5\r\n"
                             "[effects]\r\ngroup_nature = 1\r\n";
    IniEdit out{"effects", "group_nature", ""};
    out.remove = true;
    CHECK(applyIniEdits(text, {out}) == "[effects]\r\ngrass = 1\r\n[x]\r\ngroup_nature = 5\r\n[effects]\r\n");
    CHECK(applyIniEdits("[effects]\ngrass = 1\n", {out}) == "[effects]\ngrass = 1\n");  // none: nothing added
}

TEST(ini_values_in_the_file_s_order) {
    // 3.0.29-beta.50: the driver, the pad and the settings read an ini by this one function
    std::vector<std::string> seen;
    eachIniValue("lost = 1\n[Pad]\r\nDeadZone = 0.3 ; a comment\r\n# not a line\n[quality]\nnote=\"a;b\"\n[pad]\n"
                 "deadzone=0.4\n",
                 [&](const std::string& key, const std::string& value) { seen.push_back(key + "=" + value); });
    for (const std::string& one : seen) CHECK(one.find("comment") == std::string::npos);
    CHECK_EQ(seen.size(), size_t(4));
    CHECK(seen[1] == "pad.deadzone=0.3");
    CHECK(seen[3] == "pad.deadzone=0.4");
    CHECK(readIni("[Pad]\nDeadZone=0.3\n[pad]\ndeadzone=0.4\n").at("pad.deadzone") == "0.4");
}
