"""Muzzle flash of the guns, used by gen_gun_anim.py.

The flash is part of the gun's own model: the bone xbf_muzzle at the end of the barrel, a child of the bone that carries the
hold pose, so it follows every pose and animation. Two render controllers draw the attachable: one the gun without
the flash, one only the flash, for FLASH_TIME after each shot. The shots are the ones the fire animation plays
(player:shot_seq, or the predicted first shot), nothing is sent for it.
"""
import math

from PIL import Image

BONE = "xbf_muzzle"
FLASH_TIME = 0.05  # seconds
# id: diameter in first / third person, in 1/16 block. In first person about 0.25 (pistols, SMGs), 0.32 (rifles) or 0.4
# (snipers, shotguns) of the distance from the camera to the muzzle, so that it stays clear of the crosshair.
# Left out = no flash (silenced).
SIZES = {
    "glock17": (11.5, 5), "deagle": (3.8, 7), "ak47": (4.5, 7), "m4a4": (8, 6), "p90": (3.8, 5), "awp": (12, 11),
    "sg200": (4.5, 9), "ump45": (2.7, 5), "skorpion": (3.2, 5), "mdr": (4, 6), "m249": (5.7, 8), "ssg08": (7.8, 9),
    "sawed_off": (5.7, 10),
}
# bone, muzzle, direction of the guns that cannot be measured: a cube model, a front sight as far forward as the barrel
MUZZLES = {"glock17": ("main", (0, 20.35, -26), (0, 0, -1)), "ak47": ("bone", (-6.77, 2.705, 0), (-1, 0, 0))}
LENGTH, WIDTH = 1.1, 0.55  # of the two planes along the barrel; the round one across it has size 1
TILE = 32

ON_SHOT = [f"v.xbf_flash_until = q.life_time + {FLASH_TIME};", "v.xbf_flash_roll = math.random(0, 360);",
           "v.xbf_flash_size = math.random(0.85, 1.15);"]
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


def flash_bone(parent, point, direction):
    """The flash with diameter 1: a round plane across the barrel and two crossed ones along it, drawn on both sides."""
    side = [abs(direction[2]), 0, abs(direction[0])]
    up = [0, 1, 0]
    at = lambda f, s, u: [round(p + f * a + s * b + u * c, 4) for p, a, b, c in zip(point, direction, side, up)]
    w = WIDTH / 2
    planes = [
        ([at(0.04, -0.5, -0.5), at(0.04, 0.5, -0.5), at(0.04, 0.5, 0.5), at(0.04, -0.5, 0.5)], 0),
        ([at(0, -w, 0), at(LENGTH, -w, 0), at(LENGTH, w, 0), at(0, w, 0)], 4),
        ([at(0, 0, -w), at(LENGTH, 0, -w), at(LENGTH, 0, w), at(0, 0, w)], 4),
    ]
    polys = []
    for n, (_, uv) in enumerate(planes):
        corners = [[n * 4 + i, 0, uv + i] for i in range(4)]
        polys += [corners, corners[::-1]]
    return {"name": BONE, "parent": parent, "pivot": list(point), "poly_mesh": {
        "normalized_uvs": True, "positions": [p for corners, _ in planes for p in corners], "normals": [[0, 1, 0]],
        "uvs": [[0, 0], [0.5, 0], [0.5, 1], [0, 1], [0.5, 0], [1, 0], [1, 1], [0.5, 1]], "polys": polys}}


def animation(size, direction):
    """Size and turn of the flash, both different for every shot."""
    roll = "v.xbf_flash_roll ?? 0.0"
    scale = f"{round(size, 3)} * (v.xbf_flash_size ?? 1.0)"
    return {"loop": True, "bones": {BONE: {"rotation": [roll, 0, 0] if direction[0] else [0, 0, roll], "scale": [scale] * 3}}}


RENDER_CONTROLLERS = {
    "format_version": "1.8.0",
    "render_controllers": {
        "controller.render.xbf_gun": {
            "geometry": "Geometry.default", "materials": [{"*": "Material.default"}], "textures": ["Texture.default"],
            "part_visibility": [{"*": True}, {BONE: False}],
        },
        "controller.render.xbf_muzzle_flash": {
            "geometry": "Geometry.default", "materials": [{"*": "Material.flash"}], "textures": ["Texture.flash"],
            "part_visibility": [{"*": False}, {BONE: True}],
            "ignore_lighting": True,
        },
    },
}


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
