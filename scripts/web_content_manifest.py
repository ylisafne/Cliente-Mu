#!/usr/bin/env python3
"""Writes the browser build's content manifest: every file the page may read, with its size.

    python3 scripts/web_content_manifest.py <folder beside the page>

The browser build reads its content from the web server, one file at a time (Core/Content/Adapters/
ContentSourceHttp.cpp), and learns which files exist from <folder>/content-manifest.txt: one "<size>\\t<path>" line
per file, the path relative with '/', sorted. The build's own files (the page, Main.js, Main.wasm) are left out.
"""
import sys
from pathlib import Path

MANIFEST = "content-manifest.txt"
# The page and the program, not content.
SKIPPED_NAMES = {MANIFEST, "content-preload.txt", "content-packs.json", "main-version.txt", "index.html", "Main.js", "Main.wasm", "Main.html", "Main.worker.js", "Main.map"}
# Build leftovers. Not ".map": the maps' terrain layers are .map files (Data/World1/EncTerrain1.map); the linker's map
# is Main.map, by name above.
SKIPPED_SUFFIXES = {".a", ".stamp"}
# The content packs (scripts/web_content_packs.py) hold copies of content files, not content of their own.
SKIPPED_FOLDERS = {"packs"}


def content_files(folder):
    for path in sorted(folder.rglob("*")):
        if not path.is_file() or path.name in SKIPPED_NAMES or path.suffix in SKIPPED_SUFFIXES:
            continue
        relative = path.relative_to(folder)
        if relative.parts[0] in SKIPPED_FOLDERS:
            continue
        yield relative.as_posix(), path.stat().st_size


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    folder = Path(argv[1])
    lines = [f"{size}\t{path}\n" for path, size in content_files(folder)]
    target = folder / MANIFEST
    text = "".join(lines)
    if not target.exists() or target.read_text(encoding="utf-8") != text:
        target.write_text(text, encoding="utf-8", newline="\n")
    print(f"{MANIFEST}: {len(lines)} files")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
