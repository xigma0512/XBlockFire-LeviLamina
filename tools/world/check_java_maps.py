"""Checks import_java_maps.py cell by cell, with its own readers and nothing of the importer's code.

Usage:
  python tools/world/check_java_maps.py RESULT_DB ORIGINAL_DB --root <XBlockFire> --out <report dir>
         --sdk <VanillaBlockTypeIds.h> [--signs <removed-signs.txt>] [--models <cells.json>]
Needs amulet-leveldb. Exit 1 when anything differs from what is expected, else 0; <out>/differences.txt has every
difference with its place, <out>/check.json the numbers. The databases are copied before they are opened.

What is expected of the two map ranges:
  blocks    the state Dust II and Mirage got for the same Java state, or the one of java_maps_states.tsv where the table
            has none or a wrong one; then the changes of java_maps_changes.tsv. Water in the second layer for Java water
            plants and waterlogged blocks. Barriers under falling blocks over air and behind wall signs that
            hang on nothing. Item frames where the cell is free. Command blocks are air. Nothing else.
  models    after place_models.py, --models names its cells: each a Java barrier that now holds the listed state
  data      block entities, sign texts (spaces at the ends of lines aside; --signs lists the blanked ones), books of
            chiseled bookshelves, skull rotation, framed items and their rotation, flower pot plants, banner colours and
            patterns, paintings, biomes; no names, owners or container contents anywhere
  records   every chunk of a map and its margin is finalized and has only known records; everything outside is
            byte-identical; block names are in the SDK, palettes as in the world
"""
import argparse
import json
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
    "cache": ("CACHE NEW CS2 v.0.5 Quality/CACHE NEW CS2 v.0.5 Quality", 4096),
}
LEARN = (("Dust II v.0.6.2", 1024), ("Mirage CS2 v.0.6", 3072))
AIRS = ("air", "cave_air", "void_air")
DICTIONARY = b"LevelChunkMetaDataDictionary"
ALWAYS_WET = ("seagrass", "tall_seagrass", "kelp", "kelp_plant", "bubble_column")
FALLING = re.compile(r"(red_)?sand|(suspicious_)?(sand|gravel)|.*concrete_powder|dragon_egg|.*anvil")
MARGIN = 12
KNOWN_RECORDS = {0x2B, 0x2C, 0x2F, 0x31, 0x36, 0x3D, 0x3F, 0x40, 0x76}
PERSONAL = ("CustomName", "Owner", "SkullOwner", "TextOwner", "ExtraData", "PlayerName", "display")
# block entity -> what it may not keep
CONTENTS = {**dict.fromkeys(("Chest", "Barrel", "ShulkerBox", "Hopper", "BlastFurnace", "Furnace", "Smoker", "Dispenser",
                             "Dropper", "BrewingStand", "Crafter"), "Items"),
            "DecoratedPot": "item", "Jukebox": "RecordItem", "Lectern": "book", "Beehive": "Occupants"}
POTTED = {"azalea_bush": "azalea", "flowering_azalea_bush": "flowering_azalea"}  # where the plant's name differs
DYES = ("white orange magenta light_blue yellow lime pink gray light_gray cyan purple blue brown green red black").split()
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


def layers(data):
    """[(4096 indexes in x, z, y order, [palette compounds])] of a sub-chunk, one per block layer."""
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
            tag, p = bw.nbt(data, p)
            palette.append(tag)
        out.append((cells, palette))
    assert p == len(data), "bytes left in a sub-chunk"
    return out


class Bedrock:
    """cells: {(x, y, z): (state of layer 0, state of layer 1)} of the non-air cells of the chunks wanted."""

    def __init__(self, records, wanted):
        self.cells, self.entities, self.palette, self.biomes = {}, {}, {}, {}
        for key, value in records.items():
            found = chunk_of(key)
            if not found or not wanted(found[0], found[1]):
                continue
            cx, cz, tag, rest = found
            if tag == 0x31:
                p = 0
                while p < len(value):
                    entity, p = bw.nbt(value, p)
                    self.entities[entity["x"], entity["y"], entity["z"]] = entity
            elif tag == 0x2B:
                self.biomes[cx, cz] = value
            elif tag == 0x2F:
                base = struct.unpack("<b", rest)[0] * 16
                texts = []
                for cells, palette in layers(value):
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


def change(state, at, changes):
    name, props = split(state)
    for pattern, where, new, cells in changes:
        if re.fullmatch(pattern, name) and (cells is None or at in cells) and where.items() <= props.items():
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


def check_map(name, java, result, table, changes, blanked, models, differ):
    """Compare one map; report every difference to differ(kind, place, text). Returns numbers."""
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
        numbers["waterlogged cells"] += wet
        numbers["cells changed by the list"] += expected[at][0] != want
    for (x, y, z), state in source.items():
        below = x, y - 1, z
        if FALLING.fullmatch(split(state)[0]) and below not in source and change("barrier", below, changes) != "air":
            expected[below] = "barrier", "air"
            numbers["barriers"] += 1
    for (x, y, z), state in source.items():
        name, props = split(state)
        if name.endswith("_wall_sign"):
            dx, dz = {"north": (0, 1), "south": (0, -1), "west": (1, 0), "east": (-1, 0)}[props["facing"]]
            if (x + dx, y, z + dz) not in source:
                expected[x + dx, y, z + dz] = "barrier", "air"
                numbers["barriers behind signs"] += 1
    for at, frames in framed.items():
        if at not in source:
            kind = "glow_frame" if "glow" in frames[0]["id"] else "frame"
            faces = {f"{kind}[facing_direction={int(f.get('Facing', 0))},item_frame_map_bit=0,item_frame_photo_bit=0]"
                     for f in frames}
            got = result.cells.get(at, ("air", "air"))[0]
            expected[at] = got if got in faces else min(faces), "air"
    for at, state in models:
        if split(source.get(at, "air"))[0] != "barrier":
            differ("model cell without a Java barrier", at, state)
            continue
        expected[at] = join(*split(state)), expected[at][1]
        numbers["model cells"] += 1
    for at in expected.keys() | result.cells.keys():
        want, got = expected.get(at, ("air", "air")), result.cells.get(at, ("air", "air"))
        if want != got:
            differ("block", at, f"expected {want} got {got} (Java {source.get(at, 'air')})")
    numbers["non-air cells"] = len(result.cells)

    # block entities
    jbe = {(x + shift, y, z): t for (x, y, z), t in java.entities.items()}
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
            for jside, bside in (("front_text", "FrontText"), ("back_text", "BackText")):
                a = "\n".join(plain(m) for m in t.get(jside, {}).get("messages", []))
                b = here.get(bside, {}).get("Text", "")
                if lines_of(a) == lines_of(b):
                    signs["same" if a.strip("\n ") == re.sub("§.", "", b).strip("\n ") else "spacing only"] += bool(a or b)
                    if a.strip("\n ") != re.sub("§.", "", b).strip("\n "):
                        numbers.setdefault("signs that differ in spacing", [])
                        numbers["signs that differ in spacing"].append(f"{at} {bside}")
                elif not b and (at, bside) in blanked:
                    signs["blanked"] += 1
                else:
                    differ("sign text", at, f"{bside}: Java {a!r} got {b!r}")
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
        elif "rotation" in props and base.endswith(("_head", "_skull")):
            got = result.entities.get(at, {}).get("Rotation")
            numbers["skull rotations"] += 1
            if got != int(props["rotation"]) * 22.5:
                differ("skull rotation", at, f"Java {props['rotation']} got {got}")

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
        for key in personal(t):
            differ("personal data", at, f"{t.get('id')}: {key}")
        if t.get(CONTENTS.get(t.get("id"), ""), None) not in ("", [], {}, None):
            differ("contents kept", at, f"{t['id']}: {CONTENTS[t['id']]}")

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
    listed = (HERE / "java_maps_states.tsv").read_text("utf8").splitlines()
    table.update(line.split("\t") for line in listed if line and not line.startswith("#"))
    changes = read_changes()
    blanked = set()
    for line in Path(args.signs).read_text("utf8").splitlines() if args.signs else []:
        place, side, _ = line.split("\t")
        blanked.add((tuple(map(int, place.split())), side))

    models = defaultdict(list)
    for cell in json.loads(Path(args.models).read_text("utf8")) if args.models else []:
        models[cell["map"]].append(((cell["x"], cell["y"], cell["z"]), cell["state"]))

    found = []

    def differ(kind, place, text):
        found.append((kind, str(place), text))

    for name in models.keys() - MAPS.keys():
        differ("model cell of an unknown map", name, str(len(models[name])))
    summary, palette, ranges = {}, {}, []
    for name, (folder, shift) in MAPS.items():
        java = java_world.World(root / "maps" / folder)
        xs = [x + shift for x, _, _, _ in java_cells(java)]
        zs = [z for _, _, z, _ in java_cells(java)]
        box = min(xs) >> 4, max(xs) >> 4, min(zs) >> 4, max(zs) >> 4
        ranges.append(box)
        result = Bedrock(after, lambda cx, cz: inside(cx, cz, [box], MARGIN))
        palette.update(result.palette)
        summary[name], entities, _ = check_map(name, java, result, table, changes, blanked, models[name], differ)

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

    # records outside the maps
    actors = set()
    for records in (before, after):
        for key, value in records.items():
            if key.startswith(b"digp") and len(key) == 12 and inside(*struct.unpack_from("<ii", key, 4), ranges, 0):
                actors.add(key)
                actors.update(b"actorprefix" + value[i:i + 8] for i in range(0, len(value), 8))
    other = Counter()
    for key in sorted(before.keys() | after.keys()):
        chunk = chunk_of(key)
        if key in actors or key == DICTIONARY or (chunk and inside(chunk[0], chunk[1], ranges, 0)):
            continue
        if before.get(key) == after.get(key):
            other["identical"] += 1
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

    # names and states
    world = Bedrock(before, lambda cx, cz: True)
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
