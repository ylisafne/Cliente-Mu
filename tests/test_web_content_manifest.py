"""scripts/web_content_manifest.py: which files of the folder beside the page the browser build may read."""

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))
import web_content_manifest as manifest


class ContentFilesTest(unittest.TestCase):
    def listed(self, files):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            for name in files:
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b"x")
            return [path for path, _ in manifest.content_files(root)]

    def test_terrain_layers_are_content(self):
        # Every map's terrain layers are a .map file: without them each map loads as bare grass.
        self.assertIn("Data/World1/EncTerrain1.map", self.listed(["Data/World1/EncTerrain1.map"]))

    def test_build_files_are_left_out(self):
        listed = self.listed(["Main.js", "Main.wasm", "Main.map", "index.html", "libMuClient.a", "Data/Item/Sword.bmd"])
        self.assertEqual(listed, ["Data/Item/Sword.bmd"])


if __name__ == "__main__":
    unittest.main()
