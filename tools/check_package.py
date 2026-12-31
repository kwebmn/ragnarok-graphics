#!/usr/bin/env python3
"""Checks the release zip: its layout, install.bat (2.10: the settings app installs) and its Windows line endings.

The archive is unpacked into the uaRO client folder. Our ddraw.dll sits in uaro-graphics\ so unpacking never
overwrites dgVoodoo's DDraw.dll; install.bat moves the files into place.
"""
import re
import struct
import sys
import zipfile
from pathlib import Path

# 2.8: the notes and the template ini in uaro-graphics\ (core/layout); never uaro-graphics/uaro-graphics.ini - an
# older update.bat copies uaro-graphics\ of the archive over the installed one, and that path holds the player's
# settings now. uaro-flags.grf is the client's file.
EXPECTED = {"install.bat",  # 2.10: the only .bat - for an older update.bat, which runs it once
            "uaro-graphics/notes/TEST.en.md", "uaro-graphics/notes/TEST.uk.md", "uaro-graphics/notes/TEST.ru.md",
            "uaro-graphics/ddraw.dll", "uaro-graphics/uaro-graphics.exe",
            "uaro-graphics/defaults/uaro-graphics.ini", "uaro-graphics/version.txt", "uaro-graphics/uaro-render64.exe",
            "uaro-graphics/uaro-studio.exe",
            "uaro-graphics/dlss-version.txt", "uaro-graphics/models-version.txt", "uaro-graphics/remix/rtx.conf",
            "uaro-graphics/defaults/uaro-pad.ini",  # 2.9: uaRO Pad inside ddraw.dll, its template here
            # 3.0.1-beta.5: our own libraries in place of the client's old ones - put in the game's root by the app
            "uaro-graphics/clientlibs/cps.dll", "uaro-graphics/clientlibs/binkw32.dll",
            "uaro-graphics/clientlibs/ijl15.dll",  # 3.0.1-beta.6
            "uaro-graphics/clientlibs/mss32.dll",  # 3.0.1-beta.7
            "uaro-graphics/walkable.bin",  # 3.0.11-beta.8: the maps' walkable parts for the reference's routes
            "uaro-graphics/item-texts.zip",  # 3.0.28-beta.31: the items' descriptions (tools/item_words.py)
            "uaro-graphics/wings.grf",  # 3.0.18-beta.230: the wings' garment sets (tools/wings_pack.py)
            "uaro-graphics/licenses/ibm-plex-sans-ofl.txt",  # 3.0.11-beta.66: the font in ddraw.dll, its license
            # 3.0.18-beta.193: the launcher's art and the look picker's pictures; the launcher's fonts' licenses (the
            # fonts in uaro-graphics.exe)
            "uaro-graphics/launcher/art-dawn.jpg", "uaro-graphics/launcher/art-day.jpg",
            "uaro-graphics/launcher/art-sunset.jpg", "uaro-graphics/launcher/art-winter.jpg",
            "uaro-graphics/launcher/look-classic.jpg", "uaro-graphics/launcher/look-remaster.jpg",
            "uaro-graphics/launcher/look-better.jpg", "uaro-graphics/launcher/look-usual.jpg",
            "uaro-graphics/launcher/look-anime.jpg", "uaro-graphics/launcher/logo.webp",
            "uaro-graphics/licenses/exo2-ofl.txt", "uaro-graphics/licenses/cinzel-ofl.txt"}
# 3.0.27-beta.77: this version's shaders (tools/ready_shaders.sh) - a build without Microsoft's compiler at hand packs
# none, the shipped ones must have them (--ready-shaders)
READY = "uaro-graphics/ready-shaders.bin"
# 2.15: the AI models are in release/uaro-graphics-models.zip, not here
VERSION_CPP = Path(__file__).resolve().parent.parent / "src" / "core" / "version.cpp"


def fail(msg):
    print("FAIL: " + msg)
    sys.exit(1)


def ready_shaders(data):
    """The entry points of a file of core/shader_cache (format 2)."""
    if len(data) < 20 or struct.unpack_from("<II", data) != (0x53474155, 2):
        fail(READY + " is no file of shaders of format 2")
    at, names = 12, set()
    try:
        for _ in range(struct.unpack_from("<I", data, 8)[0]):
            at += 8  # its key
            parts = []
            for size in ("<H", "<H", "<I"):
                length = struct.unpack_from(size, data, at)[0]
                at += struct.calcsize(size)
                parts.append(data[at:at + length])
                at += length
            names.add(parts[0].decode("ascii"))
            if parts[2][:4] != b"DXBC":
                fail("%s: %s is no compiled shader" % (READY, parts[0]))
    except struct.error:
        at = 0
    if at != len(data) - 8:
        fail(READY + " is cut short")
    return names


def main(path, want_ready):
    try:
        z = zipfile.ZipFile(path)
    except (OSError, zipfile.BadZipFile) as e:
        fail("%s: %s" % (path, e))
    names = {n for n in z.namelist() if not n.endswith("/")}
    if names - {READY} != EXPECTED:
        fail("layout %s, expected %s" % (sorted(names), sorted(EXPECTED)))
    if READY in names:
        made = ready_shaders(z.read(READY))
        for entry in ("draw_vs", "draw_lean_ps", "sky3d_haze_ps", "seam_vs", "ai_conv"):  # 12's, 11's, the networks'
            if entry not in made:
                fail("%s has no %s" % (READY, entry))
    elif want_ready:
        fail("no " + READY)
    for bat in sorted(n for n in names if n.endswith(".bat")):
        if b"\n" in z.read(bat).replace(b"\r\n", b""):
            fail(bat + " has LF line endings: cmd.exe needs CRLF")
    # 2.10: install.bat hands the install to the settings app (app/modes --install); an update.bat of 0.11.0 or older
    # copied only the files of uaro-graphics\, so it still copies the folders such an update leaves out.
    install = z.read("install.bat").decode("ascii")
    if '"uaro-graphics\\uaro-graphics.exe" --install %1' not in install:
        fail("install.bat does not hand the install to uaro-graphics\\uaro-graphics.exe --install")
    if 'xcopy /e /i /y /q "uaro-graphics-update\\files\\uaro-graphics" "uaro-graphics"' not in install:
        fail("install.bat does not copy the folders an older update.bat leaves out")
    if len(install) > 1500:
        fail("install.bat is %d bytes: the install is the settings app's now" % len(install))
    # update.bat shows this line inside a ( ) block: no brackets or other cmd syntax, one CRLF line.
    stamp = z.read("uaro-graphics/version.txt")
    m = re.fullmatch(rb"(\d+\.\d+\.\d+(?:-[0-9A-Za-z.]+)?) build \d{4}-\d{2}-\d{2} \d{2}:\d{2}\r\n", stamp)
    if not m:
        fail("uaro-graphics/version.txt is %r, expected '<version> build YYYY-MM-DD HH:MM' and CRLF" % stamp)
    version = re.search(r'kVersion = "([^"]+)"', VERSION_CPP.read_text()).group(1)
    if m.group(1).decode() != version:
        fail("uaro-graphics/version.txt says %s, the source is %s" % (m.group(1).decode(), version))
    for lang in ("en", "uk", "ru"):  # 3.0.29-beta.47: the last releases' notes, this version's first
        head = z.read("uaro-graphics/notes/TEST.%s.md" % lang).decode("utf-8").split("\n", 1)[0]
        if not head.startswith("# uaRO Graphics %s " % version):
            fail("notes/TEST.%s.md begins with %r, not with %s's" % (lang, head, version))
    print("OK: %s: %s" % (path, ", ".join(sorted(names))))


if __name__ == "__main__":
    paths = [a for a in sys.argv[1:] if a != "--ready-shaders"]
    main(paths[0] if paths else "build-win/uaro-graphics.zip", "--ready-shaders" in sys.argv)
