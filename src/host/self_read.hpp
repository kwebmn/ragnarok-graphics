#pragma once
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/stack_scan.hpp"

// What the watches of the renderer's threads read of this very process, as a debugger reads another's - no lock of the
// loader's, no fault on a wrong place (the hang watch's, 3.0.25-beta.18; 3.0.27-beta.71: host/start_looks' too)
namespace uagfx::host::selfread {

bool readSelf(void* context, uint64_t at, uint8_t* out, size_t size);  // stackscan::ReadFn; false: cannot be read
bool wordAt(uint64_t at, uint64_t& out);
uint64_t pebNow();                           // the process's environment block
std::vector<stackscan::Module> modulesNow();  // the images loaded now
uint64_t cpuMsOf(HANDLE thread);

}  // namespace uagfx::host::selfread
