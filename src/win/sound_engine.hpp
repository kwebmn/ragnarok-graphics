#pragma once
#include <string>

namespace uagfx::win::audio {

// 1.1: the game's sounds at a place played by the driver's own engine (XAudio2 2.9, Windows 10 and later) instead of
// Miles: placed around the player for any speakers (stereo, 5.1, 7.1), quieter and muffled with the distance, with
// the place's reverberation ([sound] engine; core/sound_space.hpp, core/sound_place.hpp). Miles keeps the music and
// whatever this engine cannot play.

// A sound of the game's at (x, y, z) from the player: its file image (RIFF WAVE), its reach and full-volume distance,
// the game's volume factor. False: not taken (no engine, not this format) - the game plays it through Miles.
bool play(const void* image, float x, float y, float z, int reach, int inner, float factor);
// Each frame: the game in front or not, the map (its reverberation); the finished voices freed. The first one logs.
// 3.0.3-beta.9: others - this game's share while another game window is the main one (0: not heard)
void frame(bool foreground, const std::string& map, float others = 1.0f);
// 1.3: the sounds it plays now (the music's ducking counts them with Miles').
int playing();
// Its settings: on, the reverberation's strength (0-100), the background's volume (%), the crowd's limiter, (1.2)
// Windows' spatial sound when it is on (headphones).
void configure(bool on, int reverb, int background, bool limiter, bool headphones);
// 3.0.4-beta.1: the output device ([sound] output: Windows' endpoint id, "" its default) - at the start, and a new
// engine on it at the next frame when it changes
void setOutput(const std::string& id);
// 3.0.4-beta.7 (the user's idea 6): the maps' own sounds - birds, brooks, waves, the wind ([sound] ambience,
// ambience_volume %); the engine runs for them whatever [sound] engine says
void configureAmbience(bool on, int volume);
// 3.0.25-beta.6 (the seasons page's 25; core/winter_sound.hpp): the winter's sounds with them while the snow lies -
// the seasons on the map ([effects] seasons), its season (season: 0 the calendar's), the wind and the birds quiet
// (season_wind), the steps' crunch (season_crunch). The snow by the map as the renderer's (core/seasons.hpp)
void configureWinter(bool seasons, int season, bool wind, bool crunch);
// 3.0.25-beta.46 (core/sleigh): the renderer draws Santa's sleigh now and its bells are wanted (their switch with the
// sleigh's, the seasons, the holiday's days, the night, the 3D view outdoors on Direct3D 12) - heard with the world's
// sounds while it crosses the sky, by the same clock
// 3.0.25-beta.48: shiftMs - Ctrl+Shift+S's shift of its clock (core/sleigh summon), the renderer's too
void setSleigh(bool flying, int shiftMs);

}  // namespace uagfx::win::audio
