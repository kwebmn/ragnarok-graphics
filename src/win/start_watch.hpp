#pragma once

namespace uagfx::win::startwatch {

// 3.0.18-beta.223 (R-H42AS4, R-3PETVR «процес є, а гра так і не запускається»: the game stopped before its DirectDraw,
// where the driver's log opens - the reports had no log at all): a watch from the start (DllMain, on the game's main
// thread). 25 s without the game's DirectDraw and the log opens: where the main thread stands (sampled a few times,
// its calls by module), the command line, the modules in the process (another program's?), the main thread's windows
// (a message box hidden or off every screen - brought to the front), a minidump for the report. The DirectDraw made
// after all is told too.
// 3.0.24-beta.141 (5.12: .140 on the owner's PC gone within 5 s of its start, not a line in any log - uaRO.exe reads
// its tables before it makes its window): in the game the log and the crash handler from install() on, not from the
// DirectDraw - a fault before the window told with its place
void install();  // DllMain, DLL_PROCESS_ATTACH
void passed();   // the game's DirectDrawCreateEx
void atExit();   // DllMain, DLL_PROCESS_DETACH: a game gone before its window told

}  // namespace uagfx::win::startwatch
