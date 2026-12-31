#include "host/shader_maker.hpp"

#include <windows.h>

#include <d3dcompiler.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <string>
#include <vector>

#include "core/ai/shader_set.hpp"
#include "core/shader_cache.hpp"
#include "win/gpu/ai_textures.hpp"
#include "win/gpu/shader_compile.hpp"
#include "win/paths.hpp"
#include "win/threads.hpp"

namespace uagfx::host {
namespace {

constexpr int kThreads = 4;  // the ship's machine has other work

struct Job {
    std::string entry, profile;
    const char* source = nullptr;
    bool lean = false;
    uint64_t key = 0;
    bool kept = false;  // in the file already
    gpu::ShaderMade made;
};

struct Work {
    std::vector<Job>& jobs;
    pD3DCompile compile;
    std::atomic<size_t> next{0};
};

DWORD WINAPI run(void* p) {
    Work& w = *static_cast<Work*>(p);
    for (;;) {
        const size_t i = w.next++;
        if (i >= w.jobs.size()) return 0;
        Job& j = w.jobs[i];
        if (!j.kept) j.made = gpu::compileShader(w.compile, {j.entry.c_str(), j.profile.c_str(), j.source, j.lean});
    }
}

// Every shader wanted, each once: Direct3D 12's, what Direct3D 11 has beside them, the networks'
std::vector<Job> wanted() {
    std::vector<Job> jobs;
    const auto add = [&](const std::string& entry, const std::string& profile, const char* source, bool lean) {
        for (const Job& j : jobs)
            if (j.entry == entry && j.profile == profile) return;
        Job j;
        j.entry = entry;
        j.profile = profile;
        j.source = source;
        j.lean = lean;
        for (const Job& other : jobs)  // a source's text is hashed once
            if (other.source == source) j.key = other.key;
        if (!j.key) j.key = shader_cache::keyOf(source);
        jobs.push_back(j);
    };
    for (const auto& list : {gpu::shaderWants12(), gpu::shaderWants11()})
        for (const gpu::ShaderWant& w : list) add(w.entry, w.profile, w.source, w.lean);
    for (const bool network : {true, false})
        for (const std::string& entry : ai::shadersFor(network)) add(entry, "cs_5_0", gpu::aiShaderSource(), false);
    return jobs;
}

// Whether Microsoft's compiler made it: its name stands in the code (another d3dcompiler_47.dll, as Wine's own, may
// make code that no card's driver was tried with)
bool byMicrosoft(const std::vector<uint8_t>& code) {
    static const std::string kName = "Microsoft (R) HLSL Shader Compiler";
    return std::search(code.begin(), code.end(), kName.begin(), kName.end()) != code.end();
}

}  // namespace

int makeShaders(const std::string& file) {
    std::string said;
    const auto done = [&](int code) {
        win::writeFileAtomic(file + ".log", said);
        return code;
    };
    const ULONGLONG from = GetTickCount64();
    std::vector<Job> jobs = wanted();
    std::string bytes;
    win::readTextFile(file, bytes);
    const std::vector<uint8_t> old(bytes.begin(), bytes.end());
    const std::vector<shader_cache::Shader> have = shader_cache::unpack(old);
    size_t kept = 0;
    for (Job& j : jobs)
        for (const shader_cache::Shader& s : have) {
            bool safe = false;
            if (j.kept || s.key != j.key || !shader_cache::matches(s, j.entry, j.profile, safe) || safe) continue;
            j.kept = true;
            j.made.code = s.code;
            ++kept;
        }
    if (kept < jobs.size()) {
        const HMODULE compiler = LoadLibraryA("d3dcompiler_47.dll");
        const auto compile =
            compiler ? reinterpret_cast<pD3DCompile>(reinterpret_cast<void*>(GetProcAddress(compiler, "D3DCompile")))
                     : nullptr;
        if (!compile) {
            said = "no d3dcompiler_47.dll\n";
            return done(1);
        }
        Work work{jobs, compile};
        std::vector<HANDLE> threads;
        for (int i = 1; i < kThreads; ++i)
            if (const HANDLE t = win::startThread("shader maker", &run, &work)) threads.push_back(t);
        run(&work);
        for (const HANDLE t : threads) {
            WaitForSingleObject(t, INFINITE);
            CloseHandle(t);
        }
    }
    std::vector<shader_cache::Shader> all;
    size_t total = 0;
    int bad = 0;
    for (const Job& j : jobs) {
        std::string wrong;
        if (j.made.code.empty()) wrong = "does not compile: " + gpu::errorLine(j.made.said);
        else if (j.made.safe) wrong = "compiled only without the newest features: " + gpu::errorLine(j.made.said);
        else if (j.made.failed) wrong = "compiled only with less optimisation: " + gpu::errorLine(j.made.said);
        else if (!byMicrosoft(j.made.code)) wrong = "not made by Microsoft's compiler";
        if (!wrong.empty()) {
            said += j.entry + " (" + j.profile + ") " + wrong + "\n";
            ++bad;
        }
        total += j.made.code.size();
        all.push_back({j.entry, j.profile, j.made.code, j.key});
    }
    char line[200];
    std::snprintf(line, sizeof line,
                  "%u shaders: %u in the file already, %u made in %.1f s, %d wrong; %u bytes of code\n",
                  unsigned(jobs.size()), unsigned(kept), unsigned(jobs.size() - kept),
                  double(GetTickCount64() - from) / 1000.0, bad, unsigned(total));
    said += line;
    if (bad) return done(1);
    const std::vector<uint8_t> now = shader_cache::toWrite(old, all);
    if (!now.empty() && !win::writeFileAtomic(file, now.data(), now.size())) {
        said += "cannot write the file\n";
        return done(1);
    }
    return done(0);
}

}  // namespace uagfx::host
