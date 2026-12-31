#!/usr/bin/env python3
"""Writes a branch's release/update.ini (3.0.0-beta.2): its newest release and the archives, each by the commit that
holds it - the settings app reads it from raw.githubusercontent.com (src/core/update_check, format 2).

  release_ini.py RELEASE_DIR VERSION REF [--dlss VERSION] [--models VERSION] [--withdraw V ...] [--key PEM]
  release_ini.py --self-test

RELEASE_DIR is the repository's release/ folder as commit REF holds it (the version's own, refs/downloads/VERSION):
uaro-graphics.zip, and uaro-graphics-dlss.zip and uaro-graphics-models.zip with the versions --dlss and --models name.
A withdrawn version (--withdraw, and the old file's withdrawn line) is offered the release even when that is older -
the way back from a bad release.

3.0.29-beta.47: the file's last section [sign] is an Ed25519 signature (OpenSSL's) of every byte before it; the settings
app takes no other (src/core/update_sign). The key is outside the repository: --key, else $UAGFX_SIGN_KEY, else KEY
below; its public half is kUpdateKey of src/core/update_keys.hpp.
"""
import argparse
import hashlib
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

MOST_EACH = 5  # 3.0.17-beta.1: [history] keeps 5 releases and 5 betas (the release is made on the branch beta)
MOST_HISTORY = 2 * MOST_EACH  # its lines (src/core/update_check.hpp kMostHistory)
FILES = {"package": "uaro-graphics.zip", "dlss": "uaro-graphics-dlss.zip", "models": "uaro-graphics-models.zip"}
VERSION = r"\d+\.\d+\.\d+(-[0-9A-Za-z.]+)?"
KEY = "/root/uagfx-keys/update-1.pem"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for part in iter(lambda: f.read(1 << 20), b""):
            h.update(part)
    return h.hexdigest()


def sections(text):
    """The sections of an update.ini: name -> its lines."""
    out, name = {}, None
    for line in text.splitlines():
        m = re.fullmatch(r"\s*\[([^\]]+)\]\s*", line)
        if m:
            name = m.group(1).strip().lower()
            out[name] = []
        elif name is not None and line.strip() and not line.strip().startswith(";"):
            out[name].append(line.strip())
    return out


def value(lines, key):
    for line in lines:
        k, _, v = line.partition("=")
        if k.strip().lower() == key:
            return v.strip()
    return ""


def openssl(*args):
    r = subprocess.run(("openssl",) + args, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if r.returncode:
        raise ValueError("openssl %s: %s" % (args[0], r.stderr.decode("utf-8", "replace").strip()[-200:]))
    return r.stdout


def signed(text, key):
    """The text with its [sign] section."""
    with tempfile.TemporaryDirectory() as d:
        body = Path(d) / "body"
        body.write_bytes(text.encode("ascii"))
        signature = openssl("pkeyutl", "-sign", "-inkey", str(key), "-rawin", "-in", str(body))
    if len(signature) != 64:
        raise ValueError("%s is not a key of Ed25519" % key)
    return text + "[sign]\r\nsig = " + signature.hex() + "\r\n"


def is_signed(text, public):
    """Whether the text's [sign] section is the signature of the rest by the key whose public half is `public` (32
    bytes)."""
    body, _, tail = text.rpartition("[sign]\r\nsig = ")
    if not re.fullmatch(r"[0-9a-f]{128}\r\n", tail) or (body and not body.endswith("\n")):
        return False
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        (d / "body").write_bytes(body.encode("ascii"))
        (d / "signature").write_bytes(bytes.fromhex(tail.strip()))
        (d / "key").write_bytes(bytes.fromhex("302a300506032b6570032100") + public)
        try:
            openssl("pkeyutl", "-verify", "-pubin", "-keyform", "DER", "-inkey", str(d / "key"), "-rawin", "-in",
                    str(d / "body"), "-sigfile", str(d / "signature"))
        except ValueError:
            return False
    return True


def write(release, version, ref, dlss=None, models=None, withdraw=(), key=None):
    """release/update.ini written (through a temporary file and a rename); its text."""
    if not re.fullmatch(VERSION, version):
        raise ValueError("%s is not a version" % version)
    if not re.fullmatch(r"[0-9a-f]{40}", ref):
        raise ValueError("%s is not a commit (40 lower-case hex digits)" % ref)
    release = Path(release)
    ini = release / "update.ini"
    old = sections(ini.read_text("ascii")) if ini.is_file() else {}
    withdrawn = value(old.get("release", []), "withdrawn").split() + list(withdraw)
    withdrawn = [v for i, v in enumerate(withdrawn) if v != version and v not in withdrawn[:i]]
    lines = ["; uaRO Graphics: the newest release of this branch, for the settings app (tools/release_ini.py)",
             "[release]", "format = 2", "version = " + version]
    if withdrawn:
        lines.append("withdrawn = " + " ".join(withdrawn))
    # 3.0.17-beta.1 (a rollback to a recent version): the old file's package first, then its history - the newest
    # first, a version once, never the one written now
    history = []
    old_package, old_version = old.get("package", []), value(old.get("release", []), "version")
    if old_version and value(old_package, "ref"):
        history.append(" ".join([old_version, value(old_package, "ref"), value(old_package, "size"),
                                 value(old_package, "sha256")]))
    history += [value(old.get("history", []), "v%d" % n) for n in range(1, MOST_HISTORY + 1)]
    kept, seen, counts = [], {version}, {True: 0, False: 0}
    for line in history:
        parts = line.split()
        if len(parts) == 4 and parts[0] not in seen and counts["-" in parts[0]] < MOST_EACH:
            seen.add(parts[0])
            counts["-" in parts[0]] += 1
            kept.append(line)
    for name, given in (("package", version), ("dlss", dlss), ("models", models)):
        if given is None:
            continue
        path = release / FILES[name]
        if not path.is_file():
            raise ValueError("no %s" % path)
        lines.append("[%s]" % name)
        if name != "package":
            lines.append("version = " + given)
        lines += ["ref = " + ref, "file = release/" + FILES[name], "size = %d" % path.stat().st_size,
                  "sha256 = " + sha256(path)]
    if kept:
        lines.append("[history]")
        lines += ["v%d = %s" % (n, line) for n, line in enumerate(kept[:MOST_HISTORY], 1)]
    text = signed("\r\n".join(lines) + "\r\n", key or os.environ.get("UAGFX_SIGN_KEY") or KEY)
    fd, tmp = tempfile.mkstemp(dir=str(release), prefix="update.ini.")
    with os.fdopen(fd, "wb") as f:
        f.write(text.encode("ascii"))
    os.chmod(tmp, 0o644)
    os.replace(tmp, ini)
    return text


def self_test():
    ref = "0dfe661d7f5f3eb871c5defcd398a543196dbfd8"
    with tempfile.TemporaryDirectory() as d:
        release = Path(d)
        os.environ["UAGFX_SIGN_KEY"] = key = str(release / "key.pem")  # a key of its own
        openssl("genpkey", "-algorithm", "ed25519", "-out", key)
        public = openssl("pkey", "-in", key, "-pubout", "-outform", "DER")[-32:]
        (release / FILES["package"]).write_bytes(b"PK package")
        (release / FILES["models"]).write_bytes(b"PK models")
        (release / "update.ini").write_text("[release]\r\nformat = 2\r\nversion = 3.0.0-beta.1\r\n"
                                            "withdrawn = 2.9.1\r\n", "ascii")
        text = write(release, "3.0.0-beta.2", ref, models="models-2 1", withdraw=["3.0.0-beta.1"])
        s = sections(text)
        top, package, models = s.get("release", []), s.get("package", []), s.get("models", [])
        ok = value(top, "format") == "2" and value(top, "version") == "3.0.0-beta.2" \
            and value(top, "withdrawn") == "2.9.1 3.0.0-beta.1" \
            and value(package, "ref") == ref and value(package, "file") == "release/uaro-graphics.zip" \
            and value(package, "size") == "10" \
            and value(package, "sha256") == hashlib.sha256(b"PK package").hexdigest() \
            and value(models, "version") == "models-2 1" \
            and value(models, "file") == "release/uaro-graphics-models.zip" and "dlss" not in s
        # 3.0.29-beta.47: signed whole - another version, a line after the signature, none: not ours
        ok = ok and is_signed(text, public) and (release / "update.ini").read_bytes() == text.encode("ascii") \
            and not is_signed(text.replace("beta.2", "beta.9"), public) \
            and not is_signed(text + "[package]\r\n", public) and not is_signed(text[:text.index("[sign]")], public) \
            and not is_signed(text, bytes(32))
        # 3.0.17-beta.1: the history - the old package goes first; the same version again adds nothing
        s2 = sections(write(release, "3.0.0-beta.3", ref))
        hist = s2.get("history", [])
        ok = ok and value(hist, "v1").split()[:2] == ["3.0.0-beta.2", ref] and len(hist) == 1
        s3 = sections(write(release, "3.0.0-beta.3", ref))
        ok = ok and [value(s3.get("history", []), "v1")] == [value(hist, "v1")] and len(s3.get("history", [])) == 1
        for n in range(4, 12):
            s4 = sections(write(release, "3.0.0-beta.%d" % n, ref))
        ok = ok and len(s4.get("history", [])) == MOST_EACH \
            and value(s4["history"], "v1").split()[0] == "3.0.0-beta.10"
        # a release over those betas keeps them; the next betas keep the release
        sections(write(release, "3.0.0", ref))
        for n in range(1, 8):
            s5 = sections(write(release, "3.0.1-beta.%d" % n, ref))
        names = [value(s5["history"], "v%d" % n).split()[0] for n in range(1, MOST_HISTORY + 1)
                 if value(s5["history"], "v%d" % n)]
        ok = ok and "3.0.0" in names and sum("-" in v for v in names) == MOST_EACH
        for bad in (("3.0", ref), ("3.0.0", ref[:39]), ("3.0.0", ref.upper())):
            try:
                write(release, bad[0], bad[1])
                ok = False
            except ValueError:
                pass
        try:
            write(release, "3.0.0", ref, dlss="streamline 2.14.1")  # no DLSS zip there
            ok = False
        except ValueError:
            pass
        try:
            write(release, "3.0.0", ref, key=str(release / "none.pem"))  # no key: nothing unsigned is written
            ok = False
        except ValueError:
            pass
    print("OK: release_ini.py writes update.ini format 2, signed" if ok else "FAIL: release_ini.py's update.ini")
    return 0 if ok else 1


def main(argv):
    if argv == ["--self-test"]:
        return self_test()
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("release")
    p.add_argument("version")
    p.add_argument("ref")
    p.add_argument("--dlss")
    p.add_argument("--models")
    p.add_argument("--withdraw", nargs="+", default=[])
    p.add_argument("--key")
    a = p.parse_args(argv)
    try:
        sys.stdout.write(write(a.release, a.version, a.ref, a.dlss, a.models, a.withdraw, a.key))
    except ValueError as e:
        print("FAIL: %s" % e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
