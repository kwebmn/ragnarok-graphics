#!/usr/bin/env bash
# Builds the Windows DLL, checks it and packs build-win/uaro-graphics.zip: release/ keeps it under this one name, the
# link an older update.bat downloads (2.10: the settings app takes its updates from uaro.kiev.ua - publish_site.py).
# uaro-graphics/version.txt tells which build is installed.
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(sed -n 's/.*kVersion = "\(.*\)".*/\1/p' src/core/version.cpp)
cmake -S . -B build-win --no-warn-unused-cli -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake -DCMAKE_BUILD_TYPE=Release >/dev/null
# 2026-11-14 (the owner: «не так чтобы все ядра трещали»): 4 jobs at most (UAGFX_JOBS), not all the cores
cmake --build build-win -j"${UAGFX_JOBS:-4}" >/dev/null
# Part 3: the renderer's 64-bit process.
cmake -S . -B build-win64 --no-warn-unused-cli -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-x86_64.cmake \
      -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build-win64 -j"${UAGFX_JOBS:-4}" >/dev/null
# 3.0.26-beta.16 (the chat's microphone: Whisper on the player's PC): uaro-voice.exe - 64-bit, MinGW's posix threads;
# its models are no part of the package (the player downloads them from Alt+O into uaro-graphics\voice)
cmake -S src/voice -B build-voice64 --no-warn-unused-cli -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-x86_64-posix.cmake \
      -DCMAKE_BUILD_TYPE=Release >/dev/null 2>&1
cmake --build build-voice64 -j"${UAGFX_JOBS:-4}" >/dev/null
python3 tools/check_dll.py build-win/ddraw.dll
python3 -I tools/check_client_libs.py build-win  # 3.0.1-beta.5: our own libraries in place of the client's old ones
python3 tools/check_exe.py build-win/uaro-graphics.exe
python3 tools/check_studio.py build-win64/uaro-studio.exe  # 2.3: uaRO Studio
python3 -I tools/check_layout.py  # 2.8: our paths only in src/core/layout.cpp
out="build-win/uaro-graphics.zip"
stage="build-win/package"
python3 -I -B tools/check_text_names.py  # 2.15: every «name» in the texts is the interface's
rm -rf "$out" "$stage"
mkdir -p "$stage/uaro-graphics/remix" "$stage/uaro-graphics/notes" \
         "$stage/uaro-graphics/defaults" "$stage/uaro-graphics/clientlibs" "$stage/uaro-graphics/licenses"
cp dist/install.bat "$stage/"  # 2.10: the only .bat - an older update.bat runs it once (uaro-graphics.exe --install)
# 2.8: the notes of "What is new" and the template ini in uaro-graphics\ - never uaro-graphics\uaro-graphics.ini,
# the player's settings. 2.6.1-2.7: uaro-flags.grf went here too; it is the client's file now (its DATA.INI).
cp dist/TEST.en.md dist/TEST.uk.md dist/TEST.ru.md "$stage/uaro-graphics/notes/"
cp dist/uaro-graphics.ini "$stage/uaro-graphics/defaults/"
cp build-win/ddraw.dll build-win/uaro-graphics.exe build-win64/uaro-render64.exe \
   build-win64/uaro-studio.exe build-voice64/uaro-voice.exe dist/dlss-version.txt dist/models-version.txt \
   "$stage/uaro-graphics/"
cp dist/remix/rtx.conf "$stage/uaro-graphics/remix/"  # part 4: RTX Remix's settings for this game
cp dist/walkable.bin "$stage/uaro-graphics/"  # 3.0.11-beta.8: the maps' walkable parts (tools/walk_grids.py)
# 3.0.27-beta.77: this version's shaders made here instead of at the player's first start (44-208 s of it) - where
# Microsoft's compiler is at hand (UAGFX_FXC_DLL, tools/ready_shaders.sh); a package without them works as well
if [ -n "${UAGFX_FXC_DLL:-}" ]; then
  bash tools/ready_shaders.sh
  cp build-win64/ready-shaders.bin "$stage/uaro-graphics/"
else
  echo "no UAGFX_FXC_DLL: the package without ready shaders - compiled at the first start (tools/ready_shaders.sh)"
fi
cp dist/item-texts.zip "$stage/uaro-graphics/"  # 3.0.28-beta.31: the items' descriptions (tools/item_words.py)
cp dist/wings.grf "$stage/uaro-graphics/"  # 3.0.18-beta.230: the wings' garment sets (tools/wings_pack.py)
# 3.0.18-beta.193: the launcher's art (uaRO HD's fountain at four times) and the look picker's pictures
mkdir -p "$stage/uaro-graphics/launcher" && cp dist/launcher/*.jpg dist/launcher/*.webp "$stage/uaro-graphics/launcher/"
# 3.0.11-beta.66: IBM Plex Sans is in ddraw.dll (the new interface's words) - its SIL OFL 1.1 beside it
cp third_party/plex/LICENSE.txt "$stage/uaro-graphics/licenses/ibm-plex-sans-ofl.txt"
# 3.0.18-beta.193: Exo 2 and Cinzel are in uaro-graphics.exe (the launcher's words, its wordmark) - their OFL beside them
cp third_party/launcher_fonts/OFL-Exo2.txt "$stage/uaro-graphics/licenses/exo2-ofl.txt"
cp third_party/launcher_fonts/OFL-Cinzel.txt "$stage/uaro-graphics/licenses/cinzel-ofl.txt"
# 3.0.26-beta.16: whisper.cpp is in uaro-voice.exe; the models it downloads - OpenAI's Whisper and Silero's VAD
cp third_party/whisper/LICENSE "$stage/uaro-graphics/licenses/whisper-cpp-mit.txt"
cp third_party/whisper/LICENSE-openai-whisper.txt "$stage/uaro-graphics/licenses/whisper-model-mit.txt"
cp third_party/whisper/LICENSE-silero-vad.txt "$stage/uaro-graphics/licenses/silero-vad-mit.txt"
# 1.4: uaRO Pad (github.com/kwebmn/ragnarok-gamepad), the gamepad - the Gamepad page puts it into the game's folder.
cp dist/pad/uaro-pad.ini "$stage/uaro-graphics/defaults/"  # 2.9: uaRO Pad inside ddraw.dll, its template
cp build-win/cps.dll build-win/binkw32.dll build-win/ijl15.dll build-win/mss32.dll \
   "$stage/uaro-graphics/clientlibs/"  # the root's (mss32.dll only where XAudio2 2.9 is)
# 2.15: the AI textures' models are no part of the package (about 8 MB now): tools/models_package.py puts them in
# release/uaro-graphics-models.zip, which an update brings when the AI textures are on (app/update_run).
printf '%s build %s\r\n' "$version" "$(date '+%Y-%m-%d %H:%M')" > "$stage/uaro-graphics/version.txt"
(cd "$stage" && zip -q -r "../uaro-graphics.zip" .)
python3 tools/check_package.py "$out" ${UAGFX_FXC_DLL:+--ready-shaders}
# 0.60: the setup in one file; 2.10: the settings app itself - uaro-graphics.exe, the zip, its size (eight bytes,
# little-endian) and "UAROSETP" (app/modes: a package appended makes it the setup).
setup="build-win/uaro-graphics-setup-full.exe"
python3 - "build-win/uaro-graphics.exe" "$out" "$setup" <<'PY'
import struct, sys
stub, zipf, out = sys.argv[1:4]
data = open(zipf, "rb").read()
with open(out, "wb") as f:
    f.write(open(stub, "rb").read())
    f.write(data)
    f.write(struct.pack("<Q", len(data)) + b"UAROSETP")
PY
echo "packed $out and $setup"
