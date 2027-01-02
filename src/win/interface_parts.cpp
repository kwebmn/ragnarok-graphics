#include "win/interface_parts.hpp"

#include <cstdint>
#include <iterator>

#include "core/actor_names.hpp"
#include "core/head_bars.hpp"
#include "core/options_card.hpp"
#include "core/seasons.hpp"
#include "core/trees.hpp"
#include "core/ui_motion.hpp"
#include "core/ui_style.hpp"
#include "pad/win/hooks.hpp"
#include "pad/win/runtime.hpp"
#include "win/actor_names.hpp"
#include "win/ammo_sound.hpp"
#include "win/answer_card.hpp"
#include "win/ask_card.hpp"
#include "win/buff_column.hpp"
#include "win/carry_icon.hpp"
#include "win/cart_window.hpp"
#include "win/cast_bar.hpp"
#include "win/chances_watch.hpp"
#include "win/char_block.hpp"
#include "win/char_diary.hpp"
#include "win/char_make.hpp"
#include "win/char_select.hpp"
#include "win/chat_wheel.hpp"
#include "win/chat_window.hpp"
#include "win/chatroom_window.hpp"
#include "win/client_tables.hpp"
#include "win/collection_watch.hpp"
#include "win/collection_window.hpp"
#include "win/command_window.hpp"
#include "win/companion_window.hpp"
#include "win/console_hint.hpp"
#include "win/context.hpp"
#include "win/cursor_look.hpp"
#include "win/damage_numbers.hpp"
#include "win/detail_window.hpp"
#include "win/edge_arrow.hpp"
#include "win/edge_walk.hpp"
#include "win/emote_window.hpp"
#include "win/equip_window.hpp"
#include "win/exp_bars.hpp"
#include "win/exp_gain.hpp"
#include "win/far_bars.hpp"
#include "win/game_camera.hpp"
#include "win/ground_items.hpp"
#include "win/ground_marks.hpp"
#include "win/ground_thin.hpp"
#include "win/guild_card.hpp"
#include "win/head_bars.hpp"
#include "win/hp_bars.hpp"
#include "win/hotbar.hpp"
#include "win/hud_edit.hpp"
#include "win/hunt_panel.hpp"
#include "win/info_card.hpp"
#include "win/item_window.hpp"
#include "win/key_hint.hpp"
#include "win/key_walk.hpp"
#include "win/loading_bar.hpp"
#include "win/login_card.hpp"
#include "win/low_hp_edge.hpp"
#include "win/macro_card.hpp"
#include "win/map_title.hpp"
#include "win/menu_window.hpp"
#include "win/merc_block.hpp"
#include "win/minimap_proto.hpp"
#include "win/mob_card.hpp"
#include "win/mob_casts.hpp"
#include "win/mob_hp.hpp"
#include "win/msg_box.hpp"
#include "win/mvp_panel.hpp"
#include "win/my_shop.hpp"
#include "win/net_predict.hpp"
#include "win/net_smooth.hpp"
#include "win/net_trail.hpp"
#include "win/net_watch.hpp"
#include "win/next_step.hpp"
#include "win/npc_tag.hpp"
#include "win/npc_talk.hpp"
#include "win/old_windows.hpp"
#include "win/options_card.hpp"
#include "win/osk_window.hpp"
#include "win/own_windows.hpp"
#include "win/pad_assign.hpp"
#include "win/pad_carry.hpp"
#include "win/pad_hint.hpp"
#include "win/pad_panels.hpp"
#include "win/pad_tiles.hpp"
#include "win/part_marks.hpp"
#include "win/party_frames.hpp"
#include "win/party_marks.hpp"
#include "win/party_panel.hpp"
#include "win/party_setup.hpp"
#include "win/pet_card.hpp"
#include "win/pick_card.hpp"
#include "win/picture_draw.hpp"
#include "win/popup_window.hpp"
#include "win/present_watch.hpp"
#include "win/quest_progress_win.hpp"
#include "win/quests_window.hpp"
#include "win/recap_window.hpp"
#include "win/reference_window.hpp"
#include "win/room_window.hpp"
#include "win/server_card.hpp"
#include "win/shop_window.hpp"
#include "win/site_http.hpp"
#include "win/skill_wheel.hpp"
#include "win/skill_window.hpp"
#include "win/smart_cast.hpp"
#include "win/social_card.hpp"
#include "win/stat_window.hpp"
#include "win/storage_window.hpp"
#include "win/target_card.hpp"
#include "win/text_sizes_hook.hpp"
#include "win/threat_arc.hpp"
#include "win/things_window.hpp"
#include "win/tip_window.hpp"
#include "win/tk_mission.hpp"
#include "win/tracker.hpp"
#include "win/trade_window.hpp"
#include "win/uaui.hpp"
#include "win/uaui_showcase.hpp"
#include "win/upkeep_watch.hpp"
#include "win/vend_setup.hpp"
#include "win/vend_shop.hpp"
#include "win/view3d.hpp"
#include "win/walk_mode.hpp"
#include "win/weight_rules.hpp"
#include "win/whisper_setup.hpp"
#include "win/whisper_window.hpp"
#include "win/window_stack.hpp"
#include "win/window_switch.hpp"
#include "win/words.hpp"
#include "win/world_signs.hpp"

namespace uagfx::win::interfaceparts {
namespace {

// The usual parts: a window with the game's words in it, a panel, a part with no switch of its own (the same two ways)
template <auto Lay, bool Config::*On>
void window(const Frame& f) {
    Lay(f.window, f.ui.*On, f.codePage, f.k, f.width, f.height);
}
template <ThingsWindow& (*Of)(), bool Config::*On>
void things(const Frame& f) {
    Of().frame(f.window, f.ui.*On, f.codePage, f.k, f.width, f.height);
}
template <auto Lay, bool Config::*On>
void panel(const Frame& f) {
    Lay(f.window, f.ui.*On, f.k, f.width, f.height);
}
template <auto Lay>
void words(const Frame& f) {
    Lay(f.window, f.codePage, f.k, f.width, f.height);
}
template <auto Lay>
void plain(const Frame& f) {
    Lay(f.window, f.k, f.width, f.height);
}

// The map server's connection read each second (the minimap's badge), a lost one told
void connection(const Frame& f) {
    netwatchwin::frame();
    nettrailwin::frame(f.config.reportDisconnects, f.map, f.foreground);
}

void minimap(const Frame& f) {
    netsmoothwin::setOn(f.ui.smoothFixes);
    netwatchwin::setQuickAcks(f.config.quickAcks);
    netwatchwin::setPatientLink(f.config.connection.patientLink);
    uapad::hooks::setLoginMark(f.config.loginMark);
    netpredictwin::setOn(f.ui.predictWalk);
    minimapproto::Show show{f.ui.newMinimap,       f.config.minimapNpcs, f.config.minimapWarps,
                            f.config.minimapMobs, f.config.minimapWay,  f.config.minimapHd};
    show.kafra = f.config.minimapKafra;  // the map's layers
    show.party = f.config.minimapParty;
    show.viewFan = f.config.minimapView;
    show.classic = f.config.minimapClassic;
    show.scheme = f.config.minimapStyle == MapStyle::Scheme;
    show.netBadge = f.config.netBadge;
    show.clock = f.config.cornerClock;
    if (f.effects.seasons && f.effects.seasonMinimap)  // 3.0.25-beta.7: the winter's picture
        show.winterMonth = seasons::monthFor(f.effects.season, trees::monthNow());
    minimapproto::frame(f.window, show, f.k, f.width, f.height);
}

// Under the minimap, the game's icons hidden
void buffs(const Frame& f) {
    buffcolumn::frame(f.window, f.ui.buffs, f.ui.buffsOverflow, f.ui.buffEaten, f.codePage, f.k, f.width, f.height);
}

void nextStep(const Frame& f) {  // the newcomer's card
    nextstepwin::frame(f.window, f.ui.nextStep, f.config, f.iniPath, f.k, f.width, f.height);
}

// What the parts after it take: the interface's motion and grounds, which windows there are, the watches' switches
void switches(const Frame& f) {
    motion::setOn(f.config.animations);
    uint32_t opaque = 0;  // 3.0.11-beta.200: the windows whole while the game's «opaque» is on
    readGame(optionscard::kOpaqueFlag, &opaque, sizeof opaque);
    uistyle::set(f.config.hudOpacity, optionscard::windowOpacity(f.config.windowOpacity, opaque != 0));
    closedwin::Switches own;  // 3.0.18-beta.120: the character block's second row
    own.reference = f.ui.referenceWindow, own.hunt = f.ui.huntPanel, own.mvp = f.ui.mvpTimers;
    own.tracker = f.ui.tracker, own.party = f.ui.partyPanel, own.recap = f.ui.deathRecap;
    own.collection = f.ui.collection, own.quests = f.ui.quests;
    own.view3d = f.ui.view3dButtons && view3dwin::available();
    ownwin::setSwitches(own);
    ownwin::setKeys(f.config.ownKeys);
    collectionwatch::setOn(f.ui.killCounts, f.ui.collection, f.codePage);
    chancewatch::setOn(f.ui.refineChance, f.ui.tamingChance, f.ui.pharmacyChance);
    itemswin::setGearBonuses(f.ui.gearBonuses);
    smartcastwin::setOn(f.ui.smartCast);
    smartcastwin::setHealLowest(f.ui.healLowest);
    partymarkswin::setOn(f.ui.partyMarks, f.codePage);
    edgewalkwin::setOn(f.ui.edgeWalk, f.config.effects.seamsByPortals, f.codePage);  // by the ring's rule
    uapad::runtime::targetRules(f.ui.targetSkipTaken, f.ui.targetSkipPlants, f.ui.targetBossesFirst, f.ui.healLowest,
                                f.ui.targetSkipPassive, f.ui.targetAfterKill);
    partywin::setBuffs(f.ui.partyBuffs);
}

void character(const Frame& f) {
    switches(f);
    charpanel::frame(f.window, f.ui.character,
                     {f.ui.circleLook, f.ui.circleInside, f.ui.circleHat, f.ui.circleNumbers}, f.ui.levelMarks,
                     f.codePage, f.k, f.width, f.height);
}

void diary(const Frame& f) { chardiarywin::frame(f.codePage); }

void gain(const Frame& f) {
    expgainwin::frame(f.ui.expGain, {f.ui.expGainLook, f.ui.expGainBack, f.ui.expGainSize}, f.k, f.width, f.height);
    threatarcwin::labels(f.k, f.width, f.height);  // 3.0.19-beta.37: the threat's arcs' distances
}

void experience(const Frame& f) {
    expbars::frame(f.ui.expBars, {f.ui.expBarsLook, f.ui.expBarsSize}, f.k, f.width, f.height);
}

void target(const Frame& f) {
    targetpanel::frame(f.window, f.ui.targetCard, f.ui.padHints, f.ui.targetOfTarget, f.ui.bossFrame, f.codePage, f.k,
                       f.width, f.height);
}

// The marks on the ground, the walk, the 3D view, what is left out of the game's ground
void world(const Frame& f) {
    groundmarks::look(f.ui.targetRing);
    groundmarks::walkLook(f.config.walkArrow, f.ui.walkMark);
    keywalk::setEnabled(f.ui.arrowsWalk);
    keywalk::setSpace(f.ui.spaceAction);
    walkmodewin::frame(f.ui, f.iniPath);
    view3dwin::frame(f.config);
    Context& context = Context::get();
    if (int text = 0, arg = 0; view3dwin::takeNote(text, arg))  // 3.0.22-beta.24: the flight's points
        context.sayOnScreen(utf8Wide(settings::fmt(say(settings::Text(text)), {std::to_string(arg)})));
    // 3.0.19-beta.42; 3.0.22-beta.18 (R-WSFMDB): never while the compare key shows the game's own picture - the own
    // ground off then, the game's far cells left out drew no ground at all (comodo all water)
    groundthin::setOn(f.config.view3dFastGround && context.enhanced());
    groundthin::setOurs(f.config.fastCells && context.enhanced());
    setTextSizes(f.config.textSizes);
    groundthin::frame();
    presentwatchwin::frame(f.renderer, f.config, f.iniPath, f.window, f.codePage);
    groundmarks::groundTimers(f.ui.groundTimers);
    groundmarks::serverSpot(f.ui.serverPosition);
    hotbarwin::setTimers(f.ui.groundTimers);  // on the slots too
    groundmarks::skillCells(f.ui.skillCells);
    threatarcwin::setOn(f.config.view3dThreat);
    groundmarks::mouseCell(f.ui.mouseCell);
    groundmarks::wallCell(f.ui.wallCell);
    uapad::runtime::setRing(f.ui.targetRing != TargetRing::Off);  // the pad's fake mark off then
    uapad::runtime::setDirectWalk(f.config.padWalk == PadWalk::Arrow);
    uapad::runtime::setTiles(f.ui.padTiles);  // Start opens the tile
}

void padTiles(const Frame& f) {
    world(f);
    padtileswin::frame(f.window, f.k, f.width, f.height);
}

void keyHints(const Frame& f) {
    padhintwin::frame(f.window, f.ui.padHints, f.k, f.width, f.height);
    keyhintwin::frame(f.window, f.ui, f.k, f.width, f.height);
}

void party(const Frame& f) {
    partywin::setAlarm(f.ui.partyAlarm);
    partywin::frame(f.window, f.ui.partyPanel, f.codePage, f.k, f.width, f.height);
}

void partyFrames(const Frame& f) {  // from the panel's rows
    partyframeswin::frame(f.window, f.ui.partyPanel && f.ui.partyFrames, f.k, f.width, f.height);
}

void chat(const Frame& f) {
    chatwin::setFade(f.config.chatFade);
    chatwin::setLog(f.config.chatLog);
    chatwin::setLongLines(f.config.longChat);
    chatwin::setOwnLine(f.config.chatOwnLine);
    chatwin::setLook(f.config.chatLook == ChatLook::Classic);
    chatwin::setMention(f.config.chatMention);
    chatwin::setTimes(f.config.chatTimes);
    chatwin::setPersonTabs(f.config.chatPersonTabs);
    chatwin::setEventsOneRow(f.config.chatEventsOneRow);
    chatwin::setColours(f.config.chatParty, f.config.chatGuild, f.config.chatOwn, f.config.chatOthers);
    chatwin::frame(f.window, f.ui.chat, f.codePage, f.k, f.width, f.height);
}

void lowHp(const Frame& f) { lowhpedge::frame(f.ui.lowHpEdge, f.k, f.width, f.height); }

void mobHp(const Frame& f) {
    mobhpwin::setPercent(f.config.mobHpPercent);
    mobhpwin::setBossBars(f.ui.bossBars);
    mobhpwin::setWhoHits(f.ui.whoHits);
    mobhpwin::frame(f.window, f.ui.mobHp, f.ui.hpBars, f.k, f.width, f.height);
}

void signs(const Frame& f) { worldsigns::frame(f.ui.worldSigns, f.codePage, f.k, f.width, f.height); }
void mapTitle(const Frame& f) { maptitlewin::frame(f.ui.mapTitle, f.ui.animations, f.k, f.width, f.height); }

void drops(const Frame& f) {
    groundwin::frame(f.window, f.ui.dropNames, f.ui.dropHighlight, f.codePage, f.k, f.width, f.height);
}

void names(const Frame& f) {
    actornameswin::frame(f.window,
                         actornames::Switches{f.ui.namesMonsters, f.ui.namesNpcs, f.ui.namesPlayers, f.ui.namesPets},
                         f.codePage, f.k, f.width, f.height);
}

void hpBars(const Frame& f) {  // over the heads, yours and the party's, and under the characters
    const headbars::Switches on{f.ui.headBarSelf, f.ui.headBarsParty, f.ui.headBarNumbers, f.ui.headBarTicks,
                                f.ui.headBarHideFull};
    headbarswin::frame(f.ui.hpBars, on, f.k, f.width, f.height);
    hpbarswin::frame(f.ui.hpBars, on, f.k, f.width, f.height);
}

void cast(const Frame& f) {
    dmgnumwin::frame(f.ui.shortNumbers, f.ui.missHidden, f.ui.numberMotion);  // the game's own damage digits
    castwin::frame(f.window, f.ui.castLabel, f.codePage, f.k, f.width, f.height);
}

void hotbar(const Frame& f) {
    hotbarwin::setDelayRing(f.ui.delayRing);
    hotbarwin::setPotionWarn(f.ui.potionWarn);
    hotbarwin::setSupplies(f.config.hotbarSupplies);
    hotbarwin::setNeeds(f.config.skillNeeds, f.config.comboWindow);
    hotbarwin::setMore(f.config.hotbarNext, f.config.hotbarThird, f.config.hotbarOwn, f.config.hotbarNextShape,
                       f.config.hotbarThirdShape, f.config.hotbarOwnShape, f.config.hotbarSets);
    upkeepwatch::setOn(f.config.brokenGear, f.config.petHunger);
    hotbarwin::frame(f.window, f.ui.hotbar, f.config.hotbarPerCharacter, f.ui.padHints, f.config.hotbarAmmo,
                     f.ui.groundCounts, f.codePage, f.k, f.width, f.height);
}

void chatLines(const Frame& f) {  // what is told in the chat, a walk's next leg
    consolehint::frame(f.codePage);
    tkmissionwin::frame(f.codePage);
    edgewalkwin::frame();
}

void ammo(const Frame& f) {
    farbars::setOn(f.ui.farBars);
    ammosound::frame(f.ui.ammoSound);
}

void items(const Frame& f) {
    clienttables::pumpIcons();  // 3.0.25-beta.28 (R-WVP27C): the icons put off read ahead, a few a frame
    itemswin::frame(f.window, f.ui.itemsWindow, f.codePage, f.k, f.width, f.height, f.ui.itemToast);
}

void npcTalk(const Frame& f) {
    npcwin::frame(f.window, f.ui.npcWindow, f.config.npcRemember, f.codePage, f.k, f.width, f.height);
}

void menu(const Frame& f) {
    menuwin::frame(f.window, f.ui.menuWindow, f.ui.deathRecap, f.k, f.width, f.height);
}

void cards(const Frame& f) {
    infocardwin::setElementColours(f.config.elementColours);
    infocardwin::setItemWords(f.config.itemWords);
    infocardwin::frame(f.window, f.ui.cardWindows, f.codePage, f.k, f.width, f.height);
}

void asks(const Frame& f) {
    askcardwin::frame(f.window, f.ui.askWindows, f.ui.countWindow, f.codePage, f.k, f.width, f.height);
}

void messages(const Frame& f) {
    msgboxwin::setRelogin(f.config.connection.autoRelogin);
    msgboxwin::frame(f.window, f.ui.messageBoxes, f.codePage, f.k, f.width, f.height);
}

void weight(const Frame&) { weightrules::frame(); }  // msgstringtable's line about the weight at 70 %

void login(const Frame& f) {
    sitehttp::pump();  // the site's answers on the game's thread (the login screen's site account)
    loginwin::setWinter(winter(f.effects, f.effects.seasonLogin));
    loginwin::frame(f.window, f.ui.loginWindow, f.config.loginStatus, f.config.loginNews, f.config.loginView,
                    f.codePage, f.k, f.width, f.height);
}

void charSelect(const Frame& f) {
    charselectwin::setCarousel(f.config.charCarousel);
    charselectwin::setPortraits(f.config.portraits);
    charselectwin::frame(f.window, f.ui.charSelectWindow, f.codePage, f.k, f.width, f.height);
}

void vendShop(const Frame& f) {
    myshopwin::setChime(f.config.saleChime);  // «Моя лавка»'s
    vendshopwin::frame(f.window, f.ui.vendWindow, f.codePage, f.k, f.width, f.height);
}

void gameWindows(const Frame&) { oldwindows::frame(); }  // the ones not redrawn, told as they first show

void loadingBar(const Frame& f) { loadingbarwin::frame(f.ui.loadingBar, f.k, f.width, f.height); }

void padPanels(const Frame&) { padpanels::frame(); }  // the pad's ring on a panel's button

void skillWheel(const Frame& f) {  // the pad's, held
    int wheel = -1, sector = -1;
    if (!uapad::runtime::wheelNow(wheel, sector)) wheel = -1;
    skillwheelwin::frame(wheel, sector, f.k, f.width, f.height);
}

void options(const Frame& f) {
    optionscardwin::setSettings(&f.config, f.iniPath, f.settingsReads);
    optionscardwin::frame(f.window, f.ui.optionsWindow, f.k, f.width, f.height);
}

void detail(const Frame& f) { detailwin::frame(f.ui.detailConsole); }

void reference(const Frame& f) {
    referencewin::frame(f.window, f.ui.referenceWindow, f.k, f.width, f.height);
    // 3.0.19-beta.4: the character's quests' steps from the site while «Довідник» is open (its quest cards say them)
    questprogresswin::frame(referencewin::isOpen() || questswin::isOpen(), f.codePage);
    questswin::frame(f.window, f.ui.quests, f.k, f.width, f.height);
}

void showcase(const Frame& f) { uaui_showcase::frame(f.config.uauiShowcase); }
void edgeArrow(const Frame& f) { edgearrowwin::frame(f.k); }  // the 3D view's lock off the screen
void cursor(const Frame& f) { cursorlook::frame(f.ui.cursorLook, f.k, f.ui.cursorNow); }

// In this order: a part keeps clear of the ones before it (the hotbar of the chat, the tracker of the buffs)
struct Part {
    const char* name;  // in the log's «the driver's parts» - the reports are read by them
    void (*lay)(const Frame&);
};
constexpr Part kParts[] = {
    {"netwatchwin", connection},
    {"minimapproto", minimap},
    {"buffcolumn", buffs},
    {"trackerwin", panel<trackerwin::frame, &Config::tracker>},
    {"nextstepwin", nextStep},
    {"charpanel", character},
    {"chardiarywin", diary},
    {"expgainwin", gain},
    {"expbars", experience},
    {"targetpanel", target},
    {"padtileswin", padTiles},
    {"padassignwin", plain<padassignwin::frame>},
    {"chatwheelwin", words<chatwheelwin::frame>},
    {"oskwin", words<oskwin::frame>},
    {"padhintwin", keyHints},
    {"partywin", party},
    {"partyframeswin", partyFrames},
    {"chatwin", chat},
    {"lowhpedge", lowHp},
    {"mobhpwin", mobHp},
    {"worldsigns", signs},
    {"groundwin", drops},
    {"npctagwin", words<npctagwin::frame>},
    {"actornames", names},
    {"hpbars", hpBars},
    {"maptitle", mapTitle},
    {"castwin", cast},
    {"mobcastwin", window<mobcastwin::frame, &Config::monsterCasts>},
    {"hotbarwin", hotbar},
    {"consolehint", chatLines},
    {"ammosound", ammo},
    {"itemswin", items},
    {"statswin", panel<statswin::frame, &Config::statusWindow>},
    {"skillswin", window<skillswin::frame, &Config::skillsWindow>},
    {"equipwin", window<equipwin::frame, &Config::equipWindow>},
    {"npcwin", npcTalk},
    {"shopwin", window<shopwin::frame, &Config::shopWindow>},
    {"storagewin", things<storagewin::window, &Config::storageWindow>},
    {"tradewin", window<tradewin::frame, &Config::tradeWindow>},
    {"menuwin", menu},
    {"infocardwin", cards},
    {"askcardwin", asks},
    {"msgboxwin", messages},
    {"weightrules", weight},
    {"loginwin", login},
    {"charselectwin", charSelect},
    {"charmakewin", window<charmakewin::frame, &Config::charMakeWindow>},
    {"cartwin", things<cartwin::window, &Config::cartWindow>},
    {"vendshopwin", vendShop},
    {"pickcardwin", window<pickcardwin::frame, &Config::pickWindows>},
    {"oldwindows", gameWindows},
    {"loadingbarwin", loadingBar},
    {"partysetupwin", window<partysetupwin::frame, &Config::partySetupWindow>},
    {"petcardwin", window<petcardwin::frame, &Config::petWindow>},
    {"homunwin", window<homunwin::frame, &Config::homunWindow>},
    {"mercwin", window<mercwin::frame, &Config::mercWindow>},
    {"mercblockwin", window<mercblockwin::frame, &Config::mercWindow>},
    {"huntwin", window<huntwin::frame, &Config::huntPanel>},
    {"mobcardwin", panel<mobcardwin::frame, &Config::mobCard>},
    {"mvpwin", panel<mvpwin::frame, &Config::mvpTimers>},
    {"recapwin", panel<recapwin::frame, &Config::deathRecap>},
    {"collectionwin", panel<collectionwin::frame, &Config::collection>},
    {"padpanels", padPanels},
    {"skillwheelwin", skillWheel},
    {"optionscardwin", options},
    {"socialcardwin", window<socialcardwin::frame, &Config::socialWindow>},
    {"servercardwin", window<servercardwin::frame, &Config::serverWindow>},
    {"guildcardwin", window<guildcardwin::frame, &Config::guildWindow>},
    {"myshopwin", window<myshopwin::frame, &Config::myShopWindow>},
    {"vendsetupwin", window<vendsetupwin::frame, &Config::vendSetupWindow>},
    {"whispersetupwin", window<whispersetupwin::frame, &Config::whisperSetupWindow>},
    {"macrocardwin", window<macrocardwin::frame, &Config::macroWindow>},
    {"tipwin", window<tipwin::frame, &Config::tipWindow>},
    {"emotewin", window<emotewin::frame, &Config::emoteWindow>},
    {"commandwin", window<commandwin::frame, &Config::commandWindow>},
    {"chatroomwin", window<chatroomwin::frame, &Config::chatRoomWindows>},
    {"roomwin", window<roomwin::frame, &Config::chatRoomWindows>},
    {"detailwin", detail},
    {"popupwin", window<popupwin::frame, &Config::popupMenus>},
    {"whisperwin", window<whisperwin::frame, &Config::whisperWindows>},
    {"referencewin", reference},
    {"padcarrywin", plain<padcarrywin::frame>},
    {"uaui_showcase", showcase},
    {"edgearrow", edgeArrow},
    {"cursorlook", cursor},  // 3.0.18-beta.69: the last of them - its document shown this frame
};

}  // namespace

bool winter(const EffectSettings& effects, bool part) {
    if (!effects.seasons || !part) return false;
    const int month = seasons::monthFor(effects.season, trees::monthNow());
    return month == 12 || month <= 2;
}

void frame(const Frame& f) {
    for (const Part& part : kParts) {
        part.lay(f);
        partMark(part.name);
    }
}

void drawPanels(FrameRecord& record, gpu::Renderer& renderer) {
    uaui::draw(record, renderer, uaui::Layer::World);
    mobhpwin::draw(record, renderer);
    npctagwin::draw(record, renderer);
    buffcolumn::draw(record, renderer);
    uaui::draw(record, renderer);
    targetpanel::draw(record, renderer);
    partywin::draw(record, renderer);
    hotbarwin::draw(record, renderer);
}

void drawWindows(FrameRecord& record, gpu::Renderer& renderer) {
    windowstack::draw(record, renderer);  // 3.0.11-beta.108: the last opened or clicked in on top
    uaui::draw(record, renderer, uaui::Layer::Windows);
}

void drawOver(FrameRecord& record, gpu::Renderer& renderer, WindowSwitch& windows) {
    windows.draw(record, renderer);
    padtileswin::draw(record, renderer);
    padassignwin::draw(record, renderer);
    hudedit::draw(record, renderer);
    uaui::draw(record, renderer, uaui::Layer::Top);  // 3.0.18-beta.69: over everything of ours (the veil)
    carryicon::draw(record, renderer);               // 3.0.18-beta.91: a dragged thing's icon over the windows
    cursorlook::draw(record, renderer);              // 3.0.11-beta.198: the interface's cursor over all of it
}

}  // namespace uagfx::win::interfaceparts
