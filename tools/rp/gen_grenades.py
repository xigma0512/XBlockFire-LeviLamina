"""Generate the fragmentation grenade and incendiary (petrol bomb) models, textures, icons, entities and attachables.

Usage (from the repository root): python tools/rp/gen_grenades.py [resource_pack_dir]   Requires Pillow.
Original models made for this project (no third-party assets); same licence as the repository. Built as low-poly
meshes in the coordinates of the flashbang model (24 units tall), so its hold animations are reused.
"""
import json
import math
import sys
from pathlib import Path

from PIL import Image, ImageDraw

RP = Path(sys.argv[1] if len(sys.argv) > 1 else "packs/resource_pack")

# Every texture is a palette of full-height colour columns: only u matters.
PALETTE = {
    "green": (74, 98, 48), "green_dark": (52, 70, 34), "green_light": (98, 124, 62), "band": (196, 168, 52),
    "steel": (150, 152, 156), "steel_dark": (92, 95, 100), "ring": (198, 200, 204),
    "glass": (62, 104, 58), "glass_light": (104, 150, 92), "glass_dark": (40, 72, 40), "fuel": (150, 108, 34),
    "label": (214, 200, 168), "cloth": (226, 216, 196), "cloth_dark": (188, 172, 146), "burn": (74, 56, 44),
    "flame": (255, 150, 32), "flame_hot": (255, 226, 110), "black": (24, 24, 26),
}
NAMES = list(PALETTE)
TEX = 64


def u_of(colour):
    return round((NAMES.index(colour) * 3 + 1.5) / TEX, 5)


class Mesh:
    def __init__(self):
        self.positions, self.normals, self.uvs, self.polys = [], [], [], []

    def triangle(self, pts, colour, normals=None):
        a, b, c = pts
        ab, ac = [y - x for x, y in zip(a, b)], [y - x for x, y in zip(a, c)]
        n = [ab[1] * ac[2] - ab[2] * ac[1], ab[2] * ac[0] - ab[0] * ac[2], ab[0] * ac[1] - ab[1] * ac[0]]
        length = math.sqrt(sum(v * v for v in n))
        if length < 1e-6:
            return
        normals = normals or [[v / length for v in n]] * 3
        poly = []
        for p, nn in zip(pts, normals):
            poly.append([len(self.positions), len(self.normals), len(self.uvs)])
            self.positions.append([round(v, 3) for v in p])
            self.normals.append([round(v, 4) for v in nn])
            self.uvs.append([u_of(colour), 0.5])
        self.polys.append(poly + [poly[0]])

    def quad(self, pts, colour, normals=None):
        a, b, c, d = pts
        na = normals and [normals[0], normals[1], normals[2]]
        nb = normals and [normals[0], normals[2], normals[3]]
        self.triangle([a, b, c], colour, na)
        self.triangle([a, c, d], colour, nb)

    def lathe(self, profile, segments=12, sway=None):
        """profile: [(radius, y, colour of the band above)] bottom to top; sway(y) -> (dx, dz)."""
        sway = sway or (lambda _y: (0, 0))
        ring = lambda r, y: [[r * math.cos(2 * math.pi * i / segments) + sway(y)[0], y,
                              r * math.sin(2 * math.pi * i / segments) + sway(y)[1]] for i in range(segments)]
        for (r0, y0, colour), (r1, y1, _) in zip(profile, profile[1:]):
            lower, upper = ring(r0, y0), ring(r1, y1)
            slope = math.atan2(r0 - r1, y1 - y0) if (r0 != r1 or y1 != y0) else 0
            for i in range(segments):
                j = (i + 1) % segments
                nrm = lambda k: [math.cos(slope) * math.cos(2 * math.pi * k / segments), math.sin(slope),
                                 math.cos(slope) * math.sin(2 * math.pi * k / segments)]
                self.quad([lower[i], upper[i], upper[j], lower[j]], colour, [nrm(i), nrm(i), nrm(j), nrm(j)])

    def box(self, lo, hi, colour, pivot=(0, 0, 0), roll=0.0):
        """Axis-aligned box, then rolled about the z axis through pivot (degrees)."""
        c, s = math.cos(math.radians(roll)), math.sin(math.radians(roll))

        def r(p):
            x, y = p[0] - pivot[0], p[1] - pivot[1]
            return [pivot[0] + c * x - s * y, pivot[1] + s * x + c * y, p[2]]
        v = [r([(lo, hi)[i][0], (lo, hi)[j][1], (lo, hi)[k][2]]) for i in (0, 1) for j in (0, 1) for k in (0, 1)]
        for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)):
            self.quad([v[i] for i in f], colour)

    def torus(self, centre, radius, tube, colour, segments=12, sides=5):
        """Ring in the x-y plane."""
        def p(i, j):
            a, b = 2 * math.pi * i / segments, 2 * math.pi * j / sides
            d = radius + tube * math.cos(b)
            return [centre[0] + d * math.cos(a), centre[1] + d * math.sin(a), centre[2] + tube * math.sin(b)]
        for i in range(segments):
            for j in range(sides):
                self.quad([p(i, j), p(i + 1, j), p(i + 1, j + 1), p(i, j + 1)], colour)

    def json(self, dy=0.0):
        return {"normalized_uvs": True, "positions": [[x, round(y + dy, 3), z] for x, y, z in self.positions],
                "normals": self.normals, "uvs": self.uvs, "polys": self.polys}


def fragmentation():
    """Round green hand grenade: ball body, fuze, spoon and pull ring."""
    m = Mesh()
    r, cy, rows = 7.0, 7.0, 10
    profile = []
    for i in range(rows + 1):
        a = -math.pi / 2 + math.pi * i / rows
        colour = "band" if i == 7 else ("green_dark" if i in (0, 1, 4) else ("green_light" if i in (5, 6) else "green"))
        profile.append((max(0.0, r * math.cos(a)), cy + r * math.sin(a), colour))
    m.lathe(profile, 14)
    m.lathe([(2.4, 13.3, "steel_dark"), (2.4, 15.0, "steel"), (1.9, 15.0, "steel"), (1.9, 17.6, "steel_dark"), (0, 17.6, "steel")], 10)
    m.box([-1.4, 17.0, -1.3], [3.2, 18.6, 1.3], "steel")                                  # striker housing
    m.box([2.6, 17.6, -1.1], [6.4, 18.5, 1.1], "steel_dark", (2.6, 18.1), -38)            # spoon: out ...
    m.box([5.4, 15.9, -1.1], [6.2, 7.6, 1.1], "steel_dark", (5.6, 15.9), 14)              # ... and down the body
    m.box([-0.4, 16.0, -3.6], [0.4, 16.8, -1.5], "ring")                                  # pin
    m.torus([0.0, 14.2, -3.6], 2.2, 0.38, "ring")
    return m


def incendiary():
    """Petrol bomb: glass bottle with fuel, a rag stuffed in the neck, its end alight."""
    m = Mesh()
    m.lathe([
        (0, 0.0, "glass_dark"), (3.7, 0.0, "glass_dark"), (4.0, 0.7, "fuel"), (4.0, 3.4, "label"), (4.0, 8.0, "fuel"),
        (4.0, 9.6, "glass_light"), (3.7, 11.2, "glass"), (2.6, 13.0, "glass"), (1.7, 14.6, "glass_light"),
        (1.55, 17.4, "glass_dark"), (2.0, 17.4, "glass_dark"), (2.0, 18.4, "glass_dark"), (1.5, 18.4, "cloth"),
    ], 12)
    sway = lambda y: (max(0.0, y - 18.4) * 0.28, max(0.0, y - 20) * 0.1)
    m.lathe([(1.5, 18.2, "cloth"), (1.9, 19.2, "cloth_dark"), (1.4, 20.2, "cloth"), (1.7, 21.4, "burn"), (1.2, 22.4, "burn"),
             (0, 22.6, "burn")], 7, sway)
    m.box([-3.2, 13.6, -0.5], [-2.4, 19.0, 1.3], "cloth", (-2.4, 19.0), -10)              # loose end over the shoulder
    m.box([-3.0, 18.4, -0.5], [-1.0, 19.2, 1.3], "cloth_dark")
    m.lathe([(0.7, 21.6, "flame"), (1.7, 22.8, "flame"), (1.2, 24.6, "flame_hot"), (0.5, 26.0, "flame"), (0, 27.4, "flame")], 6, sway)
    return m


def write(path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(obj, ensure_ascii=False) + "\n" if "geometry" in str(path) or path.name.endswith(".geo.json")
                    else json.dumps(obj, indent=4, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")


def geometry(identifier, mesh, held):
    ys = [p[1] for p in mesh.positions]
    dy = round(12 - (min(ys) + max(ys)) / 2, 3) if held else 0.0  # held: centred like the flashbang (24 units tall)
    bone = {"name": "body", "pivot": [5, 20, 1] if held else [0, 0, 0], "poly_mesh": mesh.json(dy)}
    if held:
        bone["binding"] = "q.item_slot_to_bone_name(c.item_slot)"
    return {"description": {"identifier": identifier, "texture_width": TEX, "texture_height": TEX,
                            "visible_bounds_width": 3, "visible_bounds_height": 3.5, "visible_bounds_offset": [0, 1.25, 0]},
            "bones": [bone]}


def icon(mesh, path, size=64, scale=8):
    """Render the model into its inventory icon (orthographic, tilted, dark outline)."""
    px, big = size * scale // 2, size * scale
    a, b = math.radians(28), math.radians(-20)

    def view(p):
        x, y, z = p[0], p[1], p[2]
        x, z = x * math.cos(a) - z * math.sin(a), x * math.sin(a) + z * math.cos(a)
        y, z = y * math.cos(b) - z * math.sin(b), y * math.sin(b) + z * math.cos(b)
        t = math.radians(-18)
        return x * math.cos(t) + y * math.sin(t), -x * math.sin(t) + y * math.cos(t), z
    pts = [view(p) for p in mesh.positions]
    lo, hi = [min(p[i] for p in pts) for i in (0, 1)], [max(p[i] for p in pts) for i in (0, 1)]
    k = big * 0.86 / max(hi[0] - lo[0], hi[1] - lo[1])
    to = lambda p: (big / 2 + (p[0] - (lo[0] + hi[0]) / 2) * k, big / 2 - (p[1] - (lo[1] + hi[1]) / 2) * k)
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    faces = []
    for poly in mesh.polys:
        ids = [c[0] for c in poly[:3]]
        n = [sum(mesh.normals[c[1]][i] for c in poly[:3]) / 3 for i in range(3)]
        nx, ny, nz = view(n)
        shade = 0.62 + 0.38 * max(0.0, -0.45 * nx + 0.65 * ny - 0.6 * nz)
        colour = PALETTE[NAMES[int(mesh.uvs[poly[0][2]][0] * TEX) // 3]]
        faces.append((sum(pts[i][2] for i in ids) / 3, [to(pts[i]) for i in ids], tuple(int(min(255, c * shade * 1.15)) for c in colour)))
    outline = px // 32
    for _, tri, _ in faces:
        for dx in (-outline, 0, outline):
            for dy in (-outline, 0, outline):
                draw.polygon([(x + dx, y + dy) for x, y in tri], fill=(18, 18, 20, 255))
    for _, tri, colour in sorted(faces, key=lambda f: -f[0]):
        draw.polygon(tri, fill=(*colour, 255))
    path.parent.mkdir(parents=True, exist_ok=True)
    img.resize((size, size), Image.LANCZOS).save(path)


palette = Image.new("RGBA", (TEX, TEX), (0, 0, 0, 255))
for i, name in enumerate(NAMES):
    ImageDraw.Draw(palette).rectangle([i * 3, 0, i * 3 + 2, TEX - 1], fill=(*PALETTE[name], 255))

for name, item, build in (("fragmentation", "fragmentation_item", fragmentation),
                          ("incendiary_grenade", "incendiary_grenade_item", incendiary)):
    mesh = build()
    write(RP / "models" / "entity" / "grenade" / f"{name}.geo.json", {
        "format_version": "1.16.0",
        "minecraft:geometry": [geometry(f"geometry.{name}", mesh, True), geometry(f"geometry.{name}_thrown", mesh, False)],
    })
    palette.save(RP / "textures" / "models" / "grenade" / f"{name}.png")
    icon(mesh, RP / "textures" / "items" / "grenade" / f"{item}.png")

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
    print(name, len(mesh.polys), "triangles")
