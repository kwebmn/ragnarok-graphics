#pragma once
#include <windows.h>

// 3.0.29-beta.50: the performance counter, once - its ticks and what they are in milliseconds
namespace uagfx::qpc {

inline LONGLONG ticks() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}
inline double perMs() {  // the ticks of a millisecond
    static const double each = [] {
        LARGE_INTEGER f;
        return QueryPerformanceFrequency(&f) && f.QuadPart > 0 ? double(f.QuadPart) / 1000.0 : 1.0;
    }();
    return each;
}
inline double msOf(LONGLONG t) { return double(t) / perMs(); }
inline double msSince(LONGLONG from) { return msOf(ticks() - from); }
inline double nowMs() { return msOf(ticks()); }
inline double nowSeconds() { return nowMs() / 1000.0; }

}  // namespace uagfx::qpc
