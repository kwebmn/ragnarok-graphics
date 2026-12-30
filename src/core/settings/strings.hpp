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

enum class Text : uint16_t {
    AppTitle, PageRender, PageScreen, PageQuality, PageFrames, PageDiagnostics, PageService,
    Apply, ApplyAndPlay, Revert, Close,
    StatusRunning, StatusClosed, StatusPending, StatusApplied, ElevatedBanner,
    AfterRestart, LiveNote, LiveNoteRunning, AskUnsaved,
    RenderHeading, RenderNeedsWindows10,
    RenderNoD3D12, InstalledOurs, InstalledNoDriver, PauseNote,
    ScreenShow, ScreenFullscreen, ScreenWindow, ScreenMonitor, MonitorItem, MonitorMain, ScreenUi, ScreenUiHint,
    ScreenUiExact, ScreenWindowSize, ScreenWindowSizeHint, WindowItem,
    ScreenResult, ScreenCrispest, ScreenTooBig, ScreenTooSmall, ScreenBadNumber, ScreenNowWindow,
    ScreenNowFullscreen, ScreenRoext,
    ScreenFirstRun, ScreenAltTab,
    QualityHighRes, QualityHighResHint, QualityRenderScale,
    QualityRenderScaleHint, QualityWorldScale,
    QualityWorldScaleHint, QualityFullColour, QualityFullColourHint, QualitySharpen,
    QualitySharpenHint, QualityUiFilter, QualityUiFilterHint, UiSharp, UiSmooth, QualityCrispText,
    QualityCrispTextHint, QualityCrispNumbers, QualityCrispNumbersHint,
    FramesVsync, FramesVsyncHint, FramesFpsLimit, FramesFpsLimitHint, FramesTearing, FramesTearingHint,
    DiagCheck, DiagResult, DiagFix, DiagOpenLog, DiagOpenFolder, DiagReport, DiagRecheck, DiagVerboseLog,
    DiagVerboseLogHint, DiagReportDone, DiagWindows, DiagWindowsValue, DiagWindowsOld, DiagGpu, DiagGpuValue,
    DiagD3D12, DiagD3D12Ok, DiagD3D12Failed, DiagMonitor, DiagMonitorValue, DiagMonitorWork, DiagMonitorWorkValue,
    Yes, No, DiagDdraw,
    DiagDdrawOther, DiagDdrawNone, DiagModuleRoext, DiagModuleOther,
    DiagModuleOff, DiagInput, DiagInputNone, DiagFolder, DiagFolderOk, DiagFolderReadOnly, DiagFolderProgramFiles,
    DiagApp, DiagElevated, DiagGame, DiagGameRunning, DiagGameClosed, DiagCompat, DiagCompatUser, DiagCompatAll,
    CompatRunAsAdmin, CompatOldWindows, CompatDpi, CompatColors, CompatOther, CompatAllUsersHint, DiagRegistry,
    DiagRegistryValue, DiagRegistryNone, DiagLogRenderer, DiagLogCrisp, DiagLogErrors,
    DiagLogErrorsNone,
    DiagLogErrorsSome, DiagLogFps, DiagLog, DiagLogNone, DiagFixed,
    ServicePresets, PresetMaximum, PresetBalance, PresetSpeed, PresetPlain, PresetNote, PresetCustom,
    ServiceBackups, BackupRestore, BackupPrune, BackupNote, BackupNone, BackupAsk, ServiceUaroGraphics, ResetButton,
    ResetAsk, VersionsValue, Unknown,
    ErrWriteFile, ErrWriteRegistry, ErrGameRunning, ApplyWaits, ErrBackup, ErrScreen, ErrLaunch, ErrRestore,
    PageSound, PageGame, PageChat,
    GameQualityHeading, GameSprites, GameSpritesHint, GameTextures, GameTexturesHint, LevelHigh, LevelHalf, LevelLow,
    GameMipmaps, GameMipmapsHint, GameLightmaps, GameLightmapsHint, GameFog, GameFogHint, GameClosedOnly,
    SoundMode, SoundModeHint, SoundOff, Sound2D, Sound3D, SoundRate, SoundRateHint, Rate22050, Rate11025, Rate8000,
    SoundBits, SoundBitsHint, Bits16, Bits8, SoundVoices, SoundVoicesHint, Voices48, Voices32, Voices16,
    SoundSpeakers, SoundSpeakersHint, Speakers2, SpeakersPhones, SpeakersSurround, Speakers4, Speakers51, Speakers71,
    SoundMusic, SoundMusicVolume, SoundEffects, SoundEffectsVolume, SoundVolumeHint,
    GameEffects, GameMiss, GameSkillSnap, GameAttackSnap, GameItemSnap, GameCamera, GameHomunAi, GameMercAi,
    GameSkin, GameSkinHint, SkinNone, SkinMissing, GameTips, GameIntro, GameMinimap, GameStacks,
    ChatWhisperStrangers, ChatWhisperFriends, ChatWhisperSound, ChatFriendsNote, ChatRememberLogin, ChatForgetLogin,
    ChatForgetAsk, ChatLoginForgotten, ChatMacrosHeading, ChatMacrosHint,
    ChatForgetAccounts, ChatForgetAccountsAsk, ChatAccountsForgotten,  // 3.0.11-beta.179: the login screen's shelf
    ServiceGameSettings, GameSave, GameLoad, LayoutReset, GameSettingsNote, GameLoadAsk, LayoutResetAsk, GameSaved,
    GameLoaded, LayoutResetDone, ErrReadFile, FileFilterReg, DiagGpuValueCapped, GameSettingsRunning, ErrPartialFile,
    PageSmoothing, SmoothMsaa, SmoothMsaaHint, SmoothA2c, SmoothA2cHint, SmoothAniso, SmoothAnisoHint, SmoothOff,
    Factor2, Factor4, Factor8, Factor16, RenderBridge, RenderBridgeHint,
    SmoothDlss, SmoothDlssHint, DlssDlaa, DlssQuality, DlssBalanced, DlssPerformance, DlssUltra,
    FramesGeneration, FramesGenerationHint, Times3, AiEnable, AiEnableHint, AiBudget, AiBudgetHint,
    AiDenoise, AiDenoiseHint, RenderRemix, RenderRemixHint,
    PageAi, PageAiCache, AiPreset, AiPresetHint, AiPresetRecommended, AiPresetAll, AiPresetCustom, AiWhat, AiGround,
    AiGroundHint, AiObjects, AiObjectsHint, AiSprites, AiSpritesHint, AiEffects, AiEffectsHint, AiModelWorld,
    AiModelWorldHint, AiModelSprites, AiModelSpritesHint, AiModelGeneral, AiModelAnime, AiScale, AiScaleHint,
    AiScale4, AiScale2, AiSizes, AiSizesHint, AiAhead, AiAheadHint, AiOffNote,
    AiCacheSummary, AiCacheNone, AiCacheUnreadable, AiCacheMap, AiCacheColGround, AiCacheColObjects,
    AiCacheColSprites, AiCacheColEffects, AiCacheColTotal, AiCacheColSize, AiCacheAllMaps, AiCacheNoMap,
    AiCacheDeleteKinds, AiCacheDelete, AiCacheDeleteOld, AiCacheDeleteAll, AiCacheOldNote, AiCacheRunning,
    AiCacheAskDelete, AiCacheAskAll, AiCacheDeleted, AiCacheDeletedAll, AiCacheNothing, AiCacheError, SizeMb, SizeGb,
    AiIcons, AiIconsHint, AiCacheColIcons, AiUiPieces, AiUiPiecesHint, AiPlayers, AiPlayersHint, AiNpcs, AiNpcsHint,
    AiItems, AiItemsHint,
    PageEffects, FxGlow, FxGlowHint, FxGlowStrength, FxGlowStrengthHint, FxGlowSize, FxGlowSizeHint,
    FxWater, FxWaterHint, FxWaterWaves, FxWaterWavesHint, FxWaterReflections, FxWaterReflectionsHint, FxWaterClarity,
    FxWaterClarityHint, FxGlowLight, FxGlowLightHint, FxAo, FxAoHint, FxAoStrength, FxAoStrengthHint, FxAoSize,
    FxAoSizeHint, FxGrade, FxGradeHint, FxGradeSaturation, FxGradeSaturationHint, FxGradeContrast,
    FxGradeContrastHint, FxGradeBrightness, FxGradeBrightnessHint, FxGradeWarmth, FxGradeWarmthHint,
    FxGradeVignette, FxGradeVignetteHint, FxSmoothLight, FxSmoothLightHint, FxTorch, FxTorchHint, FxTorchGlow,
    FxTorchGlowHint, FxTorchLight,
    FxTorchLightHint, FxTorchFlicker, FxTorchFlickerHint, FxTorchFlame, FxTorchFlameHint,
    FxTorchBrightness, FxTorchBrightnessHint, FxSmoke, FxSmokeHint, FxSmokeDensity, FxSmokeDensityHint, FxLamps,
    FxLampsHint, FxLampsLight, FxLampsLightHint, FxFireLight, FxFireLightHint, FxFireLightStrength,
    FxFireLightStrengthHint, FxAura, FxAuraHint, FxAuraBrightness, FxAuraBrightnessHint,
    FxAuraPortals, FxAuraPortalsHint,  // 3.0.13-beta.15
    FxSilhouette, FxSilhouetteHint,  // 3.0.13-beta.30
    FxCrowdEffects, FxCrowdEffectsHint,  // 3.0.13-beta.20
    FxMage, FxMageHint, FxMageCasting, FxMageCastingHint, FxMageFire, FxMageFireHint, FxMageWater,  // 3.0.15-beta.11
    FxMageWaterHint, FxMageWind, FxMageWindHint, FxMageEarth, FxMageEarthHint, FxMageSpirit, FxMageSpiritHint,
    FxMageSoft, FxMageSoftHint,  // 3.0.16-beta.27
    FxCrispStormGust, FxCrispStormGustHint,  // 3.0.18-beta.181
    FxSkillLooks, FxSkillLooksHint, FxSkillLooksOriginal, FxSkillLooksImproved, FxSkillLooksRedrawn,
    FxSkillLooksSoft,  // 3.0.18-beta.183
    FxSword, FxSwordHint, FxAcolyte, FxAcolyteHint, FxArcher, FxArcherHint, FxThief, FxThiefHint, FxMerchant,
    FxMerchantHint, FxOther, FxOtherHint,  // 3.0.15-beta.12
    FxHit, FxHitHint, FxItem, FxItemHint, FxStatus, FxStatusHint, FxTravel, FxTravelHint, FxMonster,
    FxMonsterHint,  // 3.0.16-beta.1
    FxFireflies, FxFirefliesHint, FxFirefliesBrightness, FxFirefliesBrightnessHint, FxMapGlows, FxMapGlowsHint,
    FxMapGlowsBrightness, FxMapGlowsBrightnessHint, FxRays, FxRaysHint, FxRaysBrightness, FxRaysBrightnessHint,
    FxLava, FxLavaHint, FxLavaBrightness, FxLavaBrightnessHint, FxActorShadows, FxActorShadowsHint,
    FxActorShadowsStrength, FxActorShadowsStrengthHint, FxActorShadowsSpot, FxActorShadowsSpotHint,  // 2.6.15
    FxHeat, FxHeatHint, FxHeatStrength, FxHeatStrengthHint, FxSkillColours, FxSkillColoursHint,
    FxSkillsSoft, FxSkillsSoftHint, FxSkillBrightness, FxSkillBrightnessHint, FxPortals, FxPortalsHint,
    FxPortalsStrength, FxPortalsStrengthHint, FxWeather, FxWeatherHint, FxWeatherAmount, FxWeatherAmountHint,
    QualityWindowArt, QualityWindowArtHint, WindowArtXbr, WindowArtAi, WindowArtPixels,
    AiGenerate, AiGenerateHint, AiPackNote,
    PagePack, PackIntro, PackHas, PackNone, PackWhat, PackWorld, PackWorldHint, PackEffects, PackEffectsHint,
    PackMonsters, PackMonstersHint, PackPlayers, PackPlayersHint, PackNpcs, PackNpcsHint, PackItems, PackItemsHint,
    PackInterface, PackInterfaceHint, PackQuality, PackQualityHint, PackQualitySmall, PackQualityBalanced,
    PackQualityLossless, PackMake, PackStop, PackAnew, PackCopy, PackAskAnew, PackNoHost,
    PackNothing, PackStarting, PackReading, PackBuilding, PackBuildingNoEta, PackFile, PackDone,
    PackStopped, PackFailed, PackGone, PackGameRunning, PackBackground, 
    TimeHoursMinutes, TimeMinutes, TimeSeconds,
    RenderApi, RenderApiHint, RenderApiD3d12, RenderApiD3d11, RenderApiAuto, RenderUseD3d11, DiagD3D11,
    DiagD3D11Ok, DiagD3D11Failed, AiD3d11Note,
    AiCacheAskOld, AiCacheOldDeleted,
    ServiceUpdate, UpdateCheck, UpdateNow, UpdateChecking, UpdateNewer, UpdateLatest, UpdateFailed, UpdateAsk,
    UpdateGameRunning, UpdateGameHung, UpdateCloseHung, UpdateCloseHungFailed, UpdateNote, UpdateError,
    // 0.50: the automatic setup
    AutoHeading, AutoButton, AutoNote, AutoFound, AutoTierNoDriver, AutoTierOld, AutoTierLow, AutoTierMiddle,
    AutoTierHigh, AutoAiAll, AutoAiSprites, AutoAiNoPack, AutoAiOff, AutoAsk, AutoPending,
    // 0.50.2: the graphics card
    RenderGpu, RenderGpuHint, RenderGpuAuto, RenderGpuItem, RenderGpuMissing,
    // 0.51: reports to the developers
    ReportHeading, ReportNote, ReportAuto, ReportAutoHint,
    ReportDisconnects, ReportDisconnectsHint,  // 3.0.20-beta.60: a lost connection told by itself
    // 0.53 (the site's download gone in 2.5.28)
    PackMakeHeading,
    // 0.54
    FramesFpsCounter, FramesFpsCounterHint,
    // 0.55: profiles
    ServiceProfiles, ProfileNote, ProfileName, ProfileNameCue, ProfileSave, ProfileLoad, ProfileDelete, ProfileNone,
    ProfileSaved, ProfileLoaded, ProfileAskLoad, ProfileAskDelete, ProfileBadName,
    // 0.56
    PackBodyColours, PackBodyColoursHint,
    // 0.57
    AiCompress, AiCompressHint, AiCompressAuto, AiCompressOn, AiCompressOff,
    // 0.62
    QualityUiNative, QualityUiNativeHint,
    // 0.63
    FxNightStrength, FxNightStrengthHint,
    // 0.64
    FxFoliage, FxFoliageHint, FxFoliageStrength, FxFoliageStrengthHint,
    // 0.65
    QualityHdr, QualityHdrHint,
    QualityHdrHighlights, QualityHdrHighlightsHint,  // 3.0.26-beta.20
    // 0.67
    FxSoftParticles, FxSoftParticlesHint,
    // 0.68
    FxRimLight, FxRimLightHint, FxRimStrength, FxRimStrengthHint,
    // 0.69
    // 0.70
    FxMotes, FxMotesHint, FxMotesAmount, FxMotesAmountHint,
    // 0.71
    FxRelief, FxReliefHint, FxReliefStrength, FxReliefStrengthHint,
    // 0.72
    FxFloorReflections, FxFloorReflectionsHint, FxFloorReflectStrength, FxFloorReflectStrengthHint,
    // 0.73
    FxShafts, FxShaftsHint, FxShaftsStrength, FxShaftsStrengthHint,
    // 0.74
    FxDayCycle, FxDayCycleHint,
    // 0.75
    SmoothTaa, SmoothTaaHint,
    // 0.76
    FramesKeepFps, FramesKeepFpsHint, FramesKeepEffects, FramesKeepEffectsHint,  // 3.0.23-beta.2: keep_effects
    FramesLightSkills, FramesLightSkillsHint, LightSkillsOnNote, DebugViewsOnNote, FxCostMs,  // .23-beta.5 note
    // 0.78
    FxBloom, FxBloomHint, FxBloomStrength, FxBloomStrengthHint,
    // 0.79
    FxRegionLooks, FxRegionLooksHint, FxRegionLooksStrength, FxRegionLooksStrengthHint,
    // 0.80
    FxFootprints, FxFootprintsHint, FxStorms, FxStormsHint,
    // 0.81
    FxGrass, FxGrassHint, FxGrassAmount, FxGrassAmountHint,
    // 0.82
    FxSkillSparks, FxSkillSparksHint, FxSkillSparksAmount, FxSkillSparksAmountHint,
    // 0.83
    FxMapFade, FxMapFadeHint,
    // 0.84
    FxRoundLight, FxRoundLightHint,
    // 0.85
    FramesSavePower, FramesSavePowerHint,
    // 0.87
    DiagProfile, DiagProfileHint,
    GfxSoundOurs, GfxSoundRate, GfxSoundRateHint, GfxSoundRateGame, GfxSoundRate44, GfxSoundRate48, GfxSoundVoices,
    GfxSoundVoicesHint,
    GfxSoundBackground, GfxSoundBackgroundHint, GfxSoundLimiter, GfxSoundLimiterHint,
    GfxSoundStereo, GfxSoundStereoHint, GfxSoundStereoFlip, GfxSoundStereoFlipHint, GfxSoundSteal,
    GfxSoundStealHint, GfxSoundCrossfade, GfxSoundCrossfadeHint,
    // 0.94
    FxRipples, FxRipplesHint,
    // 0.95
    FxGlint, FxGlintHint,
    // 0.96
    FxHitFlash, FxHitFlashHint,
    FxDeathFlash, FxDeathFlashHint,  // 3.0.16-beta.7
    FxBodyTints, FxBodyTintsHint,  // 3.0.16-beta.13
    FxTorchShadows, FxTorchShadowsHint, FxTorchShadowsStrength, FxTorchShadowsStrengthHint,  // 3.0.16-beta.16
    FxBodyStamp, FxBodyStampHint,  // 3.0.16-beta.25
    FxSharpSprites, FxSharpSpritesHint,  // 3.0.16-beta.29
    FxTorchLeafLight, FxTorchLeafLightHint,  // 3.0.16-beta.30
    FxHallucinationWave, FxHallucinationWaveHint,  // 3.0.16-beta.37
    InterfaceSkillNeeds, InterfaceSkillNeedsHint, InterfaceComboWindow, InterfaceComboWindowHint,
    InterfaceBrokenGear, InterfaceBrokenGearHint, InterfacePetHunger, InterfacePetHungerHint,
    InterfaceGroundTimers, InterfaceGroundTimersHint,  // 3.0.16-beta.21
    HotbarNoItem, HotbarNoSpheres, CharBroken, CharPet, CharHomun,
    // 0.97
    FxWetGround, FxWetGroundHint,
    GfxSoundEngine, GfxSoundEngineHint, GfxSoundReverb, GfxSoundReverbHint,
    GfxSoundHeadphones, GfxSoundHeadphonesHint,
    GfxSoundDuck, GfxSoundDuckHint,
    AutoUiWhole, AutoDlaa, AutoDlssQuality, AutoSoundEngine,
    // 1.4: the Gamepad page (uaRO Pad)
    PagePad, PadHeading, PadIntro, PadStateOff, PadStateOn, PadStateOld, PadFailed, PadController, PadType, PadTypeHint,
    PadTypeAuto, PadTypeSony, PadLightbar, PadLightbarHint, ColourBlue, ColourRed, ColourGreen, ColourPurple,
    ColourOrange, ColourWhite, ColourOff, ColourOwn, PadTouchpad, PadTouchpadHint, TouchNothing, TouchBack, TouchStart,
    PadRumble, PadRumbleHint, PadStartsOn, PadStartsOnHint, PadWalkRadius, PadWalkRadiusHint, PadSettingsNote,
    PadNpcHint, PadNpcHintHint,
    // 3.0.11-beta.89 (the concept «Контроллер в интерфейсе uaRO», stage 5): the page «Контролер»
    PadSeen, PadSeenNone, PadOnInterface, PadButtons, PadWho, PadWhoHint, PadWhoDefault, PadButtonHint, PadMark,
    PadMarkHint, PadMarkOff,
    AiModelAnime6b,  // 1.5
    // 1.6: a model for each group, the preview
    AiGroupsHeading, AiGroupMonsters, AiGroupNpcs, AiGroupItems, AiGroupModelHint, AiModelSet, AiModelSetHint,
    AiModelSetFast, AiModelSetBalanced,
    AiModelSetMaximum, AiModelSetCustom, AiGroupInPack, AiGroupInPackOther, AiNoPackYet, AiUnknownSprites, AiRedo,
    AiRedoHint, AiPreviewHeading, AiPreviewGroup, AiPreviewShow, AiPreviewHint, AiPreviewWorking, AiPreviewFailed,
    AiPreviewFrom, AiPreviewGame, PackRedo, PackRedoHint,
    PackNetsGroups,
    AiPreviewZoom, AiPreviewWhole, AiPreviewZoomHint,  // 1.6.1
    AiPreviewOpen, AiPreviewWindowHint,  // 1.6.2
    AiSmall, AiSmallHint, AiSmallSide, AiSmallModel,  // 1.6.3
    // 1.7: the living world
    FxTreeVolume, FxTreeVolumeHint, FxLeafLight, FxLeafLightHint, FxTreeTints, FxTreeTintsHint,
    // 1.7.1
    FxFlowers, FxFlowersHint, FxDew, FxDewHint, FxMorningFog, FxMorningFogHint, FxSandDrift, FxSandDriftHint,
    FxTroddenPaths, FxTroddenPathsHint, FxTroddenGrass, FxTroddenGrassHint,  // 3.0.25-beta.3
    FxWetWalls, FxWetWallsHint,
    // 1.7.2
    FxSwamp, FxSwampHint,
    // 1.7.3
    FxButterflies, FxButterfliesHint, FxLeafFall, FxLeafFallHint, FxEmbers, FxEmbersHint,
    FxSplashes, FxSplashesHint, FxCaveDrips, FxCaveDripsHint, FxUnderwater, FxUnderwaterHint,
    // 1.8
    FxMaterials, FxMaterialsHint, FxMaterialsStrength, FxMaterialsStrengthHint,
    FxTier, FxTierHint, FxTierAuto, FxTierClassic, FxTierRemaster,
    // 1.9
    FxGroundSeams, FxGroundSeamsHint,
    ConsoleTitle, ConsoleKeys,
    // 1.11
    // 1.13
    // 1.15
    FxSmoothHills, FxSmoothHillsHint, FxSmoothHillsStrength, FxSmoothHillsStrengthHint,
    // 1.16
    FxWorldReflections, FxWorldReflectionsHint,
    // 1.17
    FxSpriteLight, FxSpriteLightHint, FxSpriteLightStrength, FxSpriteLightStrengthHint,
    // 1.18
    // 1.20
    FxSeasons, FxSeasonsHint, FxRainWet, FxRainWetHint,
    // 1.21
    FxNightWindows, FxNightWindowsHint,
    // 1.22
    FxSharedWind, FxSharedWindHint,
    // 1.23
    FxLitDust, FxLitDustHint,
    // 2.2: the Effects page's sets and groups
    FxPreset, FxPresetHint, FxPresetAuto, FxPresetOff, FxPresetWeak, FxPresetMedium, FxPresetStrong, FxPresetCustom,
    FxSetIntro, FxGroupTime, FxGroupTimeHint, FxGroupWeather, FxGroupWeatherHint, FxGroupCharacters,
    FxGroupCharactersHint, FxGroupSkillEffects, FxGroupSkillEffectsHint, FxGroupFire, FxGroupFireHint, FxGroupLights,
    FxGroupLightsHint, FxGroupGround, FxGroupGroundHint, FxGroupPlants, FxGroupPlantsHint, FxGroupWaters,
    FxGroupWatersHint, FxGroupStrength,
    FxGroupStrengthHint, FxDetails, FxDetailsHide, FxDetailsNote,
    // 2.2.1
    FxGroupGameFixes, FxGroupGameFixesHint,
    StatsSend, StatsSendHint, StatsAsk,
    // 2.2.2
    StatsSendNow, StatsState, StatsNever, StatsSentNow, StatsNothing, StatsFailed,
    // 2.2.5: one map's textures on the Texture pack page
    PackMapHeading, PackMapNote, PackMapName, PackMapCue, PackMapNameHint, PackMapGround, PackMapGroundHint,
    PackMapModels, PackMapModelsHint, PackMapModel, PackMapModelHint, PackMapRemake, PackMapDrop, PackMapAskRemake,
    PackMapAskDrop, PackMapBadName, PackDropped, PackWriting,
    // 2.3: uaRO Studio
    StudioTitle, StudioNoGame, StudioCopyFailed, StudioPause, StudioResume, StudioPaused, StudioEngine,
    StudioEngineNone, StudioEngineNewer, StudioJobsIdle, StudioJobRunning, StudioJobsWaiting, StudioStop,
    StudioTabTextures, StudioTabPack, StudioTabLog,
    StudioNavAll, StudioNavMaps, StudioNavFolders, StudioNavStates, StudioNavMissing, StudioNavInPack, StudioNavOwn,
    StudioNavFlagged, StudioNavOverrides, StudioNavOrphans, StudioNavModels, StudioNavReports, StudioFilterCue,
    StudioColPicture, StudioColFile, StudioColState, StudioColModel, StudioColFlags, StudioColDetail, StudioColSize,
    StudioColDate, StudioStateMissing, StudioStateInPack, StudioStateOwn, StudioStateOrphan, StudioFlagSmoothed,
    StudioFlagWashed, StudioFlagBanded, StudioFlagRinging, StudioFlagFringe, StudioFlagAlpha, StudioFlagSeams,
    StudioRowsCount, StudioCatalogEmpty,
    StudioViewPair, StudioViewWipe, StudioViewTiled, StudioViewMap, StudioViewDiff, StudioViewSmooth, StudioVsPack,
    StudioVsMade, StudioInfoFile, StudioInfoArchive, StudioInfoShadowed, StudioInfoKey, StudioInfoLow,
    StudioInfoPicture, StudioInfoNoPicture, StudioInfoMade, StudioInfoFrom, StudioInfoMaps, StudioInfoAtlas,
    StudioInfoOnePicture, StudioInfoColour, StudioInfoMetrics, StudioInfoMaterial, StudioInfoOwn, StudioInfoOrphan,
    StudioMakeAgain, StudioKeep, StudioDiscard, StudioTakeOut, StudioOwnAlways, StudioOwnNot,
    StudioMakeTitle, StudioMakeModel, StudioMakeScale, StudioMakeDenoise, StudioMakeOwnDenoise, StudioMakeBefore,
    StudioMakeDeblock, StudioMakeKey, StudioMakeAfter, StudioMakeTone, StudioMakeGrain, StudioMakeSharpen,
    StudioMakeAlpha, StudioMakeBlend, StudioMakeOriginal, StudioMakeTiles, StudioMakeGo, StudioCancel, StudioNone,
    StudioMakeMany, StudioJobMake, StudioJobKeep, StudioJobTakeOut, StudioJobOwn, StudioJobFailed,
    StudioPackPictures, StudioPackSize, StudioPackByGroup, StudioPackByModel, StudioPackByKind, StudioPackRead,
    StudioPackCompact, StudioPackCompactNote, StudioJobCompact, StudioPackGameOpen, StudioPackNone, StudioLogDone,
    DiagXray, DiagXrayHint,
    StudioViewMaterial, StudioMatGloss, StudioMatRelief, StudioMatHeight, StudioMatSave, StudioJobMaterial,
    // 2.4: the parts of the effects
    FxWaterFoam, FxWaterFoamHint, FxWaterGlints, FxWaterGlintsHint, FxCaustics, FxCausticsHint, FxWaterfalls,
    FxWaterfallsHint, FxStepDust, FxStepDustHint, FxFootprintsByGait, FxFootprintsByGaitHint, FxSeasonSnow,
    FxSeasonSnowHint,
    FxSeasonGrass, FxSeasonGrassHint, FxSeasonRoads, FxSeasonRoadsHint, FxSeasonPaths, FxSeasonPathsHint,
    FxSeasonTreeSnow, FxSeasonTreeSnowHint, FxSeasonSnowfall, FxSeasonSnowfallHint, FxSeasonDrifts,
    FxSeasonDriftsHint, FxSeasonBlizzard, FxSeasonBlizzardHint, FxSeasonIce, FxSeasonIceHint, FxSeasonFalls,
    FxSeasonFallsHint, FxSeasonSea, FxSeasonSeaHint, FxSeasonSky, FxSeasonSkyHint, FxSeasonShortDay,
    FxSeasonShortDayHint, FxSeasonCool, FxSeasonCoolHint, FxSeasonRoofs, FxSeasonRoofsHint,
    FxSeasonWindows, FxSeasonWindowsHint, FxSeasonWind, FxSeasonWindHint, FxSeasonCrunch, FxSeasonCrunchHint,
    FxHolidayGarlands, FxHolidayGarlandsHint, FxHolidayTree, FxHolidayTreeHint,
    FxHolidaySnowmen, FxHolidaySnowmenHint, FxHolidayMusic, FxHolidayMusicHint,  // 3.0.25-beta.21
    FxHolidayTownTrees, FxHolidayTownTreesHint, FxHolidayStar, FxHolidayStarHint,  // 3.0.25-beta.46
    FxHolidayHats, FxHolidayHatsHint,
    FxHolidaySleigh, FxHolidaySleighHint, FxHolidaySleighTrail, FxHolidaySleighTrailHint,  // 3.0.25-beta.46
    FxHolidaySleighBells, FxHolidaySleighBellsHint,                                        // 3.0.25-beta.46
    FxHolidayFireworks,
    FxHolidayFireworksHint, FxSeasonBlossom, FxSeasonBlossomHint, FxBrightAutumn, FxBrightAutumnHint, FxSeasonUi,
    FxSeasonUiHint, FxSeasonLogin, FxSeasonLoginHint, FxSeasonMinimap, FxSeasonMinimapHint,
    FxSeasonIcicles, FxSeasonIciclesHint, FxSeasonBreath, FxSeasonBreathHint, FxSeasonSakura, FxSeasonSakuraHint,
    FxSeasonFlurries, FxSeasonFlurriesHint, FxSeasonLight, FxSeasonLightHint,
    FxSeasonSnowdrifts, FxSeasonSnowdriftsHint, FxSeasonDriftPosts, FxSeasonDriftPostsHint,  // 3.0.25-beta.35
    FxSeasonSnowRipples, FxSeasonSnowRipplesHint, FxSeasonDriftHeight, FxSeasonDriftHeightHint,
    FxSeasonRoadRipples, FxSeasonRoadRipplesHint,  // 3.0.25-beta.44
    FxSeasonRoadSnow, FxSeasonRoadSnowHint, FxRoadSnowAsNow, FxRoadSnowSunk, FxRoadSnowBanks,
    FxHoliday,
    FxHolidayHint, FxHolidayAuto, FxHolidayAlways, FxHolidayNever, FxSeasonFade,
    FxSeasonFadeHint, FxPollen, FxPollenHint, FxIndoorDust,
    FxIndoorDustHint, FxRainSplashes,
    FxRainSplashesHint, FxSandstorm, FxSandstormHint, FxDesertHeat, FxDesertHeatHint, FxSkyRays,
    FxSkyRaysHint, FxTreeSeasons, FxTreeSeasonsHint, FxDragonflies, FxDragonfliesHint,
    DiagRegistryOld,  // 2.4.2
    DlssCustom, DlssScale, DlssScaleHint, DlssWidth, DlssHeight, DlssSizeHint, DlssModel, DlssModelHint, DlssModelAuto,
    DlssModelK, DlssModelJ, DlssModelL, DlssModelM, DlssCustomNow,
    // 2.5.19: the Service page's Palettes.grf
    ServicePalettes, PalettesNote, PalettesFromFile, PalettesFromFolder, PalettesWorking, PalettesDone, PalettesLeft,
    PalettesFailed, PalettesSameFile, PalettesFolderTitle, FileFilterGrfZip, FileFilterGrf,
    // 2.5.20: the light modes
    QualitySuperLight, QualitySuperLightHint, FramesBattery, FramesBatteryHint, FramesBatteryFps, FramesBatteryFpsHint,
    AiDyes, AiDyesHint,  // 2.5.23
    FramesReflex, FramesReflexHint,  // 2.5.26
    AiModelGameAi, AiGameAiMissing, AiGetModels, AiGetModelsFailed,  // 2.5.27
    PackUnread, PackCompact, PackCompactNote, PackCompactAsk, PackCompacting, PackCompacted,  // 2.5.28
    PackCompactFailed,
    // 2.5.28: the 38 groups and their sections on the AI page
    AiSectionGround, AiGroupGroundTown, AiGroupGroundField, AiGroupGroundDungeon, AiGroupGroundIndoor,
    AiGroupGroundOther, AiSectionModels, AiGroupBuildingsTown, AiGroupModelsField, AiGroupModelsDungeon,
    AiGroupFurniture, AiGroupModelsOther, AiGroupTrees, AiGroupPlants, AiGroupWater, AiSectionCharacters,
    AiGroupBodies, AiGroupMounted, AiGroupHeads, AiGroupWeapons, AiGroupShields, AiGroupHeadgear, AiGroupGarments,
    AiSectionMonsters, AiGroupBosses, AiGroupHomunculi, AiSectionItems, AiGroupItemIcons, AiGroupItemPictures,
    AiGroupCardPictures, AiSectionEffects, AiGroupSkillAnimations, AiGroupEffectSprites, AiSectionInterface,
    AiGroupEmotions, AiGroupCursor, AiGroupWindows, AiGroupMenuIcons, AiGroupPortraits, AiGroupMaps, AiGroupLoading,
    AiGroupLogin,
    // 2.6: the modes and the list's new entries
    ModeSimple, ModeDetailed, ModeDeveloper, ViewMain, ViewGraphics, ViewGameChat, PageDebug, AiTabWhat, AiTabModels,
    // 2.6: the Debug page's test switches
    DebugDlssJitter, DebugDlssJitterHint, DebugDlssMotion, DebugDlssMotionHint, DebugPresent, DebugPresentHint,
    DebugPresentAuto, DebugPresentWindow, DebugPresentComposition, DebugDpiScale, DebugDpiScaleHint, DebugVariants,
    DebugVariantsHint, DebugRecordScene, DebugRecordSceneHint, DebugStateCache, DebugStateCacheHint, DebugMergeDraws,
    DebugMergeDrawsHint, DebugFastPick,
    DebugFastPickHint, DebugFastFtol, DebugFastFtolHint, DebugFastTextures, DebugFastTexturesHint,
    DebugQuickAcks, DebugQuickAcksHint,  // 3.0.11-beta.128
    DebugLoginMark, DebugLoginMarkHint,  // 3.0.24-beta.139
    DeveloperOnly, // 2.6: the list's heading, the header's button
    DebugTools, DebugStudio, DebugCompact, DebugPalettes, DebugPreview, DebugKeys,  // 2.6: the Debug page's tools
    // 2.6: the Main page
    // 3.0.17-beta.2 (the concept «простой старт»): the three choices
    LookHead, LookNote, LookPicture, LookAuto, LookGame, LookBetter, LookRemaster, LookUi, LookUiNew, LookUiScreen,
    LookUiClassic, LookTextures, LookTexHd, LookTexLight, LookTexOriginal, LookChanged, LookHint,
    PlayAnotherWindow, PlayReport, PlayLookChange,  // 3.0.17-beta.3: the welcome screen
    NewListHead, NewListNone, NewListNote, ChangedListHead, ChangedListNone, ChangedListNote, PlayNewFeatures,
    PlayChangedOnly,  // 3.0.17-beta.6
    KindAllNew, KindNewLookOldUi, KindWeakPc, KindClassic, KindHead, KindNote, KindSkip,  // 3.0.17-beta.10
    SeenHead, SeenNote, SeenClose, PlayNewFeaturesShort, ConsoleHintLine,
    CardSuggest, CardMemory, CardIntegrated, CardByGame, CardByMemory, CardApply, CardFits,  // 3.0.17-beta.9
    // 3.0.17-beta.4: Alt+D's tabs (3.0.21-beta.7: «Швидко», «Усе», «Нове» and their words went with the tabs)
    ConsolePinned, ConsoleActions,
    MainIntro, MainPicture, MainQualityLow, MainQualityMedium, MainQualityHigh, MainQualitySuperLight, MainQualityOwn,
    MainQualityHint, MainOther, MainRecommended, MainWhatsNew, MainState, MainDriver,
    MainUpdateNone, MainUpdateNew, MainNoD3d, MainDlss, MainNoDlss, MainHd, MainPack, MainNoPack, MainMakePack,
    MainMore, NotesNone,
    SearchCue, SearchFound, SearchNothing, SearchMany, SearchHow,  // 2.6: the header's search
    SearchOtherMode,  // 3.0.11-beta.301
    InterfaceSecMain, InterfaceSecPanels, InterfaceSecMinimap, InterfaceSecFight, InterfaceSecGround,  // .302
    InterfaceSecLogin, InterfaceSecHomun, InterfaceSecNet, InterfaceSecWindows, InterfaceWindowsShow,
    InterfaceWindowsHide, InterfacePadNote, DotHintReset, DotNew,  // .303
    // 2.6: the status bar, the "changed" dots, the page's reset, "What's new"
    StripNoPack, DotHint, DotOn, DotOff, DotLegend, ResetPage, ResetPageAsk, WhatsNewTitle,
    ConsoleGroupOff,  // 2.6.8: an effect on whose group is off
    FxNoGameFog, FxNoGameFogHint,  // 2.6.10
    FxNoServerNight, FxNoServerNightHint,  // 2.6.13
    FxClock, FxClockHint, FxClockAuto, FxClockServer, FxClockDawn, FxClockMorning, FxClockDay,  // 2.6.11
    FxClockSunset,
    FxClockNight, FxClockDeepNight, FxTimelapseSpeed, FxTimelapseSpeedHint,
    FxMoonLight, FxMoonLightHint, FxMoonStrength, FxMoonStrengthHint, FxFirefliesLight, FxFirefliesLightHint,  // 2.7.18
    FxMoonBeams, FxMoonBeamsHint,  // 2.7.20
    FxLightOrbs, FxLightOrbsHint,  // 2.7.25
    FxMapGlowOrbs, FxMapGlowOrbsHint,  // 3.0.7-beta.1
    FxFireflyDots, FxFireflyDotsHint,  // 3.0.7-beta.3
    FxShaftsLamps, FxShaftsLampsHint,  // 3.0.7-beta.5
    FxPortalNew, FxPortalNewHint,  // 2.7.48
    FxNightFireflies, FxNightFirefliesHint,  // 2.6.11
    FxSeason, FxSeasonHint, FxSeasonAuto, FxSeasonSpring, FxSeasonSummer, FxSeasonAutumn, FxSeasonWinter,  // 2.6.22
    FxWeatherKind, FxWeatherKindHint, FxWeatherKindAuto, FxWeatherKindClear, FxWeatherKindRain,  // 2.6.22
    FxWeatherKindSnow, FxWeatherKindLeaves, FxWeatherKindSand,
    FxGroupCreatures, FxGroupCreaturesHint, FxGroupCaves, FxGroupCavesHint, FxGroupSky, FxGroupSkyHint,  // 2.6.22
    FxGroupScreen, FxGroupScreenHint, ConsoleThisMap, ConsoleSearch, ConsoleNothing,
    DebugSeams, DebugSeamsHint, DebugSeamsOff, DebugSeamsColour, DebugSeamsOnTop,  // 2.7.8
    DebugWeakCard, DebugWeakCardHint,  // 3.0.4-beta.35
    PadEnabled, PadEnabledHint,  // 2.9
    UpdateOut, UpdateRestartNote, UpdatePlayWithout, UpdateDo, UpdatingTo, UpdateLoadedGame, UpdateLoadedApp,
    UpdateWaitGame, UpdateWaitApp, UpdateInstalling, UpdateLoadingDlss, UpdateLoadingModels, UpdateNothingChanged,
    ButtonCancel,
    RollbackButton, RollbackAsk,
    RollbackShort, RollbackFailedStarts, RollbackOtherHead, RollbackOtherNote, RollbackToButton, RollbackToAsk,  // .17
    RollingBack, RepairButton, RepairAsk, Repairing, UninstallButton, UninstallAsk,
    UninstallKeep, UninstallDo, Uninstalling, UninstallDone, UninstallKept, InstallDone, DlssDownload,  // 2.10
    UninstallFailed, SetupTitle, SetupChoose, SetupNoGame, SetupDamaged,  // 2.10
    ViewPlay, LauncherDirect, LauncherDirectHint,  // 2.11
    PlayNews, PlayAsking, PlayNoSite, PlayNoNews, PlayPinned, PlayMore, PlayServer, PlayOnline, PlayUpdateLine,
    PlayUpdateNote, PlayButton, PlayUpdateButton,  // 2.11
    AutoTierIntegratedWeak, AutoTierIntegratedStrong,  // 2.12
    RenderApiSystem,  // 2.12
    RenderSafeMode, RenderSafeModeHint,  // 2.12
    AutoPicked, AutoPickedMore, MachineChanged, SafeModeAuto, SafeModeAsked, SafeModeOff, TroubleHeading,
    SwitchOff, SwitchOn, SwitchOffNote, SwitchedOff,  // 2.12
    StartRenderer, StartDlss, StartShadersLoad, StartShadersBuild, StartAiTextures, StartFirstHint,  // 2.12
    ReportsButton, ReportsButtonUnread, ReportsTitle, ReportsNew, ReportsRefresh, ReportsLoading,
    ReportsOffline, ReportsWaiting, ReportsEmpty, ReportsPick,
    ReportStatusNew, ReportStatusRead, ReportStatusNeedInfo, ReportStatusFixing,
    ReportStatusFixed, ReportStatusClosed, ReportKindGraphics, ReportKindCrash, ReportKindSlow,
    ReportKindOther, ReportTitleCrash, ReportTitleStartFailed, ReportTitleGpuLost, ReportTitleHang, ReportTitleNone,
    ReportYou,
    ReportDev, ReportEventStatus, ReportAutoSent,
    ReportReplyLabel, ReportAddShot, ReportAttached, ReportSendButton, ReportCancel, ReportConfirmNote,
    ReportFixedWait, ReportConfirm, ReportStillThere, ReportSentOk, ReportNotSent, ReportNeedWords,
    ReportShotFailed, ReportNewHeading, ReportNoGameShots, ReportAddFile, ReportPasteNone, ReportTooMany,
    ReportMapLine, ReportNewSent, ReportNewRefused, ReportPictures, ReportDiscard, ReportsOpen,  // 2.13: «Звернення»
    StartReportHint,  // 2.13: the splash names «Звернення»'s key
    PlayPatchLine, PlayPatchNote, PatchApplying, PatchFailed,  // 2.14: the client patch
    PackFromClient, CompareOffNote,  // 2.15: nothing extra
    ReportAutoAsk,  // 3.0.0-beta.1: the automatic reports asked about at the first start
    UpdateChannel, UpdateChannelRelease, UpdateChannelBeta, UpdateChannelHint,  // 3.0.0-beta.2: the channels
    ServiceClientLibs, ClientLibsNote, ClientCps, ClientCpsHint, ClientBink, ClientBinkHint,  // 3.0.1-beta.5
    ClientExe4gb, ClientExe4gbHint,  // 3.0.22-beta.44
    ClientIjl, ClientIjlHint,  // 3.0.1-beta.6
    ClientMss, ClientMssHint,  // 3.0.1-beta.7
    ClientRoext, ClientRoextHint, RoextHeading, RoextNote, RoextLock, RoextLockHint, RoextOnTop, RoextOnTopHint,
    RoextMouse, RoextMouseHint, RoextAltF4, RoextAltF4Hint, RoextMinimize, RoextMinimizeHint, RoextFreeCpu,
    RoextFreeCpuHint, RoextCodePage, RoextCodePageHint, RoextWindowX, RoextWindowY,
    RoextWindowPlaceHint,  // 3.0.1-beta.8: ROExt's work in the driver
    MainKeys, MainKeysList, PlayKeysLine,  // 3.0.2-beta.4 (the user): the game's keys of uaRO Graphics, for players
    ServiceUpdates, ClientUpdates, ClientUpdatesHint, UpdatesNone, UpdatesSome,  // 3.0.2-beta.5: the updates folder
    ViewHelp, HelpIntro, HelpFeatures, HelpFeaturesList, HelpViewPlay, HelpViewMain, HelpViewGraphics, HelpViewScreen,
    HelpViewEffects, HelpViewAi, HelpViewSound, HelpViewPad, HelpViewGameChat, HelpViewService, HelpViewDebug,
    HelpEffectsMore,  // 3.0.2-beta.6 (the user): «Довідка», every function described
    ScreenShowHint, ScreenMonitorHint,  // and the Screen page's rows had none
    SoundMusicHint, SoundEffectsHint, GameEffectsHint, GameMissHint, GameSkillSnapHint,
    GameAttackSnapHint, GameItemSnapHint, GameCameraHint, GameHomunAiHint, GameMercAiHint,
    GameTipsHint, GameIntroHint, GameMinimapHint, GameStacksHint,
    ChatWhisperStrangersHint, ChatWhisperSoundHint, ChatRememberLoginHint,  // the game's own options: names only
    WindowsTitleName, WindowsTitleNameHint, WindowsRememberPlace,
    WindowsRememberPlaceHint,  // 3.0.3-beta.2: several game windows at once
    WindowsOthersLight, WindowsOthersLightHint, WindowsOthersMusic, WindowsOthersMusicHint,  // 3.0.3-beta.3
    WindowsHeading,  // 3.0.3-beta.4: «Гра й чат»'s heading of the several windows' rows
    TitleWeight,     // 3.0.3-beta.5: the weight in the game window's title (core/window_title)
    WindowsKeys, WindowsKeysHint, WindowsKeysAll, WindowsKeysBack, WindowsKeysOff,  // 3.0.3-beta.6
    WindowsPanel, WindowsPanelHint, WindowsPanelLayout, WindowsPanelLayoutHint, WindowsPanelRow, WindowsPanelColumn,
    WindowsPanelSize, WindowsPanelSizeHint, PanelTitle, PanelWindow,  // 3.0.3-beta.7: the windows' panel
    PanelHeading, PanelOpacity, PanelOpacityHint,  // 3.0.3-beta.8: its own section, in the game's picture
    WindowsOthersSounds, WindowsOthersSoundsHint,  // 3.0.3-beta.9
    PanelMenuLayout, PanelMenuSize, PanelMenuOpacity, PanelMenuHide,  // 3.0.3-beta.10: the panel's menu
    WindowsPanelIcons,  // 3.0.3-beta.11: its small icons
    InterfaceMinimap, InterfaceMinimapHint,  // 3.0.11-beta.1: the new interface's minimap prototype
    InterfaceHeading,                        // 3.0.11-beta.2: its section on «Гра й чат» and in the console
    ViewInterface, HelpViewInterface, InterfaceNote,  // 3.0.11-beta.3: its own item in the app
    SoundOutput, SoundOutputHint, SoundOutputWindows, SoundOutputWindowsNow, SoundOutputAway, SoundOutputGone,
    SoundOutputAwayNote,  // 3.0.4-beta.1: the output device
    NotifyHeading, NotifyOn, NotifyOnHint, NotifyWhisper, NotifyParty, NotifyTrade, NotifyGuild, NotifyFriend,
    NotifyDeath, NotifyKindHint, NotifyWhisperText, NotifyPartyText, NotifyTradeText, NotifyGuildText,
    NotifyFriendText, NotifyDeathText,  // 3.0.4-beta.3: notifications from behind
    NotifyAttack, NotifyAttackHint, NotifyBuffEnding, NotifyBuffEndingHint, NotifyBuffSeconds, NotifyBuffSecondsHint,
    NotifyPartyDeath, NotifyPartyDeathHint, NotifyPartyLowHp, NotifyPartyLowHpHint, NotifyPartyHp, NotifyPartyHpHint,
    NotifyPartyChat, NotifyGuildChat, NotifyChatHint, NotifyMention, NotifyMentionHint, NotifyDisconnect,
    NotifyDisconnectHint, NotifySound, NotifySoundHint, NotifyAttackText, NotifyAttackHurtText, NotifyBuffEndingText,
    NotifyPartyDeathText, NotifyPartyLowHpText, NotifyPartyChatText, NotifyGuildChatText, NotifyMentionText,
    NotifyDisconnectText,  // 3.0.7-beta.6
    NotifyRecovered, NotifyRecoveredHint, NotifyRecoveredPercent, NotifyRecoveredPercentHint,
    NotifyRecoveredText,  // 3.0.7-beta.7
    WindowsStartCount, WindowsStartCountHint,  // 3.0.4-beta.4: «Грати» for a set of windows
    CameraHeading, CameraIndoor, CameraIndoorHint, CameraPhotoNote,  // 3.0.4-beta.5: the camera, the photo mode
    BuffsHeading, BuffTimers, BuffTimersHint,  // 3.0.4-beta.6: the time left on the buff icons
    GfxSoundAmbience, GfxSoundAmbienceHint, GfxSoundAmbienceVolume, GfxSoundAmbienceVolumeHint,  // 3.0.4-beta.7
    FxOwnGround, FxOwnGroundHint,  // 3.0.4-beta.10: the own world's prototype
    KeepFpsOffNote,                // 3.0.4-beta.11: keep_fps's choice said on the screen (R-EQDYNE)
    KeepFpsThinNote,               // 3.0.4-beta.35: keep_fps thinned the grass
    KeepFpsMsaaNote,               // 3.0.24-beta.38: keep_fps lowered MSAA (before any effect)
    CardRaisedNote,                // 3.0.4-beta.35: a weak card keeps up - the medium set on trial (3.0.11-beta.58)
    CardLoweredNote,               // 3.0.4-beta.35: the medium set too much for it - the weak set back (3.0.11-beta.58)
    CardSlowNote,                  // 3.0.11-beta.58: a card not judged yet holding the game back - a set lower
    AutopilotNote, AutopilotChange,  // 3.0.11-beta.58: «Гра»'s line of the automatic set and its button
    FxOwnFarModels, FxOwnFarModelsHint,  // 3.0.4-beta.14: a part of the own ground
    FxOwnGroundCard, FxOwnGroundCardHint,  // 3.0.20-beta.23: a part of the own ground
    FxLeavesCard, FxLeavesCardHint,  // 3.0.20-beta.34: the leaves of the models by our renderer
    CameraZoomLimit, CameraZoomLimitHint,  // 3.0.4-beta.17: the camera no further out than the character is drawn
    // 3.0.5-beta.1: «Реліз» chosen over a beta - the release offered back (update::backToRelease)
    UpdateBackNote, UpdateBackButton, PlayBackButton, MainUpdateBack, UpdateBackDo, UpdateBackOut, UpdateBackStay,
    UpdateBackRestart,
    ReportOriginalsSending, ReportOriginalsFailed,  // 3.0.5-beta.5: the report's shots in full, sent after it
    // 3.0.5-beta.6: «Тест графіки» (core/graphics_test) - the console's row, the frame counter's lines, the table,
    // the kind of its report in «Звернення»
    TestRow, TestRunning, TestNeedsMap, TestStopped, TestSending, TestSent, TestNotSent, TestNoApp, TestTitle,
    TestColSet, TestColFps, TestColSlow, TestColCard, TestColDearest, TestSetOff, TestSetOwn, TestLimit, TestNoLimit,
    TestVsync, TestNotMeasured, ReportKindTest,
    // 3.0.5-beta.7: «Тест графіки» from the settings app - the game's countdown, «Гра»'s button and the last result
    TestWaitMap, TestCountdown, TestCancelled, PlayTestNote, PlayTestButton, PlayTestRunning, PlayTestLast,
    PlayTestSent, PlayTestNotSent, PlayTestNone,
    // 3.0.5-beta.14: what effects cost the card - 3.0.5-beta.23: «Середні» without the relief, without the smooth
    // light, and the lines of «Середні»'s and «Високі»'s costs
    TestSetMediumNoRelief, TestSetMediumNoLight, TestCosts, TestCostsMedium,
    // 3.0.9-beta.4: the developer's answers where the player is - the app's strip, the game's card, the notification
    AnswerStrip, AnswerWaits, AnswerUpdate, AnswerNew, AnswerOpen,
    CardTitle, CardLater, CardFrom, CardWaits, CardUpdate, CardNew,
    NotifyAnswer, NotifyAnswerHint, NotifyAnswerText,
    // 3.0.9-beta.5: «Звернення» as a messenger - the tabs, the chat's lines, the reply's buttons, the list's lines
    TabOpen, TabClosed, TalkDevRead, TalkSend, TalkPaste, TalkFacts, ListWaitsDev, TalkWaitsBar, TalkAutomatic,
    StepFixed,
    // 3.0.9-beta.6: «Нове звернення» friendlier - one question, the screenshots as pictures, «Дякуємо» after it
    NewTitle, NewSubtitle, NewPlaceholder, NewKindLabel, NewShots, NewShotGame, NewShotRemove, NewPrivacy,
    NewPrivacyMore, NewSendHint, NewMapFromGame, SentTitle, SentBody, SentOpen, SentDone, QueuedTitle, QueuedBody,
    QueuedLimitBody,
    PickerTitle, PickerAdd,
    // 3.0.11-beta.5: the game's reference pack on «Інтерфейс» (app/reference_pack)
    ReferenceThere, ReferenceNone,
    // 3.0.11-beta.6: the minimap's hints - their switches and the words on it
    InterfaceMinimapNpcs, InterfaceMinimapNpcsHint, InterfaceMinimapWarps, InterfaceMinimapWarpsHint,
    InterfaceMinimapMobs, InterfaceMinimapMobsHint,
    // 3.0.11-beta.119 (R-5Z6J2S): the map's layers - their switches and the maps' own buttons
    InterfaceMinimapKafra, InterfaceMinimapKafraHint, InterfaceMinimapParty, InterfaceMinimapPartyHint,
    MinimapLayerWarps, MinimapLayerNpcs, MinimapLayerKafra, MinimapLayerParty,
    // 3.0.11-beta.120: the maps' picture
    InterfaceMinimapStyle, InterfaceMinimapStyleHint, MinimapStylePicture, MinimapStyleScheme, MinimapLayerScheme,
    // 3.0.11-beta.122: the round trip's badge
    InterfaceNetBadge, InterfaceNetBadgeHint, NetMs, NetStall, NetKbps,
    // 3.0.11-beta.123: the position fixes glided to
    InterfaceSmoothFixes, InterfaceSmoothFixesHint,
    InterfacePredictWalk, InterfacePredictWalkHint,  // 3.0.11-beta.130
    // 3.0.11-beta.125: the ammo left on the hotbar
    InterfaceHotbarAmmo, InterfaceHotbarAmmoHint, InterfaceHotbarSupplies, InterfaceHotbarSuppliesHint,
   HotbarAmmoLow, HotbarAmmoOut,
    InterfaceAmmoSound, InterfaceAmmoSoundHint,  // 3.0.11-beta.129
    InterfaceElementColours, InterfaceElementColoursHint,  // 3.0.18-beta.144
    CharOverweight1, CharOverweight2,            // 3.0.11-beta.139
    InterfaceMinimapHd, InterfaceMinimapHdHint,        // 3.0.11-beta.72
    InterfacePackIcons, InterfacePackIconsHint,        // 3.0.11-beta.74
    // 3.0.11-beta.75: «Розміщення інтерфейсу» - its bar, the parts' names, the console's row, the app's note
    HudEditTitle, HudEditHint, HudEditReset, HudEditDone, HudPartCharacter, HudPartMinimap, HudPartBuffs,
    HudPartTracker, HudPartHotbar, HudPartTarget, HudPartParty, HudPartChat, HudPartHunt, HudPartMvp,
    InterfaceLayoutNote,
    HudEditUnseen,
    InterfaceHotbarOwn, InterfaceHotbarOwnHint, HotbarUnlearned,  // 3.0.11-beta.78
    PartyTitle,  // 3.0.11-beta.79
    PartyDead,   // 3.0.11-beta.81
    InterfacePadHints, InterfacePadHintsHint, TargetPadAttack, TargetPadNext,  // 3.0.11-beta.86
    InterfaceTargetRing, InterfaceTargetRingHint, InterfaceTargetRingOff, InterfaceTargetRingPad,  // 3.0.11-beta.87
    InterfaceTargetRingAlways,
    InterfaceMobHp, InterfaceMobHpHint, InterfaceMobHpOff, InterfaceMobHpTarget, InterfaceMobHpWounded,
    InterfaceMobHpAll,  // 3.0.11-beta.95
    InterfaceMobHpPercent, InterfaceMobHpPercentHint,  // 3.0.11-beta.293
    InterfaceBossBars, InterfaceBossBarsHint,  // 3.0.13-beta.3
    InterfaceQuickTeleport, InterfaceQuickTeleportHint,  // 3.0.13-beta.7
    InterfaceScreenShake, InterfaceScreenShakeHint,  // 3.0.13-beta.8
    InterfaceSkillJokes, InterfaceSkillJokesHint, InterfaceSwearFilter, InterfaceSwearFilterHint,  // .8, .9
    InterfaceEscCutin, InterfaceEscCutinHint,  // 3.0.13-beta.10
    InterfaceFollow, InterfaceFollowHint,  // 3.0.13-beta.11
    InterfaceLongChat, InterfaceLongChatHint,  // 3.0.13-beta.12
    InterfaceChatOwnLine, InterfaceChatOwnLineHint,  // 3.0.26-beta.3
    InterfaceWhoHits, InterfaceWhoHitsHint,  // 3.0.13-beta.13
    InterfaceFarBars, InterfaceFarBarsHint,  // 3.0.20-beta.84
    InterfaceChatColourParty, InterfaceChatColourGuild, InterfaceChatColourOwn, InterfaceChatColourOthers,  // .3
    InterfaceChatLog, InterfaceChatLogHint, InterfaceChatColourHint, ChatColourDefault, ChatColourBlue, ChatColourGreen,
    ChatColourYellow, ChatColourOrange,
    ChatColourPink, ChatColourViolet, ChatColourWhite,
    InterfaceSkills, InterfaceSkillsHint, SkillsTitle, SkillsPoints, SkillsDrag, SkillsPassive, SkillsEnemy,
    SkillsGround, SkillsSelf, SkillsAlly, SkillsTrap, SkillsSp, SkillsRange, SkillsNeeds, SkillsUnlearned, SkillsPadUse,
    SkillsPadRaise, SkillsPadAssign, SkillsPadClose,  // 3.0.11-beta.96
    InterfaceEquip, InterfaceEquipHint, EquipTitle, EquipHeadMid, EquipHeadLow, EquipArmor, EquipGarment,
    EquipAccessory, EquipHeadTop, EquipWeapon, EquipShield, EquipShoes, EquipAmmo, EquipCards, EquipDrag, EquipLevel,
    EquipPickNone, EquipTakenBy, EquipPadOff, EquipPadPut, EquipPadChange, EquipPadCard,  // .97
    EquipPadBack,
    InterfaceNpc, InterfaceNpcHint, NpcNext, NpcKeys, NpcServer, NpcChoose,  // 3.0.11-beta.98
    InterfaceNpcRemember, InterfaceNpcRememberHint, NpcLastTime,  // 3.0.11-beta.255
    InterfacePortraits, InterfacePortraitsHint,  // 3.0.11-beta.273
    InterfaceCarousel, InterfaceCarouselHint,  // 3.0.11-beta.275
    InterfaceDelayRing, InterfaceDelayRingHint,  // 3.0.11-beta.276
    InterfaceDeathRecap, InterfaceDeathRecapHint, RecapTitle, RecapAttack, RecapAgo,  // 3.0.11-beta.277
    InterfaceHunt, InterfaceHuntHint, HuntTitle, HuntDps, HuntExp, HuntToLevel, HuntZeny, HuntKills,  // .278
    HuntParty, HuntMe,  // 3.0.13-beta.14
    InterfaceMobCard, InterfaceMobCardHint, MobCardHit, MobCardIts, MobCardBlow, MobCardMine,  // 3.0.11-beta.279
    InterfaceMvp, InterfaceMvpHint, MvpTitle,  // 3.0.11-beta.280
    InterfacePotionWarn, InterfacePotionWarnHint,  // 3.0.11-beta.281
    InterfacePartyAlarm, InterfacePartyAlarmHint,  // 3.0.11-beta.282
    InterfaceDropNames, InterfaceDropNamesHint, InterfaceDropHighlight, InterfaceDropHighlightHint,  // .283
    ChatSearch, ChatSearchHint,  // 3.0.11-beta.284
    ItemsCompareInstead, ItemsCompareNone, ItemsCompareSlots,  // 3.0.11-beta.285
    StashAlso, StashStorage, StashCart,  // 3.0.11-beta.286
    ItemsMarket,  // 3.0.11-beta.287
    InterfaceLayoutPerChar, InterfaceLayoutPerCharHint,  // 3.0.11-beta.288
    HotbarWheelLevel,  // 3.0.11-beta.289
    InterfaceHomunAi, InterfaceHomunAiHint, InterfaceHomunAggressive, InterfaceHomunAggressiveHint,  // .290
    InterfaceHomunDefend, InterfaceHomunDefendHint, InterfaceHomunSkills, InterfaceHomunSkillsHint,
    NpcTalkTag,  // 3.0.11-beta.256
    InterfaceShop, InterfaceShopHint, ShopTitle, ShopBuy, ShopSell, ShopSearch, ShopWare, ShopPrice,  // .100
    ShopWeight, ShopCart, ShopAmount, ShopSum, ShopTotal, ShopLeft, ShopAfter, ShopWeightBuy, ShopWeightSell,
    ShopClear, ShopNote, ShopEmpty, ShopWaiting, ShopChoose, ShopToCart, ShopKeyAmount, ShopRemove, ShopInfo,  // .101
    ShopSpace, ShopEditHint,
    // 3.0.11-beta.115: the Kafra storage («Склад»)
    InterfaceStorage, InterfaceStorageHint, StorageTitle, StoragePlaces, StorageTake, StoragePadTake, StoragePadMore,
    ItemsToStorage, ItemsPadToStorage,
    // 3.0.11-beta.121: the controller carries a thing between the windows
    PadCarryPut, PadCarryCancel, PadCarryNowhere,
    // 3.0.11-beta.116: the trade («Обмін»)
    InterfaceTrade, InterfaceTradeHint, TradeTitle, TradeYou, TradeZeny, TradeReady, TradeDo, TradeCancel, TradeLate,
    TradeHint, TradePadHint, ItemsToTrade, ItemsPadToTrade,
    // 3.0.11-beta.140: the menu and the death screen
    InterfaceMenu, InterfaceMenuHint, MenuTitle, MenuDead, MenuRevive, MenuSavePoint, MenuCharSelect, MenuExit,
    MenuBack,
    // 3.0.11-beta.149: the item card and the skill card
    InterfaceCards, InterfaceCardsHint, CardSlots, CardEmpty, CardUnknown, CardBroken, CardNotLearned, CardLevel,
    // 3.0.11-beta.150: the requests and the NPC's inputs
    InterfaceAsks, InterfaceAsksHint, AskTradeTitle, AskTrade, AskTradeAny, AskPartyTitle, AskParty, AskPartyAny,
    AskGuildTitle, AskGuild, AskGuildAny, AskFriendTitle, AskFriend, AskFriendAny, AskNumberTitle, AskTextTitle,
    AskTypeHint, AskAccept, AskDecline, AskOk,
    // 3.0.11-beta.151: the game's message boxes
    InterfaceMessages, InterfaceMessagesHint, MsgTitle, MsgWaitTitle, MsgYes, MsgNo, MsgCancel,
    InterfaceLogin, InterfaceLoginHint, LoginSubtitle, LoginAccount, LoginPassword, LoginRemember, LoginEnter,
    LoginExit,
    // 3.0.11-beta.172: the login's refusals in words
    LoginErrUnknownId, LoginErrPassword, LoginErrExpired, LoginErrMaintenance, LoginErrOldExe, LoginErrBannedUntil,
    LoginErrJammed, LoginErrRemoved, LoginErrRejected, LoginCreateAccount, LoginResetPassword, LoginHintCaps,
    LoginHintLayout,
    // 3.0.11-beta.173: the server's status on the login screen
    InterfaceLoginStatus, InterfaceLoginStatusHint, LoginStatusUp, LoginStatusUpCount, LoginStatusUpNoCount,
    LoginStatusDown, LoginStatusDownIdle,
    InterfaceLoginNews, InterfaceLoginNewsHint, LoginAllNews,  // 3.0.11-beta.174
    LoginAddShelf, ShelfAdded, ShelfUndo,  // 3.0.11-beta.175
    // 3.0.11-beta.176: «Полиця»
    ShelfBack, ShelfFirstNote, ShelfTitle, ShelfTitleHint, ShelfPlay, ShelfLogin, ShelfAdd, ShelfAddHint, ShelfOther,
    ShelfCreate, ShelfRefused, ShelfBusy, ShelfNoChar, ShelfMenuAutoEnter, ShelfMenuKeepPassword, ShelfMenuLabel,
    ShelfMenuEdit, ShelfMenuLeft, ShelfMenuRight, ShelfMenuRemove, ShelfMenuRemoveSure,
    // 3.0.11-beta.177: the views, «Класичний»'s links and list, «Продовжити»
    InterfaceLoginView, InterfaceLoginViewHint, LoginViewLabel, LoginViewClassic, LoginViewShelf, LoginViewContinue,
    LoginForgot, LoginOtherLogin, ContinueHeading, ContinueOtherChar, ContinueChange, ContinueBack,
    // 3.0.11-beta.180: the site account in the client
    SiteOffer, SiteOut, SiteChip, SiteTitle, SiteSubtitle, SiteWayPassword, SiteWayBrowser, SiteWayKey, SiteCode2fa,
    SiteKeyLabel, SiteStartBrowser, SiteWaiting, SiteBack, SiteErrEmpty, SiteErrNoAnswer, SiteErrFailed, SiteErrTwofa,
    SiteErrKey, SiteErrExpired,
    // 3.0.11-beta.181: the site's logins on the shelf, «Персонажі», the forms
    ShelfNoPassword, ShelfNoPasswordShort, ShelfChars, ShelfNewLogin, ShelfLinkLogin, ShelfMenuGamePassword,
    ShelfCharsTitle, ShelfCharsBack, ShelfNewChar, SiteFormNewLogin, SiteFormLink, SiteFormGamePassword, SiteGamePass,
    SiteCurrentPass, SiteNewPass, SiteSexM, SiteSexF, SiteCreate, SiteLink, SiteChange, SiteErrForm,
    // 3.0.11-beta.181: the registration in the client
    RegTitle, RegSteps, RegPassword2, RegAgree, RegRules, RegCreate, RegHaveAccount, RegFree, RegTaken, RegErrLogin,
    RegErrPassword, RegErrPassword2, RegErrEmail, RegErrSex, RegErrAgree,
    // the site's refusals in our words
    SiteErrCredentials, SiteErrLinkWrong, RegErrTaken, RegErrEmailTaken, SiteErrCurrentPass,
    // 3.0.11-beta.152: the character select
    InterfaceCharSelect, InterfaceCharSelectHint, CharsTitle, CharsEnter, CharsMake, CharsRemove, CharsBack, CharsEmpty,
    CharsMakeHint,
    // 3.0.11-beta.153: the character make
    InterfaceCharMake, InterfaceCharMakeHint, MakeTitle, MakeName, MakeNameHint, MakeHair, MakeColour, MakePairsHint,
    // 3.0.11-beta.154: the merchant's cart
    InterfaceCart, InterfaceCartHint, CartTitle, CartPadCard,
    // 3.0.11-beta.155: the game's «how many» window
    InterfaceCounts, InterfaceCountsHint, CountTitle, CountHint, CountHalf, CountAll, CountDrop, CountBuy, CountSell,
    CountTrade, CountBag, CountStorage, CountCart, CountShop, CountUnbuy, CountToBuy, CountMail,
    // 3.0.11-beta.156: another's shop
    InterfaceVending, InterfaceVendingHint, VendTitle, VendStock, VendTotal, VendZeny, VendBuy, VendPadHint,
    // 3.0.11-beta.157: the choice of things (the magnifier's, a card's)
    InterfacePicks, InterfacePicksHint, PickIdentifyTitle, PickIdentifyHint, PickIdentifyOk, PickCompoundTitle,
    PickCompoundHint, PickCompoundOk, PickEmpty, PickMenuTitle, PickMenuHint, PickMenuOk,  // .261
    PickRepairTitle, PickUpgradeTitle, PickProduceTitle, PickArrowsTitle, PickCookTitle, PickEggsTitle,  // .263
    PickCartTitle, PickCartRow,  // 3.0.18-beta.1
    // 3.0.11-beta.158: the party's settings
    InterfacePartySetup, InterfacePartySetupHint, PartySetupTitle, PartyExp, PartyPickup, PartyShare, PartyEach,
    PartyEven, PartyShared, PartyLeaderOnly, PartyThingsFixed,
    // 3.0.11-beta.159: the pet
    InterfacePet, InterfacePetHint, PetTitle, PetLevel, PetHunger, PetIntimacy, PetHungry0, PetHungry1, PetHungry2,
    PetHungry3, PetHungry4, PetClose0, PetClose1, PetClose2, PetClose3, PetClose4, PetFeed, PetPerform, PetUnequip,
    PetEgg,
    PetStatusCheck,  // 3.0.16-beta.17: the game's pet menu's «Check the Pet Status» (popup_card translated)
    // 3.0.11-beta.160: the homunculus
    InterfaceHomun, InterfaceHomunHint, HomunTitle, HomunSkills, HomunDelete, HomunClose0, HomunClose1, HomunClose2,
    HomunClose7,
    // 3.0.11-beta.161: the mercenary
    InterfaceMerc, InterfaceMercHint, MercArcher, MercSpearman, MercSwordsman, MercEnds, MercLoyalty, MercSummons,
    MercKills, MercDismiss,
    // 3.0.11-beta.162: the game's options
    InterfaceOptions, InterfaceOptionsHint, OptionsTitle, GameSoundHead, OptionsMusic, OptionsSounds, OptionsAttackSnap,
    OptionsSkillSnap, OptionsItemSnap, OptionsOpaque, OptionsSnapHint,
    // 3.0.11-beta.163: the friends and the party
    InterfaceSocial, InterfaceSocialHint, SocialFriends, SocialParty, SocialOffline, SocialEmpty, SocialNoParty,
    SocialPartyName, SocialFriendCount, SocialWhisper, SocialExpel, SocialLeave, SocialSettings, SocialDelete,
    // 3.0.11-beta.164: the server select
    InterfaceServers, InterfaceServersHint, ServersTitle, ServersHint, ServersNext, ServersEmpty,
    // 3.0.11-beta.165: the guild
    InterfaceGuild, InterfaceGuildHint, GuildTitle, GuildInfo, GuildMembers, GuildMaster, GuildLevel, GuildAverage,
    GuildExp, GuildTax, GuildTerritory, GuildNone, GuildOnline,
    // 3.0.11-beta.166: one's own open shop
    InterfaceMyShop, InterfaceMyShopHint, MyShopTitle, MyShopSign, MyShopLeft, MyShopWorth, MyShopClose, MyShopSold,
    // 3.0.16-beta.33: the shop's opening
    InterfaceVendSetup, InterfaceVendSetupHint, VendSetupTitle, VendSetupSign, VendSetupSignHint, VendSetupCart,
    VendSetupSale, VendSetupOpen, VendSetupCancel, VendSetupEmpty, VendSetupHint, VendSetupTotal,
    VendSetupPadPut, VendSetupPadTake, VendSetupPadPrice,  // 3.0.16-beta.39: the pad's hint
    // 3.0.11-beta.168: the whisper's settings
    InterfaceWhisperSetup, InterfaceWhisperSetupHint, WhisperTitle, WhisperHint, WhisperStrangers, WhisperFriends,
    WhisperSound,
    // 3.0.11-beta.169: the chat's macros
    InterfaceMacros, InterfaceMacrosHint, MacroTitle, MacroHint, MacroSave,
    // 3.0.11-beta.204: the game's «Tip of the Day»
    InterfaceTips, InterfaceTipsHint, InterfaceLoadingBar, InterfaceLoadingBarHint, TipTitle, TipBack, TipNext,
    TipClose, TipStartup,
    // 3.0.11-beta.205: the game's emotion list
    InterfaceEmotes, InterfaceEmotesHint, EmoteTitle, EmoteHint,
    // 3.0.11-beta.206: the game's command list - its tabs, a switch's state, the windows by their Alt keys
    InterfaceCommands, InterfaceCommandsHint, CmdTitle, CmdTabSwitches, CmdTabCommands, CmdTabWindows, CmdOn, CmdOff,
    CmdWinChat, CmdWinStatus, CmdWinDetail, CmdWinOptions, CmdWinItems, CmdWinCart, CmdWinSkills, CmdWinEquip,
    CmdWinBasic, CmdWinGuild, CmdWinParty, CmdWinFriendSetup, CmdWinFriends, CmdWinWhispers, CmdWinMacros,
    CmdWinEmotions, CmdWinPet,
    // 3.0.11-beta.207: the game's chat rooms - the making card
    InterfaceChatRooms, InterfaceChatRoomsHint, RoomNewTitle, RoomName, RoomPlaces, RoomOpen, RoomLocked,
    RoomPassword, RoomCreate, RoomCancel,
    // 3.0.11-beta.208: the room's own card and its settings
    RoomSetupTitle, RoomSave, RoomMembers, RoomSetup, RoomLeave, RoomKick, RoomOwner, RoomFriend,
    // 3.0.11-beta.209: Alt+D - the driver's console
    InterfaceDetailConsole, InterfaceDetailConsoleHint,
    // 3.0.11-beta.210: the guild card's other tabs (the game's own windows for now)
    GuildTabPositions, GuildTabSkills, GuildTabExpelled, GuildTabNotice,
    // 3.0.11-beta.211: the game's popup menus
    InterfacePopups, InterfacePopupsHint,
    // 3.0.11-beta.212: the game's 1:1 whisper windows
    InterfaceWhispers, InterfaceWhispersHint, WhisperCardWith, WhisperCardSend,
    // 3.0.11-beta.214: the chat wheel (the controller's Talk held) - its pages, channels, buttons, the default phrases,
    // the Gamepad page's rows
    WheelPhrases, WheelEmotes, WheelNear, WheelParty, WheelGuild, WheelKeyboard, WheelVoice, WheelHint,
    WheelPhrase1, WheelPhrase2, WheelPhrase3, WheelPhrase4, WheelPhrase5, WheelPhrase6, WheelPhrase7, WheelPhrase8,
    PadChatHeading, PadChatWheel, PadChatWheelHint, PadChatPhrase, PadChatEmotes, PadChatEmotesHint,
    OskSpace, OskSend, OskHint,  // the controller's on-screen keyboard
    // 3.0.11-beta.141: the character block's experience - the free skill points, the last level, an hour, a minute,
    // the experience's tip, the portrait's tip (Alt+V)
    CharSkillPoints, CharExpMax, CharHour, CharMinute, CharToLevel, CharLevelIn, CharPerHour, CharSession, CharLastGain,
    CharFold, CharUnfold,
    InterfaceSkillCells, InterfaceSkillCellsHint,  // 3.0.11-beta.142
    InterfaceMouseCell, InterfaceMouseCellHint, InterfaceSigns, InterfaceSignsHint,  // 3.0.16-beta.7
    InterfaceWallCell, InterfaceWallCellHint,                                        // 3.0.25-beta.3
    InterfaceSeamlessMaps, InterfaceSeamlessMapsHint,                                // 3.0.25-beta.21
    InterfaceGroundCounts, InterfaceGroundCountsHint,  // 3.0.11-beta.143
    InterfacePadWalk, InterfacePadWalkHint, InterfacePadWalkMouse, InterfacePadWalkArrow,  // 3.0.11-beta.88
    InterfaceWalkArrow, InterfaceWalkArrowHint, WalkArrowChevrons, WalkArrowSlim, WalkArrowConcept, WalkArrowRing,
    WalkArrowDots, WalkArrowCell, WalkArrowOff,  // 3.0.11-beta.103
    InterfaceCursor, InterfaceCursorHint, CursorGame, CursorDark, CursorLight,  // 3.0.11-beta.198
    InterfaceWalkMark, InterfaceWalkMarkHint,    // 3.0.11-beta.105
    InterfacePadTiles, InterfacePadTilesHint, TilesTitle, TileSkills, TileEquip, TileMap, TileOptions, TilesOpen,
    TilesClose,  // 3.0.11-beta.90
    AssignTitle, AssignPut, AssignCancel, AssignEmpty, ItemsPadUse, ItemsPadWear, ItemsPadCard,
    ItemsPadMore,  // 3.0.11-beta.91
    InterfaceMinimapWay, InterfaceMinimapWayHint,
    InterfaceMinimapWaySteps, InterfaceMinimapWayLine, InterfaceMinimapWayOff, InterfaceBuffs, InterfaceBuffsHint,
    InterfaceBuffsOff, InterfaceBuffsColumn, InterfaceBuffsRow, BuffsNames, BuffsHideNames, BuffsMore, BuffsStar,
    BuffsUnstar,
    // 3.0.11-beta.63: what the buffs' column does not hold
    InterfaceBuffsOverflow, InterfaceBuffsOverflowHint, InterfaceBuffsOverflowMore, InterfaceBuffsOverflowColumn,
    InterfaceCharacter, InterfaceCharacterHint, InterfaceCharacterOff, InterfaceCharacterBars,
    InterfaceCharacterRings, CharWeight, CharPoints, CharLowHp, CharArrows, CharAmmo, CharStats, CharEquip,
    CharItems, CharSkills, CharFriends, CharOptions, InterfaceTarget, InterfaceTargetHint, TargetWeak, TargetHeals,
    TargetBook, InterfaceParty, InterfacePartyHint, PartyOffline, InterfaceHotbar, InterfaceHotbarHint, HotbarBattle,
    HotbarBattleHint, HotbarBattleOn, HotbarBattleOff, HotbarUse,
    // 3.0.11-beta.45: the hotbar's cell states - no SP, «не тут» and why
    HotbarNoSp, HotbarNotHere, HotbarNoTeleport, HotbarNoReturn, HotbarNoWarp, HotbarNoBranch, HotbarNoIceWall,
    HotbarNoCall, HotbarNoSkills, HotbarGuildWar, HotbarOnlyGuildWar,
    // 3.0.11-beta.46: the new interface's motion
    InterfaceAnimations, InterfaceAnimationsHint,
    // 3.0.11-beta.47: the new interface's grounds
    InterfacePanelOpacity, InterfacePanelOpacityHint, InterfaceWindowOpacity, InterfaceWindowOpacityHint,
    // 3.0.11-beta.48: the cast's label over the hero
    InterfaceCast, InterfaceCastHint, CastSeconds,
    InterfaceMonsterCasts, InterfaceMonsterCastsHint,  // 3.0.27-beta.9 (#293)
    // 3.0.11-beta.49: the world dimmed under the windows
    // 3.0.11-beta.50: the screen's edges red at low HP
    InterfaceLowHpEdge, InterfaceLowHpEdgeHint,
    // 3.0.11-beta.54: the new interface's size
    InterfaceSize, InterfaceSizeHint, InterfaceSizeAuto, InterfaceSize70, InterfaceSize85, InterfaceSize100,
    InterfaceSize115, InterfaceSize130,
    // 3.0.11-beta.67: the reading windows' text
    InterfaceTextSize, InterfaceTextSizeHint, InterfaceText80, InterfaceText90, InterfaceText150,
    InterfaceItemWindows, InterfaceItemWindowsHint,  // 3.0.15-beta.9
    InterfaceChat, InterfaceChatHint, ChatTabAll,
    ChatTabParty,
    ChatTabGuild, ChatTabWhisper, ChatTabTrade, ChatTabBattle, ChatFrom, ChatTo, ChatHintSend, ChatHintType,
    ChatKilled, ChatPicked, ChatMiss, ChatNoParty, ChatNoGuild, InterfaceItems, InterfaceItemsHint, InterfaceStatus,
    InterfaceStatusHint,
    ItemsTitle, ItemsTabItems, ItemsTabGear, ItemsTabEtc, ItemsFresh, ItemsTabAll, ItemsTabCards,  // .112, .113
    ItemsSearch, ItemsUse,
    ItemsWear, ItemsCard, ItemsInfo,
    StatsTitle, StatsFree, StatsColumnStat, StatsColumnBase, StatsColumnBonus, StatsColumnTotal, StatsColumnCost,
    StatsBattle, StatsCast, StatsMaxed, StatsCost, StatsShort, StatsPlusShort, StatsTop, StatsEffectStr, StatsEffectAgi,
    StatsEffectVit, StatsEffectInt, StatsEffectDex, StatsEffectLuk, StatsHint, ItemsWorn,
    // 3.0.11-beta.266: «Характеристики» stage 2
    StatsRowDelay, StatsRowRegen, StatsRowWeight, StatsPerSecond, StatsHow, StatsHowNone, StatsHowSame,
    StatsHowMore, StatsHowWeapon, StatsHowLevel, StatsHowAspdWeapon, StatsHowAspdUnknown, StatsHowHits,
    StatsHowAspdGoal, StatsHowAspdNever, StatsHowDef, StatsHowMdef, StatsHowPerfect, StatsHowCast, StatsHowCastNone,
    StatsHowDelay, StatsHowRegen, StatsHowWeight, StatsHowJob, StatsHowNext, StatsUsesStr, StatsUsesAgi,
    StatsUsesVit, StatsUsesInt, StatsUsesDex, StatsUsesLuk,
    // 3.0.11-beta.267: stage 3
    StatsTabChar, StatsTabRef, StatsRefClass, StatsRefAspd, StatsRefWeapon, StatsRefDelay, StatsRefYourAgi,
    StatsRefCost, StatsRefCostFrom, StatsRefCostPoints, StatsRefBonus, StatsRefBonusNone, StatsRefBonusNow,
    // 3.0.11-beta.268: stage 4
    StatsTabPlan, StatsPlanLevel, StatsPlanPoints, StatsPlanShort, StatsPlanResult, StatsPlanReset, StatsPlanNote,
    // 3.0.11-beta.269: stage 5
    StatsGoals, StatsGoalAspd, StatsGoalAspdNever, StatsGoalAspdNone, StatsGoalCast, StatsGoalCastDone,
    StatsGoalCastNever,
    StatsMobs, StatsMobsHit, StatsMobsDodge, StatsMobsHits, StatsMobsNone,  // 3.0.11-beta.296
    StatsPlanBuffs, StatsPlanBuffNow,  // 3.0.11-beta.297
    AgoNow, AgoMinutes, AgoHours, AgoDays, AgoMonths,  // 3.0.11-beta.273
    SessionHead, SessionHours, SessionMinutes, SessionBase, SessionJob, SessionZeny,  // .274
    MinimapRespawn, MinimapMore,
    MinimapNoReference, MinimapNoMonsters,
    // 3.0.11-beta.7: «Довідник» - its switch, the window's words, the cards' words
    InterfaceReference, InterfaceReferenceHint, RefTitle, RefSearchHint, RefBack, RefFooter, RefNoData,
    RefSecMobs, RefSecMobsHint, RefSecBosses, RefSecBossesHint, RefSecItems, RefSecItemsHint, RefSecCards,
    RefSecMaps, RefSecMapsHint, RefSecShops, RefSecTeleports, RefSecPets, RefSecPetsHint, RefSecCraft, RefSecCraftHint,
    RefFoundMobs, RefFoundItems, RefFoundMaps, RefShownOf,
    RefWhere, RefDrops, RefDroppedBy, RefSoldAt, RefCraftOf, RefUsedIn, RefPet, RefWhoHere, RefExits, RefTeleports,
    RefShopsHere, RefNpcs, RefShopItems, RefLevel, RefHp, RefExp, RefWeight, RefPrice, RefSlots, RefYouHere,
    RefNowhere, RefNoDrops, RefMvpReward, RefZeny, RefPetLure, RefPetEgg, RefPetFood, RefPetEquip, RefBoss,
    RefItemsCount, RefMobKinds, RefType0, RefType2, RefType3, RefType4, RefType5, RefType6, RefType7,
    RefType8, RefType10, RefType11, RefType18, RefTypeOther, RefEle0, RefEle1, RefEle2, RefEle3, RefEle4, RefEle5,
    RefEle6, RefEle7, RefEle8, RefEle9, RefRace0, RefRace1, RefRace2, RefRace3, RefRace4, RefRace5, RefRace6,
    RefRace7, RefRace8, RefRace9, RefSize0, RefSize1, RefSize2, RefFlagTown, RefFlagPvp, RefFlagGvg,
    RefFlagNoTeleport, RefFlagNoMemo, RefFlagNoSave,
    RefHours, RefHoursMinutes,  // 3.0.11-beta.7: a long respawn
    RefAll,                     // a long section's «усі N ›»
    // 3.0.11-beta.8: «Як дістатися» in a map's card (core/reference_route)
    RefRoute, RefRouteFrom, RefRouteWalk, RefRouteKafra, RefRouteNpc, RefRouteMoves, RefRouteExit, RefRouteStairs,
    RefRouteVaries, RefRouteCondition, RefRouteConditionNote, RefRouteNone,
    // 3.0.11-beta.9: the way followed on the minimap
    RefRouteFollow, RefRouteFollowing, MinimapRouteLeft, MinimapRouteThere, MinimapRouteNone, MinimapGuildMate,
    RefPlayersNow,  // 3.0.11-beta.10: the site's «Онлайн»
    RefWorld, RefWorldHint, RefDungeons, RefWorldNone, RefWorldHelp,  // 3.0.11-beta.11: the world map
    // 3.0.11-beta.12: the players' public MVP timers, the site's market
    RefTimers, RefTimerSoon, RefTimerDue, RefTimerAgo, RefTimerNoMap, RefMarket, RefMarketFrom, RefMarketLots,
    MinimapTimerDue,
    RefElements, RefElementHeals,  // 3.0.11-beta.13: the server's element table in a monster's card
    RefFoundNpcs, RefKafraNear, RefHere,  // 3.0.11-beta.15: the NPCs found, the nearest Kafra
    // 3.0.11-beta.16: the site's quests
    RefSecQuests, RefSecQuestsHint, RefFoundQuests, RefQuestNpc, RefQuestItems, RefQuestSteps, RefQuestRewards,
    RefQuestFor, RefQuestLevel, RefQuestJobs, RefQuestHeadgear, RefQuestAccess, RefQuestEvents, RefQuestOther,
    RefQuestsNone,
    RefQuestSkills, RefQuestStory,  // 3.0.19-beta.4: the site's new kinds - quest skills, story quests
    // 3.0.19-beta.4: the character's step as the server keeps it
    RefQuestYou, RefQuestStepOf, RefQuestDone, RefQuestNotStarted, RefQuestNext,
    RefRecent, RefFavourites,               // 3.0.11-beta.18: the first screen's recent and starred cards
    RefOnWorld, RefWorldOf, RefAlsoInside,  // 3.0.11-beta.19: a monster's maps on the world map
    RefDroppersHere,                        // 3.0.11-beta.20: an item's droppers there
    RefSells, RefById,                      // 3.0.11-beta.22: an NPC buys it for; found by its number
    // 3.0.11-beta.26: the concept's look - the header's search, the search's explanation, the first screen's new
    // sections, the keys and the data's chips at the bottom, the chips' kinds, «Обране» empty, the tables
    RefFind, RefSearchExplain, RefSecServices, RefSecServicesHint, RefSecTables, RefSecTablesHint, RefWorldHintN,
    RefKeysList, RefKeysCard, RefLiveNow, RefLiveOff, RefKindMob, RefKindItem, RefKindMap, RefKindQuest, RefFavEmpty,
    RefTableElements,
    RefElementsHeal,  // 3.0.11-beta.26: a card's elements' line - what heals it
    RefRailHome,      // 3.0.11-beta.26: the rail's first (3.0.11-beta.30: the first screen, «Головна»)
    RefRouteSteps,    // 3.0.11-beta.26: a way's steps, a section of their own
    // 3.0.11-beta.28: the concept's search results - the group by service names, «ще N ›», the groups' notes, the
    // lines (another name, a service name, the shops, the monsters it drops from, the maps: words by «|» forms), an
    // NPC's kind, nothing found
    RefFoundAegis, RefFoundMore, RefOftenFirst, RefNearFirst, RefOtherName, RefServiceName, RefShopsN, RefDropsFrom,
    RefFromMobsN, RefMapsN, RefKindNpc, RefNothingFor, RefNothingHint,
    // 3.0.11-beta.29: the concept's world map (v19_route) - the players now, the way's panel, the marks' legend, the
    // most players, the labels on the map, its keys
    RefOnline, RefRouteTo, RefRouteShort, RefRouteFromAt, RefRouteWarn, RefFollowOn, RefFollowOff, RefReset,
    RefLegendRoute, RefLegendJump, RefLegendPlayers, RefTopPlayers, RefToDungeon, RefHereLabel, RefKeysWorld,
    RefMoreN,  // 3.0.11-beta.29: the rest of a panel's list (on the map, on the minimap)
    // 3.0.11-beta.32: the monsters' list in two (met on maps, never), the element table's line under it
    RefMobsOnMaps, RefMobsNowhere, RefTableHelp, RefTowns, RefMapsWithMobs, RefCardsDropped, RefCardsOther,
    RefCardsEnchants,
    // 3.0.11-beta.64: the world map's dungeon box, its counts
    RefDungeonOf, RefLocationsN, RefDungeonsN,
    // 3.0.11-beta.68: the concept's «Ваша панель» - the hotbar's skills against a monster's element
    RefYourBar, RefBarHeals, TargetYourBar,
    // 3.0.11-beta.69: the data's states (the concept's question 21) - the chips' and their page's
    RefFooterStale, RefLiveStale, RefDataTitle, RefDataPack, RefDataPackWhat, RefDataPackFresh, RefDataPackStale,
    RefDataLive, RefDataLiveWhat, RefDataLiveFresh, RefDataLiveStale, RefDataLiveNone,
    // 3.0.11-beta.70: the tracker panel (the concept's «Відстеження») - the cards' pins, the panel's words, its switch
    RefTrack, RefTracked, RefTrackItem, RefTrackedItem, TrackerTitle, TrackerQuest, TrackerRoute, TrackerItem,
    TrackerGiveTo, TrackerMore, InterfaceTracker, InterfaceTrackerHint,
    // 3.0.11-beta.71: a way set on the map by clicks
    MinimapPlotTo, MinimapPlotCells, MinimapPlotHint,
    ConnectionHeading, ConnPatientEntry, ConnPatientEntryHint, ConnEntryPause, ConnEntryPauseHint,  // 2.6.17
    ConnEntryWait,
    ConnEntryWaitCard,  // 3.0.18-beta.164 (R-CFNPF6): the same in the login's veil
    CameraTilt, CameraTiltHint, CameraTiltGame, CameraTiltLower, CameraTiltGround,  // 3.0.13-beta.5
    CameraRemember, CameraRememberHint,  // 3.0.11-beta.184 (R-ANMTEJ): the camera's zoom kept between the games
    InterfaceItemToast, InterfaceItemToastHint,  // 3.0.11-beta.186: the line on a thing picked up
    InterfaceMinimapView, InterfaceMinimapViewHint,  // 3.0.11-beta.187: the camera's fan on the minimap
    ShelfSearch, EnterVeilTitle, ShelfNoMatch,  // 3.0.11-beta.189: the shelf's search
    MercTile, MercLevelShort, MercLeftMinutes, MercLeftHours,  // 3.0.11-beta.216: the mercenary's block and tile
    MercDismissAsk,  // 3.0.11-beta.218: the game's Korean question on dismissing it
    GuildEdit, GuildNoticeSubject, GuildNoticeBody, GuildNoticeSave, GuildNoticeHint,  // .220, .271 the notice's
    GuildPositionsHead, GuildRightInvite, GuildRightExpel, GuildSkillPoints,  // 3.0.11-beta.220
    HomunSkillsHead,  // 3.0.11-beta.221
    InterfaceMinimapClassic, InterfaceMinimapClassicHint,  // 3.0.11-beta.222
    SkillsQuest, SkillsWedding, SkillsSoulLink, SkillsEarlier, SkillsEarlierNotice, SkillsBasicNotice,  // .223
    SkillsViewList, SkillsViewTree, SkillsPath,  // 3.0.11-beta.224
    SkillsPlan, SkillsPlanApply, SkillsPlanApplying, SkillsPlanReset, SkillsPlanned, SkillsPlanStopped,  // .225
    SkillsNextTab, SkillsAfterChange,  // 3.0.11-beta.226
    CardNoDescription, CardMostLevel,  // 3.0.11-beta.229
    SkillsLevelOf, SkillsNeedsHead, SkillsUnlocks, SkillsSideHint,  // 3.0.11-beta.229
    SkillsSpByLevel,  // 3.0.11-beta.230
    CharGuild, CharParty, CharRegen, CharRegenFull, CharRegenToFull, CharRegenNone, CharSessionHead, CharKilled,
    CharDeaths, CharTipWeight, CharTipPoints, CharTipSkillPoints, CharTipRegen1, CharTipRegen2, CharTipAtk, CharTipDef,
    CharTipFlee, CharTipAspd, CharTipOpen, CharTipTime, CharTipZeny, CharTipKills, CharTipDeaths,
    CharTipOnline,  // 3.0.11-beta.235
    InterfaceExpBars, InterfaceExpBarsHint,  // 3.0.11-beta.236
    InterfaceExpGain, InterfaceExpGainHint,  // 3.0.11-beta.237
    CharRegenPerMin, CharStanding, CharSitting, CharRegenNatural, CharRegenSkill, CharRegenSitSkill,
    CharFightCost,  // 3.0.11-beta.238
    ChatCmdParty, ChatCmdGuild, ChatCmdWhisper, ChatCmdReply, InterfaceChatFade, InterfaceChatFadeHint,
    InterfaceChatFade12, InterfaceChatFade30, InterfaceChatFadeNever,  // 3.0.11-beta.240
    ChatMenuWhisper, ChatMenuBlock, ChatMenuCopy,  // 3.0.11-beta.242
    ChatFilterSystem, ChatFilterLoot, ChatFilterAnnounce, ChatFilterTrade, ChatSysAutoloot, ChatSysAutolootOff,
    ChatSysExpOn, ChatSysExpOff, ChatSysZenyOn, ChatSysZenyOff, ChatSysExpGained,  // 3.0.11-beta.243
    ChatSysNoSp,  // 3.0.12-beta.3
    ChatMenuCopyLine,  // 3.0.11-beta.244
    InterfaceUauiShowcase, InterfaceUauiShowcaseHint,  // 3.0.18-beta.11
    InterfaceUauiMotion, InterfaceUauiMotionHint,  // 3.0.18-beta.58
    InterfaceUauiEffects, InterfaceUauiEffectsHint,  // 3.0.18-beta.61
    InterfaceTheme, InterfaceThemeHint, InterfaceThemeDark, InterfaceThemeLight,  // .13; 3.0.24-beta.19 dark/light
    InterfaceSecTheme, InterfaceThemeSame, InterfaceThemeGroupHint, InterfaceGroupHud, InterfaceGroupChat,  // .19
    InterfaceGroupItems, InterfaceGroupTrade, InterfaceGroupWindows, InterfaceGroupSettings, InterfaceAccent,
    InterfaceAccentHint, InterfaceAccentAuto, InterfaceAccentGold, InterfaceAccentBlue, InterfaceAccentGreen,
    InterfaceAccentRed, InterfaceAccentOwn, InterfaceAccentPick,
    EquipCartOff, EquipFalconOff, EquipPecoOff,  // 3.0.18-beta.114
    RecapNone, CharOwnReference, CharOwnHunt, CharOwnMvp, CharOwnTracker, CharOwnParty, CharOwnRecap,
    CharOwnSettings,  // 3.0.18-beta.120
    MenuSettings, MenuLayout, MenuTest, MenuReport,  // 3.0.18-beta.121
    SettingsWinHint, SettingsWinNone, SettingsWinConsole,  // 3.0.18-beta.122
    InterfaceSecKeys, InterfaceKeyHunt, InterfaceKeyMvp, InterfaceKeyTracker, InterfaceKeyParty, InterfaceKeyRecap,
    InterfaceKeyHint, KeyOff, KeyCtrlB, KeyCtrlD, KeyCtrlG, KeyCtrlH, KeyCtrlI, KeyCtrlJ, KeyCtrlK, KeyCtrlL, KeyCtrlN,
    KeyCtrlU, KeyCtrlY,  // 3.0.18-beta.125
    CharOwnMore,  // 3.0.18-beta.128
    PadWheelTitle,  // 3.0.18-beta.132
    TileBarProfile,  // 3.0.18-beta.136: the pad's tile, {1} the profile now
    VendFree, VendCardTip, VendShortZeny, VendNoMore,  // 3.0.23-beta.1
     // 3.0.18-beta.138: «Лавка» - free slots, a name's press
    SocialOnline, SocialNearCells, SocialNear, SocialDeadNow, SocialRoute, SocialAddFriend, SocialCopy,  // .141
    SocialExpEven, SocialExpEach, SocialNoPartyHint, SocialNoFriendsHint, SocialNameField, SocialAdd,
    SocialMouseHint, SocialPadHint,
    VendSetupAll, ThingCardTip,  // 3.0.18-beta.142: «Відкрити лавку» - all sold, a right click's card
    ThingForgedBy, ThingForged,  // 3.0.18-beta.142: a forged thing's maker
    VendPadCard,  // 3.0.18-beta.142: «картка» after the controller's button
    MyShopSoldCount, MyShopEarned, MyShopSales, MyShopNoSales,  // 3.0.18-beta.143: «Моя лавка»'s sales
    TrackerEmptyTitle, TrackerEmptyHint, TrackerEmptyTag,  // 3.0.18-beta.145: the tracker with nothing pinned
    ServersPlayers,  // 3.0.18-beta.153: a server's players now
    EquipSetsHint,   // 3.0.18-beta.154: the equipment sets
    StorageTakePicked, PickedPut, PickedHint,  // 3.0.18-beta.155: things picked with Ctrl / Shift
    StorageSort, StoragePutEtc, StorageTakeTab,  // 3.0.24-beta.51 (the audit 28.11, S1): «Склад»'s own buttons
    CountFits,  // 3.0.18-beta.156: «how many» - what the weight lets in
    LauncherPlay, LauncherUpdate, LauncherUpdating, LauncherRunning, LauncherServer, LauncherServerDown,
    LauncherServerAsking, LauncherWhatsNew, LauncherUpdated, LauncherNewSince, LauncherLog, LauncherSettings,
    LauncherReports, LauncherSite, LauncherForum, LauncherAnother, LauncherSafe, LauncherNoUpdate,
    LauncherVersionLine, LauncherAuto, LauncherChange, LauncherBack, LauncherTagline, LauncherBeta,
    LauncherRelease,  // 3.0.18-beta.193: the launcher
    LauncherPlateSafeAuto, LauncherPlateSafe, LauncherPlateOn,  // and its plates
    LauncherPickAuto, LauncherPickTest, LauncherPickAll, LauncherPickUndo, LauncherPickNoCard,  // .194: picker
    LauncherLogTitle, LauncherFilterAll, LauncherFilterReleases, LauncherFilterNew, LauncherTagNew, LauncherTry,
    LauncherToday, LauncherYesterday, LauncherMonths, LauncherLogEmpty,  // .195: «Журнал змін»
    LauncherFirstSkip, LauncherFirstFits,  // .196: the first start's cards
    LauncherPickChecked, LauncherByMemory, LauncherByGame,  // .198: the card checked without the game
    LauncherUpdateWhat, LauncherFirstFound,  // .199: the update's line, the first start's card set
    LauncherCheckingNow, LauncherChecking, LauncherCheckFailed,  // .201: the update check
    LauncherCheck, LauncherChannelBeta,  // .202: «Перевірити» beside «ГРАТИ», «Реліз | Бета»
    LauncherUi, LauncherUiDark, LauncherUiLight,  // 3.0.24-beta.19: «Інтерфейс: Темний | Світлий»
    ItemHintItems, ItemHintEquip, ItemHintStorage, ItemHintCart, ItemHintShopBuy,  // 3.0.24-beta.20: core/item_ui
    ItemHintShopSell, ItemHintVend, ItemHintVendSetup, ItemHintMyShop, ItemHintTrade, ItemHintAmount, ItemHintCard,
    ItemHintPick, ItemsTabItemsShort, ItemsTabGearShort, ItemsTabStarred,  // 3.0.24-beta.20: the tabs' column
    ShopSellEtc, ShopSellAskCard, ShopSellAskRefine,  // 3.0.24-beta.21: «Крамниця NPC» selling
    CountFitsBag, CountFitsCart, CountFitsStorage,    // 3.0.24-beta.22: «Скільки штук» - what fits there
    CardNpcPrice,                                     // 3.0.24-beta.22: «Картка речі» - what an NPC pays
    MyShopSoldOf, MyShopBuyer,                        // 3.0.24-beta.23: «Моя лавка» - sold N of M, the last buyer
    VendSetupNoSign, VendSetupNoThings, VendSetupNoPrice, VendSetupTooDear, VendSetupTooMany,  // 3.0.24-beta.23
    InterfaceSaleChime, InterfaceSaleChimeHint,
    SocialInvite,  // 3.0.24-beta.27
    ItemsMarketAverage,                                            // 3.0.24-beta.29: the site's deals' average
    LauncherRunningCount,                // .206: «Гра вже запущена · вікон: N» under «+ ЩЕ ОДНЕ ВІКНО»
    InterfaceArrowsWalk, InterfaceArrowsWalkHint,  // .207: the keyboard concept, stage 1
    InterfaceWalkMode, InterfaceWalkModeHint, ChatHintWalk,  // .208: stage 2, the walk mode
    InterfaceSpaceAction, InterfaceSpaceActionHint,          // .209: stage 3, the quick keys
    // .219 (the owner: «так и не понял как кнопкой 1 2 3 пользоваться»), .220 («сделай явно»): «Спорядження»'s sets
    EquipSetsTitle, EquipSetEmpty, EquipSetPutOn, EquipSetWornNow, EquipSetMenuKeep, EquipSetMenuClear, EquipSetKept,
    EquipSetNothingWorn, EquipSetPutting, EquipSetDone, EquipSetMissing, EquipSetPartly, EquipSetCleared,
    ItemsNotWorn,  // .224 (R-5K5NRW): the server refused a thing put on
    MenuKeys, MenuKeysBack,  // .225: the menu's «Клавіші» (the keys list in its card)
    MenuAccount,             // .226: the menu's «Змінити акаунт» (on its top)
    MakeKeysHint,            // .228: the character make's keys line
    FxFixNegative, FxFixNegativeHint,  // .229 (R-H2CQCJ): [effects] fix_negative
    // .240 (the reference's maps): the NPCs' groups, the NPC card's lines, the map's layers
    RefNpcGroupKafra, RefNpcGroupMerchant, RefNpcGroupQuest, RefNpcGroupCustom, RefNpcGroupGuide, RefNpcGroupCity,
    RefNpcGroupGuild, RefNpcGroupJob, RefNpcGroupEvent, RefNpcGroupFerry, RefNpcGroupOther, RefNpcLead, RefNpcOnMap,
    RefNpcFerry, RefNpcByKind, RefLayerNpc, RefLayerWarps, RefLayerMobs, RefLayerHere,
    RefPadKeys, RefPadCrossKeys, RefPadWorldKeys,  // .241 (the reference's pad): the bottom line - {1} A .. {6} RB
    // .242 (the reference's cards): the own timers, what the player has, the craft's have and missing, «2 з 5»
    RefTimersOwn, RefHaveBag, RefHaveCart, RefHaveStorage, RefCraftHave, RefCraftAll, RefCraftMissing, RefOfN,
    RefInReference,  // .242: the item card's link to its card in «Довідник»
    // .244 («Довідник» › «Навички»): the section, the jobs' groups, a skill's facts and parts, the search's group
    RefSecSkills, RefSecSkillsHint, RefJobsNovice, RefJobsFirst, RefJobsSecond, RefJobsTrans, RefJobsOther, RefSkillsN,
    RefSkillsEarlier, RefSkillKindWeapon, RefSkillKindMagic, RefSkillKindMisc, RefSkillKindNone, RefSkillWeaponElement,
    RefSkillOnEnemy, RefSkillOnGround, RefSkillOnSelf, RefSkillOnFriend, RefSkillTrap, RefSkillSpByLevel,
    RefSkillAllLevels, RefSkillLevelN, RefSkillNeeds, RefSkillJobs, RefFoundSkills, RefKindSkill,
    RefTypedUk, RefTypedRu, RefSearchAsTyped,  // .245: the search typed in a Cyrillic layout
    // .253 (the owner's review of the reference: lists and cards): the entries' figures' labels, an item's sources,
    // the craft's groups, the cards' facts, a monster's ways
    RefCellMaps, RefCellWeight, RefCellShop, RefCellChance, RefCellNeed, RefCellHave, RefCellHere, RefCellGoods,
    RefCellPlayers, RefCellKinds, RefCellRespawn, RefCellWeaponLv, RefCellBookLv, RefDroppedFrom, RefFromCraft,
    RefForQuest, RefForPet, RefCraftCooking, RefCraftPotions, RefCraftWeapons, RefCraftMetals, RefCraftConverters,
    RefCraftOther, RefFactWeight, RefFactPrice, RefFactSells, RefFactSlots, RefFactClass, RefFactAttack,
    RefFactDefense, RefFactWeaponLevel, RefFactRequiredLevel, RefFactJobs, RefFactLocation, RefFactElement,
    RefFactCompoundOn, RefFactHave, RefFactRange, RefFactStep, RefFactAttackEvery, RefMs, RefSeconds,
    RefModeAggressive, RefModePassive, RefModeLooter, RefModeAssist, RefModeCastSensor, RefModeDetector,
    RefModeStill, RefModePlant,
    // 3.0.19-beta.8 (R-T8FGMM, core/present_watch): the chat's line when slow presents turned the drawing over
    PresentSlowD3d11, PresentSlowCard,
    // 3.0.19-beta.9: [renderer] cross_present, and the chat's line when the present watch turned it on
    RenderCrossPresent, RenderCrossPresentHint, PresentSlowCross,
    RenderGpuPriority, RenderGpuPriorityHint,  // 3.0.27-beta.9 (#290)
    // 3.0.19-beta.10: [view3d] in «Гра» - the 3D view's own section
    View3dHeading, View3dFovFirst, View3dFovFirstHint, View3dFovBehind, View3dFovBehindHint, View3dMouse,
    View3dMouseHint, View3dKeysNote, View3dDistance, View3dDistanceHint, View3dVault, View3dVaultHint,
    View3dCeiling, View3dCeilingHint,  // 3.0.20-beta.52
    View3dOneRoom, View3dOneRoomHint,  // 3.0.20-beta.57
    View3dVaultRock, View3dVaultRockHint,  // 3.0.20-beta.54
    View3dCloseGaps, View3dCloseGapsHint,  // 3.0.20-beta.56
    View3dCameraWalls, View3dCameraWallsHint, View3dNearFade, View3dNearFadeHint,  // 3.0.20-beta.70
    View3dRoomWalls, View3dRoomWallsHint,  // 3.0.20-beta.71
    View3dRanges, View3dRangesHint,  // 3.0.20-beta.72
    View3dPanorama, View3dPanoramaHint,  // 3.0.22-beta.11
    View3dFarLandmarks, View3dFarLandmarksHint, FarLandmarksOff, FarLandmarks2, FarLandmarks3,  // 3.0.24-beta.58
    FarLandmarks4,
    View3dNearMaps, View3dNearMapsHint,  // 3.0.24-beta.62
    View3dAirships, View3dAirshipsHint,  // 3.0.24-beta.74
    View3dSeaShips, View3dSeaShipsHint, View3dLakeBoats, View3dLakeBoatsHint,  // 3.0.24-beta.131
    View3dWorldBend, View3dWorldBendHint, View3dHaze, View3dHazeHint,  // 3.0.24-beta.78
    View3dEaseSeams, View3dEaseSeamsHint,                              // 3.0.24-beta.79
    View3dSeamsByPortals, View3dSeamsByPortalsHint,                    // 3.0.27-beta.8
    View3dRealTowns, View3dRealTownsHint,                              // 3.0.24-beta.159
    View3dFarMaps, View3dFarMapsHint, View3dWorldSea, View3dWorldSeaHint,  // 3.0.24-beta.80
    View3dFarTextures, View3dFarTexturesHint,  // 3.0.24-beta.155
    View3dOneSea, View3dOneSeaHint,  // 3.0.24-beta.129
    View3dHidePart, View3dHidePartHint, HidePartNone, HidePartRing, HidePartOutskirts, HidePartTheirWater,
    HidePartOurWater, HidePartFrame, HidePartFarModels,  // 3.0.24-beta.96
    View3dGrass, View3dGrassHint, View3dThreat, View3dThreatHint,
    View3dAimPull, View3dAimPullHint, View3dCrosshair, View3dCrosshairHint, View3dCrosshairCorners,
    View3dFan, View3dFanHint,
    View3dCrosshairRing, View3dFace, View3dFaceHint, View3dShoulder,
    View3dShoulderHint, View3dOwnModels, View3dOwnModelsHint, View3dWeather, View3dWeatherHint,
    View3dStars, View3dStarsHint, View3dMoon, View3dMoonHint, View3dDawn, View3dDawnHint,  // 3.0.20-beta.49
    View3dShadows, View3dShadowsHint,  // 3.0.20-beta.50: a trial of real shadows
    View3dDenseCrowns, View3dDenseCrownsHint,  // 3.0.20-beta.51: fuller crowns
    View3dCrownVolume, View3dCrownVolumeHint,  // 3.0.20-beta.73: a body for the crowns
    View3dFastGround, View3dFastGroundHint, View3dFreeSpeed, View3dFreeSpeedHint, View3dFreeSmooth,
    View3dFreeSmoothHint, View3dMouseSmooth, View3dMouseSmoothHint, FlightPointNote, FlightClearedNote,
    FlightTwoPointsNote, FlightMostNote,
    QualityBatchGround, QualityBatchGroundHint,
    // 3.0.20-beta.17 (the owner: «сделай этот процес чтобы был гораздо приятнее»): the game's card for several answers;
    // «Нове звернення» sent on a thread of its own with its progress
    CardTitleMany, SendingTitle, SendingLogs, SendingShots, SendingUpload, SendingHint, SendingFull, SendingFullDone,
    SendingFullFailed,
    // 3.0.20-beta.19 (the owner: «такое впечатление что оно не один скрин отправляет а несколько»): one screenshot said
    // as one, its size in MB
    SendingShot, SendingFullMany, SendingFullDoneMany,
    // 3.0.20-beta.22: the console's «Записати моделі навколо»
    ConsoleDumpModels,
    // 3.0.21-beta.1 (the concept «Настройки uaRO Graphics», the owner: «Вариант 4. Каждому месту своё дело»): the
    // catalogue's areas and the groups with no name before (core/settings/catalogue)
    CatControls, CatSound, CatSpeed, CatGame, CatView3dCamera, CatView3dRooms, CatView3dSky, CatOwnWorld,
    CatClientFiles, CatAiWork,
    // 3.0.21-beta.2 (step 2): the console's laboratory - «Проби» and what a row says about itself
    ConsoleTabTrials, LabTrialsOf, LabNoTrials, LabSince, LabNeeds, LabAfterRestart, LabNextMap,
    // 3.0.21-beta.4: a row says why it does nothing now (core/settings/catalogue whyNot)
    WhyDirect3D12, WhyView3d, WhyNeeds, WhyNextMap,
    WhyHolidayDays, WhyHolidayNever,  // 3.0.25-beta.13
    WhyHolidaySnowmen, WhyHolidayMusic,  // 3.0.25-beta.21
    WhyHolidayTownTrees, WhyFirstStarWhen, WhyHolidaySleigh, WhyHolidayHats,  // 3.0.25-beta.46
    WhyHolidayTree, WhyFireworksWhen,
    WhySakuraWhere,                                                      // 3.0.25-beta.14
    WhyDriftsWhen,                                                       // 3.0.25-beta.35
    WhySeamlessWhen,                                                     // 3.0.25-beta.21
    // 3.0.25-beta.22 (RO Classic+ 4 and 3): the kills for all time, «Колекція»
    InterfaceKillCounts, InterfaceKillCountsHint, InterfaceCollection, InterfaceCollectionHint, InterfaceKeyCollection,
    CharOwnCollection, CollectionCards, CollectionPets, CollectionKills, CollectionNone, CollectionLines, TargetKills,
    WhyKillCounts, WhyCollection,
    // 3.0.25-beta.23 (RO Classic+ 7): the chances as the server counts them
    InterfaceRefineChance, InterfaceRefineChanceHint, InterfaceTamingChance, InterfaceTamingChanceHint,
    InterfacePharmacyChance, InterfacePharmacyChanceHint, ChanceRefineTo, ChanceRefineBreaks, ChanceRefineTop,
    ChanceRefineShort, TargetTaming, PickChance, WhyRefineChance, WhyTamingChance, WhyPharmacyChance,
    // 3.0.25-beta.24 (RO Classic+ 5 and 6): Smart Cast, the party panel's buffs
    InterfaceSmartCast, InterfaceSmartCastHint, InterfacePartyBuffs, InterfacePartyBuffsHint, InterfacePartyBuffsAll,
    InterfacePartyBuffsMine, InterfacePartyBuffsOff, WhySmartCast, WhyPartyBuffs, KeyHintSmartPoint,
    KeyHintSmartByHand,
    KeyHintSleighNow,  // 3.0.25-beta.48: Ctrl+Shift+S
    // 3.0.25-beta.25 (RO Classic+ 8): the damage digits' look
    QualityNumberStyle, QualityNumberStyleHint, QualityNumberStyleGame, QualityNumberStyleBold,
    QualityNumberStyleGold, WhyNumberStyle,
    // 3.0.21-beta.5 (R-KQRYFF): the login card - the login typed plays in another game window
    LoginHintBusy,
    // 3.0.21-beta.6 (variant 4, step 4): the settings app holds what is set before the game starts
    ViewScreenRender, SearchInGame, HelpInGame,
    // 3.0.21-beta.7: the console is the laboratory alone - its third tab, its row that leads to «Налаштування»
    ConsoleTabCosts, ConsoleToSettings,
    // 3.0.21-beta.10: «Налаштування» - a group's way back to the shipped values, the entry of what is off them, the
    // note of an entry that does nothing now; why a change does not show (the other renderer, the map)
    SettingsDefaults, SettingsChanged, SettingsChangedNone, SettingsNote3d, WhyDirect3D11, WhyNotHere,
    WhyRemaster,  // 3.0.24-beta.41: a row of the remaster mode alone (the torches' shadows, the world in the water)
    SettingsMoreHead,  // 3.0.21-beta.11: the small heading over a group's details (no line that opens them)
    // 3.0.21-beta.12: the 3D view's two icons on the character block - their switch, its hint, their tips
    InterfaceView3dButtons, InterfaceView3dButtonsHint, CharOwnBehind, CharOwnEyes,
    // 3.0.21-beta.13: the key hints (core/key_hints) - the keys' names, what they do, their switch
    KeyWheel, KeySpace, KeyClick, KeyClickAlone, KeyHintCursor, KeyHintDistance, KeyHintRound, KeyHintTarget,
    KeyHintByHand,
    KeyHintToEyes, KeyHintToUsual, KeyHintHoldAlt, KeyHintPoint, KeyHintPointMore, KeyHintFlight,
    KeyHintFlightStop, KeyHintPointsClear, KeyHintTimeStop, KeyHintClockBack, KeyHintFly, KeyHintUp, KeyHintDown,
    KeyHintFaster, KeyHintBack,
    KeyHintSkillEnemy, KeyHintSkillFriend, KeyHintPick, KeyHintPickRun, KeyHintPickAll, InterfaceKeyHints,
    InterfaceKeyHintsHint,
    // 3.0.22-beta.3 (ideas 1, 2): a drop's cause under the game's «Disconnected from Server.»; the re-login's countdown
    DropOtherLogin, DropGm, DropAutotrade,
    DropStillOnline, DropServerNotice, DropServerClosed, DropNetwork, ReconnectIn,
    DropNightlyRestart,  // 3.0.27-beta.7
    ConnectionAutoRelogin, ConnectionAutoReloginHint,
    ConnPatientLink, ConnPatientLinkHint,  // 3.0.27-beta.9 (#289)
    TkMissionWhere, TkMissionMore, TkMissionNowhere,  // 3.0.22-beta.4 (idea 3): the Taekwon mission's monster
    // 3.0.22-beta.5 (idea 4): the set «Для ноутбука» - the first start's card, «Гра»'s plate
    KindLaptop, LauncherFirstFitsLaptop, LookBattery, LaptopOffer, LaptopTry, LaptopBetter, LaptopOk, LaptopNoBetter,
    LaptopUndo, PlateClose,
    // 3.0.22-beta.6 (idea 10): [display] dpi_aware back - the window in the screen's real pixels where it is needed
    QualityDpiAware, QualityDpiAwareHint, DpiAwareAuto, DpiAwareOn, DpiAwareOff,
    KeyRightClick, KeyHintMove,  // 3.0.22-beta.7: Alt+right click moves a thing whole (the storage's key hint)
    // 3.0.22-beta.26 (docs/superpowers/plans/2026-11-19-guild-window.md): the guild window as «Навички»
    GuildWSub, GuildWInfoSub, GuildWExpLine, GuildWCastles, GuildWYourTax, GuildWYourTaxValue, GuildWAllies,
    GuildWEnemies, GuildWGifts, GuildWNearMaster, GuildWWarOnly, GuildWOnline, GuildWOffline, GuildWAllMembers,
    GuildWSearch, GuildWCount, GuildWColName, GuildWColJob, GuildWColLevel, GuildWColPosition, GuildWColGiven,
    GuildWInGame, GuildWAway, GuildWGiven, GuildWGivenValue, GuildWWhisper, GuildWParty, GuildWFriend,
    GuildWExpel, GuildWMembersHints, GuildWColRights, GuildWColTax,
    GuildWColPeople, GuildWNoRights, GuildWFolded, GuildWPeopleOn, GuildWGroupCastle,
    GuildWGroupGrowth, GuildWGroupAuras, GuildWGroupWar, GuildWGroupAurasMore, GuildWGroupWarMore, GuildWPassive,
    GuildWAura, GuildWActive, GuildWSp, GuildWLine0, GuildWLine1, GuildWLine2, GuildWLine3, GuildWLine4, GuildWLine5,
    GuildWLine6, GuildWLine7, GuildWLine8, GuildWLine9, GuildWLine10, GuildWLine11, GuildWLine12, GuildWLine13,
    GuildWAbout0, GuildWAbout1, GuildWAbout2, GuildWAbout3, GuildWAbout4, GuildWAbout5, GuildWAbout6, GuildWAbout7,
    GuildWAbout8, GuildWAbout9, GuildWAbout10, GuildWAbout11, GuildWAbout12, GuildWAbout13, GuildWLevels, GuildWYou,
    GuildWYouNear, GuildWWhere, GuildWCool, GuildWNeeds, GuildWWhereAura, GuildWWhereWar, GuildWCoolShared,
    GuildWReady, GuildWWait, GuildWUse, GuildWRaiseTo, GuildWPlaces, GuildWNeed, GuildWMemberFoot, GuildWSkillHints,
    GuildWWhoRaises, GuildWWhoRaisesText, GuildWCoolRow, GuildWLevelOf, GuildWAccount, GuildWReason, GuildWPreview,
    GuildWPreviewNote, GuildWNoticeEmpty, GuildWPadTabs, GuildWPadPick, GuildWPadRaise, GuildWPadAssign,
    GuildWPadActions,
    // 3.0.22-beta.27: no guild - Alt+G tells how to join and to make one
    GuildWNoGuild, GuildWNoGuildSub, GuildWJoin, GuildWJoinText, GuildWMake, GuildWMakeText,
    // 3.0.27-beta.4: the member card on our own packets - one's own leaving, the foot's asking line
    GuildWLeave, GuildWExpelAsk, GuildWLeaveAsk, GuildWReasonHint, GuildWExpelDo, GuildWLeaveDo,
    GuildWPosName, GuildWTaxHint, GuildWMasterRights, GuildWBreakAllyAsk, GuildWBreakEnemyAsk, GuildWBreakAllyDo,
    GuildWBreakEnemyDo, GuildWRelationHint, AskAllianceTitle, AskAlliance, AskAllianceAny,
    GuildWEmblem, GuildWEmblemAsk, GuildWEmblemDo, GuildWEmblemNone, GuildWEmblemDir, GuildWEmblemSize,
    GuildWEmblemNotBmp, GuildWEmblemBig, GuildWEmblemMore,
    // 3.0.22-beta.32: [mcp] - the MCP server for an AI helper
    McpEnabled, McpEnabledHint, McpPort, McpPortHint,
    // 3.0.24-beta.2: Alt+O's simple mode - its sections, the capability cards' words, the mode switch
    SimpleModeSimple, SimpleModeFull, SimpleMore, SimpleFoot, SimpleFull, SimpleFullHint, SimpleWorld,
    SimpleLightFire, SimpleFight, SimpleSmooth, SimpleSound, SimpleTime, SimpleWeather, SimpleWater, SimplePlants,
    SimpleGround, SimpleCreatures, SimpleCaves, SimpleAir, SimpleLights, SimpleFire, SimpleCharacters, SimpleSkills,
    SimpleWhoHits, SimpleBossBars, SimpleDropNames, SimplePanorama, SimpleRoomWalls, SimpleWeather3d, SimpleGrass3d,
    SimpleStars, SimpleNewUi, SimpleReference, SimpleKeepFps, SimpleSavePower, SimpleSurround, SimpleNotify,
    SimpleArrows, SimpleWalkMode, SimpleSpace, SimplePad,
    // 3.0.24-beta.3: «Перевіряємо зараз» in Alt+O
    ChecksNow, ChecksOk, ChecksBad, ChecksSince,
    // 3.0.24-beta.4: items via packets («Склад»)
    ItemsNotConnected, ItemsStorageRefused, ItemsNoAnswer,
    SettingsResetAll, SettingsResetAllSure,  // 3.0.24-beta.5: Alt+O's «Усе за замовчуванням»
    ItemsCartRefused,  // 3.0.24-beta.8: «Візок» via packets
    ItemsNoZeny, ItemsTooHeavy, ItemsShopRefused,  // .24-beta.9
    View3dCaveRift, View3dCaveRiftHint, View3dCaveCrystals, View3dCaveCrystalsHint, View3dCaveGrotto,  // .24-b.11
    View3dCaveGrottoHint,
    ItemsVendNoZeny, ItemsVendTooHeavy, ItemsVendRefused,  // b.18
    // 3.0.24-beta.31 (core/play_limit): the server's daily play-time limit in the player's words
    PlayLimitReached, PlayLimitKicked, PlayLimitLeft, PlayLimitReset, PlayLimitBuy, PlayLimitAutopay, PlayLimitBlocked,
    SocialInviteButton, ChatSysNotOnline,  // 3.0.24-beta.32: «Група»'s invite by name
    ChatScreenshot,                         // 3.0.26-beta.4: a screenshot's line, its file's name alone
    // 3.0.26-beta.5 (the chat's way B, stage 4): «Поруч», the whisper's name field, its empty list; the look
    ChatNear, ChatWhisperName, ChatNoWhispers, InterfaceChatLook, InterfaceChatLookHint, ChatLookClassic,
    ChatLookModern,
    // 3.0.26-beta.6 (stage 5a): the own tabs, a tab's menu, «N нових ↓» by the count's form; the mention, the times
    ChatOwnTabSystem, ChatOwnTabLoot, ChatOwnTabAnnounce, ChatCloseTab, ChatNewOne, ChatNewFew, ChatNewMany,
    InterfaceChatMention, InterfaceChatMentionHint, ChatMentionOff, ChatMentionMark, ChatMentionChime,
    InterfaceChatTimes, InterfaceChatTimesHint, InterfaceChatPersonTabs, InterfaceChatPersonTabsHint,
    InterfaceChatEventsOneRow, InterfaceChatEventsOneRowHint,  // 3.0.26-beta.8: the events in «Усі» one row each
    ChatNoPartyLine, ChatNoGuildLine,  // 3.0.26-beta.9: Ctrl+Enter's and Alt+Enter's - the channel as it was
    KeyDrag, KeyDragTabs, KeyHintChooseWords, KeyHintMoveChat,  // 3.0.26-beta.10: the chat's rows' hint line
    // 3.0.26-beta.7 (stage 5b): the name menu's party, friend and the chosen words; the blocked list; two key hints
    ChatMenuInvite, ChatMenuFriend, ChatMenuCopyChosen, ChatBlocked, ChatUnblock, ChatNoBlocked, ChatWaiting,
    KeyHintCopyChosen, KeyHintToChat,
    // 3.0.26-beta.14: the chat's microphone - its two settings, the bar's words over the line, why it stopped;
    // 3.0.26-beta.16 (Whisper): the speech model's row in the settings, Windows' recogniser's words gone
    InterfaceChatVoice, InterfaceChatVoiceHint, InterfaceChatVoiceLanguage, InterfaceChatVoiceLanguageHint,
    ChatVoiceLanguageAuto, ChatVoiceLanguageUkrainian, ChatVoiceLanguageRussian, ChatVoiceLanguageEnglish,
    ChatVoiceStarting, ChatVoiceListening, ChatVoiceListeningAuto, ChatVoiceSendIn, ChatVoiceKept, ChatVoiceNoModel,
    ChatVoiceModel, ChatVoiceOldCpu, ChatVoiceMicrophone, ChatVoiceSilent, ChatVoiceNoHelper, ChatVoiceQuiet,
    ChatVoiceOther, ChatVoiceOn, ChatVoiceOff, VoiceModelMissing, VoiceModelGet, VoiceModelGetting, VoiceModelCancel,
    VoiceModelReady, VoiceModelFailed, VoiceModelAgain, VoiceModelOldCpu, VoiceModelBroken, VoiceModelAnew,
    SocialPartyNameField, SocialCreateButton,  // 3.0.24-beta.51 (the audit 28.11, C6): no party - its name, the button
    // 3.0.24-beta.55 (the audit 28.11, I5): the item descriptions' table labels and the elements in the player's words
    CardLabelWeight, CardLabelJobs, CardLabelClass, CardLabelLevel, CardLabelKind, CardLabelDefense,
    CardLabelWeaponLevel, CardLabelWeaponKind, CardLabelPlace, CardLabelHeadPlace, CardLabelAttack, CardLabelSlots,
    CardLabelCompound,
    CardLabelProperty, CardLabelType, ElementWater, ElementEarth, ElementFire, ElementWind, ElementPoison, ElementHoly,
    ElementShadow, ElementGhost, ElementUndead, ElementNeutral,
    SearchCueGame,  // 3.0.24-beta.55 (the audit 28.11, C7): the game's settings' search - no Ctrl+F (the reference's)
    // 3.0.24-beta.55 (item 12): the walk mode's keys - the group, its actions, the hint, the keys' names
    KeysHeading, KeysToggle, KeysAttack, KeysPickup, KeysTalk, KeysSit, KeysTarget, KeysCameraLeft, KeysCameraRight,
    KeysHint, KeyGrave, KeyTab, KeyQ, KeyE, KeyR, KeyF, KeyC, KeyG, KeyT, KeyZ, KeyX, KeyV, KeyB,  // Space: KeySpace
    KeysWalkLine,  // 3.0.24-beta.55: «Клавіші»'s walk mode line by the player's keys ({1}-{8}: core keybinds::Bind)
    FxFixGlowSquare, FxFixGlowSquareHint,  // 3.0.24-beta.146 (R-QVKRKE): [effects] fix_glow_square
    FxSeasonHalo, FxSeasonHaloHint,  // 3.0.26-beta.19: [effects] season_halo
    FxFixAssumptioGlow, FxFixAssumptioGlowHint,  // 3.0.26-beta.24: [effects] fix_assumptio_glow
    GuildWPositionNumber,  // 3.0.27-beta.2: «Посада {1}» - a guild's position with no name
    // 3.0.27-beta.10 (#291): Tab's and the auto-target's rules, the heal keys on the most hurt, why they are off
    InterfaceTargetSkipTaken, InterfaceTargetSkipTakenHint, InterfaceTargetSkipPlants, InterfaceTargetSkipPlantsHint,
    InterfaceTargetBossesFirst, InterfaceTargetBossesFirstHint, InterfaceHealLowest, InterfaceHealLowestHint,
    WhyTargetRules, WhyHealLowest,
    // 3.0.27-beta.10 (#292): the party's marks - the switch, why off, a mark line's words (core/party_marks: a change
    // here leaves the old clients' lines unread), the party card's menu items
    InterfacePartyMarks, InterfacePartyMarksHint, WhyPartyMarks, PartyMarkHere, PartyMarkTarget, SocialHideMarks,
    SocialShowMarks,
    // 3.0.27-beta.11 (RO Classic+ idea 9): every actor's name on the screen - the group, the four switches, why off
    InterfaceSecNames, InterfaceNamesMonsters, InterfaceNamesMonstersHint, InterfaceNamesNpcs, InterfaceNamesNpcsHint,
    InterfaceNamesPlayers, InterfaceNamesPlayersHint, InterfaceNamesPets, InterfaceNamesPetsHint, WhyNames,
    // 3.0.27-beta.11 (RO Classic+ idea 14): the clock under the minimap - the switch, why off, the server's label
    InterfaceCornerClock, InterfaceCornerClockHint, WhyCornerClock, ClockServer,
    // 3.0.27-beta.11 (RO Classic+ idea 20): where the server sees the character
    InterfaceServerPosition, InterfaceServerPositionHint, WhyServerPosition,
    // 3.0.27-beta.11 (RO Classic+ idea 19): the smooth camera
    CameraSmooth, CameraSmoothHint, WhyCameraSmooth,
    // 3.0.27-beta.11 (RO Classic+ idea 10): more target rules, the walk mode's friends key
    InterfaceTargetSkipPassive, InterfaceTargetSkipPassiveHint, InterfaceTargetAfterKill, InterfaceTargetAfterKillHint,
    KeysFriend,
    // 3.0.27-beta.12 (RO Classic+ idea 8): the bars over the heads
    InterfaceSecHeadBars, InterfaceHeadBarSelf, InterfaceHeadBarSelfHint, InterfaceHeadBarsParty,
    InterfaceHeadBarsPartyHint, InterfaceHeadBarNumbers, InterfaceHeadBarNumbersHint, InterfaceHeadBarTicks,
    InterfaceHeadBarTicksHint, InterfaceHeadBarHideFull, InterfaceHeadBarHideFullHint, WhyHeadBars,
    // 3.0.27-beta.12 (RO Classic+ idea 17): whom the target hits, the boss's frame
    InterfaceTargetOfTarget, InterfaceTargetOfTargetHint, InterfaceBossFrame, InterfaceBossFrameHint, WhyTargetFrame,
    TargetWhom, TargetWhomYou, TargetCells,
    // 3.0.27-beta.12 (RO Classic+ idea 15): the damage numbers' own ways
    InterfaceSecDamageNumbers, InterfaceShortNumbers, InterfaceShortNumbersHint, InterfaceMissHidden,
    InterfaceMissHiddenHint, InterfaceNumberOpacity, InterfaceNumberOpacityHint, InterfaceNumberMotion,
    InterfaceNumberMotionHint, InterfaceNumberMotionGame, InterfaceNumberMotionUp, InterfaceNumberMotionSide,
    InterfaceNumberMotionScatter, WhyDamageNumbers,
    // 3.0.27-beta.13 (RO Classic+ idea 16): the party members' own frames
    InterfacePartyFrames, InterfacePartyFramesHint, WhyPartyFrames, KeyHintPartyFrame, PartyFrameBack,
    // 3.0.27-beta.13 (RO Classic+ idea 18): the gear's bonuses against the worn one's in the tip
    InterfaceGearBonuses, InterfaceGearBonusesHint, WhyGearBonuses, ItemsBonusBetter, ItemsBonusWorse,
    ItemsBonusPerfectDodge, ItemsBonusCritDamage, ItemsBonusRanged, ItemsBonusCast, ItemsBonusHeal, ItemsBonusHpRegen,
    ItemsBonusSpRegen,
    // 3.0.27-beta.14 (RO Classic+ idea 13): the theme's own colours, its file
    InterfaceOwnColours, InterfaceOwnColoursHint, WhyOwnColours, InterfaceColourRole, InterfaceColourRoleHint,
    ColourRoleGround, ColourRoleCells, ColourRoleInsets, ColourRoleHighlight, ColourRoleEdges, ColourRoleText,
    ColourRoleMuted, ColourRoleHp, ColourRoleSp, ColourRoleDanger, ColourRoleGood, ColourRoleInfo, ColourAsTheme,
    InterfaceThemeFile, InterfaceThemeFileHint, ThemeFileSave, ThemeFileSaved, ThemeFileTaken, ThemeFileBad,
    ThemeFileFolder, ThemeFileFailed,
    // 3.0.27-beta.14 (RO Classic+ idea 11): the layouts - the grid, the parts not shown, the file, the controller's
    InterfaceLayoutGrid, InterfaceLayoutGridHint, InterfaceLayoutGridStep, InterfaceLayoutGridStepHint,
    InterfaceLayoutPlaceholders, InterfaceLayoutPlaceholdersHint, InterfaceLayoutFile, InterfaceLayoutFileHint,
    LayoutFileFolder, InterfacePadLayout, InterfacePadLayoutHint, InterfacePadBigger, InterfacePadBiggerHint,
    WhyLayouts, WhyPadLayout, HudEditTitlePad,
    // 3.0.27-beta.15 (RO Classic+ idea 12): up to 4 skill bars, 40 cells; the gear sets' chips
    InterfaceHotbarNext, InterfaceHotbarNextHint, InterfaceHotbarThird, InterfaceHotbarThirdHint, InterfaceHotbarCells,
    InterfaceHotbarCellsHint, InterfaceHotbarNextShape, InterfaceHotbarThirdShape, InterfaceHotbarCellsShape,
    InterfaceHotbarShapeHint, HotbarShapeRow, HotbarShapeColumn, HotbarShapeBlock, InterfaceHotbarSets,
    InterfaceHotbarSetsHint, WhyMoreBars, WhyHotbarSets, HudPartHotbar2, HudPartHotbar3, HudPartHotbarCells,
    HotbarSetEmptyTip, HotbarSetPutOnTip, HotbarSetWornTip,
    // 3.0.27-beta.16 (RO Classic+ ideas 21 and 22)
    View3dNearMapsNormal, View3dNearMapsNormalHint, WhyNearMapsNormal, InterfaceEdgeWalk, InterfaceEdgeWalkHint,
    WhyEdgeWalk, EdgeWalkTo, EdgeWalkNoExit, EdgeWalkStopped,
    EdgeWalkToExit,  // 3.0.27-beta.17: the land short of the edge (the edges touching) - over the exit alone
    View3dNextMapAhead, View3dNextMapAheadHint, WhyNextMapAhead,  // 3.0.27-beta.69
    WhyNextStart,  // 3.0.27-beta.73
    StatsHowAspdRated,  // 3.0.27-beta.84
    InterfaceLevelMarks, InterfaceLevelMarksHint,  // 3.0.27-beta.86
    // 3.0.27-beta.89: «Что дальше», the newcomer's card (core/next_step)
    InterfaceNextStep, InterfaceNextStepHint, HudPartNextStep, NextHead, NextOf, NextHide, NextWay,
    NextAskHead, NextAskTitle, NextAskBody, NextAskNew, NextAskOld, NextBack,
    NextEnterTitle, NextEnterBody, NextTrainTitle, NextTrainBody, NextLessonBody, NextPracticeBody, NextFieldBody,
    NextFightTitle, NextFightBody, NextFightWay, NextWearTitle, NextWearBody, NextWearOpen,
    NextPointsTitle, NextPointsBody, NextPointsOpen, NextBasicTitle, NextBasicBody, NextBasicOpen,
    NextJobTitle, NextJobHere, NextJobAway, NextJobWay, NextChooseTitle, NextChooseBody, NextChooseOpen,
    NextChooseAsk, NextChooseLead, NextChooseNote, NextLater,
    NextGuildBody, NextOutKeyman, NextOutFinal, NextOutReception, NextLevelTitle, NextLevelBody, NextLevelAny,
    NextThanks, WhyNextStep,
    NextJobSwordman, NextLineSwordman, NextTownSwordman, NextBecomeSwordman, NextTalkSwordman,
    NextJobMage, NextLineMage, NextTownMage, NextBecomeMage, NextTalkMage,
    NextJobArcher, NextLineArcher, NextTownArcher, NextBecomeArcher, NextTalkArcher,
    NextJobMerchant, NextLineMerchant, NextTownMerchant, NextBecomeMerchant, NextTalkMerchant,
    NextJobThief, NextLineThief, NextTownThief, NextBecomeThief, NextTalkThief,
    NextJobAcolyte, NextLineAcolyte, NextTownAcolyte, NextBecomeAcolyte, NextTalkAcolyte,
    // 3.0.27-beta.92: «Квесты»
    InterfaceQuests, InterfaceQuestsHint, InterfaceKeyQuests, CharOwnQuests, WhyQuests, QuestsNow, QuestsNew,
    QuestsDone, QuestsStep, QuestsBegin, QuestsAgain, QuestsAfter, QuestsStuck, QuestsDoneText, QuestsWay,
    QuestsWayOff, QuestsMore, QuestsNoneNow, QuestsNoneNew, QuestsNoneDone, QuestsSignIn, QuestsNotYours,
    QuestsAsking, QuestsFailed, QuestsLag,
    QuestsFind, QuestsFindNone,  // 3.0.27-beta.93
    View3dNearMapsLight, View3dNearMapsLightHint, WhyNearMapsLight, DlssWait, DlssWaitHint,  // 3.0.27-beta.95
    View3dEdgeLand, View3dEdgeLandHint,  // 3.0.27-beta.96
    FramesKeepWorld, FramesKeepWorldHint, WhyWorldScale, WhyKeepWorld, KeepFpsWorldNote,  // 3.0.28-beta.1
    FramesByScreen, FramesByScreenHint, CameraEven, CameraEvenHint,  // 3.0.28-beta.3
    QualityFiner, QualityFinerHint, WhyFinerMost, WhyFinerLight,
    FramesReflexYield, FramesReflexYieldHint,  // 3.0.28-beta.18
    FramesFastCells, FramesFastCellsHint,      // 3.0.28-beta.21
    FramesThirdList, FramesThirdListHint, InterfaceCursorNow, InterfaceCursorNowHint,  // 3.0.28-beta.23
    InterfaceItemWords, InterfaceItemWordsHint,  // 3.0.28-beta.31
    SearchUnder, SearchUnderOn,                  // 3.0.28-beta.36
    WhyNoAnswer, WhyAnswered, WhyBroke, WhyDamaged, WhyDisk, WhyDiskFull, WhyAdmin, WhyGame, WhyStudio, WhyFile,
    UninstallLeft, PackRewriting,
    DebugTextSizes, DebugTextSizesHint,  // 3.0.28-beta.37
    DebugRecordEffects, DebugRecordEffectsHint,  // 3.0.28-beta.39
    BuffEaten, BuffEatenHint,  // 3.0.29-beta.1
    FxAnime, FxAnimeHint, FxAnimeLines, FxAnimeLinesHint,  // 3.0.29-beta.4
    FxAnimeDrawn, FxAnimeDrawnHint,  // 3.0.29-beta.8
    FxAnimeWater, FxAnimeWaterHint, FxAnimeLeaves, FxAnimeLeavesHint,  // 3.0.29-beta.10
    FxAnimeHand, FxAnimeHandHint, FxAnimePaving, FxAnimePavingHint,  // 3.0.29-beta.13
    LookStyle, LookStyleUsual, LookStyleAnime, LookStyleHeavy,  // 3.0.29-beta.17
    FxOvercast, FxOvercastHint, FxThinDungeonFog, FxThinDungeonFogHint,  // 3.0.29-beta.18
    WindowShare, WindowShareUsual, WindowOwnSize, WindowOwnSizeFields, UiItem, UiItemWindows, UiOwn,  // .29-beta.29
    ScreenResultWindow, ScreenPictureDesk, ScreenSettledWindow, ScreenSettledFull, WindowWholeScreen,
    Count
};

const char* tr(Lang l, Text t);  // UTF-8
// 3.0.11-beta.58 (the autopilot): a set of the effects' ladder by its level - 0 «Без ефектів», 1 «Низькі», 2
// «Середні», 3 «Високі» (out of it: the nearest)
Text effectsSetText(int level);
// "{1}", "{2}", ... replaced by the arguments.
std::string fmt(const std::string& pattern, const std::vector<std::string>& args);

}  // namespace uagfx::settings
