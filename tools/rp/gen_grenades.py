"""Generate the fragmentation grenade and incendiary (petrol bomb) models, textures, icons, entities and attachables.

Usage (from the repository root): python tools/rp/gen_grenades.py [resource_pack_dir]   Requires Pillow.
Original models made for this project (no third-party assets); same licence as the repository. Built from pixel-textured
cubes like the flashbang and smoke grenade models, in the coordinates of the flashbang model (24 units tall), so its
hold animations are reused. The inventory icon is a perspective "screenshot" of the finished model.
"""
import json
import math
import random
import sys
from pathlib import Path

from PIL import Image, ImageDraw

RP = Path(sys.argv[1] if len(sys.argv) > 1 else "packs/resource_pack")
TEX = 128

PLAIN = {
    "steel": (112, 114, 116), "steel_dark": (72, 74, 77), "ring": (168, 170, 172), "cork": (120, 92, 62),
    "cloth": (186, 176, 152), "cloth_burnt": (70, 56, 46), "flame": (238, 130, 34), "flame_hot": (252, 206, 92),
    "glass_top": (58, 78, 46), "olive_dark": (52, 58, 38),
}


def paint(material, x, y, w, h, up, rng):
    """Colour of texel (x, y) of a w * h face, y = 0 at its top edge; `up`: a top or bottom face."""
    noise = rng.choice((-7, -4, 0, 0, 3, 6))
    if material == "body":  # ribbed olive shell
        c = (84, 92, 56)
        if x % 4 == 3 or (up and y % 4 == 3) or (not up and y % 3 == 2):
            c = (62, 69, 42)
        elif not up and y % 3 == 0:
            c = (95, 103, 64)
    elif material == "bottle":  # glass with fuel up to two rows below the shoulder and a paper label
        c = (58, 78, 46) if y < 2 else (116, 82, 36)
        if up:
            c = (48, 62, 38)
        elif 4 <= y <= 8 and 1 <= x <= w - 2:
            c = (190, 178, 146)
            if y == 6 and x % 2 == 0:
                c = (150, 60, 42)
        elif x == 1 and y < 10:
            c = tuple(v + 26 for v in c)  # highlight
    else:
        c = PLAIN[material]
        if material.startswith("flame"):
            noise *= 2
    return tuple(max(0, min(255, v + noise)) for v in c)


class Model:
    """Axis-aligned cubes, optionally rolled about the z axis; every face gets its own pixels (1 texel per unit)."""
    FACES = {  # name: (normal axis, sign, u axis, v axis)
        "north": (2, -1, 0, 1), "south": (2, 1, 0, 1), "west": (0, -1, 2, 1), "east": (0, 1, 2, 1),
        "up": (1, 1, 0, 2), "down": (1, -1, 0, 2),
    }

    def __init__(self, seed):
        self.cubes, self.texels = [], []
        self.image = Image.new("RGBA", (TEX, TEX), (0, 0, 0, 0))
        self.rng = random.Random(seed)
        self.x = self.y = self.row = 0

    def allocate(self, w, h):
        if self.x + w > TEX:
            self.x, self.y, self.row = 0, self.y + self.row, 0
        at = (self.x, self.y)
        self.x, self.row = self.x + w, max(self.row, h)
        assert self.y + h <= TEX, "texture full"
        return at

    def cube(self, origin, size, material, pivot=None, roll=0):
        """roll: degrees, counter-clockwise when looking along -z (x right, y up)."""
        uv = {}
        for name, (axis, sign, ua, va) in self.FACES.items():
            w, h = max(1, round(size[ua])), max(1, round(size[va]))
            ox, oy = self.allocate(w, h)
            uv[name] = {"uv": [ox, oy], "uv_size": [w, h]}
            for i in range(w):
                for j in range(h):
                    colour = paint(material, i, j, w, h, axis == 1, self.rng)
                    self.image.putpixel((ox + i, oy + j), (*colour, 255))
                    quad = []
                    for a, b in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)):
                        p = [0.0, 0.0, 0.0]
                        p[axis] = origin[axis] + (size[axis] if sign > 0 else 0)
                        p[ua] = origin[ua] + size[ua] * a / w
                        p[va] = origin[va] + size[va] * (1 - b / h if va == 1 else b / h)
                        quad.append(self.rolled(p, pivot, roll))
                    normal = [0.0, 0.0, 0.0]
                    normal[axis] = sign
                    self.texels.append((quad, self.rolled(normal, (0, 0, 0), roll), {0: 0.62, 1: 1.0, 2: 0.82}[axis], colour))
        cube = {"origin": list(origin), "size": list(size), "uv": uv}
        if roll:
            cube["pivot"], cube["rotation"] = list(pivot), [0, 0, -roll]
        self.cubes.append(cube)

    @staticmethod
    def rolled(p, pivot, roll):
        if not roll:
            return list(p)
        c, s = math.cos(math.radians(roll)), math.sin(math.radians(roll))
        x, y = p[0] - pivot[0], p[1] - pivot[1]
        return [pivot[0] + c * x - s * y, pivot[1] + s * x + c * y, p[2]]

    def heights(self):
        ys = [p[1] for quad, *_ in self.texels for p in quad]
        return min(ys), max(ys)


def fragmentation():
    """Ribbed olive shell, steel fuze, safety lever and a square pull ring."""
    m = Model(7)
    m.cube([-3, 0, -3], [6, 1, 6], "olive_dark")
    m.cube([-4, 1, -4], [8, 12, 8], "body")          # rounded: three crossing blocks
    m.cube([-5.5, 2.5, -3], [11, 9, 6], "body")
    m.cube([-3, 2.5, -5.5], [6, 9, 11], "body")
    m.cube([-4.75, 2, -4.75], [9.5, 10, 9.5], "body")
    m.cube([-3, 13, -3], [6, 1, 6], "olive_dark")
    m.cube([-2, 14, -2], [4, 3, 4], "steel_dark")
    m.cube([-2.5, 17, -2.5], [5, 3, 5], "steel")
    m.cube([2.5, 18, -1.5], [4, 1, 3], "steel", (2.5, 19), -25)
    m.cube([5.6, 7, -1.5], [1, 10.4, 3], "steel", (6.1, 17.4), 6)
    m.cube([-0.5, 17.5, -4.5], [1, 1, 2], "ring")                                         # pin and its ring
    for origin, size in (([-2.5, 17.5, -5.5], [5, 1, 1]), ([-2.5, 13.5, -5.5], [5, 1, 1]),
                         ([-2.5, 14.5, -5.5], [1, 3, 1]), ([1.5, 14.5, -5.5], [1, 3, 1])):
        m.cube(origin, size, "ring")
    return m


def incendiary():
    """Petrol bomb: labelled bottle, a rag stuffed in the neck, its end alight."""
    m = Model(11)
    m.cube([-4, 0, -4], [8, 12, 8], "bottle")
    m.cube([-3, 12, -3], [6, 2, 6], "glass_top")
    m.cube([-1.5, 14, -1.5], [3, 4, 3], "glass_top")
    m.cube([-2, 17, -2], [4, 1, 4], "glass_top")
    m.cube([-1.5, 18, -1.5], [3, 2, 3], "cloth")
    m.cube([1.5, 14, -1], [1, 5, 2], "cloth", (2, 19), 12)
    m.cube([-1, 20, -1], [2, 1, 2], "cloth_burnt")
    m.cube([-1.5, 21, -1.5], [3, 2, 3], "flame")
    m.cube([-1, 23, -1], [2, 1, 2], "flame_hot")
    m.cube([-0.5, 24, -0.5], [1, 1, 1], "flame")
    return m


def write(path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(obj, ensure_ascii=False) + "\n" if path.name.endswith(".geo.json")
                    else json.dumps(obj, indent=4, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")


def geometry(identifier, model, held):
    low, high = model.heights()
    dy = round(12 - (low + high) / 2, 3) if held else 0  # held: centred like the flashbang (24 units tall)
    cubes = []
    for cube in model.cubes:
        cube = {**cube, "origin": [cube["origin"][0], round(cube["origin"][1] + dy, 3), cube["origin"][2]]}
        if "pivot" in cube:
            cube["pivot"] = [cube["pivot"][0], round(cube["pivot"][1] + dy, 3), 0]
        cubes.append(cube)
    bone = {"name": "body", "pivot": [5, 20, 1] if held else [0, 0, 0], "cubes": cubes}
    if held:
        bone["binding"] = "q.item_slot_to_bone_name(c.item_slot)"
    return {"description": {"identifier": identifier, "texture_width": TEX, "texture_height": TEX,
                            "visible_bounds_width": 3, "visible_bounds_height": 3.5, "visible_bounds_offset": [0, 1.25, 0]},
            "bones": [bone]}


def icon(model, path, size=400, scale=2, yaw=38, pitch=20, distance=75):
    """Perspective view of the model on a transparent background, lit per face like the game does."""
    ya, pa = math.radians(yaw), math.radians(pitch)
    forward = [math.sin(ya) * math.cos(pa), -math.sin(pa), math.cos(ya) * math.cos(pa)]
    right = [math.cos(ya), 0, -math.sin(ya)]
    up = [forward[1] * right[2] - forward[2] * right[1], forward[2] * right[0] - forward[0] * right[2],
          forward[0] * right[1] - forward[1] * right[0]]
    dot = lambda a, b: sum(x * y for x, y in zip(a, b))
    low, high = model.heights()
    eye = [-distance * f for f in forward]
    eye[1] += (low + high) / 2
    quads = []
    for quad, normal, shade, colour in model.texels:
        rel = [[p[i] - eye[i] for i in range(3)] for p in quad]
        if dot(normal, rel[0]) >= 0:
            continue  # facing away
        depth = sum(dot(r, forward) for r in rel) / 4
        quads.append((depth, [(dot(r, right) / dot(r, forward), -dot(r, up) / dot(r, forward)) for r in rel],
                      tuple(round(c * shade) for c in colour)))
    xs, ys = [p[0] for q in quads for p in q[1]], [p[1] for q in quads for p in q[1]]
    big = size * scale
    k = big * 0.92 / max(max(xs) - min(xs), max(ys) - min(ys))
    cx, cy = (max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    for _, points, colour in sorted(quads, key=lambda q: -q[0]):
        points = [(big / 2 + (x - cx) * k, big / 2 + (y - cy) * k) for x, y in points]
        draw.polygon(points, fill=(*colour, 255), outline=(*colour, 255))  # outline: no gaps between texels
    path.parent.mkdir(parents=True, exist_ok=True)
    img.resize((size, size), Image.LANCZOS).save(path, optimize=True)


for name, item, build in (("fragmentation", "fragmentation_item", fragmentation),
                          ("incendiary_grenade", "incendiary_grenade_item", incendiary)):
    model = build()
    write(RP / "models" / "entity" / "grenade" / f"{name}.geo.json", {
        "format_version": "1.16.0",
        "minecraft:geometry": [geometry(f"geometry.{name}", model, True), geometry(f"geometry.{name}_thrown", model, False)],
    })
    model.image.save(RP / "textures" / "models" / "grenade" / f"{name}.png")
    icon(model, RP / "textures" / "items" / "grenade" / f"{item}.png")

    path = RP / "attachables" / "grenade" / f"{item}.json"
    doc = json.loads(path.read_text(encoding="utf-8"))
    desc = doc["minecraft:attachable"]["description"]
    desc["textures"]["default"] = f"textures/models/grenade/{name}"
    desc["geometry"]["default"] = f"geometry.{name}"
    write(path, doc)

    path = RP / "entity" / "grenade" / f"{name}.entity.json"
    doc = json.loads(path.read_text(encoding="utf-8"))
    desc = doc["minecraft:client_entity"]["description"]
    desc["textures"]["default"] = f"textures/models/grenade/{name}"
    desc["geometry"]["default"] = f"geometry.{name}_thrown"
    write(path, doc)

    path = RP / "textures" / "item_texture.json"
    doc = json.loads(path.read_text(encoding="utf-8"))
    doc["texture_data"][item]["textures"] = f"textures/items/grenade/{item}"
    write(path, doc)
    print(name, len(model.cubes), "cubes")
