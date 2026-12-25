"""Generate the first-person animations of the guns (draw / fire / reload), their muzzle flash and the grenades (draw / pull the pin / throw).

Usage (from the repository root): python tools/rp/gen_gun_anim.py [resource_pack_dir]   (default: packs/resource_pack)

How it works
  - Every held-gun geometry gets two wrapper bones: xbf_root (carries the `binding` to the hand) > xbf_anim > the gun.
    The hold pose stays on the gun's own bone; these animations only move xbf_anim, so they add to any hold pose.
  - In first person the hand bone is rotated against the camera by a constant. FORWARD / UP below are the camera axes
    in that space, measured from the barrels and sights of all guns in their fpp_hold pose (they agree within ~4 deg).
    Key poses are written in camera terms (pitch up, yaw right, roll right, move right / up / forward).
  - The controller (controller.animation.xbf.gun_fpp) lives on the attachable and reads the owner's synced properties:
    player:state.reload, player:shot_seq (+1 per shot, GunAnimations.cpp) and player:predict_gun (first shot of a
    press, played without waiting for the server; the server's shot_seq for that shot is swallowed when it arrives).
  - The muzzle flash (muzzle_flash.py) adds bones to the gun, shown in first and third person.
  - Grenades work the same way (controller.animation.xbf.grenade_fpp), driven by the use of the item: held = the pin is out,
    released = thrown. The third-person arms are in gen_rp.py.
The script is idempotent. Run it again after gen_item_models.py. Run gen_dropped_gun.py afterwards.
"""
import json
import math
import re
import sys
from pathlib import Path

from PIL import Image

import muzzle_flash as flash

RP = Path(sys.argv[1] if len(sys.argv) > 1 else "packs/resource_pack")

# id: (attachable, bone of the hold pose, raise, reload, fire rate, style) - GunConfigs.cpp's times in units of 50 ms
GUNS = {
    "glock17": ("main2", 7, 25, 3, "pistol"),
    "deagle": ("bone", 9, 40, 10, "pistol"),
    "ak47": ("bone", 15, 45, 3, "rifle"),
    "m4a4": ("bone", 15, 40, 2.4, "rifle"),
    "p90": ("bone", 12, 50, 1.6, "rifle"),
    "awp": ("bone", 20, 60, 20, "sniper"),
    "sg200": ("bone", 15, 40, 16, "shotgun"),
    "ump45": ("bone", 12, 45, 2.8, "rifle"),
    "skorpion": ("bone", 8, 32, 2.6, "machine_pistol"),
    "mdr": ("bone", 15, 45, 1.2, "rifle"),  # rate: within the burst
    "m249": ("bone", 24, 90, 2.2, "rifle"),
    "ssg08": ("bone", 16, 50, 18, "sniper"),
    "sawed_off": ("bone", 12, 40, 6, "double"),
    "usp_s": ("bone", 7, 28, 3.2, "pistol"),
}
SCOPED = {"ssg08"}  # customScope in GunConfigs.cpp: the gun is hidden behind the scope overlay
# player:view (core/players/TeammateView.cpp): 0 = the player's own hand. The dead see what a teammate does with the item: 1 =
# nothing, 2 = uses it, 3 = sneaks, 4 = both; 5-8 the same for the next teammate. v.xbf_other: for one frame, when these
# are the hands of somebody else than before: the item is drawn again, and the other number of shots is no shot.
VIEW = [
    "v.xbf_view = c.owning_entity->q.property('player:view');",
    "v.xbf_who = v.xbf_view > 4.0 ? 2.0 : (v.xbf_view > 0.0 ? 1.0 : 0.0);",
    "v.xbf_other = v.xbf_who != (v.xbf_was ?? v.xbf_who);",
    "v.xbf_was = v.xbf_who;",
    "v.xbf_does = v.xbf_view > 4.0 ? (v.xbf_view - 4.0) : v.xbf_view;",
    "v.xbf_own_use = c.owning_entity->q.is_using_item;",
    "v.xbf_using = v.xbf_does > 0.0 ? (v.xbf_does == 2.0 || v.xbf_does == 4.0) : v.xbf_own_use;",
]
WRAPPERS = ("xbf_root", "xbf_anim")
BINDING = "q.item_slot_to_bone_name(c.item_slot)"


# ---- small vector / matrix helpers (geometry-file space) ----
def norm(v):
    n = math.sqrt(sum(c * c for c in v))
    return [c / n for c in v]


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def apply(m, v):
    return [dot(row, v) for row in m]


FORWARD = norm([0.72, -0.69, 0.0])
_up = [-0.62, -0.63, -0.46]
UP = norm([u - dot(_up, FORWARD) * f for u, f in zip(_up, FORWARD)])
RIGHT = [-c for c in cross(FORWARD, UP)]  # geometry files are mirrored (rightArm at x = -5), hence the minus


def turn(a, b, deg):
    """Rotation by deg in the plane a -> b (orthonormal)."""
    c, s = math.cos(math.radians(deg)) - 1, math.sin(math.radians(deg))
    return [[(i == j) + c * (a[i] * a[j] + b[i] * b[j]) + s * (b[i] * a[j] - a[i] * b[j]) for j in range(3)]
            for i in range(3)]


def euler(m):
    """Bedrock bone rotation [x, y, z] whose matrix (Rz(-z) Ry(y) Rx(-x) in file space) is m."""
    y = math.asin(max(-1.0, min(1.0, -m[2][0])))
    return [-math.degrees(math.atan2(m[2][1], m[2][2])), math.degrees(y), -math.degrees(math.atan2(m[1][0], m[0][0]))]


def rotation(r):
    x, y, z = (math.radians(v) for v in (-r[0], r[1], -r[2]))
    mx = [[1, 0, 0], [0, math.cos(x), -math.sin(x)], [0, math.sin(x), math.cos(x)]]
    my = [[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]]
    mz = [[math.cos(z), -math.sin(z), 0], [math.sin(z), math.cos(z), 0], [0, 0, 1]]
    return mul(mz, mul(my, mx))


# ---- camera-space key poses: (time 0..1, pitch, yaw, roll, right, up, forward) ----
REST = (0, 0, 0, 0, 0, 0)
DRAW = [(0.0, -40, 14, 18, 1.0, -6.5, -2), (0.4, -7, 3, 4, 0.2, -1.1, -0.4), (0.72, 4, -1, -1, 0, 0.35, 0.1), (1.0, *REST)]


def magazine_reload(bolt_pull):
    """Cant the gun, tug the magazine out, push the new one in, rack the bolt / slide."""
    return [
        (0.0, *REST),
        (0.13, 17, -10, -26, -1.6, -1.2, -0.8),
        (0.24, 19, -11, -29, -1.7, -1.0, -0.8),
        (0.29, 9, -8, -25, -1.6, -2.7, -0.9),   # magazine out
        (0.36, 18, -10, -28, -1.7, -1.3, -0.8),
        (0.48, 21, -12, -31, -1.9, -1.6, -0.9),
        (0.57, 16, -10, -27, -1.6, -1.8, -0.8),
        (0.61, 25, -11, -29, -1.6, -0.1, -0.7),  # magazine in
        (0.67, 17, -10, -26, -1.6, -1.2, -0.8),
        (0.76, 8, 4, 10, -0.6, -0.7, -0.4),
        (0.81, 13, 5, 13, -0.6, -0.8, -0.4 - bolt_pull),  # bolt back
        (0.86, 3, 3, 8, -0.5, -0.5, 0.3),        # bolt home
        (0.92, 5, 1, 3, -0.2, -0.2, 0.0),
        (1.0, *REST),
    ]


def shell_reload(shells):
    """Shotgun: hold it canted and thumb the shells in one by one, then pump."""
    keys = [(0.0, *REST), (0.12, 14, -8, 32, -1.4, -1.0, -0.8)]
    start, end = 0.14, 0.76
    step = (end - start) / shells
    for i in range(shells):
        t = start + i * step
        keys += [(t + step * 0.35, 13, -8, 33, -1.4, -1.5, -0.9), (t + step * 0.6, 20, -9, 30, -1.4, -0.3, -0.3),
                 (t + step * 0.98, 14, -8, 32, -1.4, -1.0, -0.8)]
    return keys + [(0.83, 7, 0, 4, -0.4, -0.5, -1.9), (0.9, 2, 0, 2, -0.1, -0.2, 0.5), (1.0, *REST)]


def break_reload():
    """Double barrel: break it open, tip the shells out, push two in, snap it shut."""
    return [
        (0.0, *REST),
        (0.12, -20, 8, 14, -1.0, -1.4, -0.6),
        (0.2, -26, 9, 16, -1.1, -1.9, -0.8),     # open
        (0.32, 26, 5, 12, -1.0, -0.8, -1.2),     # shells out
        (0.42, -18, 8, 16, -1.2, -1.6, -0.8),
        (0.5, -23, 8, 16, -1.2, -2.1, -0.7),     # first shell
        (0.58, -18, 8, 16, -1.2, -1.6, -0.8),
        (0.66, -23, 7, 15, -1.2, -2.1, -0.7),    # second shell
        (0.74, -18, 7, 14, -1.1, -1.5, -0.7),
        (0.83, 9, 1, 3, -0.3, 0.3, 0.1),         # shut
        (0.9, 2, 0, 1, -0.1, -0.1, 0.0),
        (1.0, *REST),
    ]


RELOAD = {
    "pistol": magazine_reload(1.3), "machine_pistol": magazine_reload(1.3), "rifle": magazine_reload(1.7),
    "sniper": magazine_reload(2.2), "shotgun": shell_reload(6), "double": break_reload(),
}
# Fire: (length in seconds, keys)
FIRE = {
    "pistol": (0.15, [(0.0, *REST), (0.18, 9, 0.5, 0, 0, 0.25, -1.2), (0.5, 4, 0.2, 0, 0, 0.1, -0.4), (1.0, *REST)]),
    "rifle": (0.1, [(0.0, *REST), (0.3, 3.4, -0.5, 0.8, 0, 0.1, -1.4), (1.0, *REST)]),
    "machine_pistol": (0.1, [(0.0, *REST), (0.3, 5, 0.6, -0.8, 0, 0.15, -1.0), (1.0, *REST)]),
    "double": (0.45, [(0.0, *REST), (0.1, 19, 1.5, 2, 0, 0.8, -3.0), (0.4, 6, 0.5, 1, 0, 0.2, -0.9), (1.0, *REST)]),
    # sniper, shotgun: the bolt / pump moves in time with BOLT in gen_sounds.py
    "sniper": (0.8, [(0.0, *REST), (0.06, 13, 1, 1, 0, 0.5, -3.0), (0.24, 4, 0, 0, 0, 0.1, -0.7), (0.42, *REST),
                     (0.53, 5, 3, 16, -0.4, -0.5, -0.2), (0.62, 7, 3, 18, -0.4, -0.5, -1.7),
                     (0.73, 4, 2, 15, -0.4, -0.4, 0.2), (1.0, *REST)]),
    "shotgun": (0.9, [(0.0, *REST), (0.05, 15, 1, 0, 0, 0.6, -2.8), (0.22, 4, 0, 0, 0, 0.1, -0.6), (0.36, 1, 0, 0, 0, 0, 0),
                      (0.52, 7, 0, 4, -0.2, -0.4, -1.8), (0.68, 1, 0, 1, 0, -0.1, 0.4), (1.0, *REST)]),
}


def sample(keys, t):
    for a, b in zip(keys, keys[1:]):
        if t <= b[0]:
            u = (t - a[0]) / (b[0] - a[0])
            u = u * u * (3 - 2 * u)
            return [x + (y - x) * u for x, y in zip(a[1:], b[1:])]
    return list(keys[-1][1:])


def pose(p):
    """Camera-space pose -> (bone rotation, bone position)."""
    pitch, yaw, roll, dx, dy, dz = p
    m = mul(turn(FORWARD, UP, pitch), mul(turn(FORWARD, RIGHT, yaw), turn(UP, RIGHT, roll)))
    pos = [dx * r + dy * u + dz * f for r, u, f in zip(RIGHT, UP, FORWARD)]
    return [round(v, 3) + 0.0 for v in euler(m)], [round(v, 3) + 0.0 for v in pos]


def animation(keys, length):
    # Sampled densely: the camera axes are oblique to the bone's, so interpolating sparse Euler keys would wobble.
    # Key times are included exactly so sharp hits (recoil, magazine) keep their peak.
    n = max(4, math.ceil(length / 0.05))
    times = sorted({round(i / n * length, 3) for i in range(n + 1)} | {round(k[0] * length, 3) for k in keys})
    rot, pos = {}, {}
    for t in times:
        r, p = pose(sample(keys, t / length))
        rot[f"{t:.3f}"], pos[f"{t:.3f}"] = r, p
    return {"animation_length": round(length, 3), "bones": {"xbf_anim": {"rotation": rot, "position": pos}}}


def load(path):
    return json.loads(path.read_text(encoding="utf-8"))


def dump(path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    text = json.dumps(obj, indent=2, ensure_ascii=False)
    # keep vectors (and the mesh polygons made of them) on one line
    text = re.sub(r"\[\s+([-\d.eE,\s]+?)\s+\]", lambda m: "[" + re.sub(r"\s+", " ", m[1]) + "]", text)
    text = re.sub(r"\[\s+(\[[-\d.eE, ]+\](?:,\s+\[[-\d.eE, ]+\]){2,4})\s+\]", lambda m: "[" + re.sub(r"\s+", " ", m[1]) + "]", text)
    path.write_text(text + "\n", encoding="utf-8", newline="\n")


def hold_file(gun):
    return next((RP / "animations" / "gun").glob(f"{gun}.anim*.json"))


def grip_pivot(geo, gun, bone_name):
    """Point the gun turns about: its centre in the fpp_hold pose, moved back towards the grip."""
    bone = next(b for b in geo["bones"] if b["name"] == bone_name)
    if "poly_mesh" not in bone:
        return [-9.5, 28.8, -8.9]  # glock17 (cube model): the deagle's, held in the same place
    hold = load(hold_file(gun))["animations"][f"animation.{gun}.fpp_hold"]["bones"][bone_name]
    m = rotation([a + b for a, b in zip(bone.get("rotation", [0, 0, 0]), hold["rotation"])])
    s, piv = hold.get("scale", 1), bone["pivot"]
    pts = [apply(m, [(c - p) * s for c, p in zip(v, piv)]) for v in bone["poly_mesh"]["positions"]]
    pts = [[c + p + o for c, p, o in zip(v, piv, hold["position"])] for v in pts]
    centre = [sum(v[i] for v in pts) / len(pts) for i in range(3)]
    along = [dot(v, FORWARD) for v in pts]
    back = (max(along) - min(along)) * 0.2
    return [round(c - back * f, 3) for c, f in zip(centre, FORWARD)]


animations = {}
for gun, (bone_name, raise_t, reload_t, rate, style) in GUNS.items():
    # 1. wrapper bones
    path = RP / "models" / "entity" / "gun" / f"{gun}.geo.json"
    doc = load(path)
    geo = doc["minecraft:geometry"][0]
    flash.without_flash(geo)
    bones = [b for b in geo["bones"] if b["name"] not in WRAPPERS]
    for b in bones:
        if b.get("parent") in WRAPPERS:
            del b["parent"]
        b.pop("binding", None)
    pivot = grip_pivot({"bones": bones}, gun, bone_name)
    for b in bones:
        if "parent" not in b:
            b["parent"] = "xbf_anim"
    geo["bones"] = [{"name": "xbf_root", "pivot": [0, 0, 0], "binding": BINDING},
                    {"name": "xbf_anim", "parent": "xbf_root", "pivot": pivot}] + bones
    lit = gun in flash.SIZES
    if lit:
        held = next(b for b in bones if b["name"] == bone_name)
        poses = [load(hold_file(gun))["animations"][f"animation.{gun}.{view}_hold"]["bones"][bone_name] for view in flash.VIEWS]
        hold = rotation([a + b for a, b in zip(held.get("rotation", [0, 0, 0]), poses[0]["rotation"])])
        with Image.open(RP / "textures" / "models" / "gun" / f"{gun}.png") as own:
            flash.add(geo, gun, held, [dot(column, FORWARD) for column in zip(*hold)], [pose.get("scale", 1) for pose in poses],
                      own.width)
            held_dir = RP / "textures" / "models" / "gun_held"
            held_dir.mkdir(parents=True, exist_ok=True)
            flash.held_texture(own).save(held_dir / f"{gun}.png", optimize=True)
    dump(path, doc)

    # 2. animations
    fire_len, fire_keys = FIRE[style]
    if style in ("rifle", "machine_pistol"):
        fire_len = rate / 20
    animations[f"animation.xbf.{gun}.draw"] = animation(DRAW, raise_t / 20)
    animations[f"animation.xbf.{gun}.reload"] = animation(RELOAD[style], reload_t / 20)
    animations[f"animation.xbf.{gun}.fire"] = animation(fire_keys, fire_len)

    # 3. attachable
    path = RP / "attachables" / "gun" / f"{gun}.json"
    doc = load(path)
    desc = doc["minecraft:attachable"]["description"]
    desc["animations"] = {
        "fpp_hold": f"animation.{gun}.fpp_hold", "tpp_hold": f"animation.{gun}.tpp_hold",
        "xbf_draw": f"animation.xbf.{gun}.draw", "xbf_fire": f"animation.xbf.{gun}.fire",
        "xbf_reload": f"animation.xbf.{gun}.reload", "xbf_gun_fpp": "controller.animation.xbf.gun_fpp",
        "xbf_gun_tpp": "controller.animation.xbf.gun_tpp",
    }
    owner = "c.owning_entity->"
    desc["scripts"] = {
        "pre_animation": [
            # the owner's state, read once per frame
            f"v.xbf_seq = {owner}q.property('player:shot_seq');",
            f"v.xbf_reloading = {owner}q.property('player:state.reload') == 'reloading';",
            f"v.xbf_can_fire = {owner}q.property('player:predict_gun') == '{gun}';",
            *VIEW,
            # a press counts once, and only if the gun could fire when the trigger went down (like the server)
            "v.xbf_armed = v.xbf_using ? ((v.xbf_armed ?? 0.0) && v.xbf_can_fire) : 1.0;",
            # shots already shown by prediction: swallow the server's count for them whenever it arrives (0.6 s at most)
            "v.xbf_seen = v.xbf_seen ?? v.xbf_seq;",
            "v.xbf_owed = (q.life_time < (v.xbf_owed_until ?? 0.0)) ? (v.xbf_owed ?? 0.0) : 0.0;",
            "v.xbf_late = v.xbf_owed > 0.0 && v.xbf_seq != v.xbf_seen;",
            "v.xbf_seen = v.xbf_late ? v.xbf_seq : v.xbf_seen;",
            "v.xbf_owed = v.xbf_late ? (v.xbf_owed - 1.0) : v.xbf_owed;",
            # not rendered for a moment = the gun was put away: draw it again (not the AWP: the scope hides it too)
            "v.xbf_gap = 0.0;" if gun == "awp" else "v.xbf_gap = v.xbf_other ? 1.0 : (q.life_time - (v.xbf_time ?? 0.0));",
            "v.xbf_away = q.life_time - (v.xbf_time ?? 0.0);",
            # it does not go through "draw", so the shots of other guns fired meanwhile are dropped here
            *(["v.xbf_seen = (v.xbf_away > 0.4 || v.xbf_other) ? v.xbf_seq : v.xbf_seen;"] if gun == "awp" else []),
            "v.xbf_time = q.life_time;",
            "v.xbf_third = (v.xbf_gap > 0.4) ? 0.0 : (v.xbf_third ?? 0.0);",
        ],
        "animate": [{"fpp_hold": "c.is_first_person"}, {"tpp_hold": "!c.is_first_person"},
                    {"xbf_gun_fpp": "c.is_first_person"}, {"xbf_gun_tpp": "!c.is_first_person"}],
    }
    # the attachable may come from a gun with a flash (gen_guns.py), so both cases set everything
    desc["materials"].pop("flash", None)
    desc["textures"].pop("flash", None)
    desc["textures"]["default"] = f"textures/models/{'gun_held' if lit else 'gun'}/{gun}"
    if lit:
        desc["materials"]["flash"] = "xbf_flash"  # from gen_rp.py
    desc["render_controllers"] = ["controller.render.xbf_gun" if lit else "controller.render.item_default"]
    if gun == "awp":  # who watches does not use the spyglass, so the game does not hide it
        desc["animations"]["xbf_scope_hide"] = "animation.xbf.scope_hide"
        desc["scripts"]["animate"].append({"xbf_scope_hide": "c.is_first_person && v.xbf_view > 0.0 && v.xbf_using && "
                                                             f"!v.xbf_reloading && {owner}q.property('player:can_use_item')"})
    if gun in SCOPED:  # same rule as ScopeSystem.cpp; hidden by scale, so the script above keeps running
        desc["animations"]["xbf_scope_hide"] = "animation.xbf.scope_hide"
        desc["scripts"]["animate"].append({"xbf_scope_hide": "c.is_first_person && v.xbf_using && !v.xbf_reloading && "
                                                             f"{owner}q.property('player:can_use_item')"})
    dump(path, doc)

animations["animation.xbf.scope_hide"] = {"loop": True, "bones": {"xbf_root": {"scale": 0.0}}}
dump(RP / "animations" / "xbf_gun.animation.json", {"format_version": "1.8.0", "animations": animations})
dump(RP / "render_controllers" / "xbf_gun.render_controllers.json", flash.RENDER_CONTROLLERS)

SHOT = "v.xbf_seq != v.xbf_seen"
PRESS = "v.xbf_using && v.xbf_armed && v.xbf_can_fire"
SEEN = "v.xbf_seen = v.xbf_seq;"
DONE = "q.all_animations_finished"
REDRAW = "v.xbf_gap > 0.4"
RELOADING = "v.xbf_reloading"
# the same assignments, only when there is a shot
ON_SHOT_TPP = [re.sub(r"^(\S+) = (.*);$", r"\1 = v.xbf_shot ? (\2) : (\1 ?? 0.0);", line) for line in flash.on_shot("tpp")]
dump(RP / "animation_controllers" / "xbf_gun_fpp.animation_controllers.json", {
    "format_version": "1.10.0",
    "animation_controllers": {
        "controller.animation.xbf.gun_fpp": {
            "initial_state": "draw",
            "states": {
                # No way to "reload" from here: right after a switch the synced property may still say reloading for
                # the previous gun, and the server does not start a reload before the gun is raised.
                "draw": {"on_entry": [SEEN], "on_exit": [SEEN], "animations": ["xbf_draw"], "blend_transition": 0.05,
                         "transitions": [{"hold": f"{DONE} || v.xbf_third"}]},
                "hold": {"transitions": [{"draw": REDRAW}, {"reload": RELOADING}, {"press": PRESS}, {"shot_a": SHOT}]},
                # first shot of a press, predicted
                "press": {"on_entry": [*flash.on_shot("fpp"), "v.xbf_armed = 0.0;", "v.xbf_owed = v.xbf_owed + 1.0;",
                                       "v.xbf_owed_until = q.life_time + 0.6;"],
                          "animations": ["xbf_fire"],
                          "transitions": [{"draw": REDRAW}, {"reload": RELOADING}, {"shot_a": SHOT}, {"hold": DONE}]},
                # server-confirmed shots; two states because a state cannot restart itself (full auto)
                **{cur: {"on_entry": [SEEN, *flash.on_shot("fpp")], "animations": ["xbf_fire"],
                         "transitions": [{"draw": REDRAW}, {"reload": RELOADING}, {"press": PRESS}, {nxt: SHOT},
                                         {"hold": DONE}]}
                   for cur, nxt in (("shot_a", "shot_b"), ("shot_b", "shot_a"))},
                # a frame hitch while still reloading must not cut the animation
                "reload": {"on_exit": [SEEN], "animations": ["xbf_reload"], "blend_transition": 0.12,
                           "transitions": [{"draw": f"{REDRAW} && !{RELOADING}"}, {"hold": f"!{RELOADING}"}]},
            },
        },
        # Third person shows no gun animation, only the muzzle flash. It enters a state every frame and keeps the
        # counters current, so that switching back to first person neither replays old shots nor draws a gun that is
        # already in hand. Shots fired while the gun was away or out of view do not count.
        "controller.animation.xbf.gun_tpp": {
            "initial_state": "a",
            "states": {cur: {"on_entry": [f"v.xbf_shot = {SHOT} && v.xbf_away < 0.4;", *ON_SHOT_TPP, SEEN, "v.xbf_third = 1.0;"], "transitions": [{nxt: "1"}]}
                       for cur, nxt in (("a", "b"), ("b", "a"))},
        },
    },
})

# ---- grenades ----
# The throw is (seconds, pose): the server's grenade appears about 0.2 s after the release, so the one in the hand is gone by then.
PULL_LENGTH, THROW_LENGTH, GONE = 0.45, 0.6, 0.17
COCKED = (20, 8, 8, 0.2, 2.6, -0.6)
PULL = [(0.0, *REST), (0.28, 8, -12, -20, -4.2, 2.6, 1.0), (0.42, 10, -13, -22, -4.5, 2.9, 1.0),
        (0.5, 1, -3, -8, -3.0, 1.7, 0.6), (0.62, 6, -4, -6, -2.6, 2.2, 0.2), (1.0, *COCKED)]
PIN_OUT = (0.42, 0.66)  # when the pin starts to move and when it has left
THROWS = {
    "throw": [(0.0, *COCKED), (0.05, 30, 10, 10, 1.0, 3.0, -2.0), (0.12, -14, -2, 0, -2.0, 4.0, 4.0), (GONE, -46, -10, -8, -4.0, 3.0, 11.0)],
    "throw_low": [(0.0, *COCKED), (0.06, 6, 6, 4, -0.6, -2.6, -1.4), (0.12, 18, 0, 0, -2.0, -0.8, 3.0), (GONE, 40, -6, -4, -3.4, 2.4, 10.0)],
}
# id: (bone of the hold pose, bone of the pin, file with the hold poses)
PLAYER_BONES = {"body", "head", "hat", "cape", "waist", "root", "rightArm", "leftArm", "rightLeg", "leftLeg", "rightItem", "leftItem"}
GRENADES = {
    "flashbang": ("held_item", "pin", "flashbang"), "smoke_grenade": ("main", "ring", "smoke_grenade"),
    "fragmentation": ("held_item", "pin", "flashbang"), "incendiary_grenade": ("held_item", None, "flashbang"),
}


def size_keys(*keys):
    """Three numbers per key: a single one is only valid without key frames (the vanilla files never use it either)."""
    return {f"{t:.3f}": [size] * 3 for t, size in keys}


def turned(hold, v):
    """A camera-space offset (right, up, forward) in the space of the held grenade's bone."""
    world = [v[0] * r + v[1] * u + v[2] * f for r, u, f in zip(RIGHT, UP, FORWARD)]
    m = rotation(hold["rotation"])
    return [round(sum(m[j][i] * world[j] for j in range(3)) / hold["scale"], 3) + 0.0 for i in range(3)]


animations = {}
for grenade, (bone_name, pin, poses) in GRENADES.items():
    path = RP / "models" / "entity" / "grenade" / f"{grenade}.geo.json"
    doc = load(path)
    geo = doc["minecraft:geometry"][0]
    bones = [b for b in geo["bones"] if b["name"] not in WRAPPERS]
    for b in bones:
        b.pop("binding", None)
        if b.get("parent", WRAPPERS[1]) in WRAPPERS:
            b["parent"] = WRAPPERS[1]
    hold = load(RP / "animations" / "grenade" / f"{poses}.animations.json")
    hold = hold["animations"][f"animation.{poses}_item.fpp_hold"]["bones"][bone_name]
    held = next(b for b in bones if b["name"] == bone_name)
    assert not PLAYER_BONES & {b["name"] for b in bones}, "a bone named like one of the player's would leave the hand"
    # turn about the middle of the grenade as it is held
    corners = [[c["origin"][i] + c["size"][i] / 2 for i in range(3)] for c in held["cubes"]]
    centre = [sum(c[i] for c in corners) / len(corners) for i in range(3)]
    centre = apply(rotation(hold["rotation"]), [(c - p) * hold["scale"] for c, p in zip(centre, held["pivot"])])
    pivot = [round(c + p + o, 3) for c, p, o in zip(centre, held["pivot"], hold["position"])]
    geo["bones"] = [{"name": "xbf_root", "pivot": [0, 0, 0], "binding": BINDING},
                    {"name": "xbf_anim", "parent": "xbf_root", "pivot": pivot}] + bones
    dump(path, doc)

    name = f"animation.xbf.{grenade}"
    animations[f"{name}.draw"] = animation(DRAW, 0.4)  # RAISE_MS in ItemRaise.cpp
    animations[f"{name}.pull"] = {**animation(PULL, PULL_LENGTH), "loop": "hold_on_last_frame"}
    for throw, keys in THROWS.items():
        a = animation([(t / THROW_LENGTH, *p) for t, *p in keys] + [(1.0, *keys[-1][1:])], THROW_LENGTH)
        a["bones"]["xbf_anim"]["scale"] = size_keys((0, 1), (GONE - 0.01, 1), (GONE, 0))
        animations[f"{name}.{throw}"] = a
    if pin:
        start, end = (round(PULL_LENGTH * t, 3) for t in PIN_OUT)
        animations[f"{name}.pull"]["bones"][pin] = {
            "position": {"0.0": [0, 0, 0], f"{start}": [0, 0, 0], f"{end}": turned(hold, (-9, -1.5, -1))},
            "scale": size_keys((0, 1), (end, 1), (end + 0.01, 0))}
        out = {pin: {"scale": 0}}
        for throw in THROWS:
            animations[f"{name}.{throw}"]["bones"].update(out)
        animations[f"{name}.pin_out"] = {"loop": True, "bones": out}  # third person and the thrown grenade

    path = RP / "attachables" / "grenade" / f"{grenade}_item.json"
    doc = load(path)
    desc = doc["minecraft:attachable"]["description"]
    desc["animations"] = {
        "fpp_hold": f"animation.{poses}_item.fpp_hold", "tpp_hold": f"animation.{poses}_item.tpp_hold",
        **{f"xbf_{a}": f"{name}.{a}" for a in ("draw", "pull", *THROWS)},
        "xbf_grenade_fpp": "controller.animation.xbf.grenade_fpp",
    }
    owner = "c.owning_entity->"
    desc["scripts"] = {
        "pre_animation": [
            # one "->" per statement: what follows it is evaluated on the owner
            f"v.xbf_can_use = {owner}q.property('player:can_use_item');",
            f"v.xbf_raised = {owner}q.property('player:item_raised');",
            "v.xbf_ready = v.xbf_can_use && v.xbf_raised;",
            *VIEW,
            f"v.xbf_own_low = {owner}q.is_sneaking;",
            "v.xbf_low = v.xbf_does > 0.0 ? v.xbf_does > 2.0 : v.xbf_own_low;",
            "v.xbf_gap = v.xbf_other ? 1.0 : (q.life_time - (v.xbf_time ?? 0.0));",  # see the guns
            "v.xbf_time = q.life_time;",
        ],
        "animate": [{"fpp_hold": "c.is_first_person"}, {"tpp_hold": "!c.is_first_person"},
                    {"xbf_grenade_fpp": "c.is_first_person"}],
    }
    if pin:
        desc["animations"]["xbf_pin_out"] = f"{name}.pin_out"
        desc["scripts"]["animate"].append({"xbf_pin_out": "!c.is_first_person && v.xbf_using && v.xbf_ready"})
        path_thrown = RP / "entity" / "grenade" / f"{grenade}.entity.json"
        thrown = load(path_thrown)
        thrown_desc = thrown["minecraft:client_entity"]["description"]
        if thrown_desc["geometry"]["default"] == f"geometry.{grenade}":  # the others have a model without the pin
            thrown_desc["animations"] = {"xbf_pin_out": f"{name}.pin_out"}
            thrown_desc["scripts"] = {"animate": ["xbf_pin_out"]}
            dump(path_thrown, thrown)
    dump(path, doc)
dump(RP / "animations" / "xbf_grenade.animation.json", {"format_version": "1.8.0", "animations": animations})

HELD_DOWN = "v.xbf_using && v.xbf_ready"
dump(RP / "animation_controllers" / "xbf_grenade_fpp.animation_controllers.json", {
    "format_version": "1.10.0",
    "animation_controllers": {
        "controller.animation.xbf.grenade_fpp": {
            "initial_state": "draw",
            "states": {
                "draw": {"animations": ["xbf_draw"], "blend_transition": 0.05,
                         "transitions": [{"pull": HELD_DOWN}, {"hold": DONE}]},
                "hold": {"transitions": [{"draw": REDRAW}, {"pull": HELD_DOWN}]},
                "pull": {"animations": ["xbf_pull"], "blend_transition": 0.05,
                         "transitions": [{"draw": f"{REDRAW} || !v.xbf_ready"}, {"throw_low": "!v.xbf_using && v.xbf_low"},
                                         {"throw": "!v.xbf_using"}]},
                # after it, the next one of the same kind is drawn (two flashbangs)
                **{throw: {"animations": [f"xbf_{throw}"], "blend_transition": 0.05,
                           "transitions": [{"draw": f"{REDRAW} || {DONE}"}]} for throw in THROWS},
            },
        },
    },
})
print("ok")
