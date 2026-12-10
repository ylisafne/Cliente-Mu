#!/usr/bin/env python3
"""Writes the browser build's version beside the page: a hash of Main.js and Main.wasm.

    python3 scripts/web_build_version.py <folder beside the page>

The page (src/web/index.html) loads Main.js?v=<version> and Main.wasm?v=<version>. Main.js can be kept by the browser
and by a proxy for hours while Main.wasm is fetched again, and a Main.js of another build with this Main.wasm fails at
its first call ("ASM_CONSTS[emAsmAddr] is not a function"); with the version in their urls both always come from the
same build. The file is main-version.txt, one line.
"""
import hashlib
import sys
from pathlib import Path

VERSION_FILE = "main-version.txt"
PROGRAM_FILES = ("Main.js", "Main.wasm")
VERSION_CHARS = 16


def build_version(folder):
    digest = hashlib.sha1()
    for name in PROGRAM_FILES:
        digest.update((folder / name).read_bytes())
    return digest.hexdigest()[:VERSION_CHARS]


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    folder = Path(argv[1])
    version = build_version(folder)
    (folder / VERSION_FILE).write_text(version + "\n", encoding="utf-8", newline="\n")
    print(f"{VERSION_FILE}: {version}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
