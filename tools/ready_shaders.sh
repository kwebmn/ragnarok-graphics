#!/usr/bin/env bash
# 3.0.27-beta.77 (F182): build-win64/ready-shaders.bin - every shader of this version compiled by Microsoft's own
# d3dcompiler_47.dll, for the package (uaro-graphics\ready-shaders.bin, core/shader_cache): a player's first start after
# an update took 44-208 s to compile them. build-win64/uaro-render64.exe makes them itself (host/shader_maker), only
# those the file has not got yet.
#
# UAGFX_WINDOWS: what runs a Windows program here - "" on Windows itself; on Linux a command that starts one with Wine
#   (wine 8 will do), its own d3dcompiler_47.dll set aside for the one beside the program:
#   WINEDLLOVERRIDES=d3dcompiler_47=n
# UAGFX_FXC_DLL: Microsoft's d3dcompiler_47.dll, x64 (a Windows SDK's bin\<version>\x64 has it; NuGet's
#   Microsoft.Windows.SDK.CPP too)
set -euo pipefail
cd "$(dirname "$0")/../build-win64"
here="ready-shaders"  # a folder with the program and the compiler alone
mkdir -p "$here"
cp uaro-render64.exe "$here/"
[ -z "${UAGFX_FXC_DLL:-}" ] || cp "$UAGFX_FXC_DLL" "$here/d3dcompiler_47.dll"
[ ! -f ready-shaders.bin ] || cp ready-shaders.bin "$here/"
rm -f "$here/ready-shaders.bin.log"
rc=0
(cd "$here" && ${UAGFX_WINDOWS:-} ./uaro-render64.exe --make-shaders ready-shaders.bin) || rc=$?
cat "$here/ready-shaders.bin.log" 2>/dev/null || echo "the shaders' maker did not run (UAGFX_WINDOWS, see above)"
[ $rc -eq 0 ] || { echo "FAIL: the ready shaders are not made (exit $rc)"; exit 1; }
cp "$here/ready-shaders.bin" ready-shaders.bin
