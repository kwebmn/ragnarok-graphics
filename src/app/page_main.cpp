#include <cstdio>

#include "app/text.hpp"
#include "app/modes.hpp"
#include "app/page.hpp"
#include "app/setting_ids.hpp"
#include "app/status_info.hpp"
#include "app/update.hpp"
#include "core/settings/strings.hpp"
#include "core/update_words.hpp"
#include "core/key_binds.hpp"
#include "core/settings/game_settings.hpp"
#include "core/settings/choice_presets.hpp"
#include "core/settings/presets.hpp"
#include "core/update_check.hpp"
#include "core/version.hpp"

namespace uagfx::app {
namespace {

using namespace settings;

constexpr int kQuality = 2001;
constexpr int kLookFirst = 2040;  // 3.0.17-beta.2: + presets::Choice - «Як виглядає гра»'s three choices
constexpr int kRecommended = 2003;
constexpr int kWhatsNew = 2004;
constexpr int kUpdateCheck = 2005;
constexpr int kUpdateNow = 2006;
constexpr int kMakePack = 2007;
constexpr int kAiMore = 2008;
constexpr int kGetDlss = 2009;  // 2.10: DLSS from the site, in a progress window
constexpr int kNewFeatures = 2010;  // 3.0.18-beta.193: «★ Нові можливості (N)», «Лише змінені» - «Гра»'s before
constexpr int kChangedOnly = 2011;

const Text kQualities[kMainQualityCount] = {Text::MainQualityLow, Text::MainQualityMedium, Text::MainQualityHigh,
                                            Text::MainQualitySuperLight};

std::string firstWord(const std::string& s) { return s.substr(0, s.find(' ')); }  // "2.5.28 build ..." -> "2.5.28"

// 2.6: the Simple mode's Main page - the picture's quality in one choice and the rows a player looks for first (made
// by a page of rows of the schema inside), the state of the driver, the card and the game, the HD textures.
class MainPage : public Page {
public:
    explicit MainPage(PageHost& host) : Page(host), rows_(makeSettingsPage(host, {})) {}

    void build(Panel& p) override {
        Model& m = host_.model();
        p.heading(t(Text::ViewMain));
        p.note(t(Text::MainIntro), Tone::Normal);
        buildLook(p);
        const bool two = p.split();
        p.heading(t(Text::MainPicture));
        const auto quality = mainQualityOf(m.pendingConfig());
        std::vector<std::wstring> items;
        for (Text q : kQualities) items.push_back(t(q));
        if (!quality) items.push_back(t(Text::MainQualityOwn));  // none of them: the player's own
        p.choice(kQuality, t(Text::PageQuality), items, quality ? int(*quality) : kMainQualityCount,
                 t(Text::MainQualityHint));
        // 3.0.28-beta.35: «* після перезапуску» under the rows that need one alone; the rest apply at once
        for (const char* key : {"frames.fps_limit", "frames.vsync"}) rows_->buildRow(p, key);
        p.gap(8);
        bool restart = false;
        for (const char* key : {"quality.dlss", "frames.frame_generation", "display.hdr"})
            restart = rows_->buildRow(p, key) || restart;
        if (restart) p.note(t(Text::AfterRestart));
        p.gap();
        p.heading(t(Text::MainOther));
        rows_->buildRow(p, "sound.engine");
        rows_->buildRow(p, "pad.enabled");  // 2.9: uaRO Pad inside the driver, on by default
        p.note(t(Text::AfterRestart));
        p.gap(8);
        rows_->buildRow(p, "sound.output");  // 3.0.4-beta.1: the Simple mode has no Sound page
        // 3.0.11-beta.303 (the review «Ревизия конфигуратора», E): the new interface and its text on the Main page
        rows_->buildRow(p, "interface.minimap");
        rows_->buildRow(p, "interface.text_size");
        rows_->buildRow(p, "frames.battery_saver");
        p.buttons({{kRecommended, t(Text::MainRecommended), true, true},  // blue (the user)
                   {kWhatsNew, tf(Text::MainWhatsNew, {kVersion})}});
        int fresh = 0;  // 3.0.17-beta.6: the rows new to the player; .193 here, «Гра» is the launcher now
        const settings::Machine machine = m.machine();
        for (const settings::IniSetting& s : settings::iniSettings())
            fresh += m.isNew(settings::sectionKey(s)) && settings::inLists(s, machine) ? 1 : 0;
        p.buttons({{kNewFeatures, tf(Text::PlayNewFeatures, {std::to_string(fresh)}), fresh > 0, fresh > 0},
                   {kChangedOnly, t(Text::PlayChangedOnly), true}});
        if (two)
            p.nextColumn();
        else
            p.gap(16);
        buildState(p);
        p.gap();
        buildTextures(p);
        p.gap();
        p.heading(t(Text::MainKeys));  // 3.0.2-beta.4 (the user): the keys of the game a player should know
        // 3.0.24-beta.56 (the owner's «давай», item 4): the walk mode's line by the player's keys ([keys])
        const settings::Lang l = host_.lang();
        p.note(wide(keybinds::keysList(settings::tr(l, Text::MainKeysList), settings::tr(l, Text::KeysWalkLine),
                                       host_.model().pendingConfig().keys, settings::tr(l, Text::KeySpace))),
               Tone::Normal);
        p.join();
    }

    bool ticks() const override { return checking_; }
    void tick() override {
        if (updateState().kind != UpdateState::Checking) host_.rebuild();  // the check's answer
    }

    void command(int id, int code) override {
        if (isRowId(id) || id == kOutput) {  // 3.0.4-beta.1: the output device's list too
            rows_->command(id, code);
            return;
        }
        Model& m = host_.model();
        HWND ctl = GetDlgItem(host_.window(), id);
        if (id >= kLookFirst && id < kLookFirst + presets::kChoices && (code == CBN_SELCHANGE || code == CBN_CLOSEUP)) {
            const LRESULT sel = SendMessageW(ctl, CB_GETCURSEL, 0, 0);
            const presets::Choice c = presets::Choice(id - kLookFirst);
            if (code == CBN_SELCHANGE && sel >= 0 && sel < presets::variants(c)) setLook(c, int(sel));
            if (code == CBN_CLOSEUP || !SendMessageW(ctl, CB_GETDROPPEDSTATE, 0, 0)) host_.rebuild();
            return;
        }
        if (id == kQuality && (code == CBN_SELCHANGE || code == CBN_CLOSEUP)) {
            const LRESULT sel = SendMessageW(ctl, CB_GETCURSEL, 0, 0);
            if (code == CBN_SELCHANGE && sel >= 0 && sel < kMainQualityCount) setQuality(MainQuality(sel));
            if (code == CBN_CLOSEUP || !SendMessageW(ctl, CB_GETDROPPEDSTATE, 0, 0)) host_.rebuild();
            return;
        }
        if (code != BN_CLICKED) return;
        switch (id) {
            case kRecommended: runAutoSetup(host_); return;
            case kWhatsNew: {
                const std::wstring notes = notesText(m.paths().dir, host_.lang());
                if (notes.empty())
                    host_.message(tf(Text::NotesNone, {kVersion}), false);
                else
                    host_.showNotes(notes);
                return;
            }
            case kUpdateCheck:
                startUpdateCheck();
                host_.rebuild();
                return;
            case kUpdateNow: updateAndReopen(host_, true); return;  // the update's window, then this app again
            case kGetDlss: {
                const std::wstring err = getDlss(GetAncestor(host_.window(), GA_ROOT), m.paths().dir, host_.lang());
                if (!err.empty() && err != L"stopped") host_.message(tf(Text::UpdateNothingChanged, {utf8(err)}), true);
                host_.rebuild();
                return;
            }
            case kNewFeatures: host_.search(kNewQuery); return;
            case kChangedOnly: host_.search(kChangedQuery); return;
            case kMakePack: host_.showView(View::Ai, 2); return;
            case kAiMore: host_.showView(View::Ai, 0); return;
            default: return;
        }
    }

    void scroll(int id, int code, int pos) override { rows_->scroll(id, code, pos); }

private:
    // The presets' values (or the super-light mode) as the player's changes; the game's own quality with a preset.
    // 3.0.17-beta.2 (the concept «простой старт»): «Як виглядає гра» - the picture, the interface, the textures
    // (core/settings/choice_presets), each its nearest variant and «змінено N»
    void buildLook(Panel& p) {
        const Config c = host_.model().pendingConfig();
        p.heading(t(Text::LookHead));
        p.note(t(Text::LookNote));
        for (int k = 0; k < presets::kChoices; ++k) {
            const presets::Choice choice = presets::Choice(k);
            const presets::Match now = presets::match(choice, c);
            std::vector<std::wstring> items;
            for (int v = 0; v < presets::variants(choice); ++v)
                items.push_back(v == now.variant && now.changed > 0
                                    ? tf(Text::LookChanged, {utf8(t(presets::nameOf(choice, v))),
                                                             std::to_string(now.changed)})
                                    : t(presets::nameOf(choice, v)));
            p.choice(kLookFirst + k, t(presets::headOf(choice)), items, now.variant, t(Text::LookHint));
        }
        p.gap();
    }

    void setLook(presets::Choice c, int variant) {
        Model& m = host_.model();
        for (const auto& [key, token] : presets::keysOf(c, variant))
            if (const IniSetting* s = findSetting(key)) m.setToken(*s, token);
        host_.changed();
    }

    void setQuality(MainQuality q) {
        Model& m = host_.model();
        for (const IniEdit& e : mainQualityEdits(q))
            if (const IniSetting* s = findSetting(e.section + "." + e.key)) m.setToken(*s, e.value);
        if (q != MainQuality::SuperLight) {
            const Preset p = q == MainQuality::Low ? Preset::Speed : q == MainQuality::Medium ? Preset::Balance
                                                                                               : Preset::Maximum;
            for (const auto& [name, word] : presetRegWords(p))
                if (const RegSetting* r = findRegSetting(name)) m.setRegWord(*r, word);
        }
        host_.changed();
    }

    void buildState(Panel& p) {
        Model& m = host_.model();
        p.heading(t(Text::MainState));
        const std::string installed =
            m.now().installedVersion.empty() ? std::string(kVersion) : firstWord(m.now().installedVersion);
        const UpdateState u = updateState();
        checking_ = u.kind == UpdateState::Checking;
        const bool offered = u.kind == UpdateState::Done && !u.offer.empty();
        std::wstring line = tf(Text::MainDriver, {installed});
        if (checking_) line += L" · " + t(Text::UpdateChecking);
        if (offered) line += L" · " + tf(u.back ? Text::MainUpdateBack : Text::MainUpdateNew, {u.offer});
        if (u.kind == UpdateState::Done && !offered) line += L" · " + t(Text::MainUpdateNone);
        p.note(line, offered ? Tone::Warn : Tone::Normal);
        if (u.kind == UpdateState::Failed)
            p.note(tf(Text::UpdateFailed, {update::words(host_.lang(), u.error)}), Tone::Bad);
        std::vector<ButtonItem> buttons{{kUpdateCheck, t(Text::UpdateCheck), !checking_}};
        if (offered) buttons.push_back({kUpdateNow, u.back ? tf(Text::UpdateBackButton, {u.offer}) : t(Text::UpdateNow),
                                        true, true});
        p.buttons(buttons);
        const Machine x = m.machine();
        const std::wstring api = x.d3d12 ? L"Direct3D 12" : x.d3d11 ? L"Direct3D 11" : t(Text::MainNoD3d);
        p.note(api + (x.adapter.empty() ? L"" : L" · " + wide(x.adapter)), x.d3d11 ? Tone::Normal : Tone::Bad);
        if (x.vendor == 0x10de) {  // NVIDIA: DLSS and its frame generation
            const bool dlss = dlssInstalled(m.paths().dir);
            p.note(t(dlss ? Text::MainDlss : Text::MainNoDlss), dlss ? Tone::Good : Tone::Muted);
            if (!dlss) p.buttons({{kGetDlss, t(Text::DlssDownload)}});
        }
        p.note(t(m.now().gameRunning ? Text::StatusRunning : Text::StatusClosed));
    }

    void buildTextures(Panel& p) {
        Model& m = host_.model();
        p.heading(t(Text::MainHd));
        rows_->buildRow(p, "ai.enabled");
        const PackSummary s = packSummary(m.paths().dir);
        if (!s.exists)  // 2.15: making it is the developer's; players get it with the full client
            p.note(t(host_.mode() == Mode::Developer ? Text::MainNoPack : Text::PackFromClient));
        else if (s.counted)
            p.note(tf(Text::MainPack, {num((long long)s.pictures), sizeText(s.bytes, host_.lang())}));
        else
            p.note(tf(Text::PackWriting, {sizeText(s.bytes, host_.lang())}));
        if (host_.mode() == Mode::Developer)  // 2.15: the pack comes with the full client; making it is ours
            p.buttons({{kMakePack, t(Text::MainMakePack)}, {kAiMore, t(Text::MainMore)}});
        else
            p.buttons({{kAiMore, t(Text::MainMore)}});
    }

    std::unique_ptr<Page> rows_;  // the schema's rows, built and changed as their pages do
    bool checking_ = false;      // this build saw the update check under way
};

}  // namespace

std::unique_ptr<Page> makeMainPage(PageHost& host) { return std::make_unique<MainPage>(host); }

}  // namespace uagfx::app
