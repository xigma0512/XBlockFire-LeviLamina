"""Generate held-gun models from plain 3D models: geometry, texture, inventory icon, hold animation and attachable.

Usage (from the repository root): python tools/rp/gen_guns.py [resource_pack_dir]   Requires numpy and Pillow.
Then run gen_gun_anim.py, which adds the draw / fire / reload animations (the guns must be in its GUNS table too).

  - Sources: tools/rp/source/ (see the README there for authors and licences) and the parts modelled below: the whole
    light machine gun, the suppressor of the USP-S and the knife.
  - Source space: x = towards the muzzle, y = up, z = right. ANCHOR is the top of the trigger; it is put where the
    trigger of the reference gun is in first person, so a new gun reuses the hold animations of that gun. The Deagle and
    the P90 are their own references: their old models are gone, their hold animations and bones stay.
  - The texture is painted here: every material has a 64 x 32 tile onto which the gun is projected from the side.
"""
import functools
import json
import math
import random
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

SOURCE = Path(__file__).parent / "source"
RP = Path(sys.argv[1] if len(sys.argv) > 1 else "packs/resource_pack")
TEX, TILE_W, TILE_H = 128, 64, 32

# ---- camera axes in the space of the hand, measured from the existing guns (same values as gen_gun_anim.py) ----
FORWARD = np.array([0.72, -0.69, 0.0]) / np.linalg.norm([0.72, -0.69, 0.0])
_up = np.array([-0.62, -0.63, -0.46])
UP = _up - _up.dot(FORWARD) * FORWARD
UP /= np.linalg.norm(UP)
RIGHT = -np.cross(FORWARD, UP)  # geometry files are mirrored
CAMERA = np.stack([FORWARD, UP, RIGHT])

# reference gun: position of the top of its trigger along FORWARD / UP / RIGHT in the fpp_hold pose
REFERENCE = {"ak47": (-28.6, -8.4, -15.4), "deagle": (-26.8, -8.9, -14.4), "p90": (-22.1, -10.7, -12.65)}

METAL = {"Metal", "DarkMetal", "LightMetal", "Edge"}
COLOURS = {  # base colours; a gun may override them
    "Black": (46, 47, 50), "Grey": (60, 62, 66), "Metal": (84, 86, 90), "DarkMetal": (66, 67, 70),
    "LightMetal": (150, 153, 158), "Wood": (122, 78, 50), "DarkWood": (96, 60, 40), "Glass": (44, 74, 104),
    "Main": (58, 61, 66), "MainDark": (42, 44, 49), "MainLight": (76, 80, 86), "Olive": (86, 92, 60),
    "Brass": (196, 152, 62), "Magazine": (106, 74, 56), "Edge": (222, 226, 232),
}


# ---- models: vertices (n, 3) and faces [(vertex indices, material)] ----
class Mesh:
    def __init__(self):
        self.v, self.f = [], []

    def face(self, points, material):
        start = len(self.v)
        self.v += [list(map(float, p)) for p in points]
        self.f.append((list(range(start, start + len(points))), material))

    def prism(self, profile, half_width, material, z=0.0, bevel=0.0):
        """Side profile [(x, y), ...] given counter-clockwise as seen from the right, extruded along z."""
        area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(profile, profile[1:] + profile[:1]))
        if area < 0:
            profile = profile[::-1]
        cx, cy = (sum(p[i] for p in profile) / len(profile) for i in (0, 1))
        def inset(p):  # towards the centre of the profile: a slanted rim instead of a sharp edge
            d = math.hypot(p[0] - cx, p[1] - cy) or 1
            return p[0] - (p[0] - cx) / d * bevel, p[1] - (p[1] - cy) / d * bevel
        inner = [inset(p) for p in profile] if bevel else profile
        w = half_width - bevel
        self.face([(x, y, z + half_width) for x, y in inner], material)
        self.face([(x, y, z - half_width) for x, y in inner[::-1]], material)
        for i in range(len(profile)):
            a, b, ia, ib = profile[i - 1], profile[i], inner[i - 1], inner[i]
            self.face([(*a, z + w), (*a, z - w), (*b, z - w), (*b, z + w)], material)
            if bevel:
                self.face([(*ia, z + half_width), (*a, z + w), (*b, z + w), (*ib, z + half_width)], material)
                self.face([(*a, z - w), (*ia, z - half_width), (*ib, z - half_width), (*b, z - w)], material)

    def box(self, x0, x1, y0, y1, half_width, material, z=0.0, bevel=0.0):
        self.prism([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], half_width, material, z, bevel)

    def rod(self, start, end, radius, material, sides=8, end_radius=None):
        a, b = np.array(start, float), np.array(end, float)
        axis = (b - a) / np.linalg.norm(b - a)
        u = np.cross(axis, [0, 1, 0] if abs(axis[1]) < 0.9 else [1, 0, 0])
        u /= np.linalg.norm(u)
        w = np.cross(axis, u)
        ring = [math.cos(t) * u + math.sin(t) * w for t in (2 * math.pi * (i + 0.5) / sides for i in range(sides))]
        ra, rb = [a + radius * r for r in ring], [b + (end_radius or radius) * r for r in ring]
        for i in range(sides):
            self.face([ra[i - 1], ra[i], rb[i], rb[i - 1]], material)
        self.face(ra[::-1], material)
        self.face(rb, material)


    def rings(self, stations, material, sides=8):
        """A body along x through ellipses [(x, y of the centre, radius y, radius z), ...], closed at both ends."""
        around = [2 * math.pi * (i + 0.5) / sides for i in range(sides)]
        loops = [[(x, y + ry * math.sin(t), rz * math.cos(t)) for t in around] for x, y, ry, rz in stations]
        for a, b in zip(loops, loops[1:]):
            for i in range(sides):
                self.face([a[i - 1], b[i - 1], b[i], a[i]], material)
        self.face(loops[0], material)
        self.face(loops[-1][::-1], material)


def load(name):
    mesh, material = Mesh(), None
    for line in (SOURCE / "quaternius" / f"{name}.obj").read_text(encoding="utf-8").splitlines():
        a = line.split()
        if not a:
            continue
        if a[0] == "v":
            mesh.v.append([float(c) for c in a[1:4]])
        elif a[0] == "usemtl":
            material = a[1]
        elif a[0] == "f":
            mesh.f.append(([int(c.split("/")[0]) - 1 for c in a[1:]], material))
    return mesh


def load_gltf(folder, materials):
    """scene.gltf + scene.bin; `materials` maps the names of the file to the ones of COLOURS."""
    doc = json.loads((SOURCE / folder / "scene.gltf").read_text(encoding="utf-8"))
    data = (SOURCE / folder / "scene.bin").read_bytes()
    formats = {5123: ("H", 2), 5125: ("I", 4), 5126: ("f", 4)}

    def values(accessor):
        a = doc["accessors"][accessor]
        view = doc["bufferViews"][a["bufferView"]]
        width = {"SCALAR": 1, "VEC3": 3}[a["type"]]
        letter, size = formats[a["componentType"]]
        start, stride = view.get("byteOffset", 0) + a.get("byteOffset", 0), view.get("byteStride", width * size)
        return [struct.unpack_from(f"<{width}{letter}", data, start + i * stride) for i in range(a["count"])]

    mesh = Mesh()
    def visit(node, parent):
        node = doc["nodes"][node]
        matrix = parent @ np.array(node.get("matrix", np.eye(4).ravel())).reshape(4, 4).T  # stored by columns
        for part in doc["meshes"][node["mesh"]]["primitives"] if "mesh" in node else ():
            points = np.array(values(part["attributes"]["POSITION"])) @ matrix[:3, :3].T + matrix[:3, 3]
            corners = [i for i, in values(part["indices"])]
            material = materials[doc["materials"][part["material"]]["name"]]
            join_triangles(mesh, points, [corners[i:i + 3] for i in range(0, len(corners), 3)], material)
        for child in node.get("children", ()):
            visit(child, matrix)
    for root in doc["scenes"][doc.get("scene", 0)]["nodes"]:
        visit(root, np.eye(4))
    return mesh


def join_triangles(mesh, points, triangles, material):
    """Adds the triangles; two that form a flat convex quad become one face (half the polygons, the same shape)."""
    size = np.ptp(points, axis=0).max()
    ids = {}
    weld = [ids.setdefault(tuple(np.round(p / size, 5)), len(ids)) for p in points]  # split at hard edges in the file
    where = {w: p for w, p in zip(weld, points)}
    faces = [t for t in ([weld[i] for i in t] for t in triangles) if len(set(t)) == 3]
    def normal(t):
        n = np.cross(where[t[1]] - where[t[0]], where[t[2]] - where[t[0]])
        return n / (np.linalg.norm(n) or 1)
    normals = [normal(t) for t in faces]
    edges = {}
    for i, t in enumerate(faces):
        for k in range(3):
            edges[t[k], t[(k + 1) % 3]] = i
    def quad(i, k):  # joined across edge k of triangle i
        a, b, c = faces[i][k], faces[i][(k + 1) % 3], faces[i][(k + 2) % 3]
        j = edges.get((b, a))
        if j is None or j == i or normals[i].dot(normals[j]) < 0.99995:
            return None
        d = next(v for v in faces[j] if v not in (a, b))
        ring = [where[v] for v in (a, d, b, c)]
        turns = [np.cross(ring[m] - ring[m - 1], ring[(m + 1) % 4] - ring[m]).dot(normals[i]) for m in range(4)]
        return (j, ring, np.linalg.norm(where[a] - where[b])) if min(turns) > 1e-6 * size * size else None
    options = {i: {q[0]: q for q in (quad(i, k) for k in range(3)) if q} for i in range(len(faces))}
    left = set(options)
    while left:  # the triangle with the fewest partners first
        i = min(left, key=lambda i: (len(options[i].keys() & left) or 9, i))
        left.discard(i)
        partners = sorted(options[i].keys() & left, key=lambda j: (len(options[j].keys() & left), options[i][j][2], j))
        if partners:
            left.discard(partners[0])
            mesh.face(options[i][partners[0]][1], material)
        else:
            mesh.face([where[v] for v in faces[i]], material)


def suppressed_pistol():
    m = load("Pistol_5")
    m.rod((1.44, 0.55, 0), (1.53, 0.55, 0), 0.075, "LightMetal", 10)
    m.rod((1.53, 0.55, 0), (1.6, 0.55, 0), 0.1, "Black", 10, 0.125)
    m.rod((1.6, 0.55, 0), (2.62, 0.55, 0), 0.125, "Black", 10)
    m.rod((2.62, 0.55, 0), (2.68, 0.55, 0), 0.125, "Black", 10, 0.1)
    m.rod((2.68, 0.55, 0), (2.69, 0.55, 0), 0.045, "Metal", 8)
    return m


def light_machine_gun():
    """Belt-fed light machine gun, modelled here: receiver, feed cover, box magazine with belt, folded bipod."""
    m = Mesh()
    m.box(-0.95, 1.35, 0.10, 0.50, 0.13, "DarkMetal", bevel=0.02)
    m.box(-0.60, 1.10, 0.22, 0.27, 0.14, "Metal")                                        # rail along the receiver
    m.prism([(-0.38, 0.50), (1.12, 0.50), (1.12, 0.60), (0.96, 0.70), (-0.24, 0.70), (-0.38, 0.62)], 0.125, "Metal", bevel=0.03)
    for i in range(7):
        m.box(0.0 + i * 0.13, 0.07 + i * 0.13, 0.70, 0.74, 0.07, "Black")               # optics rail
    m.box(-0.34, -0.22, 0.68, 0.80, 0.09, "Black")                                       # rear sight
    m.box(-0.31, -0.25, 0.80, 0.86, 0.025, "Black")
    m.prism([(-0.14, 0.10), (-0.42, 0.10), (-0.50, -0.10), (-0.66, -0.55), (-0.36, -0.62), (-0.22, -0.18)], 0.085, "Black", bevel=0.03)
    m.box(-0.18, 0.30, -0.17, -0.13, 0.03, "DarkMetal")                                  # trigger guard
    m.box(0.26, 0.30, -0.17, 0.10, 0.03, "DarkMetal")
    m.prism([(-0.02, 0.10), (0.05, 0.10), (0.06, -0.04), (0.10, -0.10), (0.05, -0.11), (0.0, -0.03)], 0.02, "LightMetal")
    m.prism([(-0.95, 0.47), (-0.95, 0.14), (-1.20, 0.10), (-1.72, -0.24), (-1.98, -0.24), (-1.98, 0.50)], 0.085, "Black", bevel=0.03)
    m.box(-2.06, -1.98, -0.27, 0.52, 0.08, "Grey")                                       # butt plate
    m.prism([(1.35, 0.10), (2.40, 0.15), (2.40, 0.40), (1.35, 0.42)], 0.125, "Black", bevel=0.035)
    for i in range(5):
        m.box(1.48 + i * 0.18, 1.55 + i * 0.18, 0.18, 0.36, 0.132, "Grey")              # handguard ribs
    m.rod((1.30, 0.50, 0), (3.62, 0.50, 0), 0.052, "Metal", 10)                          # barrel
    m.box(1.35, 2.30, 0.42, 0.45, 0.07, "DarkMetal")
    for i in range(6):
        m.box(1.45 + i * 0.15, 1.52 + i * 0.15, 0.44, 0.575, 0.065, "DarkMetal")        # heat shield
    m.rod((2.40, 0.29, 0), (3.00, 0.29, 0), 0.042, "Metal", 8)                           # gas tube
    m.box(2.94, 3.10, 0.23, 0.57, 0.06, "DarkMetal", bevel=0.01)
    m.prism([(2.98, 0.57), (3.08, 0.57), (3.05, 0.78), (3.01, 0.78)], 0.02, "DarkMetal")  # front sight
    m.rod((3.62, 0.50, 0), (3.92, 0.50, 0), 0.062, "Black", 10, 0.078)                   # flash hider
    m.box(1.18, 1.26, 0.50, 0.86, 0.03, "DarkMetal", z=-0.04)                            # carrying handle
    m.rod((1.00, 0.88, -0.04), (1.62, 0.88, -0.04), 0.05, "Black", 8)
    m.box(0.36, 1.08, -0.66, 0.06, 0.21, "Olive", z=-0.05, bevel=0.03)                   # ammunition box
    m.box(0.34, 1.10, 0.02, 0.10, 0.20, "Black", z=-0.05)
    m.box(0.52, 0.92, -0.46, -0.16, 0.215, "Olive", z=-0.05)
    for i, (y, z) in enumerate(((0.10, -0.235), (0.18, -0.25), (0.26, -0.255), (0.34, -0.25), (0.42, -0.225), (0.49, -0.18))):
        m.rod((0.46, y, z), (0.80, y, z), 0.034, "Brass", 6)                             # belt
        m.rod((0.80, y, z), (0.95, y, z), 0.024, "Wood", 6, 0.006)
    m.rod((0.55, 0.36, 0.13), (0.55, 0.36, 0.25), 0.03, "LightMetal", 6)                 # charging handle
    for side in (-1, 1):
        m.rod((2.88, 0.20, side * 0.07), (1.62, 0.06, side * 0.10), 0.026, "Metal", 6)   # folded bipod
        m.box(1.50, 1.64, 0.02, 0.09, 0.035, "Black", z=side * 0.10)
    m.box(2.84, 2.96, 0.13, 0.25, 0.10, "DarkMetal")
    return m


def combat_knife():
    """Clip-point combat knife, modelled here. The origin is the middle of the grip, the blade points along +x, edge down."""
    m = Mesh()
    m.rings([(-2.95, 0, 0.42, 0.34), (-2.85, 0, 0.62, 0.48), (-2.45, 0, 0.62, 0.48), (-2.35, 0, 0.5, 0.4)], "DarkMetal")
    grip, x = [], -2.35
    for i in range(5):  # rubber rings with grooves between them
        swell = 0.06 * math.sin(math.pi * (i + 0.5) / 5)
        grip += [(x, 0, 0.44, 0.33), (x + 0.1, 0, 0.55 + swell, 0.42 + swell / 2), (x + 0.68, 0, 0.55 + swell, 0.42 + swell / 2),
                 (x + 0.78, 0, 0.44, 0.33)]
        x += 0.83
    m.rings(grip, "Black")
    m.prism([(1.75, -1.12), (2.15, -1.12), (2.15, 1.0), (1.75, 1.0)], 0.42, "DarkMetal", bevel=0.1)
    # x: spine, groove from / to, start of the bevel, edge, half thickness at the spine
    blade = [(2.1, 0.62, 0.34, 0.1, -0.12, -0.6, 0.13), (2.6, 0.62, 0.34, 0.1, -0.12, -0.72, 0.13),
             (6.0, 0.62, 0.34, 0.1, -0.12, -0.72, 0.13), (6.6, 0.5, 0.28, 0.1, -0.1, -0.7, 0.1),
             (7.4, 0.3, 0.2, 0.1, -0.05, -0.56, 0.06), (8.2, 0.16, 0.12, 0.06, 0.0, -0.26, 0.04), (8.75, 0.1, 0.09, 0.08, 0.06, 0.04, 0.02)]
    def rows(x, spine, groove, floor, bevel, edge, w):  # (y, half thickness)
        return [(x, spine, w), (x, groove, w), (x, floor, w * 0.75), (x, bevel, w), (x, edge, 0.0)]
    for a, b in zip(blade, blade[1:]):
        ra, rb = rows(*a), rows(*b)
        for (p, q, r, s), material in zip(zip(ra, rb, ra[1:], rb[1:]), ("LightMetal", "Metal", "LightMetal", "Edge")):
            m.face([r, s, q, p], material)
            m.face([(c[0], c[1], -c[2]) for c in (p, q, s, r)], material)
        (x0, y0, w0), (x1, y1, w1) = ra[0], rb[0]
        m.face([(x0, y0, w0), (x1, y1, w1), (x1, y1, -w1), (x0, y0, -w0)], "LightMetal")
    return m


# id: (model, trigger anchor (x, y), reference gun, units per source unit, colour overrides)
GUNS = {
    "ump45": (load("SubmachineGun_2"), (0.40, 0.22), "ak47", 3.05, {}),
    "skorpion": (load("SubmachineGun_4"), (0.30, 0.25), "deagle", 3.1, {"Metal": (92, 94, 98)}),
    "mdr": (load("Bullpup_3"), (0.37, 0.33), "ak47", 3.3,
            {"Main": (160, 138, 104), "MainLight": (176, 154, 118), "MainDark": (62, 60, 56)}),
    "m249": (light_machine_gun(), (0.02, 0.10), "ak47", 3.05, {}),
    "ssg08": (load("SniperRifle_4"), (0.62, -0.12), "ak47", 3.4, {}),
    "sawed_off": (load("Shotgun_SawedOff"), (0.47, 0.05), "ak47", 3.3, {}),
    "deagle": (load("Revolver_1"), (0.42, 0.08), "deagle", 3.9, {"Metal": (128, 131, 137), "LightMetal": (176, 179, 184)}),
    "usp_s": (suppressed_pistol(), (0.43, 0.27), "deagle", 3.9, {"LightMetal": (104, 106, 110)}),
    "p90": (load_gltf("puresaltt", {"Plastic_.0250": "Main", "Plastic_.0125": "Black", "Metal_.0375": "DarkMetal",
                                    "Metal_.0500": "Metal", "Metal_.1000": "LightMetal", "Clear_Orange_.0875": "Magazine"}),
            (-0.14, -0.0175), "p90", 27.6, {"Main": (54, 56, 59), "Black": (40, 41, 43)}),
}


# ---- hold pose of the reference gun (geometry-file space) ----
def bone_matrix(r):
    x, y, z = np.radians([-r[0], r[1], -r[2]])
    c, s = np.cos, np.sin
    mx = np.array([[1, 0, 0], [0, c(x), -s(x)], [0, s(x), c(x)]])
    my = np.array([[c(y), 0, s(y)], [0, 1, 0], [-s(y), 0, c(y)]])
    mz = np.array([[c(z), -s(z), 0], [s(z), c(z), 0], [0, 0, 1]])
    return mz @ my @ mx


def read(path):
    return json.loads(path.read_text(encoding="utf-8"))


def write(path, obj, compact=False):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(obj, ensure_ascii=False, indent=None if compact else 4) + "\n", encoding="utf-8", newline="\n")


@functools.cache  # asked for with every polygon; build() keeps the hold of a reference gun as it is
def reference_hold(gun):
    bones = read(RP / "models" / "entity" / "gun" / f"{gun}.geo.json")["minecraft:geometry"][0]["bones"]
    bone = next(b for b in bones if b["name"] == "bone")
    animations = read(next((RP / "animations" / "gun").glob(f"{gun}.anim*.json")))["animations"]
    return bone["pivot"], bone.get("rotation", [0, 0, 0]), animations


def to_bone_space(points, gun, anchor, scale):
    """Source coordinates -> file coordinates of a bone that is held like the reference gun's bone."""
    pivot, rest, animations = reference_hold(gun)
    hold = animations[f"animation.{gun}.fpp_hold"]["bones"]["bone"]
    m = bone_matrix(np.add(rest, hold["rotation"]))
    hand = (np.array(REFERENCE[gun]) + (points - [*anchor, 0]) * scale) @ CAMERA
    return (hand - pivot - hold["position"]) @ m / hold.get("scale", 1) + pivot


# ---- polygons ----
def triangulate(points):
    """Ear clipping of a planar, possibly concave polygon; returns index triples."""
    n = sum(np.cross(points[i - 1], points[i]) for i in range(len(points)))
    drop = int(np.argmax(np.abs(n)))
    flat = np.delete(points, drop, axis=1) * ([1, 1] if (n[drop] > 0) != (drop == 1) else [-1, 1])
    cross = lambda a, b, c: (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    left, out = list(range(len(points))), []
    while len(left) > 3:
        for k in range(len(left)):
            a, b, c = left[k - 1], left[k], left[(k + 1) % len(left)]
            pa, pb, pc = flat[a], flat[b], flat[c]
            if cross(pa, pb, pc) <= 1e-12:
                continue
            if any(cross(pa, pb, flat[p]) >= 0 and cross(pb, pc, flat[p]) >= 0 and cross(pc, pa, flat[p]) >= 0
                   for p in left if p not in (a, b, c)
                   and min(np.abs(flat[p] - q).max() for q in (pa, pb, pc)) > 1e-9):
                continue
            out.append((a, b, c))
            del left[k]
            break
        else:  # only degenerate corners left
            out.append(tuple(left[:3]))
            del left[1]
    return out + [tuple(left)]


def polygons(mesh):
    """[(vertex coordinates (3 or 4), normal, material)]; quads stay whole when flat and convex."""
    v, result = np.array(mesh.v), []
    for indices, material in mesh.f:
        p = v[indices]
        normal = sum(np.cross(p[i - 1] - p[0], p[i] - p[0]) for i in range(len(p)))
        length = np.linalg.norm(normal)
        if length < 1e-10:
            continue
        normal = normal / length
        corners = [np.cross(p[i] - p[i - 1], p[(i + 1) % len(p)] - p[i]).dot(normal) for i in range(len(p))]
        if len(p) == 3 or (len(p) == 4 and min(corners) > 0):
            result.append((p, normal, material))
        else:
            result += [(p[list(t)], normal, material) for t in triangulate(p)]
    return result


# ---- texture ----
def paint(material, colour, rng):
    tile = np.zeros((TILE_H, TILE_W, 3))
    grain = [rng.choice((-10, -5, 0, 0, 5)) for _ in range(TILE_H)]
    for y in range(TILE_H):
        light = 12 - 24 * y / (TILE_H - 1)  # lighter towards the top of the gun
        for x in range(TILE_W):
            if material in ("Wood", "DarkWood"):
                if rng.random() < 0.12:
                    grain[y] = rng.choice((-14, -8, 0, 4, 8))
                n = grain[y] + rng.choice((-3, 0, 3))
            elif material in METAL:
                n = rng.choice((-4, -2, 0, 0, 2, 4)) + (9 if rng.random() < 0.02 else 0)
            else:
                n = rng.choice((-5, -2, 0, 2, 4))
            tile[y, x] = [c + n + light for c in colour]
    return np.clip(tile, 0, 255).astype(np.uint8)


def skin(name, polys, overrides):
    """The texture, and the function that maps a vertex to its pixel."""
    rng = random.Random(name)
    points = np.concatenate([p for p, *_ in polys])
    low, high = points.min(axis=0), points.max(axis=0)
    materials = sorted({m for *_, m in polys})
    assert len(materials) <= 8, "texture full"
    image = np.zeros((TEX, TEX, 4), np.uint8)
    corner = {}
    for i, material in enumerate(materials):
        corner[material] = (i % 2 * TILE_W, i // 2 * TILE_H)
        x, y = corner[material]
        image[y:y + TILE_H, x:x + TILE_W, :3] = paint(material, overrides.get(material, COLOURS[material]), rng)
        image[y:y + TILE_H, x:x + TILE_W, 3] = 255

    texel = min((TILE_W - 2) / (high[0] - low[0]), (TILE_H - 2) / (high[1] - low[1]))  # texels per source unit
    def pixel(p, normal, material):
        side = int(np.argmax(np.abs(normal)))
        x, y, z = p[0] - low[0], high[1] - p[1], p[2] - low[2]
        u, v = {0: (x + z, y), 1: (x, y + z), 2: (x, y)}[side]  # ends and tops: continue across the thickness
        cx, cy = corner[material]
        return (cx + min(TILE_W - 1, max(1, 1 + u * texel)), cy + min(TILE_H - 1, max(1, 1 + v * texel)))
    return image, pixel


def tables(polys, pixel, place):
    """The parts of a poly_mesh, and the polygons for icon(). `place`: source coordinates -> file coordinates."""
    positions, normals, uvs, faces, shaded = [], [], [], [], []
    seen = {}
    def index(table, name, value):
        key = (name, *np.round(value, 4))
        if key not in seen:
            seen[key] = len(table)
            table.append([round(float(c), 4) + 0.0 for c in value])
        return seen[key]
    origin = place(np.zeros((1, 3)))[0]
    for p, normal, material in polys:
        placed = place(p)
        direction = place(normal[None])[0] - origin
        direction /= np.linalg.norm(direction)
        px = [pixel(c, normal, material) for c in p]
        shaded.append((p, normal, px))
        ni = index(normals, "n", direction)
        face = [[index(positions, "p", c), ni, index(uvs, "u", (u / TEX, 1 - v / TEX))]  # v counts from the bottom
                for c, (u, v) in zip(placed, px)]
        faces.append(face if len(face) == 4 else face + [face[0]])
    return positions, normals, uvs, faces, shaded


def build(gun):
    mesh, anchor, reference, scale, overrides = GUNS[gun]
    polys = polygons(mesh)
    image, pixel = skin(gun, polys, overrides)
    positions, normals, uvs, faces, shaded = tables(polys, pixel, lambda p: to_bone_space(p, reference, anchor, scale))

    dropped(gun, polys, scale, uvs, faces)

    pivot, rest, animations = reference_hold(reference)
    write(RP / "models" / "entity" / "gun" / f"{gun}.geo.json", {
        "format_version": "1.16.0",
        "minecraft:geometry": [{
            "description": {"identifier": f"geometry.{gun}", "texture_width": 16, "texture_height": 16,
                            "visible_bounds_width": 3, "visible_bounds_height": 3, "visible_bounds_offset": [0, 1, 0]},
            "bones": [{"name": "bone", "pivot": pivot, "rotation": rest,
                       "poly_mesh": {"normalized_uvs": True, "positions": positions, "normals": normals, "uvs": uvs,
                                     "polys": faces}}],
        }],
    }, compact=True)
    texture = Image.fromarray(image, "RGBA")
    texture.save(RP / "textures" / "models" / "gun" / f"{gun}.png", optimize=True)
    icon(shaded, image).save(RP / "textures" / "items" / "gun" / f"{gun}.png", optimize=True)
    write(RP / "animations" / "gun" / f"{gun}.animation.json", {
        "format_version": "1.8.0",
        "animations": {f"animation.{gun}.{view}_hold": animations[f"animation.{reference}.{view}_hold"] for view in ("fpp", "tpp")},
    })
    attachable = read(RP / "attachables" / "gun" / f"{reference}.json")
    desc = attachable["minecraft:attachable"]["description"]
    desc.update({"identifier": f"xblockfire:{gun}", "geometry": {"default": f"geometry.{gun}"}})
    desc["textures"]["default"] = f"textures/models/gun/{gun}"
    write(RP / "attachables" / "gun" / f"{gun}.json", attachable)
    length = np.ptp(np.concatenate([p[:, 0] for p, *_ in polys])) * scale
    print(f"{gun}: {len(faces)} polygons, {length:.1f} units long")


def dropped(gun, polys, scale, uvs, faces):
    """The gun lying on its side on the ground; same bones as the files of gen_dropped_gun.py. Texture as in the hand."""
    points = np.concatenate([p for p, *_ in polys])
    centre = (points.min(axis=0) + points.max(axis=0)) / 2
    half = float(points[:, 2].max() - points[:, 2].min()) / 2 * scale
    to_file = lambda p: np.stack([-p[:, 2], p[:, 1], -p[:, 0]], axis=1)  # muzzle north; geometry files are mirrored
    positions, normals, seen, out = [], [], {}, []
    def index(table, name, value):
        key = (name, *np.round(value, 4))
        if key not in seen:
            seen[key] = len(table)
            table.append([round(float(c), 4) + 0.0 for c in value])
        return seen[key]
    for (p, normal, _), face in zip(polys, faces):
        placed = to_file((p - centre) * scale) + [0, half, 0]
        ni = index(normals, "n", to_file(normal[None])[0])
        corners = [[index(positions, "p", c), ni, uv] for c, (*_, uv) in zip(placed, face)]
        out.append(corners if len(corners) == 4 else corners + [corners[0]])
    write(RP / "models" / "entity" / "dropped_gun" / f"{gun}.geo.json", {
        "format_version": "1.16.0",
        "minecraft:geometry": [{
            "description": {"identifier": f"geometry.dropped_{gun}", "texture_width": 16, "texture_height": 16,
                            "visible_bounds_width": 3, "visible_bounds_height": 2, "visible_bounds_offset": [0, 0.5, 0]},
            "bones": [{"name": "xbf_spin", "pivot": [0, 0, 0]},
                      {"name": "xbf_tilt", "parent": "xbf_spin", "pivot": [0, round(half, 4), 0], "rotation": [0, 0, 90]},
                      {"name": "bone", "parent": "xbf_tilt", "pivot": [0, 0, 0],
                       "poly_mesh": {"normalized_uvs": True, "positions": positions, "normals": normals, "uvs": uvs,
                                     "polys": out}}],
        }],
    }, compact=True)


def icon(polys, texture, size=400, scale=2, margin=0.96, bright=1.15):
    """Left side of the gun, muzzle to the upper left, like the icons of the other guns."""
    big, c = size * scale, math.sqrt(0.5)
    view = np.array([[-c, c, 0], [c, c, 0]])       # x (muzzle) -> left and up; image x right, y up
    light = np.array([-0.2, 0.75, -0.63])
    flat = [(p @ view.T, p[:, 2], n, uv) for p, n, uv in polys if n[2] < 0.05]
    every = np.concatenate([q for q, *_ in flat])
    low, high = every.min(axis=0), every.max(axis=0)
    k = big * margin / (high - low).max()
    shift = big / 2 - (low + high) / 2 * k
    colour, depth = np.zeros((big, big, 4), np.uint8), np.full((big, big), np.inf)
    for q, z, n, uv in flat:
        q = q * k + shift
        q[:, 1] = big - q[:, 1]
        shade = 0.72 + 0.4 * max(0.0, float(n @ light))
        for t in ((0, 1, 2), (0, 2, 3))[:len(q) - 2]:
            a, b, d = q[list(t)]
            area = (b[0] - a[0]) * (d[1] - a[1]) - (b[1] - a[1]) * (d[0] - a[0])
            if abs(area) < 1e-9:
                continue
            x0, y0 = np.maximum(np.floor(q[list(t)].min(axis=0)).astype(int), 0)
            x1, y1 = np.minimum(np.ceil(q[list(t)].max(axis=0)).astype(int) + 1, big)
            gx, gy = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
            wb = ((gx - a[0]) * (d[1] - a[1]) - (gy - a[1]) * (d[0] - a[0])) / area
            wd = ((b[0] - a[0]) * (gy - a[1]) - (b[1] - a[1]) * (gx - a[0])) / area
            wa = 1 - wb - wd
            zz = wa * z[t[0]] + wb * z[t[1]] + wd * z[t[2]]
            hit = (wa >= -1e-6) & (wb >= -1e-6) & (wd >= -1e-6) & (zz < depth[y0:y1, x0:x1])
            u = np.clip((wa * uv[t[0]][0] + wb * uv[t[1]][0] + wd * uv[t[2]][0])[hit].astype(int), 0, TEX - 1)
            v = np.clip((wa * uv[t[0]][1] + wb * uv[t[1]][1] + wd * uv[t[2]][1])[hit].astype(int), 0, TEX - 1)
            depth[y0:y1, x0:x1][hit] = zz[hit]
            rgb = np.clip(texture[v, u, :3] * shade * bright, 0, 255)
            colour[y0:y1, x0:x1][hit] = np.concatenate([rgb, np.full((len(rgb), 1), 255)], axis=1).astype(np.uint8)
    return Image.fromarray(colour, "RGBA").resize((size, size), Image.LANCZOS)


def knife():
    """Lies along -z (blade) with the edge down, the middle of the grip at the origin; gen_gun_anim.py puts it in the hand."""
    polys = polygons(combat_knife())
    image, pixel = skin("knife", polys, {"LightMetal": (164, 168, 175), "Metal": (112, 116, 124), "Black": (72, 74, 80)})
    positions, normals, uvs, faces, shaded = tables(polys, pixel, lambda p: np.stack([-p[:, 2], p[:, 1], -p[:, 0]], axis=1))
    write(RP / "models" / "entity" / "knife" / "knife.geo.json", {
        "format_version": "1.16.0",
        "minecraft:geometry": [{
            "description": {"identifier": "geometry.xbf_knife", "texture_width": 16, "texture_height": 16,
                            "visible_bounds_width": 3, "visible_bounds_height": 3, "visible_bounds_offset": [0, 1, 0]},
            "bones": [{"name": "knife", "pivot": [0, 0, 0],
                       "poly_mesh": {"normalized_uvs": True, "positions": positions, "normals": normals, "uvs": uvs,
                                     "polys": faces}}],
        }],
    }, compact=True)
    path = RP / "textures" / "models" / "knife" / "knife.png"
    path.parent.mkdir(parents=True, exist_ok=True)
    Image.fromarray(image, "RGBA").save(path, optimize=True)
    # The slot shows the icon at about 48 pixels: a broader knife than the model, with a dark rim, pointing to the right.
    wide = [(p * [1, 1.45, 1], normal, px) for p, normal, px in shaded]
    picture = icon(wide, image, margin=0.92, bright=1.2).transpose(Image.FLIP_LEFT_RIGHT)
    rim = Image.new("RGBA", picture.size, (22, 23, 26, 255))
    rim.putalpha(picture.getchannel("A").filter(ImageFilter.MaxFilter(13)))
    rim.alpha_composite(picture)
    rim.save(RP / "textures" / "items" / "knife.png", optimize=True)
    print(f"knife: {len(faces)} polygons")


for name in GUNS:
    build(name)
knife()
items = read(RP / "textures" / "item_texture.json")
for name in GUNS:
    items["texture_data"][name] = {"textures": f"textures/items/gun/{name}"}
write(RP / "textures" / "item_texture.json", items)
