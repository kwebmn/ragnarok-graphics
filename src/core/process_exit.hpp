#pragma once

// 3.0.24-beta.150 (R-2UHBNM, R-SES5EP - the owner's desktop 5.12, .143 and .148: the game crashed at its exit, after
// «DirectDraw released, renderer closed»): the C runtime's teardown of ddraw.dll (its DLL_PROCESS_DETACH, after the
// driver's DllMain) freed the driver's static objects on a heap left broken - another object each time. Windows'
// advice (DllMain): when the process ends (lpvReserved set) the other threads are gone and heaps may be inconsistent;
// a DLL leaves its memory to Windows then. win/exports' entry keeps the runtime's teardown for FreeLibrary alone.
namespace uagfx::processexit {

// Whether the C runtime's own part of DllMainCRTStartup runs for this call (`reason` a DLL_* number; `processEnds`:
// lpvReserved set): not at DLL_PROCESS_DETACH when the process ends
bool runtimeTeardown(unsigned long reason, bool processEnds);

// 3.0.24-beta.150: the game's WinMain puts its own crash filter on top (uaRO.exe 0x6555f0: SetUnhandledExceptionFilter
// of 0x4e8890, its crash dialog, the one before it dropped) - after the driver's, set at the driver's load since
// 3.0.24-beta.141; an in-game crash went past the driver's log and minidump. At the game's DirectDraw the driver's goes
// on top again: whom it hands a crash on to - the filter that was on top (`wasOnTop`, the game's), or what it had when
// it was its own already
const void* handOnTo(const void* wasOnTop, const void* ours, const void* had);

}  // namespace uagfx::processexit
