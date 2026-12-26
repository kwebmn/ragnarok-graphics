#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::shader_cache {

// 0.39.5: the shaders compiled once and kept between runs - a start reads their code from a file instead of compiling
// them again (3.5 s of every start on a player's machine). The file holds the code of each entry point and profile and
// the key it was made for: its source's hash and what else decides the code; a file cut short or damaged - nothing of
// it is used.
// 3.0.27-beta.77 (F182): one shader changed by an update, and the first start compiled all 89 anew - 44 s on the
// owner's PC, 59 the players' median, 208 the longest. They come ready with the update now (layout kReadyShaders, made
// at the ship by Microsoft's own compiler: host/shader_maker), and each shader of a file has a key of its own: the
// draw shaders of the game's states, made on the way, are kept as long as the draw shader they are made from is the
// same.
struct Shader {
    std::string entry;
    std::string profile;
    std::vector<uint8_t> code;
    uint64_t key = 0;  // what it was made from: keyOf(its source), a state's draw shader's keyOfState
};

uint64_t keyOf(const std::string& source);  // the source with the compiler's settings of this version
// A state's draw shader (core/shader_variants): the code of the draw shader it is made from - the same program - and
// the text's parts under UAGFX_FIXED, which only the states' have. 0, no key: `base` is empty (it did not compile)
uint64_t keyOfState(const std::vector<uint8_t>& base, const std::string& source);

// 2.2.2: a shader compiled without the newest features (UAGFX_SAFE: the player's compiler would not take them) is
// kept with "+safe" after its profile, so that the next starts know it as well.
std::string profileOf(const std::string& profile, bool safe);
// Whether a kept shader is the one wanted (entry and profile); `safe`: compiled so.
bool matches(const Shader& s, const std::string& entry, const std::string& profile, bool& safe);
std::vector<uint8_t> pack(const std::vector<Shader>& shaders);
std::vector<Shader> unpack(const std::vector<uint8_t>& file);  // every one of the file, each with its key
std::vector<Shader> ofKey(const std::vector<Shader>& all, uint64_t key);  // those made for one key
// The kept file (its bytes, empty: none) as it should be with these shaders; empty: it is so already, or no file and
// nothing to keep
std::vector<uint8_t> toWrite(const std::vector<uint8_t>& kept, const std::vector<Shader>& shaders);
// 3.0.24-beta.36 (the laptop's run: the 64-bit renderer ended before its shaders were done kept nothing, each start
// again): `first`, then those of `then` it has not (an entry and its profile, "+safe" aside), in their order - a
// renderer's own file and the other renderer's (the same source and key: shaders-64.bin, shaders-32.bin), or this
// start's shaders and the last file's not reached yet (kept on the way)
std::vector<Shader> merged(const std::vector<Shader>& first, const std::vector<Shader>& then);

}  // namespace uagfx::shader_cache
