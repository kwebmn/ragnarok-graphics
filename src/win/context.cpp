#include "win/context.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "core/effect_costs.hpp"
#include "core/effect_exe.hpp"
#include "core/effect_groups.hpp"
#include "core/game_camera.hpp"
#include "core/grid_cell.hpp"
#include "core/ground_way.hpp"
#include "core/layout.hpp"
#include "core/light_mode.hpp"
#include "core/live_config.hpp"
#include "core/model_census.hpp"
#include "core/settings/lang.hpp"
#include "core/usage.hpp"
#include "pad/win/runtime.hpp"
#include "win/answer_card.hpp"
#include "win/buff_overlay.hpp"
#include "win/code_page.hpp"
#include "win/crisp/crisp.hpp"
#include "win/cursor_look.hpp"
#include "win/game_camera.hpp"
#include "win/grid_cell_hook.hpp"
#include "win/holiday_hats.hpp"
#include "win/interface_parts.hpp"
#include "win/loading_bar.hpp"
#include "win/log.hpp"
#include "win/map_entry_hook.hpp"
#include "win/map_start.hpp"
#include "win/model_census.hpp"
#include "win/net_trail.hpp"
#include "win/notifier.hpp"
#include "win/part_marks.hpp"
#include "win/paths.hpp"
#include "win/qpc.hpp"
#include "win/real_ddraw.hpp"
#include "win/sound_engine.hpp"
#include "win/sound_hook.hpp"
#include "win/sprite_hook.hpp"
#include "win/startup.hpp"
#include "win/texture_hook.hpp"
#include "win/uaui.hpp"
#include "win/updates_hook.hpp"
#include "win/view3d.hpp"

namespace uagfx::win {
namespace {

// 3.0.11-beta.102 (the concept «Контроллер в интерфейсе uaRO»: «Курсор при игре с контроллера скрыт и не прыгает;
// двинул мышь — он там, где был»): the game's cursor out of the frame while the controller plays and its stick walks
// by the map's cells (nothing to point at: the arrow on the ground shows the way)
void hidePadCursor(FrameRecord& record, PadWalk walk) {
    static bool told = false;
    if (walk != PadWalk::Arrow || !uapad::runtime::look().shown) return;
    int cx = 0, cy = 0;
    if (!readGameCursor(cx, cy)) return;
    const int at = panel::cursorDraw(record, float(cx), float(cy));
    if (at < 0) return;
    record.dropCommand(size_t(at));
    if (!told) {
        told = true;
        LOG_INFO("pad: the game's cursor hidden while the controller plays (the mouse brings it back where it was)");
    }
}

}  // namespace

EffectSettings Context::madeEffects(const EffectSettings& file) const {
    // 2.5.20: as the light modes leave them - super-light none, the battery's at most the weak set's
    EffectSettings e = light::effectsOf(effect_groups::effective(file, cardLevel()), light_);
    e = effect_groups::looksStyled(e);  // 3.0.18-beta.183: [effects] skill_looks
    // 3.0.4-beta.35: a card weak by its memory - the grass thinned (its roots on every second row), even raised by its
    // speed; keep_fps thins it too (keepOff_'s grass_thin)
    e.grassThin = startup().memoryLevel == 1;
    e.lean = startup().memoryLevel == 1;  // 3.0.24-beta.43: and the dearest effects' lean ways
    return e;
}

const EffectSettings& Context::effects() const {
    if (test_.running()) return testFx_;  // 3.0.5-beta.6: the set «Тест графіки» shows
    if (!effectsMade_) {
        effects_ = madeEffects(config.effects);
        effectsMade_ = true;
        // 3.0.25-beta.6: the holiday's tree (into Prontera's map as it is read) and the winter's sounds by them
        setHolidayTree(effects_.seasons && effects_.holidayTree, effects_.seasons && effects_.holidaySnowmen,
                       effects_.seasons && effects_.holidayTownTrees, effects_.holiday);
        setHolidayMusic(effects_.seasons && effects_.holidayMusic, effects_.holiday);  // 3.0.25-beta.21
        holidayhatswin::set(effects_.seasons && effects_.holidayHats, effects_.holiday);  // 3.0.25-beta.46
        audio::configureWinter(effects_.seasons, effects_.season, effects_.seasonWind, effects_.seasonCrunch);
    }
    return effects_;
}

Context& Context::get() {
    static Context c;
    return c;
}

Context::Context() {
    InitializeCriticalSection(&cs_);
    // 3.0.3-beta.11 (the user: «счетчик кадров замер»): the frame counter and the console are windows of their own over
    // all others - hidden when the game window goes behind, not left over another game window with what they last said
    windowSwitch_.onLeave = [this] {
        fps_.hide();
        console_.hide();
    };
    windowSwitch_.onBehind = [this] { behind(); };  // 3.0.3-beta.12
    screenWidth = GetSystemMetrics(SM_CXSCREEN);  // what a windowed client sees until SetDisplayMode
    screenHeight = GetSystemMetrics(SM_CYSCREEN);
}

bool Context::setTarget(int width, int height) {
    if (renderer) renderer->setWindow(window);
    if (!renderer || !renderer->setTarget(width, height)) return false;
    scaledWidth_ = width;  // the renderer is back at the game's size until the next present
    scaledSamples_ = 1;    // and at one sample per pixel
    scaledUpscale_ = false;
    scaledHeight_ = height;
    scaleMade_ = true;     // that target exists (0.4.2 review)
    record.reset();
    installShadowHandler();
    if (!shadow.resize(width, height, screenFormat)) {
        LOG_ERROR("cannot allocate the %dx%d CPU copy of the target", width, height);
        return false;
    }
    return true;
}

namespace {
// 3.0.27-beta.90 (F221): the way's draw (win/ground_way) in the frame as it goes to the renderer - once in 5 seconds
void tellWay(const FrameRecord& r) {
    static ULONGLONG at = 0;
    if (GetTickCount64() - at < 5000) return;
    for (size_t i = 0; i < r.commands().size(); ++i) {
        const Command& c = r.commands()[i];
        if (c.type != Cmd::Draw || r.draws()[c.index].effectId != uagfx::groundway::kDrawId) continue;
        at = GetTickCount64();
        size_t later = 0;  // the world's draws after it
        for (size_t k = i + 1; k < r.commands().size(); ++k)
            later += r.commands()[k].type == Cmd::Draw && !r.commands()[k].ui;
        LOG_DEBUG("ground way: in the frame sent - command %zu of %zu, the interface from %zu, %zu of the world's "
                  "draws after it", i, r.commands().size(), r.firstInterface(), later);
        return;
    }
}
}  // namespace

void Context::flush() {
    if (!renderer || record.empty()) return;
    // Also when execute throws (out of memory): played again, the record's draws would show twice (0.5.2 review 2c).
    struct Done {
        Context& c;
        ~Done() {
            c.record.reset();
            c.shadow.gpuChanged();
        }
    } done{*this};
    // Part 4: the world goes back into world space with the camera of this frame; 0.19: the modern water draws its
    // waves and reflections in the world, with the same camera; 0.23, 0.24: the torches' flicker and the smoke's
    // wisps keep to their places in the world with it; 0.25, 0.28: the map file's lamps and fireflies stand in it.
    // 0.46.1: Direct3D 11 draws none of them.
    if (wlog::enabled(LogLevel::Debug)) tellWay(record);  // 3.0.27-beta.90 (F221)
    const EffectSettings fx = effects();
    // 1.8.4: every effect the renderer draws itself - the grass, the living world, the materials... need the camera
    // too (only the older ones were listed: alone, the newer ones went without it)
    const bool world = drawnByRenderer(fx);
    // 2.5: Direct3D 11 takes it too - its water (0.99, never given it until now), haze, sky and weather
    // 3.0.20-beta.9: and the game's still models by the renderer ([view3d] own_models) - placed by this camera
    // 3.0.22-beta.30 (the owner's video session: «при включении Pause ... мелькают странные ракурсы сверху»): under
    // Pause too - the renderer kept the 3D view's last camera all Pause long (its sky and haze over the old picture)
    if (renderer->remix() || !enhanced_ || world || config.view3dOwnModels) {
        passCamera();
    }
    // 3.0.13-beta.26: [effects] fade_models - the hole round the character, told while there is one
    const bool hole = enhanced_ && hole_[3] > 0.0f;
    if (hole || holeSent_) {
        const float none[8] = {};
        renderer->setSeeThrough(hole ? hole_ : none, hole ? holeFlags_ : uint8_t(0));
        holeSent_ = hole;
    }
    modelcensus::beforeRecord();  // 3.0.20-beta.4: the frame's nodes left out of the game's draw, before its draws
    renderer->execute(record);
}

bool Context::readTarget(std::vector<uint32_t>& argb) {
    flush();
    ++stats_.readBacks;
    ++totalReads_;
    return renderer && renderer->readTarget(argb);
}

void Context::writeTarget(const Rect& rect, const uint32_t* argb) {
    record.writeTarget(rect, argb);
    flushIfFull();
}

void Context::flushIfFull() {
    if (record.full()) flush();
}

void Context::updateLight() {
    const ULONGLONG now = GetTickCount64();
    if (!config.batterySaver) {
        onBattery_ = false;
    } else if (!powerChecked_ || now - powerChecked_ >= 3000) {  // a cable pulled out is seen within 3 seconds
        powerChecked_ = now;
        SYSTEM_POWER_STATUS p{};
        onBattery_ = GetSystemPowerStatus(&p) && p.ACLineStatus == 0;
    }
    // 3.0.3-beta.3: several game windows - the ones not played in light, while another one is the main;
    // 3.0.3-beta.9: one asked to be shown next draws whole behind it, one wholly behind another one 2 frames a second
    const bool foreground = !window || GetForegroundWindow() == window || drivenOverMcp();  // 3.0.24-beta.42
    mainWindow_ = frontGame_.main(foreground) || windowSwitch_.summoned(foreground);
    const light::Role role = mainWindow_              ? light::Role::Main
                             : windowSwitch_.hidden() ? light::Role::Hidden
                                                      : light::Role::Other;
    const light::Overrides o = light::overridesOf(config, onBattery_, role);
    if (o == light_) return;
    if (o.other && (!light_.other || o.fpsMax != light_.fpsMax))
        LOG_INFO("windows: another game window is the main one - this one light: no effects, AI pictures or DLSS, "
                 "half the render scale, %d frames a second%s",
                 o.fpsMax, role == light::Role::Hidden ? " (wholly behind another game window)" : "");
    else if (!o.other && light_.other)
        LOG_INFO("windows: the main game window - the settings as the file has them");
    if (o.superLight != light_.superLight)
        LOG_INFO("super-light: %s", o.superLight ? "on - no effects, no AI pictures, the map's ground and houses at "
                                                   "half size, their textures as their colour alone where they have "
                                                   "mip levels, no DLSS; Direct3D "
                                                   "11: the characters at half size with them, 16-bit"
                                                 : "off - the settings as the file has them");
    if (o.battery != light_.battery) {
        if (o.battery)
            LOG_INFO("battery saver: on the battery - %d frames at most, the effects at most the weak set's, the world "
                     "at 75 %% at most", o.fpsMax);
        else
            LOG_INFO("battery saver: %s - the settings as the file has them",
                     config.batterySaver ? "on the mains" : "off");
    }
    light_ = o;
    effectsMade_ = false;  // effects() made again
}

// 2.7.14: the cards' sparkles (Device7::record) - added light of their own kind: no soft particle (2.7.14)
void Context::drawSparkles() {
    for (const Sparkle& s : sparkles) {
        DrawCmd cmd;
        cmd.state = record.addState(s.setup);
        cmd.effect = uint8_t(effect_exe::Kind::Glint);
        cmd.primitive = d3d7::PT_TRIANGLELIST;
        cmd.fvf = d3d7::FVF_TL1;
        record.draw(cmd, s.v, glint::kSparkle, nullptr, 0);
    }
    sparkles.clear();
    if (orbSprites > 0 && orbLogs < 3) {  // 2.7.26: which of Ruwach's sprites the ball is on, the first frames
        ++orbLogs;
        const glint::OrbHeads::Head* h = orbHeads.heads().empty() ? nullptr : &orbHeads.heads()[0];
        LOG_INFO("orbs of light: %d of Ruwach's sprites, %d of them up in the air (the others its shadows); the head "
                 "%.0f pixels across, alpha %.2f, at %.0f,%.0f",
                 orbSprites, orbOwn, h ? h->size : 0.0f, h ? h->alpha : 0.0f, h ? h->x : 0.0f, h ? h->y : 0.0f);
    }
    orbSprites = orbOwn = 0;
    for (const glint::OrbHeads::Head& h : orbHeads.heads()) {  // 2.7.25
        glint::Vertex v[glint::kOrb];
        glint::orb(h.x, h.y, h.z, h.rhw, h.size, v);
        DrawCmd cmd;
        cmd.state = record.addState(orbSetup);
        cmd.effect = uint8_t(effect_exe::Kind::Glint);
        cmd.primitive = d3d7::PT_TRIANGLELIST;
        cmd.fvf = d3d7::FVF_TL1;
        record.draw(cmd, v, glint::kOrb, nullptr, 0);
    }
    orbHeads.clear();
}

void Context::markGameWindows(size_t facesBefore) {
    Guard guard;
    if (gameWindowsMarked_) return;  // the first time a frame
    gameWindowsMarked_ = true;
    gameWindowsFaces_ = facesBefore;
}

void Context::markNpcPicture(size_t facesAfter) {
    Guard guard;
    if (pictureFaces_ == SIZE_MAX) pictureFaces_ = facesAfter;  // the first time a frame, as its windows' mark
}

void Context::markInterfaceEnd(size_t faces) {
    Guard guard;
    interfaceFaces_ = faces;
}

uitheme::Look Context::interfaceLook() const {
    uitheme::Look look = lookOf(config);
    // 3.0.25-beta.7: winter's frost on the windows
    look.winter = interfaceparts::winter(effects(), effects().seasonUi);
    return look;
}

partsturn::Where Context::whereNow() const { return {mapStarts(), mapStarting(), inGameWorld()}; }

bool Context::drawOwnParts() {
    switch (partsTurn_.of(whereNow())) {
        case partsturn::Parts::All: return false;
        case partsturn::Parts::LoadingBar:
            if (partsK_ <= 0.0) break;  // no present yet
            uaui::begin(window, gameCodePage(config), partsK_, partsW_, partsH_, interfaceLook());
            uaui::anew();  // 3.0.27-beta.80 (F191): the bar alone, not a panel's size corner under the pointer
            loadingbarwin::frame(interfaceConfig().loadingBar, partsK_, partsW_, partsH_);
            uaui::end();
            uaui::draw(record, *renderer, uaui::Layer::Top);
            break;
        case partsturn::Parts::Pointer:
            hidePadCursor(record, config.padWalk);
            cursorlook::draw(record, *renderer);
            break;
    }
    return true;
}

void Context::endScene() {
    // 3.0.3-beta.12 (the user's R-KVTEMT: «всеравно курсор не видно»): the scene goes to the GPU here, before the
    // present - beta.9's and beta.11's panel, put in at the present, found no cursor in an empty record and covered it
    const uint32_t sceneWork = record.takeWork();
    paceWork_ += sceneWork;  // 3.0.19-beta.52: the game's draws, for the frame's pace
    const bool drawn = sceneWork > 0;
    // 3.0.11-beta.215: the next frames' cell under the mouse - none while the cursor is hidden (hidePadCursor's rule)
    // 3.0.16-beta.7: [interface] mouse_cell - the game's cell hidden, ours drawn (win/ground_marks)
    hideGridCell(gridcell::hides(config.padWalk == PadWalk::Arrow, uapad::runtime::look().shown) ||
                 interfaceConfig().mouseCell);  // 3.0.22-beta.25: the old client's cell under Pause
    if (photoNow()) {  // 3.0.4-beta.5: the photo mode - the world alone (.16: a big shot)
        const size_t dropped = record.dropInterface();
        // 3.0.22-beta.30 (the owner's video session: «выключается режим фото: возвращаются чат и окна» after Pause):
        // the first frames after the compare key - what the photo mode left out of them
        if (photoToldFrames_ > 0) {
            --photoToldFrames_;
            LOG_INFO("photo mode: %zu of the game's interface draws left out of a frame after the compare key (the "
                     "driver's windows not drawn)", dropped);
        }
    }
    if (drawn && renderer && !photoNow() && partsTurn_.of(whereNow()) == partsturn::Parts::All)
        buffoverlay::draw(record, *renderer);  // 3.0.4-beta.6: the buffs' times
    const bool parts = panelSlot_.endScene(drawn) && renderer && !photoNow();
    if (parts && drawOwnParts()) {  // 3.0.27-beta.79 (F189): a map's loading picture, another place's first one
        record.takeWork();
    } else if (parts) {
        hidePadCursor(record, config.padWalk);  // 3.0.11-beta.102: no cursor while the controller plays
        // 3.0.11-beta.109 (the concept «Концепция окон и инвентаря», question 5 «да»): the game's own windows (the ones
        // the driver does not draw anew - the arrows' list, the storage, the trade, its options) and its cursor out of
        // the frame while the driver's interface is drawn, back after the driver's windows: over them
        // 3.0.11-beta.185: from its interface's draw past the faces it filed before its windows - the world and the
        // names over the heads, the chat's balloons stay under the driver's windows
        // 3.0.11-beta.190 (R-RCFQHR): to the interface list's end - the depth-sorted screen list after it (the bars
        // under the characters) stays under the driver's windows
        // 3.0.27-beta.43: the NPC's picture, the first of them, back over the panels and under the driver's windows
        std::vector<Command> game, picture;
        size_t sorted = 0;
        if (gameWindowsMarked_ && gameWindowsFaces_ != SIZE_MAX) {
            const size_t from = record.interfaceDraw(gameWindowsFaces_);
            const size_t to = interfaceFaces_ != SIZE_MAX && interfaceFaces_ >= gameWindowsFaces_
                                  ? record.interfaceDraw(interfaceFaces_)
                                  : record.commands().size();
            sorted = record.commands().size() - std::min(to, record.commands().size());
            const size_t mid = pictureFaces_ != SIZE_MAX && pictureFaces_ > gameWindowsFaces_
                                   ? record.interfaceDraw(pictureFaces_)
                                   : from;
            size_t world = 0;  // 3.0.11-beta.294 (R-WTXHXN): the world's draws among them stay under the panels
            FrameRecord::TakenInterface taken = record.takeInterface(from, mid, to, world);
            game = std::move(taken.over);
            picture = std::move(taken.under);
            if (!picture.empty() && !pictureTold_) {
                pictureTold_ = true;
                LOG_INFO("windows: the NPC's picture (%zu draws) under the driver's windows, over its panels",
                         picture.size());
            }
            if (world > 0 && worldInWindowsTold_ < 5) {
                ++worldInWindowsTold_;
                LOG_INFO("windows: %zu of the world's draws among the game's own windows (from its interface draw "
                         "%zu, %zu faces filed before them%s) - kept under the driver's interface",
                         world, from, gameWindowsFaces_,
                         interfaceFaces_ == SIZE_MAX ? ", its interface list's end not known" : "");
            }
        }
        // 3.0.11-beta.193 (R-9RSSAW): the game's cursor is among them - while they are out, a part looking for it
        // (panel::cursorDraw, to stay under it) finds none, not the bar under the mouse
        record.setCursorAside(!game.empty() || !picture.empty());
        if (!game.empty() && !gameWindowsTold_) {
            gameWindowsTold_ = true;
            LOG_INFO("windows: the game's own windows and its cursor (%zu draws) over the driver's interface; the "
                     "world, the %zu faces filed before them (the names, the balloons) and %zu after its interface "
                     "list (the bars under the characters) under it",
                     game.size(), gameWindowsFaces_, sorted);
        }
        const double from = qpc::nowMs();
        drawInterface(game, picture);
        stats_.ownMs += qpc::nowMs() - from;
        record.takeWork();  // the driver's own draws are not the game's
    }
    gameWindowsMarked_ = false;  // 3.0.11-beta.109: the next frame's own
    interfaceFaces_ = pictureFaces_ = SIZE_MAX;
    flush();
}

// The driver's interface into this picture; `game` and `picture` - the game's own windows with its cursor and the NPC's
// picture, taken out of it meanwhile (none but at the scene's end): back over the driver's windows, over its panels
void Context::drawInterface(std::vector<Command>& game, std::vector<Command>& picture) {
    partsBegin();
    interfaceparts::drawPanels(record, *renderer);
    partMark("panels drawn");
    if (!picture.empty()) record.putBack(picture);  // 3.0.27-beta.43
    interfaceparts::drawWindows(record, *renderer);
    partMark("windows drawn");
    if (!game.empty()) record.putBack(game);  // 3.0.11-beta.109
    record.setCursorAside(false);
    interfaceparts::drawOver(record, *renderer, windowSwitch_);
    partMark("drawn over them");
}

// 3.0.3-beta.8: a picture drawn without a scene of the game's - the interface into it at the present, and only when the
// game drew it anew: the target keeps its pixels across a present, over the same picture again a panel would darken
// itself
void Context::drawLate(bool drawnAnew) {
    if (!panelSlot_.present(drawnAnew) || !renderer || photoNow() || drawOwnParts()) return;
    hidePadCursor(record, config.padWalk);
    std::vector<Command> none;
    drawInterface(none, none);
}

// 3.0.3-beta.12 (R-KVTEMT: «звуки со второго окна слышно»): a game window behind another one - on its full screen the
// game no longer presents there, and what its presents did stopped with them: its sounds' fade (the background's
// volume, the other windows quiet) and its entry for the other windows' panels (its HP and SP)
void Context::behind() {
    Guard guard;
    if (!window || !renderer) return;
    if (!checkingWindows_ && GetTickCount64() - windowsAt_ >= 250) {
        windowsAt_ = GetTickCount64();
        checkingWindows_ = true;
        windowSwitch_.check(window, false, readOwnName(), config);
        checkingWindows_ = false;
    }
    mainWindow_ = frontGame_.main(false);
    soundFrame(false, mainWindow_ || config.windowOthersMusic, mainWindow_ || config.windowOthersSounds);
    // 3.0.25-beta.41 (the MCP check 11.12: «notify: the game behind - told from now» ten times a second): in front
    // while driven over the MCP, as its presents say (drivenOverMcp) - this timer and they took turns till now
    notifier::frame(window, drivenOverMcp(), mainWindow_, config);  // 3.0.4-beta.3
    answercard::behind(window);                                       // 3.0.9-beta.4: a new answer told from behind
    // 3.0.26-beta.13 (R-B3F24Y, R-QCJNUC: one tester's full screen, «Одразу в гру» and away at once): the way onto a
    // map - a quick restart's held selection, its pings - lived in the presents: behind, the selection never went and
    // the character server closed the quiet connection a minute on; the game's login loop polls its connection behind
    // too (uaRO.exe 0x5A0180 - only its drawing is skipped), so what is queued here goes out
    mapEntryFrame(config.connection, window);
    nettrailwin::frame(config.reportDisconnects, map_, drivenOverMcp());  // a drop's file: behind, not in front
    // 3.0.26-beta.15 (the MCP check of .14, 13.12: on the login screen the game behind drew nothing for minutes and
    // every MCP call timed out - only the minimised branch of the presents answered): answered from here too, all
    // but a screenshot
    mcpFrame(false);
}

// The compare key's turn (Pause, Scroll Lock); 3.0.22-beta.32: the MCP's «pause» too
void Context::toggleCompare() {
    enhanced_ = !enhanced_;
    // 3.0.22-beta.30 (the owner's video session: «выключается режим фото» after Pause): the photo mode told too
    LOG_INFO("compare key: improvements %s (the photo mode %s)", enhanced_ ? "on" : "off", photo_ ? "on" : "off");
    photoToldFrames_ = photo_ ? 3 : 0;
    // 3.0.22-beta.18 (the owner's R-WSFMDB: «когда отключаешь графику то все нововведения отключались совсем и
    // работала старая графика»): the 3D view too - the game's own camera while they are off; 3.0.22-beta.30 (the
    // owner's video session: «было первое лицо, становится вид из-за спины»): held as it is and back the same -
    // the view, the free camera and its flight, the look, the zoom (it was turned off and asked anew); the own
    // models and the 3D view's thin ground follow enhanced_ below
    view3dwin::hold(!enhanced_, enhanced_ ? "the compare key - the improvements back"
                                          : "the compare key (Pause, Scroll Lock) - the game's own picture");
    // 2.15 said on the screen while they were off (a stray press looked like a broken game); 3.0.22-beta.29 (the
    // owner: «убери надпись про паузу ... пускай будет тупо старый клиент без надписи»): no line - whatever was
    // said goes too, and nothing more is said while they are off (core/overlay_line Notes)
    notes_.toggled();
    fps_.setNote(notes_.shown());
    // 3.0.22-beta.25: and the old client's interface - the driver's parts off, the game's windows back (ui below)
    classicFresh_ = false;
    if (!enhanced_) LOG_INFO("compare key: the old client's interface too - the driver's windows and bars off");
}

bool Context::drivenOverMcp() const {  // 3.0.24-beta.42
    return light::drivenOverMcp(config.mcpEnabled, mcpCalledMs_, GetTickCount64());
}

void Context::noteGroundFactors() {
    float f[3] = {1.0f, 1.0f, 1.0f};
    if (!knownGameBuild() || !readGame(::uagfx::modelcensus::kFactors, f, sizeof f)) f[0] = f[1] = f[2] = 1.0f;
    camera::setGroundFactors(f);
    if (!groundFactorsTold_ && (f[0] != 1.0f || f[1] != 1.0f || f[2] != 1.0f)) {
        groundFactorsTold_ = true;
        LOG_INFO("own ground: the game draws its ground in the factors %.3f %.3f %.3f now (uaRO.exe 0x7710E4 - the "
                 "night, a dungeon's darkness): the own ground's walls in them too", f[0], f[1], f[2]);
    }
}

void Context::noteCharacter(bool known) {
    float view[12], at[3] = {};
    known = known && readCameraAndTarget(view, at);
    camera::setCharacter(known, at);
}

// The game's camera to the renderer, with what the world is lit by and stands round the character; false: none now
bool Context::passCamera() {
    float view[12];
    float targetZ = 0;
    const bool known = readGameCamera(view);
    if (!known || !readCameraTargetDepth(targetZ)) targetZ = 0;
    noteGroundFactors();
    noteCharacter(known);
    renderer->setCamera(known, view, targetZ);
    return known;
}

const Config& Context::interfaceConfig() {
    if (enhanced_) return config;
    if (!classicFresh_) {
        classic_ = classicLook(config);
        classicFresh_ = true;
    }
    return classic_;
}

// 3.0.4-beta.35: a line on the screen for 10 s (the frame counter's)
void Context::sayOnScreen(const std::wstring& note, bool evenOff) {
    notes_.say(note, GetTickCount64(), enhanced_, evenOff);
    fps_.setNote(notes_.shown());
}

const std::string& Context::iniPath() {
    if (iniPath_.empty()) iniPath_ = ourFile(layout::File::Ini);
    return iniPath_;
}

void Context::watchSettings() {
    const uint64_t now = GetTickCount64();
    if (settingsChecked_ && now - settingsChecked_ < 1000) return;
    settingsChecked_ = now;
    const std::string path = ourFile(layout::File::Ini);
    iniPath_ = path;  // 3.0.18-beta.172: the frame's users take it from here - not a file lookup each frame
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &a)) return;  // no file: the defaults stay
    const uint64_t size = (uint64_t(a.nFileSizeHigh) << 32) | a.nFileSizeLow;
    if (settingsKnown_ && CompareFileTime(&a.ftLastWriteTime, &settingsTime_) == 0 && size == settingsSize_) return;
    std::string text;
    if (!readTextFile(path, text)) return;  // the settings app is replacing it right now: the next look reads it
    settingsKnown_ = true;
    settingsTime_ = a.ftLastWriteTime;
    settingsSize_ = size;
    ++settingsReads_;
    const LiveUpdate u = liveUpdate(config, parseConfig(text));
    config.written = u.next.written;  // 3.0.27-beta.73: what the settings' windows show - a value put back too
    if (u.applied.empty() && u.waiting.empty()) return;
    const Config was = config;
    config = u.next;  // render_scale, high_resolution, sharpen, vsync and fps_limit are read at every present
    settingsChanged();
    // 3.0.4-beta.11: an effect the player turns on now is theirs for this game - keep_fps leaves it (and gives back
    // one it had turned off)
    for (const std::string& k : effect_costs::turnedOn(was.effects, config.effects)) {
        keepByHand_.insert(k);
        if (keepOff_.erase(k)) LOG_INFO("keep_fps: effects.%s turned on again by the player - back on", k.c_str());
    }
    if (config.uiFilter != was.uiFilter) renderer->setUiSharp(config.uiFilter == UiFilter::Sharp);
    if (config.language != was.language)  // 3.0.11-beta.174: our words in the language chosen in the settings app
        setLanguage(
            settings::windowLang(settings::parseLang(config.language), PRIMARYLANGID(GetUserDefaultUILanguage())));
    if (config.crispText != was.crispText) {
        if (config.crispText) {
            crisp::install(true);
        } else {
            crisp::uninstall();
            LOG_INFO("crisp text: off (crisp_text = 0)");  // as at a start without it: the Diagnostics page reads it
        }
    }
    if (config.windowArt != was.windowArt) crisp::setWindowArt(config.windowArt);  // 0.41: the windows redrawn
    if (config.fullColour != was.fullColour) setFullColour(config.fullColour);  // 2.5.18: the textures loaded next
    if (config.aiNow.dyes != was.aiNow.dyes) setSpriteDyes(config.aiNow.dyes);  // 2.5.23: the frames written next
    if (config.logLevel != was.logLevel) wlog::setLevel(config.logLevel);
    if (config.fpsCounter != was.fpsCounter) fpsShown_ = config.fpsCounter;  // 2.2.1: at once
    if (config.sound.output != was.sound.output) soundOutput(config.sound.output);  // 3.0.4-beta.1
    if (config.sound.ambience != was.sound.ambience || config.sound.ambienceVolume != was.sound.ambienceVolume)
        audio::configureAmbience(config.sound.ambience, config.sound.ambienceVolume);  // 3.0.4-beta.7
    if (config.statsSend && usage_.begun()) {  // 2.2.1: what was changed in the game - what was liked, or not
        std::string lines;  // 2.2.2: the effects by what is drawn (a set made the player's own changes nothing)
        for (const std::string& a : usage::changes(was.effects, config.effects, cardLevel(), u.applied))
            usage_.change(a, lines);
        writeUsage(lines);
    } else if (!config.statsSend && was.statsSend && usage_.begun()) {
        std::string lines;
        usage_.close(lines);  // the leave taken back: the stretch so far, then nothing more
        writeUsage(lines);
    }
    std::string line = "settings: uaro-graphics.ini changed:";
    for (size_t i = 0; i < u.applied.size(); ++i) line += (i ? ", " : " ") + u.applied[i];
    if (!u.waiting.empty()) line += u.applied.empty() ? " at the next start:" : "; at the next start:";
    for (size_t i = 0; i < u.waiting.size(); ++i) line += (i ? ", " : " ") + u.waiting[i];
    LOG_INFO("%s", line.c_str());
}

}  // namespace uagfx::win
