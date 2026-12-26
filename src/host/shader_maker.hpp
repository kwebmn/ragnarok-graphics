#pragma once
#include <string>

// 3.0.27-beta.77 (F182): the ship's maker of the shaders that come ready with an update (layout kReadyShaders) -
// uaro-render64.exe --make-shaders FILE, run where the package is built (tools/package.sh; on Linux under Wine with
// Microsoft's own d3dcompiler_47.dll beside the program). A game never calls it.
namespace uagfx::host {

// Every shader both renderers ask for at shader model 5 and the networks' (cs_5_0) into `file`, those already in it
// for this source left as they are; what was done - into file + ".log". The program's exit code: 0 - the file is
// whole, each shader made by Microsoft's compiler with its full optimisation; 1 - not, and the old file is left.
int makeShaders(const std::string& file);

}  // namespace uagfx::host
