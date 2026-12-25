"""Draw the icons used in texts (kill feed) as font/glyph_E2.png: U+E200 C4, U+E201 explosion, U+E202 skull (headshot).

Usage (from the repository root): python tools/rp/gen_glyphs.py [resource_pack_dir]   (default: packs/resource_pack)
A glyph page is a 16 x 16 grid of 16 px cells. Vanilla uses the pages E0 and E1; E2 is free. Bigger cells would be drawn
bigger, not sharper. Own drawings, no external material. Requires Pillow. The codes are used in PlayerDeathHandler.cpp.
"""
import sys
from pathlib import Path

from PIL import Image

RP = Path(sys.argv[1] if len(sys.argv) > 1 else "packs/resource_pack")
CELL = 16

COLORS = {
    "k": "#1c1a18",  # outline
    "b": "#a08a68", "B": "#7a6749",  # C4 body
    "g": "#2f5a48",  # C4 panel
    "l": "#d2e61e",  # C4 display
    "w": "#ffffff", "W": "#c9c9c9",  # keys, bone
    "r": "#ff3b30",  # wire
    "K": "#8a8f98", "G": "#7a7f88", "H": "#565b63",  # knife: guard, grip
    "o": "#ff8a1c", "O": "#e2491b", "y": "#ffd83a",  # fire
}

C4 = """
................
...kkk....kkk...
...krk....krk...
..kkkkkkkkkkkk..
..kbbbbbbbbbBk..
..kbggggggggBk..
..kbgllllllgBk..
..kbgllllllgBk..
..kbggggggggBk..
..kbgwgwgwggBk..
..kbggggggggBk..
..kbgwgwgwggBk..
..kbggggggggBk..
..kBBBBBBBBBBk..
..kkkkkkkkkkkk..
................
"""

EXPLOSION = """
.......O........
..O....O.....O..
..OO..OoO...OO..
...OoOOoO.OoO...
...OoooooOooO...
....OoyyoooO....
.OOOooyyyyoo....
OoooyyywwyyooOO.
.OOoyywwwwyyoooO
...ooyywwyyooOO.
...OooyyyyooO...
..OooooyyoooO...
..OoOOooooOooO..
.OO...OoO..OOO..
.O....OoO.....O.
.......O........
"""

SKULL = """
................
....kkkkkkkk....
...kwwwwwwwwk...
..kwwwwwwwwwWk..
..kwwwwwwwwwWk..
..kwwwwwwwwwWk..
..kwkkkwwkkkWk..
..kwkkkwwkkkWk..
..kwkkkwwkkkWk..
..kwwwwkkwwwWk..
...kwwwkkwwWk...
....kwwwwwWk....
....kwkwkwkk....
....kwkwkwkk....
.....kkkkkk.....
................
"""

# U+E203, kills with the knife
KNIFE = """
.............kkk
...........kkwwk
..........kwwwwk
.........kwwwwwk
........kwwwwwk.
.......kwwwwwWk.
...kk.kwwwwwWk..
...kKkwwwwwWk...
....kKkwwwWk....
....kGKkwWk.....
...kGHGKkk......
..kGHGHkKk......
.kGHGHk.kk......
.kHGHk..........
.kkHk...........
...k............
"""

GLYPHS = [C4, EXPLOSION, SKULL, KNIFE]

page = Image.new("RGBA", (CELL * 16, CELL * 16), (0, 0, 0, 0))
for index, drawing in enumerate(GLYPHS):
    rows = drawing.split()
    assert len(rows) == CELL and all(len(row) == CELL for row in rows), f"glyph {index}: not {CELL} x {CELL}"
    for y, row in enumerate(rows):
        for x, char in enumerate(row):
            if char != ".":
                rgb = tuple(int(COLORS[char][i : i + 2], 16) for i in (1, 3, 5))
                page.putpixel((index % 16 * CELL + x, index // 16 * CELL + y), (*rgb, 255))

target = RP / "font" / "glyph_E2.png"
target.parent.mkdir(parents=True, exist_ok=True)
page.save(target)
print(target)
