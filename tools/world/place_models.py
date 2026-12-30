"""Rebuild the display models of the imported Java maps from ordinary full blocks, on their barrier cells.

  python tools/world/place_models.py place <db copy> --maps <XBlockFire/maps> --root <XBlockFire> --layout <json>
         [--cells <json>]
Check the result with check_java_maps.py --models <the --cells json>.
Needs amulet-leveldb and numpy, and java_world.py of the Java repository (<root>/java/tools/world).
Always: original db copy -> import -> place (the importer refuses a placed db).

Chunker drops Java's block_display entities, leaving only the barriers that gave the models their collision. A barrier
is a full cube, so a full block in its place changes nothing about routes or cover: only cells that are a barrier in the
original AND in the db are replaced, and only by blocks in ALLOWED (beyond those, the WALLS get their connection). The
choice comes from the original alone (what one sees of the model through the open faces of a cell), so running it again
changes nothing. --cells: list what was chosen.
The barriers that --layout adds close holes in the models: they count as the original's, and every one gets a block.
"""
import argparse
import copy
import itertools
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np

import import_java_maps as imp

MIN_COVER = 0.35        # share of an open face behind which the model must show: less is a sliver from next door
MAX_RECESS = 0.6        # deeper than this behind a face, a surface belongs to the far side of the cell
MIN_FILL = 0.15         # share of the cell's volume inside the model that counts even with no surface to see
FLAT, FLUSH = 0.2, 0.1  # a panel this thin and this close in front of a barrier face belongs to that barrier
REACH_OUT = 0.5         # wheels and bumpers stick out of their barrier cell by up to this
ENTER = 0.08            # a box must reach this far into a cell to claim it, or boxes next door would
WEIGHT = (1, 1, 0.2, 0.7, 1, 1)  # faces -x +x -y +y -z +z: undersides are hardly seen, tops less than sides
ODD_KEEP = 0.6          # a cell unlike all its neighbours takes theirs if that shows at least this share as much
# Measured on a server: do it again when the layout or the models change (check_java_maps.py has the full states)
WALLS = {("cache", -67, 72, -26): ("west", "tall"),  # walls that connect to a placed block once the game loads them
         ("cache", -67, 73, -26): ("west", "short")}

ALLOWED = frozenset("""
    black_concrete blue_concrete brown_concrete cyan_concrete gray_concrete green_concrete light_blue_concrete
    light_gray_concrete lime_concrete orange_concrete red_concrete white_concrete yellow_concrete
    black_terracotta brown_terracotta cyan_terracotta gray_terracotta green_terracotta light_blue_terracotta
    light_gray_terracotta lime_terracotta pink_terracotta red_terracotta white_terracotta yellow_terracotta hardened_clay
    black_wool blue_wool brown_wool gray_wool green_wool light_blue_wool red_wool white_wool yellow_wool
    black_stained_glass light_gray_stained_glass red_stained_glass white_stained_glass
    acacia_planks bamboo_planks birch_planks cherry_planks crimson_planks dark_oak_planks mangrove_planks oak_planks
    pale_oak_planks spruce_planks warped_planks
    pale_oak_wood stripped_birch_wood stripped_jungle_wood stripped_oak_wood stripped_pale_oak_wood
    waxed_copper waxed_exposed_copper waxed_weathered_copper waxed_oxidized_copper waxed_exposed_cut_copper
    waxed_weathered_cut_copper waxed_exposed_chiseled_copper waxed_weathered_chiseled_copper waxed_exposed_copper_grate
    bedrock bone_block brown_mushroom_block calcite coarse_dirt deepslate_tiles diorite gold_block iron_block mud_bricks
    netherite_block polished_deepslate polished_diorite polished_granite quartz_block quartz_bricks quartz_pillar
    sandstone smooth_sandstone smooth_stone stone""".split())
WOODS = "oak|spruce|birch|acacia|dark_oak|mangrove|cherry|pale_oak|bamboo|crimson|warped"
# thin, see-through or plant shapes without a full block that looks like them
IGNORED = re.compile(r"^(air|cobweb|short_grass|bush|wheat|beetroots|wildflowers|lever|.*_chain|potted_.*|flower_pot)$")
RENAMED = {"terracotta": "hardened_clay", "iron_trapdoor": "iron_block", "iron_bars": "iron_block",
           "oak_fence": "oak_planks", "candle": "white_terracotta", "sand": "sandstone",
           "dirt": "coarse_dirt",  # grass cannot spread onto it
           "hay_block": "yellow_terracotta",  # hay breaks falls
           "pearlescent_froglight": "white_concrete"}  # a display gives no light
NOT_SOLID = re.compile(r"(_slab|_stairs|door|_fence|_wall|_pane|bars|_sign|_button|_plate|candle|chain|carpet|torch|ladder"
                       r"|vine|grass|bush|_head|rail|lantern|banner|lever|rod|snow|_bed|flower|petals)$|^(air|.*_air|light|barrier)$")


def block_for(name):
    """The full block that looks like a display's block, or None."""
    if IGNORED.match(name):
        return None
    name = RENAMED.get(name, name)
    name = re.sub(r"_(concrete_powder|candle)$", "_concrete", name)
    name = name.replace("_stained_glass_pane", "_stained_glass")
    if "copper" in name:
        name = "waxed_" + re.sub(r"_(slab|stairs|door|trapdoor|bars)$", "", name.removeprefix("waxed_"))
        name = name.replace("waxed_copper_block", "waxed_copper")
    wood = re.match(rf"^({WOODS})_(slab|door|trapdoor|shelf|button|pressure_plate)$", name)
    name = wood[1] + "_planks" if wood else re.sub(r"_(slab|stairs|wall)$", "", name)
    assert name in ALLOWED, f"no full block chosen for the display block {name}"
    return name


def states_of(name):
    """The block states a palette entry of `name` carries: {name: [tag type, value]}."""
    if name.endswith("_wood") or name in ("quartz_block", "quartz_pillar"):
        return {"pillar_axis": [8, b"y"]}
    return {"bone_block": {"deprecated": [3, 0], "pillar_axis": [8, b"y"]}, "bedrock": {"infiniburn_bit": [1, 0]},
            "brown_mushroom_block": {"huge_mushroom_bits": [3, 14]}}.get(name, {})


def boxes(name, p):
    """The boxes (lo, hi in 1/16) of a Java block state."""
    facing = p.get("facing", "north")
    side = {"north": (0, 0, 13, 16, 16, 16), "south": (0, 0, 0, 16, 16, 3),  # a panel at the back of `facing`
            "west": (13, 0, 0, 16, 16, 16), "east": (0, 0, 0, 3, 16, 16)}
    out = [(0, 0, 0, 16, 16, 16)]
    if name.endswith("_slab"):
        kind = p.get("type", "bottom")
        out = [(0, 8 if kind == "top" else 0, 0, 16, 8 if kind == "bottom" else 16, 16)]
    elif name.endswith("_stairs"):  # corner shapes are drawn as straight ones: a quarter block of difference
        y = 0 if p.get("half") == "top" else 8
        x0, _, z0, x1, _, z1 = {"north": (0, 0, 0, 16, 0, 8), "south": (0, 0, 8, 16, 0, 16),
                                "west": (0, 0, 0, 8, 0, 16), "east": (8, 0, 0, 16, 0, 16)}[facing]
        out = [(0, 8 - y, 0, 16, 16 - y, 16), (x0, y, z0, x1, y + 8, z1)]
    elif name.endswith("trapdoor"):
        y = 13 if p.get("half") == "top" else 0
        out = [side[facing] if p.get("open") == "true" else (0, y, 0, 16, y + 3, 16)]
    elif name.endswith("_door"):
        turn = ["north", "east", "south", "west"]
        opened = 0 if p.get("open") != "true" else -1 if p.get("hinge") == "right" else 1
        out = [side[turn[(turn.index(facing) + opened) % 4]]]
    elif name.endswith("_shelf"):
        out = [side[facing]]
    elif name.endswith("_button"):
        out = [{"floor": (5, 0, 6, 11, 2, 10), "ceiling": (5, 14, 6, 11, 16, 10)}.get(p.get("face"), (5, 6, 7, 11, 10, 9))]
    elif name.endswith("_pressure_plate"):
        out = [(1, 0, 1, 15, 1, 15)]
    elif name.endswith("candle"):
        out = [(5, 0, 5, 11, 6, 11)]
    elif name.endswith(("_pane", "bars")):
        arms = {"north": (7, 0, 0, 9, 16, 7), "south": (7, 0, 9, 9, 16, 16), "west": (0, 0, 7, 7, 16, 9), "east": (9, 0, 7, 16, 16, 9)}
        out = [(7, 0, 7, 9, 16, 9)] + [box for d, box in arms.items() if p.get(d) == "true"]
    return [(np.array(b[:3]) / 16, np.array(b[3:]) / 16) for b in out]


def quaternion(q):
    x, y, z, w = map(float, q)
    s = 2 / (x * x + y * y + z * z + w * w or 1)
    return np.array([[1 - s * (y * y + z * z), s * (x * y - z * w), s * (x * z + y * w)],
                     [s * (x * y + z * w), 1 - s * (x * x + z * z), s * (y * z - x * w)],
                     [s * (x * z - y * w), s * (y * z + x * w), 1 - s * (x * x + y * y)]])


def matrix(e, pos):
    """world = A @ block coordinates (0..1) + b"""
    t = e["transformation"]
    a = quaternion(t["left_rotation"]) @ np.diag([float(f) for f in t["scale"]]) @ quaternion(t["right_rotation"])
    u, s, v = np.linalg.svd(a)
    a = u @ np.diag(np.maximum(s, 1e-4)) @ v  # flat displays must stay invertible
    yaw, pitch = np.radians(-float(e["Rotation"][0])), np.radians(float(e["Rotation"][1]))
    turn = np.array([[np.cos(yaw), 0, np.sin(yaw)], [0, 1, 0], [-np.sin(yaw), 0, np.cos(yaw)]]) @ np.array(
        [[1, 0, 0], [0, np.cos(pitch), -np.sin(pitch)], [0, np.sin(pitch), np.cos(pitch)]])
    return turn @ a, turn @ np.array([float(f) for f in t["translation"]]) + np.array([float(f) for f in pos])


# rays into a cell through its six faces, 8 x 8 each, from REACH_OUT in front of the face; and points filling it
def _rays():
    grid = (np.arange(8) + 0.5) / 8
    origins, directions = [], []
    for axis, sign in itertools.product(range(3), (-1, 1)):
        for u, v in itertools.product(grid, grid):
            o = [u, v]
            o.insert(axis, 1 + REACH_OUT if sign > 0 else -REACH_OUT)
            origins.append(o)
            directions.append(-sign * np.eye(3)[axis])
    return np.array(origins), np.array(directions)


ORIGINS, DIRECTIONS = _rays()
POINTS = np.array(list(itertools.product((np.arange(6) + 0.5) / 6, repeat=3)))
STEPS = [tuple(int(v) for v in sign * np.eye(3, dtype=int)[axis]) for axis, sign in itertools.product(range(3), (-1, 1))]


def plus(a, b):
    return a[0] + b[0], a[1] + b[1], a[2] + b[2]


class Models:
    def __init__(self, world, extra=frozenset()):
        self.solid, self.barrier = set(), set(extra)  # extra: barriers the layout adds
        for (cx, sy, cz), (palette, cells) in world.blocks.items():
            names = [p.split("[")[0] for p in palette]
            for i, c in enumerate(cells):
                at = cx * 16 + (i & 15), sy * 16 + (i >> 8), cz * 16 + (i >> 4 & 15)
                if names[c] == "barrier":
                    self.barrier.add(at)
                elif not NOT_SOLID.search(names[c]):
                    self.solid.add(at)
        self.displays = []  # the block displays with a block that counts
        stack = [(e, e["Pos"]) for e in world.free]
        while stack:
            e, pos = stack.pop()
            stack += [(rider, pos) for rider in e.get("Passengers", [])]
            kind = e["id"].removeprefix("minecraft:")
            if kind != "block_display":
                continue
            name = e["block_state"]["Name"].removeprefix("minecraft:")
            block = block_for(name)
            if block:
                a, b = matrix(e, pos)
                shape = boxes(name, e["block_state"].get("Properties", {}))
                self.displays.append({"block": block, "A": a, "b": b, "boxes": shape})
        self.displays.sort(key=lambda d: (*d["b"], d["block"], *d["A"].flat))  # the result must not depend on the order
        inverse, offset, low, high, lo, hi, owner = [], [], [], [], [], [], []
        for n, d in enumerate(self.displays):
            inv = np.linalg.inv(d["A"])
            ends = []
            for p0, p1 in d["boxes"]:
                corners = np.array(list(itertools.product(*zip(p0, p1)))) @ d["A"].T + d["b"]
                ends += [corners.min(0), corners.max(0)]
                inverse.append(inv), offset.append(d["b"]), low.append(p0), high.append(p1)
                lo.append(corners.min(0)), hi.append(corners.max(0)), owner.append(n)
            d["lo"], d["hi"] = np.min(ends, 0), np.max(ends, 0)
        self.inverse, self.offset, self.low, self.high = map(np.array, (inverse, offset, low, high))
        self.lo, self.hi, self.owner = map(np.array, (lo, hi, owner))
        self.size = np.prod(self.hi - self.lo, axis=1)
        self.near = defaultdict(list)  # cell: boxes that may show in it
        for i, (a, b) in enumerate(zip(self.lo, self.hi)):
            spans = (range(int(np.floor(a[k] - REACH_OUT)), int(np.floor(b[k] + REACH_OUT)) + 1) for k in range(3))
            for at in itertools.product(*spans):
                self.near[at].append(i)
        self.group = self.groups()

    def groups(self, eps=0.1):
        """Displays whose boxes touch belong to one model: the group number of each display."""
        parent = list(range(len(self.displays)))

        def find(a):
            while parent[a] != a:
                parent[a] = parent[parent[a]]
                a = parent[a]
            return a
        grid = defaultdict(list)
        for i, d in enumerate(self.displays):
            spans = (range(int((d["lo"][k] - eps) // 2), int((d["hi"][k] + eps) // 2) + 1) for k in range(3))
            for at in itertools.product(*spans):
                grid[at].append(i)
        for members in grid.values():
            lo = np.array([self.displays[i]["lo"] for i in members]) - eps
            hi = np.array([self.displays[i]["hi"] for i in members])
            touch = np.all(lo[:, None, :] <= hi[None, :, :], 2)
            for a, b in zip(*np.nonzero(np.triu(touch & touch.T, 1))):
                parent[find(members[a])] = find(members[b])
        return [find(i) for i in range(len(self.displays))]

    def look(self, cell):
        """What the rays and points of a cell meet: (box ids, first box per ray or -1, its depth behind the face,
        ids of the boxes that enter the cell, points inside each box)."""
        ids = np.array(self.near.get(cell, []), int)
        if not len(ids):
            return None
        at = np.array(cell, float)
        inv = self.inverse[ids]
        origin = np.einsum("pij,prj->pri", inv, at + ORIGINS[None] - self.offset[ids, None])
        step = np.einsum("pij,rj->pri", inv, DIRECTIONS)
        step = np.where(np.abs(step) < 1e-9, 1e-9, step)
        a, b = (self.low[ids, None] - origin) / step, (self.high[ids, None] - origin) / step
        near, far = np.minimum(a, b).max(2), np.maximum(a, b).min(2)
        start = np.maximum(near, 0)
        t = np.where((start <= far) & (start <= REACH_OUT + 1), start, np.inf)
        inside = np.einsum("pij,pqj->pqi", inv, at + POINTS[None] - self.offset[ids, None])
        inside = np.all((inside >= self.low[ids, None]) & (inside <= self.high[ids, None]), 2)
        enters = np.all((self.lo[ids] < at + 1 - ENTER) & (self.hi[ids] > at + ENTER), 1)
        return ids, t, enters, inside

    def first(self, ids, t, keep):
        """(box id or -1, depth behind the face) of every ray, among the boxes in `keep`. A detail flush with a body wins."""
        t = np.where(keep[:, None], t + 1e-4 * np.minimum(self.size[ids], 1)[:, None], np.inf)
        best = t.argmin(0)
        value = t[best, np.arange(t.shape[1])]
        return np.where(np.isfinite(value), ids[best], -1), value - REACH_OUT

    def claims(self, cell, ids, enters):
        """The boxes that belong to the cell: those reaching into it, and panels hung on one of its faces."""
        at = np.array(cell)
        flat = (self.hi[ids] - self.lo[ids]).min(1) <= FLAT
        near = np.all((self.lo[ids] < at + 1 + FLUSH) & (self.hi[ids] > at - FLUSH), 1)
        return enters | flat & near

    def shows(self, cell, looked, hidden):
        """Whether the model is really in the cell."""
        ids, t, enters, inside = looked
        mine = self.claims(cell, ids, enters)
        if not mine.any():
            return False
        box, depth = self.first(ids, t, mine)
        covered = ((box >= 0) & (depth <= MAX_RECESS)).reshape(6, 64).mean(1)
        cover = max((covered[f] for f, step in enumerate(STEPS) if plus(cell, step) not in hidden), default=0)
        fill = inside[enters].any(0).mean()
        return cover >= MIN_COVER or fill >= MIN_FILL

    def votes(self, cell, looked, hidden):
        """{block: how much of it one sees in the cell}, and {group: share}"""
        ids, t, enters, inside = looked
        box, depth = self.first(ids, t, np.ones(len(ids), bool))
        seen, groups = Counter(), Counter()
        for face, step in enumerate(STEPS):
            if plus(cell, step) in hidden:
                continue
            for r in range(face * 64, face * 64 + 64):
                if box[r] >= 0 and depth[r] <= MAX_RECESS:
                    n = self.owner[box[r]]
                    weight = WEIGHT[face] * (1 - max(depth[r], 0)) / 64  # what lies recessed is in shadow
                    seen[self.displays[n]["block"]] += weight
                    groups[self.group[n]] += weight
        if not seen:  # walled in: go by volume, the smallest box at each point
            sizes = np.where(inside & enters[:, None], self.size[ids, None], np.inf)
            for point in np.nonzero(np.isfinite(sizes.min(0)))[0]:
                n = self.owner[ids[sizes[:, point].argmin()]]
                seen[self.displays[n]["block"]] += 1 / len(POINTS)
                groups[self.group[n]] += 1 / len(POINTS)
        return seen, groups

    def thin(self, looks, chosen, hidden):
        """A model none of whose barriers got a block would stop players and bullets unseen. Fill the ones it stands in
        that rest on the map or on another filled cell, all in the block one sees most of it; no cube hangs in the air."""
        stands = defaultdict(list)
        for cell, looked in sorted(looks.items()):
            if looked:
                ids, _, enters, _ = looked
                for g in {self.group[n] for n in self.owner[ids[self.claims(cell, ids, enters)]]}:
                    stands[g].append(cell)
        wanted = []
        for g, cells in sorted(stands.items()):
            if any(c in chosen for c in cells):
                continue
            seen, volume = Counter(), Counter()
            for cell in cells:
                ids, t, enters, inside = looks[cell]
                own = np.array([self.group[n] == g for n in self.owner[ids]])
                seen += self.votes(cell, (ids[own], t[own], enters[own], inside[own]), hidden)[0]
                volume.update(self.displays[n]["block"] for n in self.owner[ids[own]])
            block = max(sorted(seen or volume), key=(seen or volume).get)
            wanted += [(cell[1], cell, block, g) for cell in cells]
        added = {}
        for _, cell, block, g in sorted(wanted):  # from the ground up, so that a stack can rest on itself
            below = plus(cell, (0, -1, 0))
            if below in self.solid or below in chosen or below in added:
                added.setdefault(cell, (block, g, "thin"))
        return added

    def plan(self):
        """{barrier cell: (block, group, "model" | "thin")}, {barrier cell near a model: what meets it}"""
        looks = {cell: self.look(cell) for cell in sorted(self.barrier)}
        touched = [cell for cell, looked in looks.items() if looked and self.shows(cell, looked, self.solid)]
        hidden = self.solid | set(touched)
        score, chosen = {}, {}
        for cell in touched:
            seen, groups = self.votes(cell, looks[cell], hidden)
            if not seen:
                continue
            score[cell] = seen
            chosen[cell] = max(sorted(seen), key=seen.get), max(sorted(groups), key=groups.get), "model"
        first = dict(chosen)
        for cell, (block, group, _) in first.items():  # settle single odd cells
            around = Counter(first[n][0] for step in STEPS if (n := plus(cell, step)) in first and first[n][1] == group)
            fit = [b for b in around if score[cell][b] >= ODD_KEEP * score[cell][block]]
            if fit and block not in around:
                chosen[cell] = max(sorted(fit), key=lambda b: (around[b], score[cell][b])), group, "model"
        chosen.update(self.thin(looks, chosen, hidden))
        return chosen, looks

    def fill(self, cell, looked, chosen):
        """A block for a layout barrier that the normal choice left empty: the one most used in the models that show
        in the cell, else that of the nearest filled cell."""
        near = {self.group[n] for n in self.owner[looked[0]]} if looked else set()
        used = Counter(block for block, group, _ in chosen.values() if group in near)
        if used:
            return max(sorted(used), key=used.get), None, "layout"
        nearest = min(sorted(chosen), key=lambda c: sum((a - b) ** 2 for a, b in zip(c, cell)))
        return chosen[nearest][0], None, "layout"


# ---- the db ----

def load_world(args, name):
    sys.path.insert(0, str(Path(args.root) / "java/tools/world"))
    import java_world
    return java_world.World(Path(args.maps) / imp.MAPS[name][0])


def state_text(name):
    """name[state=value,...], the form check_java_maps.py compares."""
    states = ",".join(f"{k}={v[1].decode() if v[0] == 8 else v[1]}" for k, v in sorted(states_of(name).items()))
    return name + (f"[{states}]" if states else "")


def entry(name, version):
    return {"name": [8, b"minecraft:" + name.encode()], "states": [10, states_of(name)], "version": [3, version]}


def same(tag, other):
    return tag["name"] == other["name"] and tag["states"] == other["states"]


def connect(db, batch, listed):
    """Add to `batch` the connections the game would give the WALLS beside placed blocks; how many were not set yet."""
    done = 0
    for (name, x, y, z), (side, height) in WALLS.items():
        at = x + imp.MAPS[name][1], y, z
        key = imp.chunk_key(at[0] >> 4, z >> 4, imp.SUBCHUNK, bytes([(y >> 4) & 255]))
        layers = imp.read_subchunk(batch.get(key) or db.get(key))
        indexes, palette = layers[0]
        i = (at[0] & 15) << 8 | (z & 15) << 4 | y & 15
        tag = copy.deepcopy(palette[indexes[i]])
        block = imp.block_name(tag)
        if not block.endswith("_wall"):
            sys.exit(f"{name}: {at} holds {block}, not a wall")
        connection = imp.state_key(tag, f"wall_connection_type_{side}")
        if tag["states"][1][connection][1] != height.encode():
            tag["states"][1][connection] = [8, height.encode()]
            if tag not in palette:
                palette.append(tag)
            indexes[i] = palette.index(tag)
            used = sorted(set(indexes))
            layers[0] = [[used.index(n) for n in indexes], [palette[n] for n in used]]
            batch[key] = imp.write_subchunk(y >> 4, layers)
            done += 1
        states = ",".join(f"{k.removeprefix('minecraft:')}={v[1].decode() if v[0] == 8 else v[1]}"
                          for k, v in sorted(tag["states"][1].items(), key=lambda kv: kv[0].removeprefix("minecraft:")))
        listed.append({"map": name, "x": at[0], "y": y, "z": z, "block": block, "state": f"{block}[{states}]",
                       "by": "wall"})
    return done


def place(args):
    imp.refuse_server(args.db)
    listed, totals, wanted = [], {}, {}
    layout = json.loads(Path(args.layout).read_text("utf8"))
    for name, (_, shift, _) in imp.MAPS.items():
        extra = {tuple(c) for added in layout[name]["barriers"] for c in added["cells"]}
        models = Models(load_world(args, name), extra)
        chosen, looks = models.plan()
        for cell in sorted(extra - chosen.keys()):
            chosen[cell] = models.fill(cell, looks[cell], chosen)
        for (x, y, z), (block, group, how) in sorted(chosen.items()):
            wanted[x + shift, y, z] = block
            listed.append({"map": name, "x": x + shift, "y": y, "z": z, "block": block,
                           "state": state_text(block), "by": how})
        totals[name] = {"barriers": len(models.barrier), "replaced": len(chosen), **Counter(v[2] for v in chosen.values())}
    subs = defaultdict(list)
    for x, y, z in wanted:
        subs[imp.chunk_key(x >> 4, z >> 4, imp.SUBCHUNK, bytes([(y >> 4) & 255]))].append((x, y, z))
    db = imp.open_db(args.db)
    try:
        batch, bad, done = {}, [], 0
        for key, cells in subs.items():  # every cell is checked before anything is written
            data = db.get(key)
            layers = imp.read_subchunk(data)
            indexes, palette = layers[0]
            before = done
            for at in cells:
                i = (at[0] & 15) << 8 | (at[2] & 15) << 4 | at[1] & 15
                tag = palette[indexes[i]]
                new = entry(wanted[at], tag["version"][1])
                if imp.block_name(tag) == "barrier":
                    if new not in palette:
                        palette.append(new)
                    indexes[i] = palette.index(new)
                    done += 1
                elif not same(tag, new):
                    bad.append((at, imp.block_name(tag), wanted[at]))
            if done > before:
                used = sorted(set(indexes))
                layers[0] = [[used.index(n) for n in indexes], [palette[n] for n in used]]
                batch[key] = imp.write_subchunk((key[9] + 128) % 256 - 128, layers)
        if bad:
            sys.exit(f"nothing written: {len(bad)} cells hold neither a barrier nor the planned block, e.g. {bad[:3]}")
        walls = connect(db, batch, listed)
        if batch:
            db.putBatch(batch)
    finally:
        db.close()
    if args.cells:
        Path(args.cells).write_text(json.dumps(listed, separators=(",", ":")), "utf8")
    print(f"replaced {done} barriers in {len(batch)} sub-chunks ({len(wanted) - done} were in place already), connected {walls} walls")
    for name, numbers in totals.items():
        print(name, json.dumps(numbers))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(required=True)
    p = sub.add_parser("place")
    p.add_argument("db")
    for flag in ("--maps", "--root", "--layout"):
        p.add_argument(flag, required=True)
    p.add_argument("--cells")
    p.set_defaults(run=place)
    args = ap.parse_args()
    args.run(args)


if __name__ == "__main__":
    main()
