#pragma once
#include <cstdint>

namespace uagfx::daylight {

// 0.74, the day going round (effects.day_cycle): by the computer's clock the sun rises at 6:00 on the right of the
// screen and sets at 20:00 on its left (the night has the hours between) - the characters' shadows fall the other way,
// long in the morning and the evening, short at noon; the light pink in the morning, white at noon, golden in the
// evening.
struct Light {
    float shadow[2] = {0.83f, 0.56f};  // the way the shadows fall on the screen, a unit vector (x right, y down)
    float length = 1.0f;               // the shadows' length, times the usual
    float tint[3] = {1.0f, 1.0f, 1.0f};
};

// minute: of the day, 0-1439; below 0 the cycle is off - the usual sun (as from behind the camera's left), no tint.
Light at(int minute);
// 3.0.25-beta.5 (the owner 9.12 «делай все» - the seasons page, item 18): the winter's short day - the clock's minute
// as the day's own, the sun up at 6:00 and down at 20:00 of it: `shortDay` 0 the usual (the minute as it is), 1 the
// deepest winter's - up at 7:30, down at 17:00, the night the longer
int winterMinute(int minute, float shortDay);

// 2.6.11, [effects] clock: the time of day all that goes by the hour takes (the day's sun, the night, the creatures
// of the day, the dew, the morning fog) - the computer's clock, or a moment the player chose, kept fixed: dawn 6:30,
// morning 9:00, day 13:00, sunset 18:30, night 0:00 (in the order of the file's words). 2.6.19: the master of the
// time of day, by the Quality and the Mode (the user: «Часы главные»), and «От сервера» - the server's night
// (ServerClock's minute).
// 2.7.16: kClockDeepNight - 3:00, near black whatever the night's strength (applyClock, night_ps)
enum Clock {
    kClockAuto,
    kClockServer,
    kClockDawn,
    kClockMorning,
    kClockDay,
    kClockSunset,
    kClockNight,
    kClockDeepNight,
    kClocks
};
// localMinute: the computer's, 0-1439; serverMinute: ServerClock's (below 0: nothing heard - day)
int minuteOf(int clock, int localMinute, int serverMinute = -1);

// 2.6.19: the server's night as the time of day - its status SI_NIGHT on the player (core/server_night.hpp: the maps
// that have nights): day 13:00, night 0:00. When it comes the day goes down through the sunset, when it goes it comes
// up through the dawn, kMinutesPerSecond (about a minute either way); turned halfway, back the way it came. First
// heard: as it is, at once.
class ServerClock {
public:
    static constexpr double kMinutesPerSecond = 13.0;
    int minute(bool night, double now);  // now: seconds, any steady clock

private:
    double minute_ = 13 * 60.0;  // the evening runs from 13:00 to 24:00 (the night), the morning from 0:00 to 13:00
    double last_ = -1.0;
};

// 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 2 - the day going into the night in one take for the channel's
// videos): Ctrl+Shift+T in the game - the time runs from the minute shown at [effects] timelapse_speed minutes a
// second; again - it stops where it is; again - the clock's own once more. The sun, the moon, the night and the lights
// all go by it (the minute given to applyLapse). A choice of the «Годинник» anew turns it off.
class Lapse {
public:
    enum class State : uint8_t { Off, Running, Held };
    State state() const { return state_; }
    void press(int minuteShown, double now);  // Off -> Running (from minuteShown) -> Held -> Off
    // The minute now, 0-1439 (running it goes on, a stall of the game at most a second's worth; held it stays); off -1
    int minute(double now, double perSecond);
    void off() { state_ = State::Off; }

private:
    State state_ = State::Off;
    double minute_ = 0.0;
    double last_ = -1.0;
};

}  // namespace uagfx::daylight
