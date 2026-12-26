#pragma once
#include <windows.h>

#include <d3dcompiler.h>

#include <cstdint>
#include <string>
#include <vector>

#include "core/shader_cache.hpp"

// 3.0.27-beta.77 (F182): how a shader is had - ready with the update (layout kReadyShaders), kept from the last start,
// or compiled here; the two renderers' and the ship's own maker's (host/shader_maker) one way.
namespace uagfx::gpu {

// A shader a renderer wants: its entry point in its source; lean - with UAGFX_LEAN (draw_lean_ps, draw_glow_lean_ps)
struct ShaderWant {
    const char* entry;
    const char* profile;
    const char* source;
    bool lean = false;
};

struct ShaderMade {
    std::vector<uint8_t> code;  // empty: at no level
    int failed = 0;             // the levels that failed before it
    bool safe = false;          // 2.2.2: without the newest features (UAGFX_SAFE)
    std::string said;           // what the compiler said at the first level where that failed
};

ShaderMade compileShader(pD3DCompile compile, const ShaderWant& want);
// 0.39.4: of what the compiler said, the line of its error (a warning may come first), without the game's folder
// before the file's name; at most 200 letters
std::string errorLine(const std::string& said);

// A file of kept or ready shaders, whole; empty: none, damaged, another format's. "" none
std::vector<shader_cache::Shader> readShaders(const std::string& file);

// What each renderer asks for at shader model 5 (the maker's lists): pipeline.cpp's, renderer11.cpp's
std::vector<ShaderWant> shaderWants12();
std::vector<ShaderWant> shaderWants11();

}  // namespace uagfx::gpu
