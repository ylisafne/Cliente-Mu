"""scripts/web_content_packs.py: each map's files, and the start's, as one compressed download."""

import gzip
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))
import web_content_manifest as manifest
import web_content_packs as packs


def unpack(data):
    """[[path, bytes], ...] of a pack file's bytes, read as the page reads them (src/web/index.html, unpackChunk)."""
    raw = gzip.decompress(data)
    assert raw[:4] == packs.MAGIC
    (header_length,) = struct.unpack("<I", raw[4:8])
    offset = 8 + header_length
    files = []
    for path, size in json.loads(raw[8:offset]):
        files.append([path, raw[offset:offset + size]])
        offset += size
    return files


class PacksTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)

    def tearDown(self):
        self.temporary.cleanup()

    def write(self, name, data):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def build(self):
        self.assertEqual(manifest.main(["", str(self.root)]), 0)
        self.assertEqual(packs.main(["", str(self.root)]), 0)
        return json.loads((self.root / packs.INDEX).read_text(encoding="utf-8"))["packs"]

    def test_a_map_pack_holds_its_listed_files_by_their_stored_names(self):
        # The lists name files in lower case; the pack names them as the manifest does, as the game asks for them.
        self.write("Data/Object1/Tree01.bmd", b"tree")
        self.write("Data/World1/EncTerrain1.map", b"terrain")
        self.write("Data/Maps/Files/Map0.json",
                   json.dumps({"files": ["data/object1/tree01.bmd", "data/world1/encterrain1.map", "data/gone.bmd"]})
                   .encode())
        index = self.build()
        chunk = (self.root / index["map0"][0]["url"]).read_bytes()
        self.assertEqual(unpack(chunk), [["Data/Object1/Tree01.bmd", b"tree"], ["Data/World1/EncTerrain1.map", b"terrain"]])
        self.assertEqual(index["map0"][0]["bytes"], len(chunk))

    def test_maps_with_the_same_files_share_one_pack(self):
        self.write("Data/World12/EncTerrain12.map", b"castle")
        for number in (11, 12):
            self.write(f"Data/Maps/Files/Map{number}.json", b'{"files": ["data/world12/encterrain12.map"]}')
        index = self.build()
        self.assertEqual(index["map11"], index["map12"])

    def test_the_shared_pack_is_the_preload_list(self):
        self.write("Data/Local/Text.txt", b"hello")
        self.write("Data/Item/Sword.bmd", b"sword")
        self.write("content-preload.txt", b"Data/Local/Text.txt\n")
        index = self.build()
        files = unpack((self.root / index["shared"][0]["url"]).read_bytes())
        self.assertEqual(files, [["Data/Local/Text.txt", b"hello"]])

    def test_the_monsters_pack_holds_what_no_map_brings(self):
        self.write("Data/Monster/Monster01.bmd", b"bull")
        self.write("Data/Monster/Monster99.bmd", b"invader")
        self.write("Data/Maps/Files/Map0.json", b'{"files": ["data/monster/monster01.bmd"]}')
        self.write("Data/Maps/Files/Monsters.json",
                   b'{"1": ["data/monster/monster01.bmd"], "99": ["data/monster/monster99.bmd"]}')
        index = self.build()
        files = unpack((self.root / index["monsters"][0]["url"]).read_bytes())
        self.assertEqual(files, [["Data/Monster/Monster99.bmd", b"invader"]])

    def test_the_audio_pack_holds_the_music_the_start_does_not(self):
        self.write("Data/Music/Aida.ogg", b"aida")
        self.write("Data/Sound/eBlood.wav", b"blood")
        self.write("content-preload.txt", b"Data/Sound/eBlood.wav\n")
        index = self.build()
        files = unpack((self.root / index["audio"][0]["url"]).read_bytes())
        self.assertEqual(files, [["Data/Music/Aida.ogg", b"aida"]])

    def test_packs_are_not_content_and_old_ones_are_removed(self):
        self.write("Data/World1/EncTerrain1.map", b"one")
        self.write("Data/Maps/Files/Map0.json", b'{"files": ["data/world1/encterrain1.map"]}')
        old_url = self.build()["map0"][0]["url"]
        self.write("Data/World1/EncTerrain1.map", b"two")
        new_url = self.build()["map0"][0]["url"]
        self.assertNotEqual(old_url, new_url)
        self.assertFalse((self.root / old_url).exists())
        listed = [path for path, _ in manifest.content_files(self.root)]
        self.assertFalse(any(path.startswith("packs/") or path == packs.INDEX for path in listed))


if __name__ == "__main__":
    unittest.main()
