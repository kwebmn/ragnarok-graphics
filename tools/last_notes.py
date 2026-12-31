#!/usr/bin/env python3
"""The notes of "What is new" that go into the package (3.0.29-beta.47, the audit's task 13): dist/TEST.<lang>.md keep
every version since the first, 5.5 MB; the package has the last five releases' with their betas' and what is newer - all
that a player of the release before them has not seen, and all the versions a rollback offers.

  last_notes.py FROM TO    TEST.en.md, TEST.uk.md and TEST.ru.md of the folder FROM, shortened, into TO
  last_notes.py --self-test
"""
import re
import sys
from pathlib import Path

RELEASES = 5
HEAD = "# uaRO Graphics "


def last(text, releases=RELEASES):
    keep, seen = [], 0
    for part in re.split(r"(?m)^(?=# )", text):  # the newest first: a release, under it its betas
        head = part.split("\n", 1)[0]
        if head.startswith(HEAD) and "-" not in head[len(HEAD):].split(" ", 1)[0]:
            seen += 1
        if seen > releases:
            break
        keep.append(part)
    return "".join(keep).rstrip("\n") + "\n"


def self_test():
    versions = ["2.0.1-beta.2", "2.0.1-beta.1", "2.0.0", "2.0.0-beta.1", "1.1.0", "1.1.0-beta.3", "1.0.0"]
    text = "\n".join("%s%s — what's new · 2026-12-31\n\n- a point\n" % (HEAD, v) for v in versions)
    got = [re.match(r"\S+", p[len(HEAD):]).group(0) for p in re.split(r"(?m)^(?=# )", last(text, 2)) if p]
    if got != versions[:6] or last(text, 9) != text or last(text, 1).count(HEAD) != 4:
        sys.exit("FAIL: last_notes.py keeps %s" % got)
    print("OK: last_notes.py keeps the last releases with their betas")


def main(source, to):
    for lang in ("en", "uk", "ru"):
        name = "TEST.%s.md" % lang
        text = (Path(source) / name).read_text(encoding="utf-8")
        short = last(text)
        (Path(to) / name).write_bytes(short.encode("utf-8"))
        print("%s: %d of %d versions, %d KB of %d" % (name, short.count("\n" + HEAD) + 1, text.count("\n" + HEAD) + 1,
                                                      len(short.encode()) >> 10, len(text.encode()) >> 10))


if __name__ == "__main__":
    if sys.argv[1:] == ["--self-test"]:
        self_test()
    elif len(sys.argv) == 3:
        main(*sys.argv[1:])
    else:
        sys.exit(__doc__)
