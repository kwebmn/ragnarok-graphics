#pragma once

// 3.0.27-beta.78 (F184; the owner's PC: 45 of the 120 ms between a map left and the next one's loading picture were
// that picture's JPEG, 1920x1080 in the HD client): the picture the next loading window shows is read and unpacked
// while the map is played, on a thread of its own at the lowest priority, and handed over when the game loads it: the
// same one, by the game's own turn of them (core/loading_picture). Not ready, or another's bytes: as before
namespace uagfx::win::loadingahead {

bool install();  // once; false, with a log line, in another build of uaRO.exe
void frame();    // each frame, the game's thread: two seconds into a map the next one's begun

}  // namespace uagfx::win::loadingahead
