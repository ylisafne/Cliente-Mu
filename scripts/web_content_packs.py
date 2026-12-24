#!/usr/bin/env python3
"""Writes the browser build's content packs: each map's files, and the files the page downloads before the game
starts, as one compressed file each, so that the page fetches a map with one request instead of hundreds.

    python3 scripts/web_content_packs.py <folder beside the page>

Over the internet each request costs a round trip to the server (most of a second behind a proxy that does not cache
the game's files), whatever its size, so a map of 300 small files took tens of seconds to arrive one file at a time.

Run after scripts/web_content_manifest.py. It writes:
- packs/<pack>-<hash>.bin: a gzip stream of "MUPK", the header's length (4 bytes, little endian), the header (UTF-8
  JSON, [[path, size], ...]) and the files' bytes one after another. The hash is of the files, so a pack whose files
  did not change keeps its name (and the browser's and the proxy's copies) and is not compressed again;
- content-packs.json: {"packs": {"<pack>": [{"url": ..., "bytes": <compressed size>}, ...]}}, the chunks of each pack.

The packs are "shared" (content-preload.txt, in chunks of about SHARED_CHUNK_BYTES so the page fetches them at once),
"map<n>" (Data/Maps/Files/Map<n>.json) and "monsters" (the files of Data/Maps/Files/Monsters.json that no other pack
holds: the monsters a server spawns outside their maps) and "audio" (the music and sounds no other pack holds). src/web/index.html reads them; a file no pack holds is still fetched on
its own. Pack files that are no longer named are removed.
"""
import gzip
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

PACKS_FOLDER = "packs"
INDEX = "content-packs.json"
MANIFEST = "content-manifest.txt"
PRELOAD = "content-preload.txt"
MAP_LISTS = "Data/Maps/Files"
MONSTER_LIST = "Monsters.json"
MONSTERS_PACK = "monsters"
AUDIO_PACK = "audio"
AUDIO_FOLDERS = ("Data/Music/", "Data/Sound/")
MAP_LIST_NAME = re.compile(r"^Map(\d+)\.json$", re.IGNORECASE)
MAGIC = b"MUPK"
SHARED_PACK = "shared"
# About this many bytes of files in each chunk of the shared pack: a few chunks download at once, and each shows on the
# loader's progress as it arrives.
SHARED_CHUNK_BYTES = 24 * 1048576
COMPRESS_LEVEL = 6
HASH_CHARS = 16


def read_manifest(folder):
    """The stored path of each content file by its lower case spelling, as the lists name files."""
    stored = {}
    for line in (folder / MANIFEST).read_text(encoding="utf-8").splitlines():
        size, tab, path = line.partition("\t")
        if tab:
            stored[path.lower()] = path
    return stored


def resolve(paths, stored):
    """The stored paths of `paths` that are content, once each, in order."""
    seen = set()
    resolved = []
    for path in paths:
        found = stored.get(path.strip().lower())
        if found and found not in seen:
            seen.add(found)
            resolved.append(found)
    return resolved


def chunked(paths, folder, limit):
    """`paths` in runs of about `limit` bytes."""
    chunks, current, size = [], [], 0
    for path in paths:
        current.append(path)
        size += (folder / path).stat().st_size
        if size >= limit:
            chunks.append(current)
            current, size = [], 0
    if current:
        chunks.append(current)
    return chunks


def pack_lists(folder, stored):
    """{pack name: [chunk, ...]}, each chunk a list of stored paths."""
    packs = {}
    preload = folder / PRELOAD
    if preload.exists():
        shared = resolve(preload.read_text(encoding="utf-8").splitlines(), stored)
        if shared:
            packs[SHARED_PACK] = chunked(shared, folder, SHARED_CHUNK_BYTES)
    lists = folder / MAP_LISTS
    for list_file in sorted(lists.glob("*.json")) if lists.is_dir() else []:
        match = MAP_LIST_NAME.match(list_file.name)
        if not match:
            continue
        files = resolve(json.loads(list_file.read_text(encoding="utf-8")).get("files", []), stored)
        if files:
            packs[f"map{int(match.group(1))}"] = [files]
    monsters = monster_files(lists / MONSTER_LIST, stored, packs)
    if monsters:
        packs[MONSTERS_PACK] = [monsters]
    audio = audio_files(stored, packs)
    if audio:
        packs[AUDIO_PACK] = [audio]
    return packs


def audio_files(stored, packs):
    """The stored paths of the music and sounds that none of `packs` holds."""
    held = {path for chunks in packs.values() for chunk in chunks for path in chunk}
    return sorted(path for path in stored.values() if path.startswith(AUDIO_FOLDERS) and path not in held)


def monster_files(list_file, stored, packs):
    """The stored paths of the monsters' files that none of `packs` holds."""
    if not list_file.is_file():
        return []
    held = {path for chunks in packs.values() for chunk in chunks for path in chunk}
    listed = [path for files in json.loads(list_file.read_text(encoding="utf-8")).values() if isinstance(files, list)
              for path in files]
    return sorted(path for path in resolve(listed, stored) if path not in held)


def write_chunk(folder, name, paths, written):
    """Writes one chunk unless a file with its contents is there already: its url, relative to the folder. `written`
    holds the url of each chunk written so far by its hash: maps with the same files (Blood Castle's levels) share one."""
    contents = [(folder / path).read_bytes() for path in paths]
    header = json.dumps([[path, len(data)] for path, data in zip(paths, contents)], separators=(",", ":")).encode()
    digest = hashlib.sha1(header)
    for data in contents:
        digest.update(data)
    hash_text = digest.hexdigest()[:HASH_CHARS]
    if hash_text in written:
        return written[hash_text]
    url = f"{PACKS_FOLDER}/{name}-{hash_text}.bin"
    written[hash_text] = url
    target = folder / url
    if not target.exists():
        raw = b"".join([MAGIC, struct.pack("<I", len(header)), header, *contents])
        target.parent.mkdir(parents=True, exist_ok=True)
        partial = target.with_suffix(".partial")
        partial.write_bytes(gzip.compress(raw, compresslevel=COMPRESS_LEVEL, mtime=0))
        partial.replace(target)
    return url


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    folder = Path(argv[1])
    stored = read_manifest(folder)
    index = {}
    written = {}
    for name, chunks in pack_lists(folder, stored).items():
        suffixes = [""] if len(chunks) == 1 else [str(number) for number in range(len(chunks))]
        index[name] = []
        for suffix, paths in zip(suffixes, chunks):
            url = write_chunk(folder, name + suffix, paths, written)
            index[name].append({"url": url, "bytes": (folder / url).stat().st_size})
    # The index first, then the packs it no longer names: a page never finds an index naming a pack that is gone.
    # Bytes, not text, for the "\n" line ends with any Python 3 (write_text has no newline before 3.10).
    named = {chunk["url"] for chunks in index.values() for chunk in chunks}
    data = (json.dumps({"packs": index}, indent=1, sort_keys=True) + "\n").encode("utf-8")
    target = folder / INDEX
    if not target.exists() or target.read_bytes() != data:
        partial = target.with_suffix(".partial")
        partial.write_bytes(data)
        partial.replace(target)
    for old in (folder / PACKS_FOLDER).glob("*") if (folder / PACKS_FOLDER).is_dir() else []:
        if old.is_file() and f"{PACKS_FOLDER}/{old.name}" not in named:
            old.unlink()
    total = sum((folder / url).stat().st_size for url in named)
    print(f"{INDEX}: {len(index)} packs, {len(named)} files, {total / 1048576:.1f} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
