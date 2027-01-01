#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <vector>

// 3.0.29-beta.60 (the code audit's task 18): what the shaders' own text needs to run as C++ (written by
// tools/shader_functions.cpp) - HLSL's vectors with their swizzles, its functions, pictures to read. As much of the
// language as the functions of tests/shader_functions.txt use; a new one that needs more gets it here.
namespace hlsl {

using uint = uint32_t;

template <class T, int N>
struct Vec;
template <class T>
struct Vec<T, 2> {
    T x{}, y{};
};
template <class T>
struct Vec<T, 3> {
    T x{}, y{}, z{};
};
template <class T>
struct Vec<T, 4> {
    T x{}, y{}, z{}, w{};
};

template <class T, int N, int... I>
struct Part;

// A vector: made of any numbers and vectors, as many as it holds (or one number, each); a.xz is sw<0, 2>() read and
// part<0, 2>() written
template <class T, int N>
struct V : Vec<T, N> {
    V() = default;
    template <class A, class... B, class = std::enable_if_t<(sizeof...(B) > 0) || !std::is_arithmetic_v<A>>>
    V(const A& a, const B&... b) {
        int at = 0;
        put(at, a);
        (put(at, b), ...);
    }
    V(T all) {
        for (int i = 0; i < N; ++i) (*this)[i] = all;
    }
    T& operator[](int i) { return (&this->x)[i]; }
    const T& operator[](int i) const { return (&this->x)[i]; }
    template <int... I>
    V<T, int(sizeof...(I))> sw() const {
        return V<T, int(sizeof...(I))>((*this)[I]...);
    }
    template <int... I>
    Part<T, N, I...> part() {
        return Part<T, N, I...>{*this};
    }

private:
    template <class A>
    void put(int& at, const A& a) {
        if constexpr (std::is_arithmetic_v<A>) {
            if (at < N) (*this)[at++] = T(a);
        } else {
            for (int i = 0; i < a.size() && at < N; ++i) (*this)[at++] = T(a[i]);
        }
    }

public:
    static constexpr int size() { return N; }
};

using float2 = V<float, 2>;
using float3 = V<float, 3>;
using float4 = V<float, 4>;
using int2 = V<int, 2>;
using int3 = V<int, 3>;
using int4 = V<int, 4>;
using uint2 = V<uint, 2>;
using uint3 = V<uint, 3>;
using uint4 = V<uint, 4>;
using bool2 = V<bool, 2>;
using bool3 = V<bool, 3>;
using bool4 = V<bool, 4>;

template <class T>
constexpr bool number = std::is_arithmetic_v<T>;

// A function of numbers, number by number over vectors (a number beside a vector: the same for each)
template <class F, class A>
auto each(F f, const A& a) {
    if constexpr (number<A>) {
        return f(a);
    } else {
        V<decltype(f(a[0])), A::size()> r;
        for (int i = 0; i < A::size(); ++i) r[i] = f(a[i]);
        return r;
    }
}
template <class A>
auto at(const A& a, int i) {
    if constexpr (number<A>)
        return a;
    else
        return a[i];
}
template <class A, class... B>
constexpr int widest() {
    int n = 0;
    if constexpr (!number<A>) n = A::size();
    if constexpr (sizeof...(B) > 0) n = std::max(n, widest<B...>());
    return n;
}
template <class F, class... A>
auto zip(F f, const A&... a) {
    constexpr int n = widest<A...>();
    if constexpr (n == 0) {
        return f(a...);
    } else {
        V<decltype(f(at(a, 0)...)), n> r;
        for (int i = 0; i < n; ++i) r[i] = f(at(a, i)...);
        return r;
    }
}

template <class A, class = void>
constexpr bool counted = false;  // a vector, or a part of one: it tells how many numbers it has
template <class A>
constexpr bool counted<A, std::void_t<decltype(A::size())>> = true;
template <class A, class B>
constexpr bool vectors = !(number<A> && number<B>) && (number<A> || counted<A>) && (number<B> || counted<B>);
#define HLSL_OPERATOR(op)                                                                    \
    template <class A, class B, class = std::enable_if_t<vectors<A, B>>>                     \
    auto operator op(const A& a, const B& b) {                                               \
        return zip([](auto x, auto y) { return x op y; }, a, b);                             \
    }
HLSL_OPERATOR(+)
HLSL_OPERATOR(-)
HLSL_OPERATOR(*)
HLSL_OPERATOR(/)
HLSL_OPERATOR(%)
HLSL_OPERATOR(<<)
HLSL_OPERATOR(>>)
HLSL_OPERATOR(&)
HLSL_OPERATOR(|)
HLSL_OPERATOR(^)
HLSL_OPERATOR(<)
HLSL_OPERATOR(>)
HLSL_OPERATOR(<=)
HLSL_OPERATOR(>=)
HLSL_OPERATOR(==)
HLSL_OPERATOR(!=)
#undef HLSL_OPERATOR
template <class T, int N>
V<T, N> operator-(const V<T, N>& a) {
    return each([](T x) { return T(-x); }, a);
}
#define HLSL_ASSIGN(op)                                   \
    template <class T, int N, class B>                    \
    V<T, N>& operator op##=(V<T, N>& a, const B& b) {     \
        for (int i = 0; i < N; ++i) a[i] = T(a[i] op at(b, i)); \
        return a;                                         \
    }
HLSL_ASSIGN(+)
HLSL_ASSIGN(-)
HLSL_ASSIGN(*)
HLSL_ASSIGN(/)
HLSL_ASSIGN(^)
#undef HLSL_ASSIGN

template <class T, int N, int... I>
struct Part {
    V<T, N>& of;
    template <class F, class B>
    void each(F f, const B& b) {
        const int way[] = {I...};
        for (int i = 0; i < int(sizeof...(I)); ++i) of[way[i]] = T(f(of[way[i]], hlsl::at(b, i)));
    }
    template <class B> void operator=(const B& b) { each([](auto, auto y) { return y; }, b); }
    template <class B> void operator+=(const B& b) { each([](auto x, auto y) { return x + y; }, b); }
    template <class B> void operator-=(const B& b) { each([](auto x, auto y) { return x - y; }, b); }
    template <class B> void operator*=(const B& b) { each([](auto x, auto y) { return x * y; }, b); }
    template <class B> void operator/=(const B& b) { each([](auto x, auto y) { return x / y; }, b); }
};

#define HLSL_ONE(name, what)                                  \
    template <class A>                                        \
    auto name(const A& a) {                                   \
        return each([](auto x) { return what; }, a);          \
    }
HLSL_ONE(floor, std::floor(float(x)))
HLSL_ONE(ceil, std::ceil(float(x)))
HLSL_ONE(frac, float(x) - std::floor(float(x)))
HLSL_ONE(sqrt, std::sqrt(float(x)))
HLSL_ONE(sin, std::sin(float(x)))
HLSL_ONE(cos, std::cos(float(x)))
HLSL_ONE(exp, std::exp(float(x)))
HLSL_ONE(exp2, std::exp2(float(x)))
HLSL_ONE(log, std::log(float(x)))
HLSL_ONE(log2, std::log2(float(x)))
HLSL_ONE(saturate, std::min(std::max(float(x), 0.0f), 1.0f))
HLSL_ONE(sign, float((x > 0) - (x < 0)))
HLSL_ONE(rcp, 1.0f / float(x))
HLSL_ONE(trunc, std::trunc(float(x)))
#undef HLSL_ONE
template <class A>
auto abs(const A& a) {
    return each([](auto x) { return x < 0 ? decltype(x)(-x) : x; }, a);
}
template <class A, class B>
auto min(const A& a, const B& b) {
    return zip([](auto x, auto y) { using C = std::common_type_t<decltype(x), decltype(y)>; return std::min<C>(x, y); },
               a, b);
}
template <class A, class B>
auto max(const A& a, const B& b) {
    return zip([](auto x, auto y) { using C = std::common_type_t<decltype(x), decltype(y)>; return std::max<C>(x, y); },
               a, b);
}
template <class A, class B, class C>
auto clamp(const A& x, const B& least, const C& most) {
    return min(max(x, least), most);
}
template <class A, class B>
auto pow(const A& a, const B& b) {
    return zip([](auto x, auto y) { return std::pow(float(x), float(y)); }, a, b);
}
template <class A, class B>
auto fmod(const A& a, const B& b) {
    return zip([](auto x, auto y) { return std::fmod(float(x), float(y)); }, a, b);
}
template <class A, class B>
auto atan2(const A& a, const B& b) {
    return zip([](auto x, auto y) { return std::atan2(float(x), float(y)); }, a, b);
}
template <class A, class B>
auto step(const A& edge, const B& x) {
    return zip([](auto e, auto v) { return v >= e ? 1.0f : 0.0f; }, edge, x);
}
template <class A, class B, class C>
auto lerp(const A& a, const B& b, const C& t) {
    return zip([](auto x, auto y, auto s) { return float(x) + (float(y) - float(x)) * float(s); }, a, b, t);
}
template <class A, class B, class C>
auto smoothstep(const A& a, const B& b, const C& x) {
    return zip(
        [](auto from, auto to, auto v) {
            const float t = std::min(std::max((float(v) - float(from)) / (float(to) - float(from)), 0.0f), 1.0f);
            return t * t * (3.0f - 2.0f * t);
        },
        a, b, x);
}
template <class T, int N>
float dot(const V<T, N>& a, const V<T, N>& b) {
    float s = 0.0f;
    for (int i = 0; i < N; ++i) s += float(a[i]) * float(b[i]);
    return s;
}
template <class T, int N, class = std::enable_if_t<(N > 0)>>
float dot(const V<T, N>& a, float b) {
    return dot(a, V<T, N>(b));
}
template <class T, int N>
float length(const V<T, N>& a) {
    return std::sqrt(dot(a, a));
}
template <class T, int N>
V<T, N> normalize(const V<T, N>& a) {
    return a / length(a);
}
inline float3 cross(const float3& a, const float3& b) {
    return float3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
template <class A>
bool all(const A& a) {
    if constexpr (number<A>) return a != 0;
    else {
        for (int i = 0; i < A::size(); ++i)
            if (!a[i]) return false;
        return true;
    }
}
template <class A>
bool any(const A& a) {
    if constexpr (number<A>) return a != 0;
    else {
        for (int i = 0; i < A::size(); ++i)
            if (a[i]) return true;
        return false;
    }
}
inline uint firstbitlow(uint v) {  // the lowest bit's place; none: all ones (both compilers take the less unsigned)
    for (uint i = 0; i < 32; ++i)
        if ((v >> i) & 1u) return i;
    return ~0u;
}
inline uint asuint(float f) {
    uint u = 0;
    std::memcpy(&u, &f, 4);
    return u;
}
inline float asfloat(uint u) {
    float f = 0;
    std::memcpy(&f, &u, 4);
    return f;
}
inline float2 asfloat(const uint2& u) { return {asfloat(u.x), asfloat(u.y)}; }
inline float3 asfloat(const uint3& u) { return {asfloat(u.x), asfloat(u.y), asfloat(u.z)}; }
inline float4 asfloat(const uint4& u) { return {asfloat(u.x), asfloat(u.y), asfloat(u.z), asfloat(u.w)}; }

inline float f16tof32(uint v) {  // the low 16 bits, a half
    const uint exponent = (v >> 10) & 31u, rest = v & 1023u;
    const float size =
        exponent == 0u ? std::ldexp(float(rest), -24) : std::ldexp(float(rest | 1024u), int(exponent) - 25);
    return (v & 0x8000u) != 0u ? -size : size;
}

struct Discarded {};  // thrown by a pixel's `discard`
struct Sampler {};

// A picture a shader reads, its first level alone: nothing outside it by Load, its edge carried on by the samplers
template <class T>
struct Texture {
    int width = 0, height = 0;
    std::vector<T> texels;  // row by row

    void make(int w, int h) { width = w, height = h, texels.assign(size_t(w) * size_t(h), T{}); }
    void take(const std::vector<float>& from, int w, int h) {  // four floats a texel, as the renderers hand them over
        make(w, h);
        for (size_t i = 0; i < texels.size(); ++i)
            texels[i] = T(from[i * 4], from[i * 4 + 1], from[i * 4 + 2], from[i * 4 + 3]);
    }
    T& put(int x, int y) { return texels[size_t(y) * size_t(width) + size_t(x)]; }
    T Load(const int3& p) const {
        const bool in = p.x >= 0 && p.y >= 0 && p.x < width && p.y < height && p.z == 0;
        return in ? texels[size_t(p.y) * size_t(width) + size_t(p.x)] : T{};
    }
    T SampleLevel(Sampler, const float2& uv, float) const {
        const float x = uv.x * float(width) - 0.5f, y = uv.y * float(height) - 0.5f;
        const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
        const float fx = x - float(x0), fy = y - float(y0);
        return (edge(x0, y0) * (1.0f - fx) + edge(x0 + 1, y0) * fx) * (1.0f - fy) +
               (edge(x0, y0 + 1) * (1.0f - fx) + edge(x0 + 1, y0 + 1) * fx) * fy;
    }
    T Sample(Sampler s, const float2& uv) const { return SampleLevel(s, uv, 0.0f); }
    T SampleGrad(Sampler s, const float2& uv, const float2&, const float2&) const { return SampleLevel(s, uv, 0.0f); }
    float4 GatherRed(Sampler, const float2& uv) const {  // (0,1) (1,1) (1,0) (0,0)
        const int x = int(std::floor(uv.x * float(width) - 0.5f)), y = int(std::floor(uv.y * float(height) - 0.5f));
        return float4(red(x, y + 1), red(x + 1, y + 1), red(x + 1, y), red(x, y));
    }
    void GetDimensions(float& w, float& h) const { w = float(width), h = float(height); }
    void GetDimensions(uint& w, uint& h) const { w = uint(width), h = uint(height); }

private:
    T edge(int x, int y) const {
        return texels[size_t(std::clamp(y, 0, height - 1)) * size_t(width) + size_t(std::clamp(x, 0, width - 1))];
    }
    float red(int x, int y) const {
        if constexpr (number<T>) return edge(x, y);
        else return edge(x, y).x;
    }
};

// A buffer of the card's, a T an element; past its end nothing
template <class T>
struct Buffer {
    std::vector<T> elements;
    T Load(int at) const { return at >= 0 && size_t(at) < elements.size() ? elements[size_t(at)] : T{}; }
};

}  // namespace hlsl
