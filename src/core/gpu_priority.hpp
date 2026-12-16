#pragma once

namespace uagfx::gpuprio {

// 3.0.27-beta.9 (#290, RO Classic+'s gpuprio.c; the owner 16.12 «можно», «приступай»): [renderer] gpu_priority - the
// 64-bit renderer draws in a process of its own without a window, so Windows' boost of the program in front goes to
// uaRO.exe and not to it: OBS, a stream or a recording loading the card make our frames wait their turn (theirs
// stretched to 15-25 ms every few seconds). While the game's window is in front the renderer's process asks the card's
// scheduler for HIGH (D3DKMTSetProcessSchedulingPriorityClass; ABOVE_NORMAL where Windows refuses HIGH), NORMAL
// behind other windows. No Windows here (host/gpu_priority).

// D3DKMT_SCHEDULINGPRIORITYCLASS's values
enum class Class : int { Idle = 0, BelowNormal = 1, Normal = 2, AboveNormal = 3, High = 4, Realtime = 5 };

// The class wanted: off or behind other windows - Normal; in front - High, AboveNormal once Windows refused High
inline Class wanted(bool on, bool foreground, bool highRefused) {
    if (!on || !foreground) return Class::Normal;
    return highRefused ? Class::AboveNormal : Class::High;
}

inline const char* nameOf(Class c) {
    switch (c) {
        case Class::Idle: return "IDLE";
        case Class::BelowNormal: return "BELOW_NORMAL";
        case Class::Normal: return "NORMAL";
        case Class::AboveNormal: return "ABOVE_NORMAL";
        case Class::High: return "HIGH";
        case Class::Realtime: return "REALTIME";
    }
    return "?";
}

}  // namespace uagfx::gpuprio
