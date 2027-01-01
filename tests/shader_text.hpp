#pragma once
#include <cstddef>
#include <cstring>

#include "hlsl.hpp"
#include "win/gpu/shaders.hpp"

// 3.0.29-beta.60 (the code audit's task 18): the shaders' own functions (src/win/gpu/shaders.cpp) for the tests to call
// - those tests/shader_functions.txt names, written as C++ by tools/shader_functions.cpp as the tests are built. A
// Shader holds the shaders' constants and pictures, all nothing until a test sets them as the renderers do:
//   Shader s;
//   s.sourceRect = {...};
//   CHECK(s.snowLine({x, z}) == ...);
namespace hlsl {

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-parameter"
struct Shader {
#include "shader_functions.inc"
};
#pragma GCC diagnostic pop

// its constants as a renderer hands them over: both in the cbuffer's order
inline void tell(Shader& s, const uagfx::gpu::Constants& c) {
    static_assert(offsetof(Shader, holeF) + sizeof s.holeF - offsetof(Shader, targetSize) == sizeof c);
    std::memcpy(static_cast<void*>(&s.targetSize), &c, sizeof c);
}

}  // namespace hlsl
