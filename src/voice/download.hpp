#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace uagfx::voice {

// 3.0.26-beta.16: the models (core/voice_model) into `folder` over HTTPS - each into its «.part» (an interrupted one
// goes on from where it stopped), GitHub's pieces first, Hugging Face's whole file when GitHub fails; its SHA-256
// checked before it takes its name. `progress` (done, total bytes) now and then; false and why on failure.
bool downloadModels(const std::wstring& folder, const std::function<void(uint64_t, uint64_t)>& progress,
                    std::string& error);

}  // namespace uagfx::voice
