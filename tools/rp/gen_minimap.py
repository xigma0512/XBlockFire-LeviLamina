"""Draw the minimap pictures (textures/ui/xbf_minimap/) from the world itself: the area a player can walk to from the
spawns, shaded by height, with the bomb sites (redstone blocks under the floor) in red.

Every picture shows a square of the world as long as the longest side of that area, the shorter side centred (so the
square can start half way through a block), with the margin of the HUD panel around it.

Usage: python tools/rp/gen_minimap.py <copy of worlds/<name>/db> [resource_pack_dir]
Needs `pip install amulet-leveldb numpy pillow`. Prints the MinimapArea of every map for src/xbf/game/settings/GameMaps.cpp.
"""
import math
import re
import sys
from collections import deque
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

from bedrock_world import load

# id: spawn blocks (from GameMaps.cpp) the walkable area is searched from
MAPS = {0: [(130, 86, 28), (178, 86, -16)],
        2: [(1019, 81, -6), (992, 75, 83)], 3: [(2007, 86, 0), (2054, 90, 118)],
        4: [(3030, 79, -209), (2978, 75, -303)], 5: [(4156, 71, 1), (4033, 71, -25)]}
RADIUS = 128  # blocks around the spawns that are read
CELLS = 64    # Minimap::SIZE
MARGIN = 2    # cells around the square (the HUD control shows CELLS + 2 * MARGIN of them)
PANEL = CELLS + 2 * MARGIN
LARGEST = 720  # texture pixels of a picture, at most (a pixel of rounding aside)
OUTLINE = 3 / 544  # thickness of the outline, as a part of the picture
DIRECTIONS = 12

PASSABLE = re.compile(r"^(air|light_block.*|.*carpet|.*button|.*banner|.*sign|frame|vine|torch|tripwire_hook|.*fern"
                      r"|short_grass|tall_grass|.*dry_grass|.*bush|leaf_litter|wildflowers|pink_petals|small_dripleaf_block"
                      r"|.*coral_fan|.*coral_wall_fan|glow_lichen|resin_clump|cave_vines.*|redstone_wire|.*rail|.*candle"
                      r"|snow_layer|lever|.*pressure_plate|end_rod|ladder|flower_pot|.*door)$")
TALL = re.compile(r"(fence|wall$|barrier)")  # cannot be jumped onto
CLIMB = {"ladder", "vine"}
MAX_DROP = 12


def walkable(blocks, names, starts):
    """{(x, z): floor height} of every column that can be reached on foot, with the height it is reached at first."""
    solid = np.array([not PASSABLE.match(n) for n in names])[blocks]
    tall = np.array([bool(TALL.search(n)) for n in names])[blocks]
    climb = np.array([n in CLIMB for n in names])[blocks]
    size_x, size_z, _ = blocks.shape

    def free(x, z, y):
        return not solid[x, z, y] and not solid[x, z, y + 1]

    queue, seen, height = deque(), set(), {}
    for x, y, z in starts:
        while not solid[x, z, y - 1]:
            y -= 1
        queue.append((x, z, y))
        seen.add((x, z, y))
    while queue:
        x, z, y = queue.popleft()
        height.setdefault((x, z), y)
        steps = [(x, z, y + 1)] if climb[x, z, y] and free(x, z, y + 1) else []
        for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            a, b = x + dx, z + dz
            assert 0 <= a < size_x and 0 <= b < size_z, "the walkable area is not closed (or RADIUS is too small)"
            if free(a, b, y):
                floor = y
                while floor > 1 and not solid[a, b, floor - 1] and not climb[a, b, floor - 1]:
                    floor -= 1
                if y - floor < MAX_DROP:
                    steps.append((a, b, floor))
            elif solid[a, b, y] and not tall[a, b, y] and free(a, b, y + 1) and not solid[x, z, y + 2]:
                steps.append((a, b, y + 1))
        for step in steps:
            if step not in seen:
                seen.add(step)
                queue.append(step)
    return height


def square(columns):
    """(north-west corner, side length) of the square of the world that is shown: the MinimapArea of the map."""
    low = [min(c[i] for c in columns) for i in (0, 1)]
    high = [max(c[i] for c in columns) + 1 for i in (0, 1)]
    blocks = max(h - l for h, l in zip(high, low))
    return [(l + h - blocks) / 2 for l, h in zip(low, high)], blocks


def layout(columns):
    """(picture size, pixels per block, pixel of the west and north edge of the area).

    The square lies MARGIN / PANEL of the picture inside every edge and a block is a whole number of pixels, so the
    edges are off by less than one texture pixel.
    """
    origin, blocks = square(columns)
    px = int(LARGEST * CELLS / PANEL // blocks)
    if px < 1:
        raise ValueError(f"a square of {blocks} blocks does not fit a picture of {LARGEST} px")
    size = round(blocks * px * PANEL / CELLS)
    low = [min(c[i] for c in columns) for i in (0, 1)]
    return size, px, [round(size * MARGIN / PANEL + (low[i] - origin[i]) * px) for i in (0, 1)]


def draw_map(height, sites):
    size, px, start = layout(height)
    west, north = (min(c[i] for c in height) for i in (0, 1))
    inside = np.zeros((size, size), bool)
    rgb = np.zeros((size, size, 3), np.float32)
    levels = sorted(height.values())
    low, high = levels[len(levels) // 50], levels[-1 - len(levels) // 50]
    for (x, z), y in height.items():
        u, v = start[0] + (x - west) * px, start[1] + (z - north) * px
        shade = 0.62 + 0.38 * min(1, max(0, (y - low) / max(1, high - low)))
        colour = np.array([222, 84, 70] if (x, z) in sites else [150, 162, 178], np.float32) * shade
        inside[v:v + px, u:u + px] = True
        rgb[v:v + px, u:u + px] = colour
    # light outline just outside the walkable area
    grown = inside.copy()
    for _ in range(round(OUTLINE * size)):
        step = grown.copy()
        step[1:] |= grown[:-1]
        step[:-1] |= grown[1:]
        step[:, 1:] |= grown[:, :-1]
        step[:, :-1] |= grown[:, 1:]
        grown = step
    edge = grown & ~inside
    rgb[edge] = [226, 232, 240]
    alpha = np.where(inside, 215, np.where(edge, 235, 0))
    return Image.fromarray(np.dstack([rgb, alpha]).astype(np.uint8), "RGBA")


def draw_arrow(index):
    """The viewer, turned to yaw index * 30 degrees (0 = south = down, clockwise)."""
    big = 256
    image = Image.new("RGBA", (big, big))
    yaw = math.radians(index * 360 / DIRECTIONS)
    fx, fz = -math.sin(yaw), math.cos(yaw)

    def shape(k):
        points = [(0.92, 0), (-0.72, 0.68), (-0.34, 0), (-0.72, -0.68)]  # (forward, sideways)
        return [(big / 2 * (1 + k * (f * fx - s * fz)), big / 2 * (1 + k * (f * fz + s * fx))) for f, s in points]

    draw = ImageDraw.Draw(image)
    draw.polygon(shape(1.0), fill=(20, 24, 30, 255))
    draw.polygon(shape(0.72), fill=(255, 255, 255, 255))
    return image.resize((32, 32), Image.LANCZOS)


def draw_dot(colour):
    big = 256
    image = Image.new("RGBA", (big, big))
    draw = ImageDraw.Draw(image)
    draw.ellipse((8, 8, big - 8, big - 8), fill=(20, 24, 30, 255))
    draw.ellipse((52, 52, big - 52, big - 52), fill=(*colour, 255))
    return image.resize((32, 32), Image.LANCZOS)


def read_map(db, spawns):
    """({(x, z): floor height} of the walkable area, the columns of it that are bomb sites)."""
    x0, z0 = min(s[0] for s in spawns) - RADIUS, min(s[2] for s in spawns) - RADIUS
    x1, z1 = max(s[0] for s in spawns) + RADIUS, max(s[2] for s in spawns) + RADIUS
    blocks, names = load(db, x0, z0, x1, z1)
    names = [n.removeprefix("minecraft:") for n in names]
    height = walkable(blocks, names, [(x - x0, y, z - z0) for x, y, z in spawns])
    redstone = blocks == names.index("redstone_block")
    sites = {(x + x0, z + z0) for (x, z), y in height.items() if redstone[x, z, :y].any()}
    return {(x + x0, z + z0): y for (x, z), y in height.items()}, sites


def main():
    out = Path(sys.argv[2] if len(sys.argv) > 2 else "packs/resource_pack") / "textures" / "ui" / "xbf_minimap"
    out.mkdir(parents=True, exist_ok=True)
    for map_id, spawns in MAPS.items():
        height, sites = read_map(sys.argv[1], spawns)
        origin, blocks = square(height)
        draw_map(height, sites).save(out / f"map_{map_id}.png")
        size, px, _ = layout(height)
        print(f"map {map_id}: {len(height)} columns, {len(sites)} site columns, picture {size} px, {px} px per block, "
              f"MinimapArea {{{origin[0]:g}, {origin[1]:g}, {blocks}}}")
    for index in range(DIRECTIONS):
        draw_arrow(index).save(out / f"self_{index}.png")
    draw_dot((86, 230, 107)).save(out / "teammate.png")
    draw_dot((255, 92, 64)).save(out / "c4.png")


if __name__ == "__main__":
    main()
