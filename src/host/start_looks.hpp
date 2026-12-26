#pragma once
#include <string>

// 3.0.27-beta.71 (F174: NVIDIA's own start of DLSS in the background takes 8 s on some PCs, under 2 on others, and the
// first map of a quick login waits for its end): the thread that runs it looked at ten times a second - its registers
// and its stack's top copied while it is held still, nothing asked for meanwhile -, its calls named by the images' own
// exports, and Streamline's own words on its steps timed: the shares of the time and the longest silences told in the
// log (core/thread_looks)
namespace uagfx::host::startlooks {

void begin();                 // on the thread that is looked at
void told(const char* what);  // on it: the looks since begin() or the last told(), into the log under these words
void end();                   // on it
void said(const std::string& word);  // a line of Streamline's own, any thread

}  // namespace uagfx::host::startlooks
