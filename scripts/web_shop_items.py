#!/usr/bin/env python3
"""Prepares the pictures of the web shop (src/web/shop.js) from those of OpenMU's admin panel.

    python3 scripts/web_shop_items.py <from> <to>

<from> is a copy of OpenMU's wwwroot/_content/MUnique.OpenMU.Web.ItemEditor/img/items (item_<group>_<number>_<level>
[_a|_e].png, e.g. with `docker exec openmu-startup tar -C /app/wwwroot/_content/MUnique.OpenMU.Web.ItemEditor/img/items
-cf - . | tar -xf - -C <from>`). Each picture is written to <to> with the same name and without the transparent margin
around the item, which in OpenMU's pictures is often most of the picture: trimmed, the item fills the shop's slot. <to>
then goes beside the page as shop-items/. Needs Pillow.
"""
import argparse
from pathlib import Path

from PIL import Image

# Alpha up to this counts as transparent: the edges of the renders carry a faint haze.
ALPHA_THRESHOLD = 8
# Pixels kept around the item, so that its glow isn't cut.
PADDING = 2


def trim(source: Path, target: Path) -> None:
    with Image.open(source) as opened:
        image = opened.convert("RGBA")
    box = image.getchannel("A").point(lambda alpha: 255 if alpha > ALPHA_THRESHOLD else 0).getbbox()
    if box:
        left, top, right, bottom = box
        image = image.crop((max(0, left - PADDING), max(0, top - PADDING),
                            min(image.width, right + PADDING), min(image.height, bottom + PADDING)))
    image.save(target, optimize=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("source", type=Path, help="folder with OpenMU's item pictures")
    parser.add_argument("target", type=Path, help="folder to write the trimmed pictures to (shop-items/)")
    arguments = parser.parse_args()
    arguments.target.mkdir(parents=True, exist_ok=True)
    count = 0
    for source in sorted(arguments.source.glob("item_*.png")):
        trim(source, arguments.target / source.name)
        count += 1
    print(f"{count} pictures in {arguments.target}")


if __name__ == "__main__":
    main()
