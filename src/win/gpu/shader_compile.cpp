#include "win/gpu/shader_compile.hpp"

#include <cstring>

#include "win/paths.hpp"

namespace uagfx::gpu {

ShaderMade compileShader(pD3DCompile compile, const ShaderWant& want) {
    // 0.39.2: the compiler's optimiser fails now and then with an internal error ("argument pulled into unrelated
    // predicate": ray_glow_ps on a player's machine) - then again with less of it.
    // 0.76: and at last without the newest features (UAGFX_SAFE in shaders.cpp) - a compiler that will not take them
    // leaves the picture as before them rather than none.
    static const UINT kLevels[4] = {D3DCOMPILE_OPTIMIZATION_LEVEL3, D3DCOMPILE_OPTIMIZATION_LEVEL1,
                                    D3DCOMPILE_SKIP_OPTIMIZATION, D3DCOMPILE_OPTIMIZATION_LEVEL1};
    static const D3D_SHADER_MACRO kSafe[2] = {{"UAGFX_SAFE", "1"}, {nullptr, nullptr}};
    static const D3D_SHADER_MACRO kLean[2] = {{"UAGFX_LEAN", "1"}, {nullptr, nullptr}};
    static const D3D_SHADER_MACRO kLeanSafe[3] = {{"UAGFX_LEAN", "1"}, {"UAGFX_SAFE", "1"}, {nullptr, nullptr}};
    ShaderMade made;
    for (int i = 0; i < 4 && made.code.empty(); ++i) {
        ID3DBlob* code = nullptr;
        ID3DBlob* errors = nullptr;
        const bool safe = i == 3;
        const D3D_SHADER_MACRO* macros = safe ? (want.lean ? kLeanSafe : kSafe) : want.lean ? kLean : nullptr;
        const HRESULT hr = compile(want.source, std::strlen(want.source), "uaro-graphics.hlsl", macros, nullptr,
                                   want.entry, want.profile, kLevels[i], 0, &code, &errors);
        if (SUCCEEDED(hr) && code) {
            const auto* p = static_cast<const uint8_t*>(code->GetBufferPointer());
            made.code.assign(p, p + code->GetBufferSize());
            made.safe = safe;
        } else {
            ++made.failed;
            if (i == 0)
                made.said = errors ? std::string(static_cast<const char*>(errors->GetBufferPointer()),
                                                 errors->GetBufferSize())
                                   : std::string("compile failed");
        }
        if (code) code->Release();
        if (errors) errors->Release();
    }
    return made;
}

std::string errorLine(const std::string& said) {
    std::string first;
    for (size_t start = 0; start < said.size();) {
        size_t end = said.find_first_of("\r\n", start);
        if (end == std::string::npos) end = said.size();
        std::string line = said.substr(start, end - start);
        const size_t file = line.find("uaro-graphics.hlsl");
        if (file != std::string::npos) line.erase(0, file);
        if (first.empty()) first = line;
        if (line.find("error") != std::string::npos) return line.substr(0, 200);
        start = end + 1;
    }
    return first.substr(0, 200);
}

std::vector<shader_cache::Shader> readShaders(const std::string& file) {
    std::string bytes;
    if (file.empty() || !win::readTextFile(file, bytes)) return {};
    return shader_cache::unpack(std::vector<uint8_t>(bytes.begin(), bytes.end()));
}

}  // namespace uagfx::gpu
