"""Draw the glyphs used in texts as font/glyph_E2.png: U+E200 C4, U+E201 explosion, U+E202 skull (headshot), U+E203 knife,
U+E204 feather (the shop), U+E205..E207 the signal bars of the ping, and from U+E210 the weapon icons of the kill feed.

Usage (from the repository root): python tools/rp/gen_glyphs.py [resource_pack_dir]   (default: packs/resource_pack)
A glyph page is a 16 x 16 grid of 16 px cells. Vanilla uses the pages E0 and E1; E2 is free. Bigger cells would be drawn
bigger, not sharper. Own drawings, no external material; the weapon icons are made from the pack's item pictures
(textures/items/, so after gen_guns.py and gen_item_models.py). Requires Pillow. The codes are used by KillFeed.cpp,
Sidebar.cpp (PingText.h), zh_TW.cpp and PlayerDeathHandler.cpp.
"""
import sys
from pathlib import Path

from PIL import Image, ImageChops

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

# U+E204, "take the feather" of the buying phase
FEATHER = """
................
..........kkkk..
........kkwwwwk.
.......kwwwwWwk.
......kwwwwWwwk.
.....kwwwwWwwwk.
....kWwwwWwwwk..
....kwwwWwwkk...
...kwwwWwwwk....
...kWwWwwwk.....
...kwWwwkk......
...kWwkk........
..kHkk..........
..kHk...........
.kHk............
.kk.............
"""

GLYPHS = [C4, EXPLOSION, SKULL, KNIFE, FEATHER]

# U+E205..E207: the ping in front of its number, with 1, 2 and 4 of 4 bars lit. White, the colour code of the text tints them.
PING_LIT = (1, 2, 4)
PING_ON, PING_OFF = (255, 255, 255, 255), (85, 85, 85, 255)


def ping_bars(lit):
    cell = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
    for bar in range(4):
        cell.paste(PING_ON if bar < lit else PING_OFF, (3 * bar, 11 - 3 * bar, 3 * bar + 2, 14))
    return cell


# The weapons of the kill feed: id -> (first code, number of cells). Must match kFeedIcons in KillFeed.cpp (scripts/check.py).
WEAPON_ICONS = {
    "glock17": (0xE210, 2),
    "usp_s": (0xE212, 3),
    "deagle": (0xE215, 2),
    "skorpion": (0xE217, 2),
    "ump45": (0xE219, 2),
    "p90": (0xE21B, 3),
    "sawed_off": (0xE21E, 3),
    "ak47": (0xE221, 3),
    "m4a4": (0xE224, 3),
    "mdr": (0xE227, 3),
    "sg200": (0xE22A, 3),
    "m249": (0xE22D, 3),
    "ssg08": (0xE230, 3),
    "awp": (0xE233, 3),
    "knife": (0xE236, 2),
    "fragmentation": (0xE238, 1),
    "incendiary_grenade": (0xE239, 1),
    "flashbang": (0xE23A, 1),
    "smoke_grenade": (0xE23B, 1),
}
GRENADES = ("fragmentation", "incendiary_grenade", "flashbang", "smoke_grenade")


def weapon_icon(weapon, wide, high=14):
    """The item picture, turned level with the muzzle to the right and brightened for a dark background."""
    name = f"grenade/{weapon}_item" if weapon in GRENADES else weapon if weapon == "knife" else f"gun/{weapon}"
    image = Image.open(RP / "textures" / "items" / f"{name}.png").convert("RGBA")
    # the colour of what cannot be seen must not get into the edges when turning
    alpha = image.getchannel("A")
    image = Image.merge("RGBA", [ImageChops.multiply(c, alpha) for c in image.split()[:3]] + [alpha])
    if name.startswith("gun/"):  # they point to the upper left
        image = image.rotate(45, Image.BICUBIC, expand=True).transpose(Image.FLIP_LEFT_RIGHT)
    if weapon == "knife":
        image = image.rotate(-45, Image.BICUBIC, expand=True)
    image = image.crop(image.getchannel("A").point(lambda v: 255 * (v > 40)).getbbox())
    scale = min(wide / image.width, high / image.height)
    image = image.resize((max(1, round(image.width * scale)), max(1, round(image.height * scale))), Image.BOX)
    out = Image.new("RGBA", image.size, (0, 0, 0, 0))
    for x in range(image.width):
        for y in range(image.height):
            *color, a = image.getpixel((x, y))
            if a < 100:
                continue
            color = [min(255, c * 255 // a) for c in color]
            bright = (255 / max(*color, 24)) ** 0.5  # or a dark gun is lost on a dark box
            out.putpixel((x, y), (*(round(c * bright) for c in color), 255))
    return out.crop(out.getbbox())

page = Image.new("RGBA", (CELL * 16, CELL * 16), (0, 0, 0, 0))
for index, drawing in enumerate(GLYPHS):
    rows = drawing.split()
    assert len(rows) == CELL and all(len(row) == CELL for row in rows), f"glyph {index}: not {CELL} x {CELL}"
    for y, row in enumerate(rows):
        for x, char in enumerate(row):
            if char != ".":
                rgb = tuple(int(COLORS[char][i : i + 2], 16) for i in (1, 3, 5))
                page.putpixel((index % 16 * CELL + x, index // 16 * CELL + y), (*rgb, 255))



def put(code, cell):
    index = code - 0xE200
    page.paste(cell, (index % 16 * CELL, index // 16 * CELL))


for number, lit in enumerate(PING_LIT):
    put(0xE205 + number, ping_bars(lit))

code = 0xE210
for weapon, (first, cells) in WEAPON_ICONS.items():
    icon = weapon_icon(weapon, min(cells, 3) * CELL)
    # The parts are separate characters: they join only when the picture touches the borders of the cells, without a gap.
    empty = [x for x in range(icon.width) if not icon.crop((x, 0, x + 1, icon.height)).getbbox()]
    assert not empty, f"{weapon}: empty columns {empty}"
    assert (first, cells) == (code, (icon.width + CELL - 1) // CELL), f"{weapon}: {icon.width} px wide, from U+{code:X}"
    strip = Image.new("RGBA", (cells * CELL, CELL), (0, 0, 0, 0))
    strip.paste(icon, (0, (CELL - icon.height) // 2))
    for part in range(cells):
        put(code + part, strip.crop((part * CELL, 0, (part + 1) * CELL, CELL)))
    code += cells

target = RP / "font" / "glyph_E2.png"
target.parent.mkdir(parents=True, exist_ok=True)
page.save(target)
print(target)
