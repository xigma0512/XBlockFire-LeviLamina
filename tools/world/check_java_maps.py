"""Checks import_java_maps.py and place_models.py cell by cell, with nothing of their code but java_world.py.

Usage:
  python tools/world/check_java_maps.py RESULT_DB ORIGINAL_DB --root <XBlockFire> --out <report dir>
         --sdk <VanillaBlockTypeIds.h> --layout <layout.json> [--signs <removed-signs.txt>] [--models <cells.json>]
Needs amulet-leveldb, and the readers java_world.py and bedrock_world.py of the Java repository (<root>/java/tools/world).
Exit 1 when anything differs from what is expected, else 0; <out>/differences.txt has every difference with its place,
<out>/check.json the numbers. The databases are copied before they are opened. No message quotes a sign: it
may hold a name.

What is expected of the two map ranges:
  blocks    the state Dust II and Mirage got for the same Java state, or the one of java_maps_states.tsv where the table
            has none or a wrong one; then the changes of java_maps_changes.tsv. Water in the second layer for Java water
            plants and waterlogged blocks. Barriers under falling blocks over air and behind wall signs that
            hang on nothing. Item frames where the cell is free. Command blocks are air. Nothing else.
            Last, map_edits.tsv: its cells hold the state before by all the rules here, and now the state after.
            A sign that map_signs.tsv removes is air, or water if it was waterlogged, and needs no barrier behind it
  layout    the barriers of --layout and a redstone block under every column of its bomb sites, each in a free cell
            (air, or for a barrier an invisible light block)
  models    after place_models.py, --models names its cells: each a layout barrier, or a Java barrier that a block
            display touches, and now one of the FULL blocks; the WALLS as written here; no layout barrier is left
            invisible. Which of the FULL blocks a cell gets is not checked, only that the db holds the listed one
  data      block entities, one in a cell and with none but the KEYS of their type, sign texts (spaces at the ends of
            lines aside), colour, glow and wax of signs, books of chiseled bookshelves, skull rotation, framed items and
            their rotation, flower pot plants, banner colours and patterns, paintings, biomes; no container contents.
            The halves of a double chest name each other and one of them leads, no other chest names one. The BLANK
            signs hold a nickname in Java and must be empty, no other may be; --signs, the importer's list, must name
            just these
  records   every chunk of a map and its margin is finalized and has only known records; everything outside is
            byte-identical, but for the chunks where a sign is removed or blanked: there every other cell, in both
            layers, and every other block entity, in the old order, has the same bytes; block names are in the SDK,
            palettes as in the world. In the whole result a sub-chunk names its own height, and a block entity is in its
            own chunk
And of the signs of the whole world, by map_signs.tsv:
  list      each cell once, as "remove", "blank" or "keep", and with a sign with writing in the source: the Java map, or
            the original db outside the two maps. Colour codes and white space are no writing
  remove    neither block nor block entity is left
  blank     the sign is there without writing, and all else of it is as in the source
  keep      the sign is there and says the same as in the source
  others    no sign with writing anywhere that is not a "keep" cell
"""
import argparse
import itertools
import json
import math
import re
import shutil
import struct
import sys
import tempfile
from collections import Counter, defaultdict
from pathlib import Path

from leveldb import LevelDB

HERE = Path(__file__).parent
MAPS = {  # name: (folder below maps/, shift in x)
    "inferno": ("Inferno CS2 v.1.2/Inferno CS2 v.1.2", 2048),
    "cache": ("CACHE NEW CS2 v.0.5 Perfomance/CACHE NEW CS2 v.0.5 Perfomance", 4096),
}
LEARN = (("Dust II v.0.6.2", 1024), ("Mirage CS2 v.0.6", 3072))
AIRS = ("air", "cave_air", "void_air")
DICTIONARY = b"LevelChunkMetaDataDictionary"
ALWAYS_WET = ("seagrass", "tall_seagrass", "kelp", "kelp_plant", "bubble_column")
FALLING = re.compile(r"(red_)?sand|(suspicious_)?(sand|gravel)|.*concrete_powder|dragon_egg|.*anvil")
MARGIN = 12
TOUCH = 0.1  # a panel this close in front of a barrier belongs to it
KNOWN_RECORDS = {0x2B, 0x2C, 0x2F, 0x31, 0x36, 0x3D, 0x3F, 0x40, 0x76}
PERSONAL = ("CustomName", "Owner", "SkullOwner", "TextOwner", "ExtraData", "PlayerName", "display")  # in an actor
BLANK = {"inferno": {(2059, 93, 63), (1985, 90, 123)}, "cache": set()}  # signs with a nickname
# The walls beside a model that the game connects to it, {(x, y, z) in the world: state}: measured on a server, again when
# the layout or a model changes. None now, as in place_models.py
WALLS = {"inferno": {}, "cache": {}}
# What may stand for a barrier: full, solid cubes without gravity, light, block entity or random ticks; opaque but for
# stained glass, which the models have as windows
FULL = re.compile(r"""
    (white|orange|magenta|light_blue|yellow|lime|pink|gray|light_gray|cyan|purple|blue|brown|green|red|black)
        _(concrete|terracotta|wool|stained_glass)
    |(oak|spruce|birch|jungle|acacia|dark_oak|mangrove|cherry|pale_oak|bamboo|crimson|warped)_planks
    |(stripped_(oak|birch|jungle|pale_oak)|pale_oak)_wood\[pillar_axis=y\] |quartz_(block|pillar)\[pillar_axis=y\]
    |waxed_((exposed|weathered|oxidized)_)?(copper|cut_copper|chiseled_copper)
    |hardened_clay|smooth_stone|smooth_sandstone|polished_granite|deepslate_tiles|mud_bricks|iron_block|coarse_dirt
    |bone_block\[deprecated=0,pillar_axis=y\] |brown_mushroom_block\[huge_mushroom_bits=14\]""", re.X)


def under(above, keys):
    return " ".join([above, *(f"{above}.{key}" for key in keys.split())])


# block entity -> the keys it may have besides id, x, y, z and isMovable, those of inner compounds after a dot
ITEM = "Count Damage Name WasPickedUp " + under("Block", "name states version")
FRAME = "ItemRotation " + under("Item", f"{ITEM} tag tag.DoingAnimation tag.SkullType " + under(
    "Block.states", "connection_east connection_north connection_south connection_west rail_direction"))
SIGN = "IsWaxed " + " ".join(under(side, "Text SignTextColor IgnoreLighting") for side in ("FrontText", "BackText"))
KEYS = {
    "Banner": under("Patterns", "Color Pattern") + " Base", "Barrel": "Items", "Bed": "color", "Beehive": "", "Bell": "",
    "BlastFurnace": "Items BurnDuration BurnTime CookTime", "BrushableBlock": "brush_count brush_direction type",
    "Campfire": " ".join(f"ItemTime{n} " + under(f"Item{n}", ITEM) for n in (1, 2, 3, 4)),
    "Cauldron": "IsSplash PotionId PotionType", "Chest": "Items pairlead pairx pairz", "ChiseledBookshelf": under("Items", ITEM),
    "CreakingHeart": "", "DaylightDetector": "", "DecoratedPot": "sherds",
    "FlowerPot": under("PlantBlock", "name states states.age_bit version"), "GlowItemFrame": FRAME, "HangingSign": SIGN,
    "Hopper": "Items", "ItemFrame": FRAME, "Jukebox": "", "Lectern": "hasBook page", "Lodestone": "", "Music": "note",
    "PistonArm": "LastProgress NewState Progress State Sticky", "Shelf": under("Items", ITEM),
    "ShulkerBox": "Items facing", "Sign": SIGN, "Skull": "DoingAnimation Rotation SkullType", "SporeBlossom": "",
    "TrialSpawner": ""}
PARTNER = {"north": (1, 0), "east": (0, 1), "south": (-1, 0), "west": (0, -1)}  # facing: from a left half to the right one
CONTAINERS = ("Chest", "Barrel", "ShulkerBox", "Hopper", "BlastFurnace")  # nothing may be in their Items
POTTED = {"azalea_bush": "azalea", "flowering_azalea_bush": "flowering_azalea"}  # where the plant's name differs
DYES = ("white orange magenta light_blue yellow lime pink gray light_gray cyan purple blue brown green red black").split()
SIGN_COLOURS = dict(zip(DYES, (  # Java dye -> RGB of the writing on a Bedrock sign
    0xF0F0F0, 0xF9801D, 0xC74EBD, 0x3AB3DA, 0xFED83D, 0x80C71F, 0xF38BAA, 0x474F52,
    0x9D9D97, 0x169C9C, 0x8932B8, 0x3C44AA, 0x835432, 0x5E7C16, 0xB02E26, 0x000000)))
PATTERNS = dict(p.split(":") for p in (  # Java banner pattern : Bedrock code
    "base:b stripe_bottom:bs stripe_top:ts stripe_left:ls stripe_right:rs stripe_center:cs stripe_middle:ms "
    "stripe_downright:drs stripe_downleft:dls small_stripes:ss cross:cr straight_cross:sc diagonal_left:ld "
    "diagonal_up_right:rd diagonal_up_left:lud diagonal_right:rud half_vertical:vh half_vertical_right:vhr "
    "half_horizontal:hh half_horizontal_bottom:hhb square_bottom_left:bl square_bottom_right:br square_top_left:tl "
    "square_top_right:tr triangle_bottom:bt triangle_top:tt triangles_bottom:bts triangles_top:tts circle:mc rhombus:mr "
    "border:bo curly_border:cbo bricks:bri gradient:gra gradient_up:gru creeper:cre skull:sku flower:flo mojang:moj "
    "globe:glb piglin:pig flow:flw guster:gus").split())
# Bedrock name -> its name in the SDK header where they differ ("air" is not listed there)
SDK_NAMES = {"air": None, "dripstone_block": "dripstone", "farmland": "farmlandblock", "frame": "itemframe",
             "glow_frame": "glowitemframe", "small_dripleaf_block": "smalldripleaf"}
ITEMS = {"cobweb": "web"}  # Java item -> Bedrock item where the name differs; banners are all "banner"
BIOMES = {"minecraft:plains": 1, "minecraft:cherry_grove": 192}
# Bedrock block entities that Java has none for -> the blocks that carry them
BEDROCK_ONLY = {"FlowerPot": r"flower_pot", "Music": r"noteblock", "Cauldron": r"cauldron", "Lodestone": r"lodestone",
                "PistonArm": r"(sticky_)?piston", "SporeBlossom": r"spore_blossom"}
BE_NAMES = {"brushable_block": "BrushableBlock", "bell": "Bell", "trial_spawner": "TrialSpawner"}  # else CamelCase


def read_db(path):
    with tempfile.TemporaryDirectory() as tmp:
        shutil.copytree(path, Path(tmp) / "db")
        db = LevelDB(str(Path(tmp) / "db"))
        records = {bytes(k): bytes(v) for k, v in db.iterate()}
        db.close()
    return records


def chunk_of(key):
    """(cx, cz, tag, rest) of an overworld chunk record, else None."""
    if len(key) in (9, 10) and 0x2B <= key[8] <= 0x77 and not key.startswith((b"digp", b"actorprefix")):
        return (*struct.unpack_from("<ii", key), key[8], key[9:])
    return None


def entities_of(data):
    """(place, NBT, its bytes) of each block entity of a record."""
    p = 0
    while p < len(data):
        start, (tag, p) = p, bw.nbt(data, p)
        yield (tag["x"], tag["y"], tag["z"]), tag, data[start:p]


def layers(data):
    """[(4096 indexes in x, z, y order, [bytes of the palette compounds])] of a sub-chunk, one per block layer."""
    assert data[0] in (8, 9), f"sub-chunk version {data[0]}"
    p, out = 2 if data[0] == 8 else 3, []
    for _ in range(data[1]):
        bits = data[p] >> 1
        p += 1
        cells, count = [0] * 4096, 1
        if bits:
            cells, p = bw.packed(data, p, bits)
            count = struct.unpack_from("<i", data, p)[0]
            p += 4
        palette = []
        for _ in range(count):
            start, (_, p) = p, bw.nbt(data, p)
            palette.append(data[start:p])
        out.append((cells, palette))
    assert p == len(data), "bytes left in a sub-chunk"
    return out


class Bedrock:
    """cells: {(x, y, z): (state of layer 0, state of layer 1)} of the non-air cells of the chunks wanted."""

    def __init__(self, records, wanted):
        self.cells, self.entities, self.palette, self.biomes = {}, {}, {}, {}
        self.twice = []  # cells with a second block entity
        for key, value in records.items():
            found = chunk_of(key)
            if not found or not wanted(found[0], found[1]):
                continue
            cx, cz, tag, rest = found
            if tag == 0x31:
                for at, entity, _ in entities_of(value):
                    if at in self.entities:
                        self.twice.append(at)
                    self.entities[at] = entity
            elif tag == 0x2B:
                self.biomes[cx, cz] = value
            elif tag == 0x2F:
                base = struct.unpack("<b", rest)[0] * 16
                texts = []
                for cells, palette in layers(value):
                    palette = [bw.nbt(t, 0)[0] for t in palette]
                    names = [join(*split(bw.state_text(t))) for t in palette]  # properties sorted
                    for text, t in zip(names, palette):
                        self.palette.setdefault((text, t.get("version")), t)
                    texts.append([names[c] for c in cells])
                if not texts:
                    continue
                assert len(texts) <= 2
                second = texts[1] if len(texts) > 1 else ["air"] * 4096
                for i, (a, b) in enumerate(zip(texts[0], second)):
                    if a != "air" or b != "air":
                        self.cells[cx * 16 + (i >> 8), base + (i & 15), cz * 16 + (i >> 4 & 15)] = a, b


def java_cells(world):
    for (cx, sy, cz), (palette, cells) in world.blocks.items():
        air = [s in AIRS for s in palette]
        for i, c in enumerate(cells):
            if not air[c]:
                yield cx * 16 + (i & 15), sy * 16 + (i >> 8), cz * 16 + (i >> 4 & 15), palette[c]


def split(state):
    """(name, {property: value}) of a state text."""
    name, _, rest = state.partition("[")
    return name, dict(p.split("=", 1) for p in rest.rstrip("]").split(",") if p)


def join(name, props):
    return name + ("[" + ",".join(f"{k}={v}" for k, v in sorted(props.items())) + "]" if props else "")


def dry(state):
    name, props = split(state)
    props.pop("waterlogged", None)
    return join(name, props)


def learned(before, root, java_world):
    """{Java state: the Bedrock state most of its cells have in the maps already in the world}."""
    votes = defaultdict(Counter)
    for folder, shift in LEARN:
        java = java_world.World(root / "maps" / folder)
        xs = {cx + shift // 16 for cx, _, _ in java.blocks}
        old = Bedrock(before, lambda cx, cz: cx in xs)
        for x, y, z, state in java_cells(java):
            votes[state][old.cells.get((x + shift, y, z), ("air", "air"))[0]] += 1
    for state, count in list(votes.items()):
        if dry(state) != state:
            votes[dry(state)] += count
    return {s: c.most_common(1)[0][0] for s, c in votes.items()}


def read_changes():
    """[(name pattern, {state: text} that must hold, {state: text} to set, cells or None)] on Bedrock states."""
    out = []
    for line in (HERE / "java_maps_changes.tsv").read_text("utf8").splitlines():
        if line and not line.startswith("#"):
            name, where, new, cells, _ = line.split("\t")
            out.append((name, split(f"[{where.strip('-')}]")[1], split(f"[{new.strip('-')}]")[1],
                        None if cells == "*" else {tuple(map(int, c.split(","))) for c in cells.split()}))
    return out


def read_edits(differ):
    """{cell: (state before, state after)} of map_edits.tsv."""
    out = {}
    for line in (HERE / "map_edits.tsv").read_text("utf8").splitlines():
        if line and not line.startswith("#"):
            cell, before, after = line.split("\t")
            at = tuple(map(int, cell.split(",")))
            if at in out:
                differ("edit listed twice", at, after)
            out[at] = join(*split(before)), join(*split(after))
    return out


def change(state, at, changes):
    name, props = split(state)
    for pattern, where, new, cells in changes:
        if (cells is None or at in cells) and re.fullmatch(pattern, name) and where.items() <= props.items():
            new = dict(new)
            if "name" in new:
                name, props = new.pop("name"), {}
            props.update(new)
    return join(name, props)


def plain(message):
    """Text of a Java text component."""
    if isinstance(message, str):
        return message
    if isinstance(message, list):
        return "".join(map(plain, message))
    return message.get("text", message.get("", "")) + "".join(map(plain, message.get("extra", [])))


def lines_of(text):
    return "\n".join(line.strip() for line in re.sub("§.", "", text).split("\n")).strip("\n")


def read_signs(differ):
    """{cell: "remove", "blank" or "keep"} of map_signs.tsv."""
    out = {}
    for line in (HERE / "map_signs.tsv").read_text("utf8").splitlines():
        if line and not line.startswith("#"):
            cell, word = line.split("\t")[:2]
            at = tuple(map(int, cell.split(",")))
            if at in out:
                differ("sign listed twice", at, word)
            if word not in ("remove", "blank", "keep"):
                differ("sign listed with an unknown word", at, word)
            out[at] = word
    return out


def writing(tag):
    """{side: text} of the sides of a Bedrock sign that say something; "" for the one side of old versions."""
    sides = {"": tag, "FrontText": tag.get("FrontText"), "BackText": tag.get("BackText")}
    texts = {side: lines_of(t.get("Text") or "") or lines_of(t.get("FilteredText") or "")
             for side, t in sides.items() if t}
    return {side: text for side, text in texts.items() if text.strip()}


def unwritten(raw):
    """The bytes of a Bedrock sign with its texts cut out."""
    out, p = b"", 0
    for found in re.finditer(rb"\x08(\x04\0|\x0c\0Filtered)Text", raw):
        if found.start() >= p:
            out += raw[p:found.end()]
            p = found.end() + 2 + struct.unpack_from("<H", raw, found.end())[0]
    return out + raw[p:]


def java_writing(tag):
    texts = {side: lines_of("\n".join(map(plain, tag.get(key, {}).get("messages", []))))
             for key, side in (("front_text", "FrontText"), ("back_text", "BackText"))}
    return {side: text for side, text in texts.items() if text.strip()}


def is_sign(state):
    return split(state)[0].endswith("sign")


def compare_entities(chunk, old, new, gone, blank, differ):
    """The block entities of a chunk outside the maps that loses the signs in the cells `gone`, and those in the cells
    `blank` their writing."""
    old, new = ([(at, unwritten(raw) if at in blank else raw) for at, _, raw in entities_of(data)]
                for data in (old, new))
    old = [(at, raw) for at, raw in old if at not in gone]
    was, now = defaultdict(list), defaultdict(list)
    for entities, cells in ((old, was), (new, now)):
        for at, raw in entities:
            cells[at].append(raw)
    for at in was.keys() | now.keys():
        if was[at] != now[at]:
            differ("block entity outside the maps", at, "of a removed sign is left" if at in gone else
                   "lost" if not now[at] else "not expected" if not was[at] else "changed")
    if was == now and old != new:
        differ("block entities outside the maps in another order", chunk, "")


def compare_cells(key, old, new, gone, differ):
    """The blocks of a sub-chunk outside the maps, both layers; the signs in the cells `gone` are removed."""
    (cx, cz, _, rest), cells = chunk_of(key), []
    base = struct.unpack("<b", rest)[0] * 16
    if old[0] != new[0] or old[0] == 9 and old[2] != new[2]:
        differ("sub-chunk head outside the maps", (cx, cz), f"section {base >> 4}")
    for data in (old, new):
        both = []
        for indexes, palette in layers(data):
            palette = [b"" if bw.nbt(t, 0)[0]["name"] == "minecraft:air" else t for t in palette]
            both.append([palette[i] for i in indexes])
        if len(both) > 2:
            differ("more than two block layers", (cx, cz), f"section {base >> 4}")
        cells.append(list(zip(*(both + [[b""] * 4096] * 2)[:2])))
    for i, (was, now) in enumerate(zip(*cells)):
        at = cx * 16 + (i >> 8), base + (i & 15), cz * 16 + (i >> 4 & 15)
        if at in gone:
            was = was[1] if b"water" in was[1] else b"", b""
        if was != now:
            a, b = (" + ".join(bw.state_text(bw.nbt(t, 0)[0]) if t else "air" for t in both) for both in (was, now))
            differ("block outside the maps", at, f"expected {a} got {b}" if a != b else f"{a} with other bytes")


def personal(tag):
    """Names, owners and the like that hold something, anywhere inside an NBT compound."""
    if isinstance(tag, dict):
        for key, value in tag.items():
            if key in PERSONAL and value not in ("", [], {}, None):
                yield key
            yield from personal(value)
    elif isinstance(tag, list):
        for value in tag:
            yield from personal(value)


def keys_of(tag, above=""):
    """The keys anywhere inside an NBT compound, as in KEYS."""
    if isinstance(tag, dict):
        for key, value in tag.items():
            path = above + key.removeprefix("minecraft:")
            yield path
            yield from keys_of(value, path + ".")
    elif isinstance(tag, list):
        for value in tag:
            yield from keys_of(value, above)


def rotated(q, v):
    """The vector v turned by the quaternion q (x, y, z, w)."""
    def cross(a, b):
        return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
    once = cross(q, v)
    twice, size = cross(q, once), sum(c * c for c in q) or 1
    return [a + 2 * (q[3] * b + c) / size for a, b, c in zip(v, once, twice)]


def displayed(java, shift):
    """The cells that a block display of the Java map reaches into or touches, by the box around its whole block."""
    cells, stack = set(), [(e, e["Pos"]) for e in java.free]
    while stack:
        e, pos = stack.pop()
        stack += [(rider, pos) for rider in e.get("Passengers", [])]
        if e["id"] != "minecraft:block_display" or e["block_state"]["Name"] == "minecraft:air":
            continue
        t, (yaw, pitch) = e["transformation"], (math.radians(a) / 2 for a in e["Rotation"])
        corners = []
        for corner in itertools.product((0, 1), repeat=3):
            v = rotated(t["left_rotation"], [a * b for a, b in zip(t["scale"], rotated(t["right_rotation"], corner))])
            v = rotated((math.sin(pitch), 0, 0, math.cos(pitch)), [a + b for a, b in zip(v, t["translation"])])
            corners.append([a + b for a, b in zip(rotated((0, -math.sin(yaw), 0, math.cos(yaw)), v), pos)])
        spans = [range(math.floor(min(c) - TOUCH), math.floor(max(c) + TOUCH) + 1) for c in zip(*corners)]
        cells.update((x + shift, y, z) for x, y, z in itertools.product(*spans))
    return cells


def check_map(name, java, result, table, changes, design, models, gone, blank, edits, differ):
    """Compare one map; report every difference to differ(kind, place, text). Returns numbers. The edits of the map are
    taken out of `edits`."""
    shift = MAPS[name][1]
    source = {(x + shift, y, z): s for x, y, z, s in java_cells(java)}
    entities, stack = [], list(java.free)
    while stack:
        entities.append(stack.pop())
        stack += entities[-1].get("Passengers", [])
    framed = defaultdict(list)
    for t in entities:
        if t["id"].endswith("item_frame"):
            x, y, z = t["block_pos"]
            framed[x + shift, y, z].append(t)

    # blocks
    expected, numbers = {}, Counter()
    for at, state in source.items():
        if split(state)[0].endswith("command_block"):
            numbers["command blocks left out"] += 1
            continue
        want = table.get(state) or table.get(dry(state))
        if want is None:
            differ("state without a known result", at, state)
            continue
        wet = split(state)[1].get("waterlogged") == "true" or split(state)[0] in ALWAYS_WET
        expected[at] = change(want, at, changes), "water[liquid_depth=0]" if wet else "air"
        if at in gone and is_sign(state):
            expected[at] = expected[at][1], "air"
            continue
        numbers["waterlogged cells"] += wet
        numbers["cells changed by the list"] += expected[at][0] != want
    for (x, y, z), state in source.items():
        below = x, y - 1, z
        if FALLING.fullmatch(split(state)[0]) and below not in source and change("barrier", below, changes) != "air":
            expected[below] = "barrier", "air"
            numbers["barriers"] += 1
    unheld = numbers["cells behind removed signs without a barrier"] = []
    for (x, y, z), state in source.items():
        base, props = split(state)
        if base.endswith("_wall_sign"):
            dx, dz = {"north": (0, 1), "south": (0, -1), "west": (1, 0), "east": (-1, 0)}[props["facing"]]
            if (x + dx, y, z + dz) in source:
                continue
            if (x, y, z) in gone:  # no sign, nothing to hold it
                unheld.append((x + dx, y, z + dz))
            else:
                expected[x + dx, y, z + dz] = "barrier", "air"
                numbers["barriers behind signs"] += 1
    for at, frames in framed.items():
        if at not in source:
            kind = "glow_frame" if "glow" in frames[0]["id"] else "frame"
            faces = {f"{kind}[facing_direction={int(f.get('Facing', 0))},item_frame_map_bit=0,item_frame_photo_bit=0]"
                     for f in frames}
            got = result.cells.get(at, ("air", "air"))[0]
            expected[at] = got if got in faces else min(faces), "air"
    if design["blocks"]:
        differ("layout blocks", name, "their format is not defined: this check knows nothing about them")
    patches = [(x + shift, y, z) for entry in design["barriers"] for x, y, z in entry["cells"]]
    sites = [(x + shift, site["y"], z) for site in design["sites"].values() for x1, z1, x2, z2 in site["boxes"]
             for x in range(x1, x2 + 1) for z in range(z1, z2 + 1)]
    for block, cells in (("barrier", patches), ("redstone_block", sites)):
        for at in cells:
            held = expected.get(at, ("air",))[0]
            if held != "air" and not (block == "barrier" and held.startswith("light_block")):  # as empty as air
                differ("layout cell not free", at, f"{block} where {held} is")
            expected[at] = block, "air"
        numbers[f"layout {block}"] = len(cells)
    if models is not None:
        for at in set(patches) - {at for at, _ in models}:
            differ("layout barrier left invisible", at, "no model block listed")
        touched = displayed(java, shift)
        for at, state in models:
            if at in WALLS[name]:  # below
                if state != WALLS[name][at]:
                    differ("wall listed with another state", at, state)
            elif not FULL.fullmatch(state):
                differ("model block not allowed", at, state)
            elif at not in patches and split(source.get(at, "air"))[0] != "barrier":
                differ("model cell without a barrier", at, state)
            elif at not in patches and at not in touched:
                differ("model cell without a model", at, state)
            else:
                expected[at] = state, expected[at][1]
                numbers["model cells"] += 1
        for at, state in WALLS[name].items():
            held = expected.get(at, ("air",))[0]
            if split(held)[0] != split(state)[0]:
                differ("no wall beside the model", at, held)
            expected[at] = state, "air"
    xs = [at[0] for at in source]
    for at in [at for at in edits if min(xs) <= at[0] <= max(xs)]:
        before, after = edits.pop(at)
        held = expected.get(at, ("air", "air"))
        if held[0] != before:
            differ("edited cell held another block", at, f"listed {before}, held {held[0]}")
        expected[at] = after, held[1]
        numbers["cells edited by hand"] += 1
    for at in expected.keys() | result.cells.keys():
        want, got = expected.get(at, ("air", "air")), result.cells.get(at, ("air", "air"))
        if want != got:
            differ("block", at, f"expected {want} got {got} (Java {source.get(at, 'air')})")
    numbers["non-air cells"] = len(result.cells)

    # block entities
    jbe = {(x + shift, y, z): t for (x, y, z), t in java.entities.items()}
    jbe = {at: t for at, t in jbe.items() if at not in gone or not t["id"].endswith("sign")}
    signs = Counter()
    for at, t in jbe.items():
        kind = t["id"].removeprefix("minecraft:")
        if kind == "command_block" or expected.get(at, ("",))[0] == "air":
            continue
        bedrock = BE_NAMES.get(kind) or "".join(map(str.capitalize, kind.split("_")))
        here = result.entities.get(at, {})
        numbers[f"block entity {bedrock}"] += 1
        if here.get("id") != bedrock:
            differ("block entity missing", at, f"{bedrock}, found {here.get('id')}")
            continue
        if "sign" in kind:
            if here.get("IsWaxed") != int(t.get("is_waxed", 0)):
                differ("sign wax", at, f"Java {int(t.get('is_waxed', 0))} got {here.get('IsWaxed')}")
            for jside, bside in (("front_text", "FrontText"), ("back_text", "BackText")):
                a = "\n".join(plain(m) for m in t.get(jside, {}).get("messages", []))
                b = here.get(bside, {}).get("Text", "")
                look, got = t.get(jside, {}), here.get(bside, {})
                want = look.get("color", "black"), int(look.get("has_glowing_text", 0))
                if got.get("SignTextColor") != SIGN_COLOURS[want[0]] - (1 << 24):  # opaque, as a signed number
                    differ("sign colour", at, f"{bside}: Java {want[0]} got {got.get('SignTextColor')}")
                if got.get("IgnoreLighting") != want[1]:
                    differ("sign glow", at, f"{bside}: Java {want[1]} got {got.get('IgnoreLighting')}")
                if at in blank:
                    continue  # main() looks for writing
                if at in BLANK[name]:
                    signs["blank"] += 1
                    if b.strip():
                        differ("sign not blank", at, f"{bside} holds text")
                elif lines_of(a) == lines_of(b):
                    signs["same" if a.strip("\n ") == re.sub("§.", "", b).strip("\n ") else "spacing only"] += bool(a or b)
                    if a.strip("\n ") != re.sub("§.", "", b).strip("\n "):
                        numbers.setdefault("signs that differ in spacing", [])
                        numbers["signs that differ in spacing"].append(f"{at} {bside}")
                else:
                    differ("sign text", at, f"{bside}: " + ("lost" if not lines_of(b) else "not in the Java map"
                           if not lines_of(a) else "not as in the Java map"))  # never the text itself
    for at, t in result.entities.items():
        kind = t.get("id", "")
        block = split(result.cells.get(at, ("air",))[0])[0]
        if (at not in jbe or expected.get(at, ("",))[0] == "air") and not (kind in BEDROCK_ONLY and re.fullmatch(BEDROCK_ONLY[kind], block)
                                  or kind in ("ItemFrame", "GlowItemFrame") and at in framed):
            differ("block entity not expected", at, f"{kind} on {block}")
    for at, state in source.items():
        base, props = split(state)
        if base == "chiseled_bookshelf":
            want = [f"minecraft:book" if props[f"slot_{n}_occupied"] == "true" else "minecraft:air" for n in range(6)]
            got = [i.get("Name") or "minecraft:air" for i in result.entities.get(at, {}).get("Items", [])]
            numbers["books"] += want.count("minecraft:book")
            if want != [g or "minecraft:air" for g in got]:
                differ("books", at, f"expected {want} got {got}")
        elif "rotation" in props and base.endswith(("_head", "_skull")) and expected[at][0] != "air":
            got = result.entities.get(at, {}).get("Rotation")
            numbers["skull rotations"] += 1
            if got != int(props["rotation"]) * 22.5:
                differ("skull rotation", at, f"Java {props['rotation']} got {got}")

    # double chests: Java has the half in the state, Bedrock the place of the other half in the block entity
    for at, state in source.items():
        base, props = split(state)
        if "chest" not in base or "type" not in props or expected.get(at, ("air",))[0] == "air":
            continue
        want, lead = {}, result.entities.get(at, {}).get("pairlead")
        if props["type"] != "single":
            step = 1 if props["type"] == "left" else -1
            other = at[0] + step * PARTNER[props["facing"]][0], at[1], at[2] + step * PARTNER[props["facing"]][1]
            if dry(source.get(other, "air")) == join(base, {**split(dry(state))[1], "type": "right" if step == 1 else "left"}):
                numbers["halves of double chests"] += 1
                want = {"pairx": other[0], "pairz": other[2]}
                if sorted([lead, result.entities.get(other, {}).get("pairlead")], key=str) != [0, 1]:
                    differ("double chest without one leading half", at, f"pairlead {lead}")
        got = {k: v for k, v in result.entities.get(at, {}).items() if k in ("pairx", "pairz") or k == "pairlead" and not want}
        if got != want:
            differ("chest names a wrong other half", at, f"expected {want} got {got}")

    # flower pots and banners: what they show is in the block entity
    for at, state in source.items():
        base, _ = split(state)
        here = result.entities.get(at, {})
        if (base == "flower_pot" or base.startswith("potted_")) and expected.get(at, ("air",))[0] != "air":
            plant = base.removeprefix("potted_") if base != "flower_pot" else None
            want = plant and "minecraft:" + POTTED.get(plant, plant)
            got = here.get("PlantBlock", {}).get("name")
            numbers["flower pots"] += 1
            if got != want:
                differ("flower pot plant", at, f"expected {want} got {got}")
        elif base.endswith("_banner") and expected.get(at, ("air",))[0] != "air":
            colour = base.removesuffix("_banner").removesuffix("_wall")
            want = 15 - DYES.index(colour), [(15 - DYES.index(p["color"]), PATTERNS.get(p["pattern"].removeprefix("minecraft:")))
                                            for p in jbe.get(at, {}).get("patterns", [])]
            got = here.get("Base"), [(p.get("Color"), p.get("Pattern")) for p in here.get("Patterns", [])]
            numbers["banners"] += 1
            if got != want:
                differ("banner", at, f"expected {want} got {got}")

    for at, t in result.entities.items():
        for key in sorted(set(keys_of(t)) - {"id", "x", "y", "z", "isMovable", *KEYS.get(t.get("id"), "").split()}):
            differ("block entity key not allowed", at, f"{t.get('id')}: {key}")
        if t.get("id") in CONTAINERS and t.get("Items"):
            differ("contents kept", at, t["id"])
    for at in result.twice:
        differ("second block entity in a cell", at, result.entities[at].get("id"))
    for at in BLANK[name] - {at for at, t in jbe.items() if t["id"].endswith("sign")}:
        differ("no sign to blank", at, "the Java map has none here: look where it went")

    # item frames
    lost = Counter()
    for at, frames in framed.items():
        lost["second frame in a cell"] += len(frames) - 1
        if at in source:
            lost["cell holds a block"] += 1
            continue
        here = result.entities.get(at, {})
        got = here.get("Item", {}).get("Name", "-").removeprefix("minecraft:"), here.get("ItemRotation", 0.0)
        wants = []
        for f in frames:
            item = f.get("Item", {}).get("id", "-").removeprefix("minecraft:")
            item = "banner" if item.endswith("_banner") else ITEMS.get(item, item)
            wants.append((item, int(f.get("ItemRotation", 0)) * 45.0 if item != "-" else 0.0))
        numbers["item frames"] += 1
        if got not in wants:
            differ("framed item", at, f"expected one of {wants} got {got}")
    numbers["item frames lost"] = dict(lost)
    numbers["sign sides"] = dict(signs)
    return numbers, entities, source


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("result")
    ap.add_argument("original")
    for flag in ("--root", "--out", "--sdk"):
        ap.add_argument(flag, required=True)
    ap.add_argument("--layout", required=True)
    ap.add_argument("--signs")
    ap.add_argument("--models")
    args = ap.parse_args()
    global bw
    root, out = Path(args.root), Path(args.out)
    sys.path.insert(0, str(root / "java/tools/world"))
    import bedrock_world as bw
    import java_world

    out.mkdir(parents=True, exist_ok=True)
    before, after = read_db(args.original), read_db(args.result)
    table = learned(before, root, java_world)
    lines = (HERE / "java_maps_states.tsv").read_text("utf8").splitlines()
    table.update(line.split("\t") for line in lines if line and not line.startswith("#"))
    changes = read_changes()
    layout = json.loads(Path(args.layout).read_text("utf8"))
    models = defaultdict(list)
    for cell in json.loads(Path(args.models).read_text("utf8")) if args.models else []:
        models[cell["map"]].append(((cell["x"], cell["y"], cell["z"]), cell["state"]))

    found = []

    def differ(kind, place, text):
        found.append((kind, str(place), text))

    listed = read_signs(differ)
    gone, blank = ({at for at, word in listed.items() if word == wanted} for wanted in ("remove", "blank"))
    for at in listed.keys() & set().union(*BLANK.values()):
        differ("blanked sign in the list", at, listed[at])
    if args.signs:
        lines = Path(args.signs).read_text("utf8").splitlines()
        for at in {tuple(map(int, line.split("\t")[0].split())) for line in lines} ^ set().union(*BLANK.values()):
            differ("blanked signs are not the agreed ones", at, "only in --signs or only in this check")
    for name in models.keys() - MAPS.keys():
        differ("model cell of an unknown map", name, str(len(models[name])))
    edits = read_edits(differ)
    summary, palette, ranges, source_signs = {}, {}, [], {}
    for name, (folder, shift) in MAPS.items():
        java = java_world.World(root / "maps" / folder)
        xs = [x + shift for x, _, _, _ in java_cells(java)]
        zs = [z for _, _, z, _ in java_cells(java)]
        box = min(xs) >> 4, max(xs) >> 4, min(zs) >> 4, max(zs) >> 4
        ranges.append(box)
        result = Bedrock(after, lambda cx, cz: inside(cx, cz, [box], MARGIN))
        palette.update(result.palette)
        summary[name], entities, source = check_map(name, java, result, table, changes, layout[name],
                                                    models[name] if args.models else None, gone, blank, edits, differ)
        for (x, y, z), t in java.entities.items():
            if is_sign(source.get((x + shift, y, z), "air")) and (texts := java_writing(t)):
                source_signs[x + shift, y, z] = texts

        # paintings, the only actors of a map
        paintings = [t for t in entities if t["id"] == "minecraft:painting"]
        actors = []
        for key, value in after.items():
            if key.startswith(b"digp") and len(key) == 12 and inside(*struct.unpack_from("<ii", key, 4), [box], 0):
                actors += [bw.nbt(after[b"actorprefix" + value[i:i + 8]], 0)[0] for i in range(0, len(value), 8)]
        hung = Counter((a.get("identifier"), *(round(v, 2) for v in a["Pos"]), str(a.get("Motif")).lower().replace("_", ""),
                        a.get("Direction")) for a in actors)
        want = Counter(("minecraft:painting", round(t["Pos"][0] + shift, 2), round(t["Pos"][1], 2), round(t["Pos"][2], 2),
                        t["variant"].removeprefix("minecraft:").replace("_", ""), t["facing"]) for t in paintings)
        for a in (want - hung).elements():
            differ("painting missing", a[1:4], f"{a[4]} facing {a[5]}")
        for a in (hung - want).elements():
            differ("actor not expected", a[1:4], f"{a[0]} {a[4]} facing {a[5]}")
        summary[name]["paintings"] = len(paintings)
        for a in actors:
            for key in personal(a):
                differ("personal data", a["Pos"], f"{a.get('identifier')}: {key}")

        # biomes
        sections = {}
        for (cx, sy, cz), names in java.biomes.items():
            at = cx + shift // 16, cz
            if not inside(*at, [box], 0):
                continue
            if at not in sections:
                sections[at] = bw.World.biome_sections(result.biomes[at]) if at in result.biomes else []
            column = sections[at]
            got = column[sy + 4] if 0 <= sy + 4 < len(column) else None
            summary[name]["biome sections"] = summary[name].get("biome sections", 0) + 1
            # Java: 4x4x4 cells in y, z, x order; Bedrock: every block, x, z, y order
            wrong = got is None or any(got[(x << 8) | (z << 4) | y] != BIOMES.get(names[(y >> 2) * 16 + (z >> 2) * 4 + (x >> 2)])
                                       for x in range(0, 16, 4) for z in range(0, 16, 4) for y in range(0, 16, 4))
            if wrong:
                differ("biome", (at[0] * 16, sy * 16, at[1] * 16), f"Java {sorted(set(names))}")

    for at in edits:
        differ("edit outside the two maps", at, "")

    # records outside the maps
    actors = set()
    for records in (before, after):
        for key, value in records.items():
            if key.startswith(b"digp") and len(key) == 12 and inside(*struct.unpack_from("<ii", key, 4), ranges, 0):
                actors.add(key)
                actors.update(b"actorprefix" + value[i:i + 8] for i in range(0, len(value), 8))
    other, edited = Counter(), {(x >> 4, z >> 4) for x, _, z in gone | blank}
    for key in sorted(before.keys() | after.keys()):
        chunk = chunk_of(key)
        if key in actors or key == DICTIONARY or (chunk and inside(chunk[0], chunk[1], ranges, 0)):
            continue
        if before.get(key) == after.get(key):
            other["identical"] += 1
        elif chunk and chunk[:2] in edited and chunk[2] == 0x31:
            compare_entities(chunk[:2], before.get(key, b""), after.get(key, b""), gone, blank, differ)
            other["compared by content: a sign is gone or blank"] += 1
        elif chunk and chunk[:2] in edited and chunk[2] == 0x2F and key in before and key in after:
            compare_cells(key, before[key], after[key], gone, differ)
            other["compared by content: a sign is gone or blank"] += 1
        elif key not in before and chunk and inside(chunk[0], chunk[1], ranges, MARGIN):
            other["new records of empty chunks in the margin"] += 1
        else:
            differ("record outside the maps changed", chunk[:2] if chunk else "-", repr(key))

    def entries(data):
        p, values = 4, {}
        for _ in range(struct.unpack_from("<i", data)[0]):
            key = data[p:p + 8]
            _, end = bw.nbt(data, p + 8)
            values[key] = data[p + 8:end]
            p = end
        assert p == len(data)
        return values
    old_entries, new_entries = entries(before[DICTIONARY]), entries(after[DICTIONARY])
    for key, value in old_entries.items():
        if new_entries.get(key) != value:
            differ("metadata dictionary entry lost", "-", key.hex())
    chunks = defaultdict(dict)
    for key, value in after.items():
        if chunk := chunk_of(key):
            chunks[chunk[0], chunk[1]][key] = value
    for box in ranges:
        for cx in range(box[0] - MARGIN, box[1] + MARGIN + 1):
            for cz in range(box[2] - MARGIN, box[3] + MARGIN + 1):
                records = chunks.get((cx, cz), {})
                # a chunk beside the map that the world had before stays as it was
                if records and not inside(cx, cz, [box], 0) and all(before.get(k) == v for k, v in records.items()):
                    continue
                tags = {key[8]: value for key, value in records.items()}
                if 0x2C not in tags or tags.get(0x36) != struct.pack("<i", 2):
                    differ("chunk missing or not finalized", (cx, cz), sorted(map(hex, tags)).__str__())
                for tag in tags.keys() - KNOWN_RECORDS:
                    differ("unknown record", (cx, cz), hex(tag))
                if 0x3F in tags and tags[0x3F] not in new_entries:
                    differ("metadata hash without entry", (cx, cz), tags[0x3F].hex())
    summary["other records"] = dict(other)

    # signs of the whole world
    world, now = Bedrock(before, lambda cx, cz: True), Bedrock(after, lambda cx, cz: True)
    for at, t in world.entities.items():
        if not inside(at[0] >> 4, at[2] >> 4, ranges, 0) and is_sign(world.cells.get(at, ("air",))[0]) and writing(t):
            source_signs[at] = writing(t)
    signs = Counter({"removed": 0, "blanked": 0, "kept": 0, "nicknames blanked": 0})
    for at, word in listed.items():
        here, t = now.cells.get(at, ("air", "air"))[0], now.entities.get(at)
        if at not in source_signs:
            differ("listed cell without a sign with writing in the source", at, word)
        elif word == "remove":
            if is_sign(here) or t:
                differ("sign not removed", at, "block and block entity" if is_sign(here) and t else
                       "block" if is_sign(here) else "block entity")
            signs["removed"] += not is_sign(here) and not t
        elif word == "blank":
            if not is_sign(here) or not t:
                differ("sign to be blank", at, "block entity lost" if is_sign(here) else "lost")
            elif writing(t):
                differ("sign to be blank", at, "writing on " + " and ".join(writing(t)))
            else:
                signs["blanked"] += 1
        elif word == "keep":
            same = is_sign(here) and t and writing(t) == source_signs[at]
            if not same:
                differ("kept sign", at, "its writing is not that of the source" if is_sign(here) and t else "lost")
            signs["kept"] += bool(same)
    for key, value in after.items():
        chunk = chunk_of(key)
        if chunk and chunk[2] == 0x2F and value[0] == 9 and value[2:3] != chunk[3]:
            differ("sub-chunk names another height", chunk[:2], f"section {struct.unpack('<b', chunk[3])[0]}")
        elif chunk and chunk[2] == 0x31:
            for at, t, _ in entities_of(value):
                if (at[0] >> 4, at[2] >> 4) != chunk[:2]:
                    differ("block entity in the record of another chunk", at, str(chunk[:2]))
                if writing(t) and listed.get(at) != "keep":
                    differ("sign with writing", at, "listed to be removed" if at in gone else
                           "listed to be blank" if at in blank else "not in the list")
    for at in set().union(*BLANK.values()):
        here, t = now.cells.get(at, ("air",))[0], now.entities.get(at)
        signs["nicknames blanked"] += bool(is_sign(here) and t and not writing(t))
    summary["signs"] = dict(signs)
    palette.update({k: t for k, t in now.palette.items() if k not in world.palette})

    # names and states
    versions = {v for _, v in world.palette}
    keys = defaultdict(set)
    for (text, _), tag in world.palette.items():
        keys[split(text)[0]].add(tuple(sorted(tag.get("states", {}))))
    sdk = {m.lower() for m in re.findall(r"HashedString const& (\w+)\(\);", Path(args.sdk).read_text("utf8"))}
    for (text, version), tag in sorted(palette.items(), key=str):
        name = split(text)[0]
        short = SDK_NAMES.get(name, name.replace("_", ""))
        if short is not None and short not in sdk:
            differ("name not in the SDK", "-", name)
        if version not in versions:
            differ("palette version the world has not", "-", f"{version} {text}")
        if name in keys and tuple(sorted(tag.get("states", {}))) not in keys[name]:
            differ("state keys differ from the world's", "-", text)

    summary["differences"] = dict(Counter(kind for kind, _, _ in found))
    (out / "differences.txt").write_text("".join("\t".join(d) + "\n" for d in sorted(found)), "utf8")
    text = json.dumps(summary, indent=1, sort_keys=True, ensure_ascii=False)
    (out / "check.json").write_text(text, "utf8")
    print(text)
    sys.exit(bool(found))


def inside(cx, cz, boxes, margin):
    return any(a - margin <= cx <= b + margin and c - margin <= cz <= d + margin for a, b, c, d in boxes)


if __name__ == "__main__":
    main()
