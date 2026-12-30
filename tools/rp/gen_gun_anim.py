"""Generate the first-person animations of the guns (draw / fire / reload / inspect), their muzzle flash, the grenades (draw / pull the pin /
throw) and the knife (draw / slash / inspect), and the sway of everything in the hand, the C4 and the defuser too.

Usage (from the repository root): python tools/rp/gen_gun_anim.py [resource_pack_dir]   (default: packs/resource_pack)

How it works
  - Every held-gun geometry gets two wrapper bones: xbf_root (carries the `binding` to the hand) > xbf_anim > the gun.
    The hold pose stays on the gun's own bone; these animations only move xbf_anim, so they add to any hold pose.
  - Between xbf_anim and the gun, xbf_size makes the gun smaller in first person only (FIRST_PERSON). The inspect of every gun
    is made for its size, and the script stops when a gun would leave the screen.
  - In first person the hand bone is rotated against the camera by a constant. FORWARD / UP below are the camera axes
    in that space, measured from the barrels and sights of all guns in their fpp_hold pose (they agree within ~4 deg).
    Key poses are written in camera terms (pitch up, yaw right, roll right, move right / up / forward).
  - The controller (controller.animation.xbf.gun_fpp) lives on the attachable and reads the owner's synced properties:
    player:state.reload, player:shot_seq (+1 per shot, GunAnimations.cpp) and player:predict_gun (first shot of a
    press, played without waiting for the server; the server's shot_seq for that shot is swallowed when it arrives).
  - player:raise_seq (GunRaiseSystem.cpp) changes with every raise: gun index * 16 + counter. A new number of this gun starts
    the draw, also when the gun in the hand has not been out of sight (quick switches, another gun of the same kind, the AWP).
    The client also starts the draw by its own guess, without waiting; the number of that raise is swallowed when it arrives.
  - The muzzle flash (muzzle_flash.py) adds bones to the gun, shown in first and third person.
  - Grenades work the same way (controller.animation.xbf.grenade_fpp), driven by the use of the item: held = the pin is out,
    released = thrown. The third-person arms are in gen_rp.py.
  - The knife (controller.animation.xbf.knife_fpp) counts its swings with player:shot_seq like the guns: odd = slash_a, even =
    slash_b (KnifeSystem.cpp). The first swing of a press is predicted.
  - Guns and the knife are inspected on a left click: player:inspect_seq (InspectSystem.cpp), see look().
The script is idempotent. Run it again after gen_item_models.py. Run gen_dropped_gun.py afterwards.
"""
import ast
import itertools
import json
import math
import re
import sys
from pathlib import Path

from PIL import Image

import muzzle_flash as flash
from spline import spline

RP = Path(sys.argv[1] if len(sys.argv) > 1 else "packs/resource_pack")

# id: (attachable, bone of the hold pose, raise, reload, fire rate, style) - GunConfigs.cpp's times in units of 50 ms
GUNS = {
    "glock17": ("main2", 7, 25, 1.6, "pistol"),
    "deagle": ("bone", 9, 40, 3.6, "pistol"),
    "ak47": ("bone", 15, 45, 3, "rifle"),
    "m4a4": ("bone", 15, 40, 2.4, "rifle"),
    "p90": ("bone", 12, 50, 1.6, "rifle"),
    "awp": ("bone", 20, 60, 20, "sniper"),
    "sg200": ("bone", 15, 40, 16, "shotgun"),
    "ump45": ("bone", 12, 45, 2.8, "rifle"),
    "skorpion": ("bone", 8, 32, 2.4, "machine_pistol"),
    "mdr": ("bone", 15, 45, 1.2, "rifle"),  # rate: within the burst
    "m249": ("bone", 24, 90, 2.2, "rifle"),
    "ssg08": ("bone", 16, 50, 18, "sniper"),
    "sawed_off": ("bone", 12, 40, 6, "double"),
    "usp_s": ("bone", 7, 28, 1.6, "pistol"),
}


def gun_order():
    """The guns in the order of their index (kGunOrder in GunConfigs.h): the keys of ORDER in gen_dropped_gun.py, which
    scripts/check.py compares with it. Read, not imported: that script writes files."""
    for node in ast.parse((Path(__file__).parent / "gen_dropped_gun.py").read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and any(getattr(t, "id", None) == "ORDER" for t in node.targets):
            return [ast.literal_eval(key) for key in node.value.keys]
    raise ValueError("ORDER not found in gen_dropped_gun.py")


GUN_ORDER = gun_order()
# Seconds after a draw that the client began by its own guess in which the server's number of this raise is still expected.
# Who watches a teammate gets gun and number at almost the same time.
ECHO, ECHO_WATCHING = 0.7, 0.25


def raised(index):
    """v.xbf_due: the server has raised this gun (player:raise_seq) and the draw of it has not begun. Set by every new number
    of this gun, except the one that belongs to a draw already begun by guess (until v.xbf_guess)."""
    return [
        "v.xbf_raise = c.owning_entity->q.property('player:raise_seq');",
        # not shown before: the number that is there is no raise. A number of another gun is only remembered.
        "v.xbf_moved = v.xbf_raise != (v.xbf_heard ?? v.xbf_raise);",
        f"v.xbf_new = v.xbf_moved && math.floor(v.xbf_raise / 16.0) == {index}.0;",
        "v.xbf_first = (v.xbf_heard ?? -1.0) < 0.0;",
        "v.xbf_heard = v.xbf_raise;",
        # back from being put away, and another gun has been raised since: the number of the guess has passed by unseen
        # Also when it has been put away again after a draw that began with a number already there (v.xbf_unsure): the next
        # one may as well be that of the second return.
        "v.xbf_guess = (v.xbf_away > 0.1 && ((v.xbf_moved && !v.xbf_new) || (v.xbf_unsure ?? 0.0))) ? -1.0 : "
        "(v.xbf_guess ?? -1.0);",
        # the lower limit: the clock starts again with every life
        "v.xbf_echo = v.xbf_new && q.life_time < v.xbf_guess && q.life_time > v.xbf_guess - 1.0;",
        "v.xbf_guess = v.xbf_echo ? -1.0 : v.xbf_guess;",
        # a mark that could not be used before the gun was put away is not for its return
        "v.xbf_due = (v.xbf_new && !v.xbf_echo) ? 1.0 : (v.xbf_away > 0.4 ? 0.0 : (v.xbf_due ?? 0.0));",
        # A number of this gun that is there when the gun comes back, or is shown for the first time, may be an old one, which
        # arrived after the gun had been put away: then the number of this return is still to come, and belongs to the draw that
        # begins now. Kept after the draw begins: the controller may enter it twice in the first frame.
        f"v.xbf_stale = (math.floor(v.xbf_raise / 16.0) == {index}.0 && (v.xbf_first || (v.xbf_moved && v.xbf_away > 0.4))) ? 1.0 : "
        "((v.xbf_new || v.xbf_other || v.xbf_away > 0.4) ? 0.0 : (v.xbf_stale ?? 0.0));",
    ]


# on entering the draw: the mark is used up. Without one, or with a number that may be old (v.xbf_stale), the draw is the
# client's guess, and its number is still to come.
DRAWN_BY = [
    f"v.xbf_guess = ((v.xbf_due && !v.xbf_stale) || v.xbf_third) ? -1.0 : q.life_time + (v.xbf_view > 0.0 ? {ECHO_WATCHING} : {ECHO});",
    "v.xbf_unsure = v.xbf_stale;",
    "v.xbf_due = 0.0;",
]

# Size in first person, with the P90 (as it was modelled) as the measure: length of the gun and distance from its near end to
# the camera, in 1/16 block. Not to scale: a gun that is much longer in reality is a little longer here.
FIRST_PERSON = {
    "glock17": (6.8, 5.0), "deagle": (6.8, 4.8), "usp_s": (9.6, 4.6), "skorpion": (7.2, 5.0),
    "ump45": (11.5, 2.6), "mdr": (12.6, 2.4), "ak47": (14.6, 2.0), "m4a4": (14.4, 2.0), "m249": (15.6, 2.0),
    "sg200": (12.0, 2.4), "sawed_off": (9.8, 4.0), "ssg08": (17.0, 1.8), "awp": (18.0, 1.8),
}
# Where the end of the barrel is seen: right, up. Low enough for the middle of what is on the screen to be about as low as the
# P90's: a small gun that is wholly on the screen looks as if it floats.
BARREL = (6.2, -3.2)
HIGHER = {"deagle": 0.4, "usp_s": 0.4}  # these would be lower than the P90 there
INSPECT_AT = (2.6, -1.2)  # the same for the centre of an inspected gun
ON_SCREEN = (0.88, 0.63)  # right, up at distance 1 with a margin: field of view 70 up and down, 4:3 (wider ones see more)
NOT_THE_GUN = ("rightarm", "leftarm", "muzzleflash", "scope")  # bones of the glock17's model, not drawn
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
WRAPPERS = ("xbf_root", "xbf_anim", "xbf_size")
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
# The origin of the hand for the first-person camera (right, up, forward): right and forward follow from the arm's pose in
# gen_rp.py (animation.xbf.first_person_hand). A screenshot of the game agrees within about 1.
HAND_AT = (20.48, 5.4, 33.13)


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
STILL = (0, 0, 0)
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


# Left click: the left side of the gun, then the right one, as (length, way keys, wrist keys). The way: how much of it to the
# place in front of the camera the centre of the gun has gone, and (right, up, forward) on top of that.
INSPECT = (3.0, [(0, 0, *STILL), (0.32, 0.55, 0, 0.5, 0), (0.62, 1, *STILL), (1.28, 1, -0.2, 0.15, 0), (1.62, 1, 0.2, -0.3, 0.3),
                 (2.0, 1, -1.2, 0, 0), (2.48, 1, -1.0, 0.15, 0), (2.76, 0.35, 0, -0.1, 0), (3.0, 0, *STILL)],
           [(0, *STILL), (0.36, 13, 24, -14), (0.68, 20, 42, -26), (1.3, 22, 46, -29), (1.68, 24, 2, 14),
            (2.02, 20, -40, 44), (2.5, 19, -43, 47), (2.8, 6, -13, 15), (3.0, *STILL)])


def sample(keys, t):
    for a, b in zip(keys, keys[1:]):
        if t <= b[0]:
            u = (t - a[0]) / (b[0] - a[0])
            u = u * u * (3 - 2 * u)
            return [x + (y - x) * u for x, y in zip(a[1:], b[1:])]
    return list(keys[-1][1:])


def turned_by(pitch, yaw, roll):
    return mul(turn(FORWARD, UP, pitch), mul(turn(FORWARD, RIGHT, yaw), turn(UP, RIGHT, roll)))


def pose(p):
    """Camera-space pose -> (bone rotation, bone position)."""
    pitch, yaw, roll, dx, dy, dz = p
    m = turned_by(pitch, yaw, roll)
    pos = [dx * r + dy * u + dz * f for r, u, f in zip(RIGHT, UP, FORWARD)]
    return [round(v, 3) + 0.0 for v in euler(m)], [round(v, 3) + 0.0 for v in pos]


def animation(keys, length, step=0.05):
    # Sampled densely: the camera axes are oblique to the bone's, so interpolating sparse Euler keys would wobble.
    # Key times are included exactly so sharp hits (recoil, magazine) keep their peak.
    n = max(4, math.ceil(length / step))
    times = sorted({round(i / n * length, 3) for i in range(n + 1)} | {round(k[0] * length, 3) for k in keys})
    rot, pos = {}, {}
    for t in times:
        r, p = pose(sample(keys, t / length))
        rot[f"{t:.3f}"], pos[f"{t:.3f}"] = r, p
    return {"animation_length": round(length, 3), "bones": {"xbf_anim": {"rotation": rot, "position": pos}}}


def smooth(length, hand, wrist, across, fps=60):
    """The hand and the wrist run through keys of their own without stopping: (seconds, right, up, forward) and (seconds, pitch,
    yaw, roll[, turn in the plane `across`]). For the knife."""
    rotations, positions = {}, {}
    before = STILL
    frames = round(length * fps)
    for i in range(frames + 1):
        t = i / frames * length
        pitch, yaw, roll, *about = spline(wrist, t)
        _, at = pose((*STILL, *spline(hand, t)))
        r = euler(mul(turned_by(pitch, yaw, roll), turn(*across, *about))) if about else euler(turned_by(pitch, yaw, roll))
        if i:
            # these turns are wide enough to pass 180 degrees: no jump by a whole turn between two keys
            r = [v - 360 * round((v - b) / 360) for v, b in zip(r, before)]
            assert max(abs(v - b) for v, b in zip(r, before)) < 60, "a jump between two keys"
        rotations[f"{t:.3f}"], positions[f"{t:.3f}"] = [round(v, 3) + 0.0 for v in r], at
        before = r
    assert max(map(abs, before)) < 1, "a whole turn too far at the end"
    return {"animation_length": length, "bones": {"xbf_anim": {"rotation": rotations, "position": positions}}}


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


def held_points(bones, gun, bone_name):
    """The points of the gun in its fpp_hold pose."""
    hold = load(hold_file(gun))["animations"][f"animation.{gun}.fpp_hold"]["bones"][bone_name]
    by_name = {b["name"]: b for b in bones}
    points = []
    for bone in bones:
        own = list(bone.get("poly_mesh", {}).get("positions", []))
        if bone["name"] not in NOT_THE_GUN:
            for cube in bone.get("cubes", []):
                corners = [[o + s * k for o, s, k in zip(cube["origin"], cube["size"], ks)] for ks in itertools.product((0, 1), repeat=3)]
                if "rotation" in cube:
                    m, piv = rotation(cube["rotation"]), cube["pivot"]
                    corners = [[c + p for c, p in zip(apply(m, [a - b for a, b in zip(v, piv)]), piv)] for v in corners]
                own += corners
        while own and bone:
            pose = hold if bone["name"] == bone_name else {}
            m = rotation([a + b for a, b in zip(bone.get("rotation", STILL), pose.get("rotation", STILL))])
            s, piv, at = pose.get("scale", 1), bone["pivot"], pose.get("position", STILL)
            own = [[c + p + o for c, p, o in zip(apply(m, [(a - b) * s for a, b in zip(v, piv)]), piv, at)] for v in own]
            bone = by_name.get(bone.get("parent"))
        points += own
    return points


def seen(point):
    """A point in the hand as the first-person camera sees it: right, up, forward."""
    return [dot(point, axis) + at for axis, at in zip((RIGHT, UP, FORWARD), HAND_AT)]


def in_hand(offset):
    """The other way round, for a direction."""
    return [offset[0] * r + offset[1] * u + offset[2] * f for r, u, f in zip(RIGHT, UP, FORWARD)]


def middle(points):
    return [(min(axis) + max(axis)) / 2 for axis in zip(*points)]


def fitted(points, gun):
    """FIRST_PERSON as a pose of the bone xbf_size, and the points in it: the end of the barrel goes to its place."""
    length, near = FIRST_PERSON[gun]
    view = [seen(p) for p in points]
    back, front = min(v[2] for v in view), max(v[2] for v in view)
    scale = length / (front - back)
    tip = middle([p for p, v in zip(points, view) if v[2] > front - 0.02 * (front - back)])
    right, up = BARREL
    move = in_hand([a - b for a, b in zip((right, up + HIGHER.get(gun, 0), near + length), seen(tip))])
    tip, move, scale = [[round(c, 3) for c in tip], [round(c, 3) for c in move], round(scale, 4)]
    return tip, {"position": move, "scale": scale}, [[(c - t) * scale + t + o for c, t, o in zip(p, tip, move)] for p in points]


def grip_pivot(points):
    """Point the gun turns about: its centre in the hand, moved back towards the grip."""
    along = [dot(p, FORWARD) for p in points]
    back = (max(along) - min(along)) * 0.2
    return [round(sum(axis) / len(points) - back * f, 3) for axis, f in zip(zip(*points), FORWARD)]


def inspect(points, pivot, gun, fps=30):
    """INSPECT for one gun: it turns about its centre, which goes to a place far enough away to see all of the gun."""
    length, way, wrist = INSPECT
    centre = middle(points)
    start = seen(centre)
    size = max(seen(p)[2] for p in points) - min(seen(p)[2] for p in points)
    place = (INSPECT_AT[0], INSPECT_AT[1], 5.0 + 0.6 * size)
    arm = [c - p for c, p in zip(centre, pivot)]
    rotations, positions = {}, {}
    frames = round(length * fps)
    for i in range(frames + 1):
        t = i / frames * length
        done, *extra = spline(way, t)
        m = turned_by(*spline(wrist, t))
        move = in_hand([(a - b) * done + e for a, b, e in zip(place, start, extra)])
        # the bone turns about the grip: what that does to the centre is taken back
        at = [a + b - c for a, b, c in zip(arm, move, apply(m, arm))]
        rotations[f"{t:.3f}"], positions[f"{t:.3f}"] = [round(v, 3) + 0.0 for v in euler(m)], [round(v, 3) + 0.0 for v in at]
        view = [seen([a + b + c for a, b, c in zip(apply(m, [c - p for c, p in zip(q, pivot)]), pivot, at)]) for q in points]
        assert min(v[2] for v in view) > 0.9, f"{gun}: inspected too close to the camera at {t:.2f}"
        if 0.6 <= t <= 1.3 or 2.0 <= t <= 2.5:  # the two sides
            assert all(abs(v[i]) < ON_SCREEN[i] * v[2] for v in view for i in (0, 1)), f"{gun}: leaves the screen at {t:.2f}"
    return {"animation_length": length, "bones": {"xbf_anim": {"rotation": rotations, "position": positions}}}


def look(owner, away):
    """v.xbf_look: a left click a moment ago (player:inspect_seq, InspectSystem.cpp), for guns and the knife alike. It is the
    property of the player who owns the item, so whoever watches through these eyes sees it too. Not kept for later: what
    comes while the weapon is busy is over soon. After a switch, also of the teammate who is watched (VIEW), only new ones
    count."""
    return [
        f"v.xbf_look_seq = {owner}q.property('player:inspect_seq');",
        f"v.xbf_look_from = ({away} <= 0.4 && !v.xbf_other && v.xbf_look_seq != (v.xbf_look_seen ?? v.xbf_look_seq)) ? q.life_time : (v.xbf_look_from ?? -1.0);",
        "v.xbf_look_seen = v.xbf_look_seq;",
        "v.xbf_look = !v.xbf_using && q.life_time >= v.xbf_look_from && q.life_time < v.xbf_look_from + 0.15;",
    ]


LOOKED = "v.xbf_look_from = -1.0;"


# ---- the sway of whatever is in the hand (first person) ----
# Breathing, the same while moving. It is added to all other animations.
def sway(bone, hold=None):
    """`hold`: the rotation that the bone already has, for an item without a bone of its own for the animations."""
    breath, drift = "math.sin(q.life_time * 95.0)", "math.sin(q.life_time * 61.0)"
    side, up = 0.12, 0.16
    # degrees about the axes of the hand
    turns = {breath: (0.5, 0, 0.4), drift: (0, 0.6, 0)}
    if hold:
        # small enough to add angles: what each turn changes about the rotation of the bone
        start = euler(rotation(hold))
        turns = {wave: [(b - a + 180) % 360 - 180 for a, b in zip(start, euler(mul(rotation(turn), rotation(hold))))]
                 for wave, turn in turns.items()}
    return {"loop": True, "bones": {bone: {
        "position": [f"{drift} * {side * r:.4f} + {breath} * {up * u:.4f}" for r, u in zip(RIGHT, UP)],
        "rotation": [" + ".join(f"{wave} * {turn[axis]:.3f}" for wave, turn in turns.items() if turn[axis]) for axis in range(3)]}}}


SWAY = "animation.xbf.sway"  # of xbf_anim
sways = {SWAY: sway("xbf_anim")}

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
    points = held_points(bones, gun, bone_name)
    size = []
    if gun in FIRST_PERSON:
        tip, fit, points = fitted(points, gun)
        size = [{"name": "xbf_size", "parent": "xbf_anim", "pivot": tip}]
        animations[f"animation.xbf.{gun}.size"] = {"loop": True, "bones": {"xbf_size": fit}}
    pivot = grip_pivot(points)
    for b in bones:
        if "parent" not in b:
            b["parent"] = "xbf_size" if size else "xbf_anim"
    geo["bones"] = [{"name": "xbf_root", "pivot": [0, 0, 0], "binding": BINDING},
                    {"name": "xbf_anim", "parent": "xbf_root", "pivot": pivot}, *size] + bones
    lit = gun in flash.SIZES
    if lit:
        held = next(b for b in bones if b["name"] == bone_name)
        poses = [load(hold_file(gun))["animations"][f"animation.{gun}.{view}_hold"]["bones"][bone_name] for view in flash.VIEWS]
        hold = rotation([a + b for a, b in zip(held.get("rotation", [0, 0, 0]), poses[0]["rotation"])])
        with Image.open(RP / "textures" / "models" / "gun" / f"{gun}.png") as own:
            scales = [pose.get("scale", 1) for pose in poses]
            scales[0] *= fit["scale"] if size else 1
            flash.add(geo, gun, held, [dot(column, FORWARD) for column in zip(*hold)], scales, own.width)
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
    animations[f"animation.xbf.{gun}.inspect"] = inspect(points, pivot, gun)

    # 3. attachable
    path = RP / "attachables" / "gun" / f"{gun}.json"
    doc = load(path)
    desc = doc["minecraft:attachable"]["description"]
    desc["animations"] = {
        "fpp_hold": f"animation.{gun}.fpp_hold", "tpp_hold": f"animation.{gun}.tpp_hold",
        "xbf_draw": f"animation.xbf.{gun}.draw", "xbf_fire": f"animation.xbf.{gun}.fire",
        "xbf_reload": f"animation.xbf.{gun}.reload", "xbf_inspect": f"animation.xbf.{gun}.inspect", "xbf_gun_fpp": "controller.animation.xbf.gun_fpp",
        "xbf_gun_tpp": "controller.animation.xbf.gun_tpp", "xbf_sway": SWAY,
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
            # The clock starts again with every life.
            "v.xbf_away = q.life_time < (v.xbf_time ?? 0.0) - 0.5 ? 1.0 : (q.life_time - (v.xbf_time ?? 0.0));",
            "v.xbf_gap = 0.0;" if gun == "awp" else "v.xbf_gap = v.xbf_other ? 1.0 : v.xbf_away;",
            # The number belongs to all guns: what was fired while this one was away, by the teammate watched before, or with the
            # gun before and only arrives now, is dropped. Not until the end of the draw: a number comes at the moment of
            # its shot, which may be a little sooner than the client is done with the draw. Whoever watches (v.xbf_view) gets gun
            # and number in the order of the server; the shooter's own switch is ahead of the server by the ping.
            "v.xbf_drawn = (v.xbf_drawn ?? -10.0) > q.life_time ? -10.0 : (v.xbf_drawn ?? -10.0);",
            f"v.xbf_drawing = q.life_time < v.xbf_drawn + (v.xbf_view > 0.0 ? {round(raise_t / 20 - 0.2, 2)} : {round(raise_t / 20 - 0.05, 2)});",
            "v.xbf_seen = (v.xbf_away > 0.4 || v.xbf_other || v.xbf_drawing) ? v.xbf_seq : v.xbf_seen;",
            *look(owner, "v.xbf_away"),
            "v.xbf_time = q.life_time;",
            *raised(GUN_ORDER.index(gun) + 1),
            "v.xbf_third = (v.xbf_gap > 0.4 || v.xbf_due) ? 0.0 : (v.xbf_third ?? 0.0);",
        ],
        "animate": [{"fpp_hold": "c.is_first_person"}, {"tpp_hold": "!c.is_first_person"},
                    {"xbf_gun_fpp": "c.is_first_person"}, {"xbf_gun_tpp": "!c.is_first_person"}, {"xbf_sway": "c.is_first_person"}],
    }
    if size:
        desc["animations"]["xbf_size"] = f"animation.xbf.{gun}.size"
        desc["scripts"]["animate"].append({"xbf_size": "c.is_first_person"})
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
RAISE = f"{REDRAW} || v.xbf_due"
# While the draw runs, a change of whose hands these are (v.xbf_other) does not start it again: the item of the other one came
# a tick before player:view, and has begun the draw already.
RAISE_AGAIN = f"({REDRAW} && !v.xbf_other) || v.xbf_due"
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
                # Two states, like the shots: a raise during the draw starts it again.
                **{cur: {"on_entry": [SEEN, "v.xbf_drawn = v.xbf_third ? -10.0 : q.life_time;", *DRAWN_BY], "animations": ["xbf_draw"],
                         "blend_transition": 0.05, "transitions": [{nxt: RAISE_AGAIN}, {"hold": f"{DONE} || v.xbf_third"}]}
                   for cur, nxt in (("draw", "draw_b"), ("draw_b", "draw"))},
                "hold": {"transitions": [{"draw": RAISE}, {"reload": RELOADING}, {"press": PRESS}, {"shot_a": SHOT},
                                         {"inspect": "v.xbf_look"}]},
                # Everything else comes first and ends it, also a trigger or a scope that only the server knows about, and
                # the time that the AWP was hidden by its scope.
                "inspect": {"on_entry": [LOOKED], "animations": ["xbf_inspect"], "blend_transition": 0.1,
                            "transitions": [{"draw": RAISE}, {"reload": RELOADING}, {"press": PRESS}, {"shot_a": SHOT},
                                            {"hold": f"{DONE} || v.xbf_using || v.xbf_other || v.xbf_away > 0.25"}]},
                # first shot of a press, predicted
                "press": {"on_entry": [*flash.on_shot("fpp"), "v.xbf_armed = 0.0;", "v.xbf_owed = v.xbf_owed + 1.0;",
                                       "v.xbf_owed_until = q.life_time + 0.6;"],
                          "animations": ["xbf_fire"],
                          "transitions": [{"draw": RAISE}, {"reload": RELOADING}, {"shot_a": SHOT}, {"hold": DONE}]},
                # server-confirmed shots; two states because a state cannot restart itself (full auto)
                **{cur: {"on_entry": [SEEN, *flash.on_shot("fpp")], "animations": ["xbf_fire"],
                         "transitions": [{"draw": RAISE}, {"reload": RELOADING}, {"press": PRESS}, {nxt: SHOT},
                                         {"hold": DONE}]}
                   for cur, nxt in (("shot_a", "shot_b"), ("shot_b", "shot_a"))},
                # A frame hitch while still reloading must not cut the animation. Nothing is dropped on exit: the first shot
                # after the reload may come before the property that ends it.
                "reload": {"on_entry": [SEEN], "animations": ["xbf_reload"], "blend_transition": 0.12,
                           "transitions": [{"draw": f"({RAISE}) && !{RELOADING}"}, {"hold": f"!{RELOADING}"}]},
            },
        },
        # Third person shows no gun animation, only the muzzle flash. It enters a state every frame and keeps the
        # counters current, so that switching back to first person neither replays old shots nor draws a gun that is
        # already in hand. Shots fired while the gun was away or out of view do not count.
        "controller.animation.xbf.gun_tpp": {
            "initial_state": "a",
            # Nothing is drawn here: a raise of the third person is over (v.xbf_due).
            "states": {cur: {"on_entry": [f"v.xbf_shot = {SHOT} && v.xbf_away < 0.4;", *ON_SHOT_TPP, SEEN, "v.xbf_third = 1.0;",
                                          "v.xbf_due = 0.0;", "v.xbf_stale = 0.0;"], "transitions": [{nxt: "1"}]}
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


# The thrown one tumbles. The server says how fast (kGrenadeSpin): 180 degrees per second for each step of 'grenade:spin'. At
# rest it turns on until it lies on its side.
SPIN_START = ["v.xbf_turn = math.random(0, 360);", "v.xbf_lies = 0;", "v.xbf_time = q.life_time;"]
SPIN = [
    "v.xbf_gap = q.life_time - v.xbf_time;", "v.xbf_time = q.life_time;", "v.xbf_speed = q.property('grenade:spin');",
    "v.xbf_lies = v.xbf_speed > 0 ? 0 : math.min(1, v.xbf_lies + v.xbf_gap * 8);",
    "v.xbf_turn = v.xbf_turn + (v.xbf_speed > 0 ? v.xbf_speed * 180 * v.xbf_gap"
    " : (math.floor(v.xbf_turn / 180) * 180 + 90 - v.xbf_turn) * math.min(1, v.xbf_gap * 10));",
]


def thrown_geometry(doc, grenade, bones, pin):
    """The model without the pin, in a bone that turns about its middle."""
    identifier = f"geometry.{grenade}_thrown"
    geometries = doc["minecraft:geometry"]
    thrown = next((g for g in geometries if g["description"]["identifier"] == identifier), None)
    if thrown is None:  # gen_item_models.py makes those of the others
        thrown = {"description": {**geometries[0]["description"], "identifier": identifier}}
        geometries.append(thrown)
    source = bones if pin and grenade in ("flashbang", "smoke_grenade") else thrown["bones"]
    kept = json.loads(json.dumps([b for b in source if b["name"] not in (pin, "xbf_spin")]))
    names = {b["name"] for b in kept}
    for b in kept:
        if b.get("parent") not in names:
            b["parent"] = "xbf_spin"
    cubes = [c for b in kept for c in b["cubes"]]
    body = max(cubes, key=lambda c: math.prod(c["size"]))
    low, high = min(c["origin"][1] for c in cubes), max(c["origin"][1] + c["size"][1] for c in cubes)
    middle = [body["origin"][i] + body["size"][i] / 2 for i in range(3)]
    pivot = [round(middle[0], 3), round((low + high) / 2, 3), round(middle[2], 3)]
    thrown["bones"] = [{"name": "xbf_spin", "pivot": pivot}] + kept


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
    thrown_geometry(doc, grenade, bones, pin)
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
        animations[f"{name}.pin_out"] = {"loop": True, "bones": out}  # third person

    path = RP / "attachables" / "grenade" / f"{grenade}_item.json"
    doc = load(path)
    desc = doc["minecraft:attachable"]["description"]
    desc["animations"] = {
        "fpp_hold": f"animation.{poses}_item.fpp_hold", "tpp_hold": f"animation.{poses}_item.tpp_hold",
        **{f"xbf_{a}": f"{name}.{a}" for a in ("draw", "pull", *THROWS)},
        "xbf_grenade_fpp": "controller.animation.xbf.grenade_fpp", "xbf_sway": SWAY,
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
                    {"xbf_grenade_fpp": "c.is_first_person"}, {"xbf_sway": "c.is_first_person"}],
    }
    if pin:
        desc["animations"]["xbf_pin_out"] = f"{name}.pin_out"
        desc["scripts"]["animate"].append({"xbf_pin_out": "!c.is_first_person && v.xbf_using && v.xbf_ready"})
    dump(path, doc)

    path = RP / "entity" / "grenade" / f"{grenade}.entity.json"
    doc = load(path)
    desc = doc["minecraft:client_entity"]["description"]
    desc["geometry"]["default"] = f"geometry.{grenade}_thrown"
    desc["animations"] = {"xbf_spin": "animation.xbf.grenade_spin"}
    desc["scripts"] = {"initialize": SPIN_START, "pre_animation": SPIN, "animate": ["xbf_spin"]}
    dump(path, doc)
animations["animation.xbf.grenade_spin"] = {"loop": True, "bones": {"xbf_spin": {
    "rotation": ["v.xbf_turn", "v.xbf_turn * 0.4", 0], "position": [0, "v.xbf_lies * -8", 0]}}}  # on its side: 4 thick, not 12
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

# ---- knife ----
# The server hits the moment the swing starts, so there is hardly a wind-up: the blade crosses the middle of the view about
# 0.08 s after the press. The hand and the wrist have keys of their own and the wrist is a little later, both run through
# their keys without stopping, and the way back is slow and goes a little too far. At the usual rate the next swing starts
# before the knife is back, from the side where this one ended. Keys on top of KNIFE_HOLD:
# hand (seconds, right, up, forward), wrist (seconds, pitch, yaw, roll).
KNIFE_PERIOD = 0.5     # WeaponSettings knife.attacksPerSecond default: a press sooner after a swing is not predicted
COMBO_SECONDS = 1.0    # KnifeSystem.cpp COMBO_MS: after a longer pause it starts with slash_a again
SLASH_SECONDS = 0.3    # the cut itself, shorter than KNIFE_PERIOD; the rest of a slash is the way back
KNIFE_SCALE = {"fpp": 0.85, "tpp": 0.75}
KNIFE_HOLD = ((34, -24, 22), (0.0, 0.0, 0.0))        # pitch, yaw, roll; right, up, forward from KNIFE_GRIP
KNIFE_GRIP = (-14.2, -10.6, -26.0)                    # where the grip is, along RIGHT / UP / FORWARD (the Deagle's grip)
KNIFE_THIRD = {"rotation": [30, 0, 0], "position": [0, 22.6, -2.4]}  # blade at a right angle to the arm, a little down
KNIFE_MOVES = {
    # up from below with the blade down, then flipped forward; RAISE_MS in ItemRaise.cpp
    "draw": (0.4, [(0, 3.0, -9.0, -3.0), (0.09, 1.6, -3.6, -0.6), (0.18, -0.3, 0.7, 0.6), (0.27, -0.1, 0.2, 0.1), (0.4, *STILL)],
             [(0, -74, 26, -70), (0.09, -48, 18, -44), (0.19, 13, -6, 10), (0.27, 4, -2, 4), (0.34, -2, 1, -1), (0.4, *STILL)]),
    # upper right -> lower left
    "slash_a": (0.75, [(0, *STILL), (0.03, 1.6, 2.8, -0.8), (0.075, -4.2, 2.6, 1.4), (0.12, -11.6, -2.0, 1.2), (0.17, -15.0, -4.8, 0.0),
                       (0.26, -15.2, -5.8, -0.8), (0.38, -13.2, -5.4, -1.1), (0.5, -8.6, -3.9, -1.0), (0.62, -2.0, -1.1, -0.4),
                       (0.685, 0.3, 0.2, 0.1), (0.75, *STILL)],
                [(0, *STILL), (0.035, 10, 22, 12), (0.088, -10, -18, -28), (0.135, -44, -62, -58), (0.19, -58, -80, -68),
                 (0.28, -56, -77, -66), (0.4, -45, -60, -55), (0.52, -25, -32, -33), (0.63, -5, -5, -8), (0.695, 2, 2, 2), (0.75, *STILL)]),
    # lower left -> upper right, back of the hand first
    "slash_b": (0.75, [(0, *STILL), (0.035, -6.0, -1.8, -0.2), (0.08, -2.6, 1.0, 1.6), (0.125, 4.2, 4.8, 1.0), (0.18, 6.8, 6.6, -0.4),
                       (0.27, 6.9, 6.5, -1.0), (0.39, 6.0, 5.6, -1.1), (0.5, 4.0, 3.8, -1.0), (0.62, 0.9, 0.8, -0.4),
                       (0.685, -0.2, -0.2, 0.0), (0.75, *STILL)],
                [(0, *STILL), (0.04, -14, -32, 36), (0.092, -6, 0, 72), (0.14, 16, 46, 86), (0.2, 23, 64, 80),
                 (0.3, 22, 62, 77), (0.41, 18, 50, 63), (0.52, 10, 28, 36), (0.63, 2, 5, 7), (0.695, -1, -2, -2), (0.75, *STILL)]),
    # one side of the blade, a turn about the blade (the fourth number), the other side
    "inspect": (2.6, [(0, *STILL), (0.35, -3.2, 2.9, -1.0), (0.55, -3.5, 2.6, -1.0), (1.0, -3.9, 3.0, -1.1), (1.13, -3.7, 2.3, -0.9),
                      (1.3, -3.2, 3.8, -1.0), (1.5, -3.6, 2.8, -1.0), (2.0, -3.9, 3.1, -1.0), (2.22, -1.6, 1.3, -0.5), (2.42, 0.1, -0.4, 0.1),
                      (2.6, *STILL)],
                [(0, *STILL, 0), (0.4, 24, -38, 46, 0), (0.6, 22, -34, 40, 0), (1.05, 26, -41, 51, -4), (1.17, 24, -38, 46, -18),
                 (1.38, 17, -26, 34, 188), (1.55, 21, -33, 42, 174), (2.0, 25, -38, 48, 184), (2.26, 8, -10, 14, 22), (2.43, -4, 2, 5, -6),
                 (2.6, *STILL, 0)]),
}
SLASHES = {name: move for name, move in KNIFE_MOVES.items() if name.startswith("slash_")}
for _, hand_keys, _ in SLASHES.values():
    assert max(hand_keys, key=lambda key: abs(key[1]))[0] < SLASH_SECONDS, "the cut is longer than SLASH_SECONDS"


def knife_hold(view):
    """The knife lies along -z with the edge down and the right side at -x (gen_guns.py)."""
    if view == "tpp":
        return {**KNIFE_THIRD, "scale": KNIFE_SCALE[view]}
    angles, offset = KNIFE_HOLD
    axes = [[-r, u, -f] for r, u, f in zip(RIGHT, UP, FORWARD)]
    at = [g + o for g, o in zip(KNIFE_GRIP, offset)]
    return {"rotation": [round(v, 3) for v in euler(mul(turned_by(*angles), axes))],
            "position": [round(at[0] * r + at[1] * u + at[2] * f, 3) for r, u, f in zip(RIGHT, UP, FORWARD)],
            "scale": KNIFE_SCALE[view]}


path = RP / "models" / "entity" / "knife" / "knife.geo.json"
doc = load(path)
geo = doc["minecraft:geometry"][0]
bone = next(b for b in geo["bones"] if b["name"] == "knife")
bone["parent"] = WRAPPERS[1]
geo["bones"] = [{"name": "xbf_root", "pivot": [0, 0, 0], "binding": BINDING},
                {"name": "xbf_anim", "parent": "xbf_root", "pivot": knife_hold("fpp")["position"]}, bone]
dump(path, doc)
blade = apply(turned_by(*KNIFE_HOLD[0]), FORWARD)
side = norm(cross(blade, UP))
dump(RP / "animations" / "xbf_knife.animation.json", {"format_version": "1.8.0", "animations": {
    **{f"animation.xbf.knife.{view}_hold": {"loop": True, "bones": {"knife": knife_hold(view)}} for view in ("fpp", "tpp")},
    **{f"animation.xbf.knife.{name}": smooth(*move, across=(side, cross(blade, side))) for name, move in KNIFE_MOVES.items()},
}})

owner = "c.owning_entity->"
dump(RP / "attachables" / "knife" / "knife.json", {"format_version": "1.20.0", "minecraft:attachable": {"description": {
    "identifier": "xblockfire:knife",
    "materials": {"default": "entity_alphatest", "enchanted": "entity_alphatest_glint"},
    "textures": {"default": "textures/models/knife/knife", "enchanted": "textures/misc/enchanted_item_glint"},
    "geometry": {"default": "geometry.xbf_knife"},
    "animations": {
        **{name: f"animation.xbf.knife.{name}" for name in ("fpp_hold", "tpp_hold")},
        **{f"xbf_{name}": f"animation.xbf.knife.{name}" for name in KNIFE_MOVES},
        "xbf_knife_fpp": "controller.animation.xbf.knife_fpp", "xbf_knife_tpp": "controller.animation.xbf.knife_tpp",
        "xbf_sway": SWAY,
    },
    "scripts": {
        "pre_animation": [  # as for the guns, see there
            f"v.xbf_seq = {owner}q.property('player:shot_seq');",
            f"v.xbf_can_use = {owner}q.property('player:can_use_item');",
            f"v.xbf_raised = {owner}q.property('player:item_raised');",
            *VIEW,
            "v.xbf_swung = ((v.xbf_swung ?? -10.0) > q.life_time) ? -10.0 : (v.xbf_swung ?? -10.0);",
            "v.xbf_since = q.life_time - v.xbf_swung;",
            f"v.xbf_can_swing = v.xbf_view < 1.0 && v.xbf_can_use && v.xbf_raised && v.xbf_since >= {KNIFE_PERIOD};",
            "v.xbf_seq_b = math.mod(v.xbf_seq, 2.0) < 0.5;",
            "v.xbf_armed = v.xbf_using ? ((v.xbf_armed ?? 0.0) && v.xbf_can_swing) : 1.0;",
            # counts of the weapon before; a swing held through the raise comes after it and stays to be shown
            "v.xbf_seen = v.xbf_raised ? (v.xbf_seen ?? v.xbf_seq) : v.xbf_seq;",
            "v.xbf_owed = (v.xbf_raised && q.life_time < (v.xbf_owed_until ?? 0.0)) ? (v.xbf_owed ?? 0.0) : 0.0;",
            "v.xbf_late = v.xbf_owed > 0.0 && v.xbf_seq != v.xbf_seen;",
            "v.xbf_seen = v.xbf_late ? v.xbf_seq : v.xbf_seen;",
            "v.xbf_owed = v.xbf_late ? (v.xbf_owed - 1.0) : v.xbf_owed;",
            "v.xbf_last_a = v.xbf_late ? (v.xbf_seq_b ? 0.0 : 1.0) : (v.xbf_last_a ?? 0.0);",  # a wrong guess costs one swing
            # the server's rule for the side of the next swing, for the predicted one
            f"v.xbf_next_b = v.xbf_last_a && v.xbf_since < {COMBO_SECONDS};",
            "v.xbf_gap = (v.xbf_other || (v.xbf_time ?? 0.0) > q.life_time) ? 1.0 : (q.life_time - (v.xbf_time ?? 0.0));",  # it restarts on respawn
            *look(owner, "v.xbf_gap"),
            "v.xbf_time = q.life_time;",
            "v.xbf_third = (v.xbf_gap > 0.4) ? 0.0 : (v.xbf_third ?? 0.0);",
        ],
        "animate": [{"fpp_hold": "c.is_first_person"}, {"tpp_hold": "!c.is_first_person"},
                    {"xbf_knife_fpp": "c.is_first_person"}, {"xbf_knife_tpp": "!c.is_first_person"}, {"xbf_sway": "c.is_first_person"}],
    },
    "render_controllers": ["controller.render.item_default"],
}}})

# A swing goes to its own state, and from there to the other one: "p" = predicted, "s" = counted by the server.
CAN_PRESS = "v.xbf_using && v.xbf_armed && v.xbf_can_swing"
SWINGS = [{"press_b": f"{CAN_PRESS} && v.xbf_next_b"}, {"press_a": CAN_PRESS},
          {"swing_b": f"{SHOT} && v.xbf_seq_b"}, {"swing_a": SHOT}]


def swing_state(side, predicted):
    begin = [f"v.xbf_last_a = {1.0 if side == 'a' else 0.0};", "v.xbf_swung = q.life_time;"]
    begin += ["v.xbf_armed = 0.0;", "v.xbf_owed = v.xbf_owed + 1.0;", "v.xbf_owed_until = q.life_time + 0.6;"] if predicted else [SEEN]
    own = ("press_" if predicted else "swing_") + side  # wanted again (after a wrong guess of the side): once through "hold"
    return {"on_entry": begin, "animations": [f"xbf_slash_{side}"], "blend_transition": 0.06,
            "transitions": [{"draw": REDRAW}, *({"hold": t[own]} if own in t else t for t in SWINGS), {"hold": DONE}]}


# In third person: keep up with the server, and do not predict a press that is already being held when the view changes back.
KNIFE_AWAY = ["v.xbf_swung = (v.xbf_seq != v.xbf_seen) ? q.life_time : v.xbf_swung;",
              "v.xbf_last_a = (v.xbf_seq != v.xbf_seen) ? (v.xbf_seq_b ? 0.0 : 1.0) : v.xbf_last_a;",
              "v.xbf_armed = v.xbf_using ? 0.0 : 1.0;", SEEN, "v.xbf_third = 1.0;"]
dump(RP / "animation_controllers" / "xbf_knife_fpp.animation_controllers.json", {
    "format_version": "1.10.0",
    "animation_controllers": {
        "controller.animation.xbf.knife_fpp": {
            "initial_state": "draw",
            "states": {
                # two of them, so that a draw that was cut short starts again
                **{cur: {"on_entry": ["v.xbf_seen = v.xbf_third ? v.xbf_seen : v.xbf_seq;"], "animations": ["xbf_draw"],
                         "blend_transition": 0.05, "transitions": [{nxt: REDRAW}, {"hold": f"{DONE} || v.xbf_third"}]}
                   for cur, nxt in (("draw", "draw2"), ("draw2", "draw"))},
                "hold": {"transitions": [{"draw": REDRAW}, *SWINGS, {"inspect": "v.xbf_look"}]},
                **{f"{kind}_{side}": swing_state(side, kind == "press") for kind in ("press", "swing") for side in "ab"},
                "inspect": {"on_entry": [LOOKED], "animations": ["xbf_inspect"], "blend_transition": 0.1,  # as for the guns
                            "transitions": [{"draw": REDRAW}, *SWINGS, {"hold": f"{DONE} || v.xbf_using"}]},
            },
        },
        # keeps the counters current, like the one of the guns
        "controller.animation.xbf.knife_tpp": {
            "initial_state": "a",
            "states": {cur: {"on_entry": KNIFE_AWAY, "transitions": [{nxt: "1"}]}
                       for cur, nxt in (("a", "b"), ("b", "a"))},
        },
    },
})

# ---- C4 and defuser: only the sway ----
# Their models are used elsewhere too (the planted C4), so they get no wrapper bones.
for item, file, bone in (("c4", "c4.animations", "ALL"), ("defuser", "defuser.animation", "held_item")):
    hold = load(RP / "animations" / item / f"{file}.json")["animations"][f"animation.{item}.fpp_hold"]["bones"][bone]
    sways[f"{SWAY}_{item}"] = sway(bone, hold["rotation"])
    path = RP / "attachables" / item / f"{item}.json"
    doc = load(path)
    desc = doc["minecraft:attachable"]["description"]
    desc["animations"]["xbf_sway"] = f"{SWAY}_{item}"
    desc["scripts"] = {
        "animate": [{"fpp_hold": "c.is_first_person"}, {"tpp_hold": "!c.is_first_person"}, {"xbf_sway": "c.is_first_person"}],
    }
    dump(path, doc)
dump(RP / "animations" / "xbf_sway.animation.json", {"format_version": "1.8.0", "animations": sways})
print("ok")
