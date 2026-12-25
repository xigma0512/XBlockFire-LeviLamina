"""Muzzle flash of the guns, used by gen_gun_anim.py.

The flash is part of the gun's own model: bones at the end of the barrel, children of the bone that carries the hold pose,
so they follow every pose and animation. There
are VARIANTS of it for each view; one of them is visible for FLASH_TIME after each shot. The shots are the ones the fire
animation plays (player:shot_seq, or the predicted first shot), nothing is sent for it.

One render controller draws the gun and the flash. With a second one for the flash, the client applied the fixed offset of
a model bound to the hand (24 down) once more to what that one drew: the flash was far above the gun. One controller means
one texture, so held_texture() puts the flash to the right of the gun's own texture and add() halves the gun's texture
coordinates to match; without_flash() undoes that.
"""
import math

from PIL import Image

PREFIX = "xbf_muzzle"
VIEWS = ("fpp", "tpp")
VARIANTS = [(0, 1.0), (40, 0.86), (75, 1.14)]  # turn about the barrel in degrees, size
BONES = [f"{PREFIX}_{i}" for i in range(len(VIEWS) * len(VARIANTS))]  # those of the first person first
FLASH_TIME = 0.05  # seconds
# id: diameter in first / third person, in 1/16 block. In first person about 0.22 (pistols, SMGs), 0.28 (rifles) or 0.35
# (snipers, shotguns) of the distance from the camera to the muzzle (FIRST_PERSON and HAND_AT in gen_gun_anim.py), so that it
# stays clear of the crosshair.
# Left out = no flash (silenced).
SIZES = {
    "glock17": (3, 5), "deagle": (2.9, 7), "ak47": (5.1, 7), "m4a4": (4.9, 6), "p90": (3.8, 5), "awp": (7.3, 11),
    "sg200": (5.4, 9), "ump45": (3.4, 5), "skorpion": (3, 5), "mdr": (4.6, 6), "m249": (5.3, 8), "ssg08": (6.9, 9),
    "sawed_off": (5.4, 10),
}
# bone, muzzle, direction of the guns that cannot be measured: a cube model, a front sight as far forward as the barrel
MUZZLES = {"glock17": ("main", (0, 20.35, -26), (0, 0, -1)), "ak47": ("bone", (-6.77, 2.705, 0), (-1, 0, 0))}
LENGTH, WIDTH = 1.1, 0.55  # of the two planes along the barrel; the round one across it has size 1
TILE = 32



def on_shot(view):
    first = VIEWS.index(view) * len(VARIANTS)
    return [f"v.xbf_flash_until = q.life_time + {FLASH_TIME};",
            f"v.xbf_flash_kind = math.random_integer({first}, {first + len(VARIANTS) - 1});"]


ACTIVE = "q.life_time < (v.xbf_flash_until ?? 0.0)"


def muzzle(gun, bone, forward):
    """(bone, point, direction) of the end of the barrel; `forward`: the direction of the shots in the bone's space."""
    if gun in MUZZLES:
        return MUZZLES[gun]
    axis = max(range(3), key=lambda i: abs(forward[i]))
    sign = 1 if forward[axis] > 0 else -1
    points = bone["poly_mesh"]["positions"]
    along = [p[axis] * sign for p in points]
    tip = [p for p, a in zip(points, along) if a > max(along) - 0.012 * (max(along) - min(along))]
    centre = [(min(p[i] for p in tip) + max(p[i] for p in tip)) / 2 for i in range(3)]
    centre[axis] = max(along) * sign
    return bone["name"], [round(c, 3) for c in centre], [sign if i == axis else 0 for i in range(3)]


def _uv_box(tile, width):
    """Left, right, top and bottom of a flash tile in held_texture() of a gun with a texture this wide, 0..1."""
    side = max(width, 2 * TILE)
    return (side + tile * TILE) / (2 * side), (side + (tile + 1) * TILE) / (2 * side), 0.0, TILE / side


def flash_bones(parent, point, direction, sizes, texture_width):
    """The flash of every view and variant: a round plane across the barrel and two crossed ones along it, two-sided."""
    side, up = [abs(direction[2]), 0, abs(direction[0])], [0, 1, 0]
    uvs = []
    for tile in range(2):
        left, right, top, bottom = _uv_box(tile, texture_width)
        uvs += [[left, 1 - bottom], [right, 1 - bottom], [right, 1 - top], [left, 1 - top]]
    bones = []
    for n, (size, (turn, factor)) in enumerate((size, variant) for size in sizes for variant in VARIANTS):
        c, s, k = math.cos(math.radians(turn)), math.sin(math.radians(turn)), size * factor
        across = [[c * a + s * b for a, b in zip(side, up)], [c * b - s * a for a, b in zip(side, up)]]
        at = lambda f, x, y: [p + k * (f * d + x * a + y * b) for p, d, a, b in zip(point, direction, *across)]
        w = WIDTH / 2
        planes = [([at(0.04, -0.5, -0.5), at(0.04, 0.5, -0.5), at(0.04, 0.5, 0.5), at(0.04, -0.5, 0.5)], 0),
                  ([at(0, -w, 0), at(LENGTH, -w, 0), at(LENGTH, w, 0), at(0, w, 0)], 4),
                  ([at(0, 0, -w), at(LENGTH, 0, -w), at(LENGTH, 0, w), at(0, 0, w)], 4)]
        polys = []
        for i, (_, uv) in enumerate(planes):
            corners = [[i * 4 + j, 0, uv + j] for j in range(4)]
            polys += [corners, corners[::-1]]
        bones.append({"name": BONES[n], "parent": parent["name"], "pivot": parent["pivot"], "poly_mesh": {
            "normalized_uvs": True, "positions": [[round(v, 4) for v in p] for corners, _ in planes for p in corners],
            "normals": [[0, 1, 0]], "uvs": uvs, "polys": polys}})
    return bones


def flash_cubes(parent, point, direction, sizes, texture_width, units):
    """The same for a model of cubes (glock17, muzzle towards -z), made of flat cubes: how the coordinates of a mesh relate
    to those of cubes is not known for sure. `units`: the width of the gun's own texture in texture coordinates."""
    assert list(direction) == [0, 0, -1]
    x, y, z = point
    boxes = [_uv_box(tile, texture_width) for tile in range(2)]
    front, flame = ({"uv": [left * 2 * units, top * units], "uv_size": [(right - left) * 2 * units, (bottom - top) * units]}
                    for left, right, top, bottom in boxes)
    mirrored = {"uv": [flame["uv"][0] + flame["uv_size"][0], flame["uv"][1]], "uv_size": [-flame["uv_size"][0], flame["uv_size"][1]]}
    bones = []
    for n, (size, (turn, factor)) in enumerate((size, variant) for size in sizes for variant in VARIANTS):
        k = size * factor
        w, length = k * WIDTH, k * LENGTH
        cube = lambda angle, origin, dims, faces: {"origin": [round(v, 4) for v in origin], "size": [round(v, 4) for v in dims],
                                                   "pivot": list(point), "rotation": [0, 0, angle], "uv": faces}
        along = lambda angle: cube(angle, [x, y - w / 2, z - length], [0, w, length], {"east": flame, "west": mirrored})
        bones.append({"name": BONES[n], "parent": parent["name"], "pivot": parent["pivot"], "cubes": [
            cube(turn, [x - k / 2, y - k / 2, z - 0.04 * k], [k, k, 0], {"north": front, "south": front}),
            along(turn), along(turn + 90)]})
    return bones


def _scale_u(geo, factor):
    for bone in geo["bones"]:
        if "poly_mesh" in bone:  # 0..1; the coordinates of cubes are relative to texture_width
            scaled = [(u * factor, v) for u, v in bone["poly_mesh"]["uvs"]]
            bone["poly_mesh"]["uvs"] = [[int(u) if u == int(u) else u, v] for u, v in scaled]


def without_flash(geo):
    """The model as it was before add(), for its own texture."""
    bones = [b for b in geo["bones"] if not b["name"].startswith(PREFIX)]
    lit = len(bones) < len(geo["bones"])
    geo["bones"] = bones
    if lit:
        _scale_u(geo, 2)
        geo["description"]["texture_width"] //= 2


def add(geo, gun, held, forward, scales, texture_width):
    """Adds the flash to a model without one. `held`: the bone with the hold pose, `scales`: its scale in first / third person."""
    name, point, direction = muzzle(gun, held, forward)
    parent = next(b for b in geo["bones"] if b["name"] == name)
    sizes = [size / scale for size, scale in zip(SIZES[gun], scales)]
    units = geo["description"]["texture_width"]
    _scale_u(geo, 0.5)
    geo["description"]["texture_width"] = 2 * units
    geo["bones"] += (flash_bones(parent, point, direction, sizes, texture_width) if "poly_mesh" in held
                     else flash_cubes(parent, point, direction, sizes, texture_width, units))


RENDER_CONTROLLERS = {
    "format_version": "1.8.0",
    "render_controllers": {
        "controller.render.xbf_gun": {
            "geometry": "Geometry.default", "textures": ["Texture.default"],
            "materials": [{"*": "Material.default"}, {f"{PREFIX}*": "Material.flash"}],
            "part_visibility": [{"*": True}, *({bone: f"{ACTIVE} && v.xbf_flash_kind == {i}"} for i, bone in enumerate(BONES))],
        },
    },
}


def held_texture(gun):
    """The gun's own texture in the left half, the two flash tiles at the top left of the right half."""
    side = max(gun.width, 2 * TILE)
    image = Image.new("RGBA", (2 * side, side), (255, 150, 40, 0))
    image.paste(gun.convert("RGBA").resize((side, side), Image.NEAREST), (0, 0))
    image.paste(texture(), (side, 0))
    return image


def texture():
    """Left tile: seen along the barrel, a core with spikes. Right tile: from the side, muzzle on the left."""
    spikes = [(0.3, 1.0), (1.25, 0.7), (2.05, 0.95), (3.0, 0.62), (3.9, 1.0), (4.75, 0.75), (5.6, 0.9)]  # angle, length

    def star(x, y):
        r, a = math.hypot(x, y), math.atan2(y, x)
        reach = 0.42 + sum((length - 0.42) * max(0.0, math.cos(a - at)) ** 40 for at, length in spikes)
        return 1 - r / reach

    def flame(x, y):
        t = (x + 1) / 2
        half = 0.9 * math.sqrt(min(1.0, t * 5)) * (1 - t) ** 0.8 * (1 + 0.18 * math.sin(t * 19))
        return (1 - abs(y) / half) * (1 - 0.55 * t) if half > 0.02 else 0

    image = Image.new("RGBA", (2 * TILE, TILE), (255, 150, 40, 0))
    stops = [(0.0, (255, 120, 30, 0)), (0.18, (255, 140, 40, 150)), (0.42, (255, 200, 90, 225)), (0.7, (255, 244, 205, 250)),
             (1.0, (255, 255, 245, 255))]
    for tile, heat_at in enumerate((star, flame)):
        for py in range(TILE):
            for px in range(TILE):
                heat = min(1.0, heat_at((px + 0.5) / TILE * 2 - 1, (py + 0.5) / TILE * 2 - 1))
                for (a, low), (b, high) in zip(stops, stops[1:]):
                    if a < heat <= b:
                        k = (heat - a) / (b - a)
                        image.putpixel((tile * TILE + px, py), tuple(round(l + (h - l) * k) for l, h in zip(low, high)))
    return image
