"""Put Codre's Java maps Inferno CS2 and Cache CS2 into a COPY of the game world's db.

  python tools/world/import_java_maps.py convert --maps <XBlockFire/maps> --work <dir> --java <java.exe> --chunker <jar>
  python tools/world/import_java_maps.py import <db copy> --work <dir> --maps <XBlockFire/maps> --root <XBlockFire>
         --layout <java-env/new-maps/layout.json> --hide-words <file>
  python tools/world/import_java_maps.py edit <db copy>
  python tools/world/import_java_maps.py diff <db> <db>
Needs amulet-leveldb, and java_world.py of the Java repository (<root>/java/tools/world). Check the result with
check_java_maps.py.

convert copies each original into <work>/src and lets Chunker write <work>/out/<map> and, from a copy without the
entities, <work>/out/<map>-bare (Chunker puts item frames over blocks, so blocks come from the second one).
import replaces what is in the two target ranges (the old Inferno) with the converted maps, shifted in x, and applies
the block changes listed in java_maps_changes.tsv. Invisible barriers hold up sand and its kind and the wall signs
that hang on nothing. From --layout, the design shared with the Java version, it adds the barriers and a redstone block
under every column of the bomb sites. It writes <work>/import-report.json and <work>/removed-signs.txt.
--hide-words: one word per line (player names); a sign that holds one is blanked. The words stay out of the repository;
an empty file says that there are none.
In all maps of the world, also those not imported here, import turns the signs marked "remove" in map_signs.tsv into
air and empties the text of those marked "blank", which stay as plates; those marked "keep" are only checked.

edit applies map_edits.tsv, the blocks changed by hand in the Bedrock world, and stops if one is not as listed there.

Always: a copy of the original db -> import -> place_models.py -> edit. The db as it was stays beside the result as <db>.old,
and import refuses to run while that exists, so that later edits are never thrown away unnoticed.
"""
import argparse
import functools
import json
import re
import shutil
import struct
import subprocess
import sys
from collections import Counter
from pathlib import Path

MAPS = {  # name: (folder below maps/, shift in x, index for actor ids)
    "inferno": ("Inferno CS2 v.1.2/Inferno CS2 v.1.2", 2048, 0),
    "cache": ("CACHE NEW CS2 v.0.5 Perfomance/CACHE NEW CS2 v.0.5 Perfomance", 4096, 1),
}
OLD_INFERNO = (1884, 2144, 5, 148, -93, 189)  # x0, x1, y0, y1, z0, z1 of what may be thrown away
TARGET = "BEDROCK_1_26_60"
DICTIONARY = b"LevelChunkMetaDataDictionary"
DATA3D, VERSION, SUBCHUNK, BLOCK_ENTITIES, FINALIZED = 0x2B, 0x2C, 0x2F, 0x31, 0x36
KEEP = {DATA3D, VERSION, BLOCK_ENTITIES, 0x3D, 0x3F, 0x40, 0x76}  # records copied from Chunker besides sub-chunks
ACTOR_WORLD = 0x7F000000  # high half of the actor keys written here; the game counts its own up from 1

MARGIN = 12  # chunks of empty ground stored around each map
CHANGES = Path(__file__).with_name("java_maps_changes.tsv")
SIGNS = Path(__file__).with_name("map_signs.tsv")
EDITS = Path(__file__).with_name("map_edits.tsv")
CONTAINERS = {"Chest", "Barrel", "ShulkerBox", "Hopper", "BlastFurnace", "Furnace", "Smoker", "Dispenser", "Dropper",
              "BrewingStand", "Crafter"}
ABSOLUTE_LISTS = {"AttachedBlocks", "BreakBlocks"}  # piston positions: not expected in these maps
PERSONAL = re.compile(r"https?:|www\.|discord|\.(com|net|org|gg|io|ru|ua)\b|@|\b\d{15,19}\b"
                      r"|[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}", re.I)
FALLS = re.compile(r"^(sand|red_sand|gravel|suspicious_sand|suspicious_gravel|.*concrete_powder|dragon_egg|.*anvil)$")
# facing_direction of a wall sign -> from the sign to the block it hangs on
BEHIND = {2: (0, 0, 1), 3: (0, 0, -1), 4: (1, 0, 0), 5: (-1, 0, 0)}


# ---- little-endian NBT that keeps the tag types, so that unchanged data is written back byte for byte ----

SIZES = {1: "<b", 2: "<h", 3: "<i", 4: "<q", 5: "<f", 6: "<d"}


def read_value(data, p, kind):
    if kind in SIZES:
        return struct.unpack_from(SIZES[kind], data, p)[0], p + struct.calcsize(SIZES[kind])
    if kind == 8:
        n = struct.unpack_from("<H", data, p)[0]
        return data[p + 2:p + 2 + n], p + 2 + n
    if kind in (7, 11, 12):
        n = struct.unpack_from("<i", data, p)[0] * {7: 1, 11: 4, 12: 8}[kind]
        return data[p:p + 4 + n], p + 4 + n
    if kind == 9:
        item, n = data[p], struct.unpack_from("<i", data, p + 1)[0]
        p, out = p + 5, []
        for _ in range(n):
            v, p = read_value(data, p, item)
            out.append(v)
        return (item, out), p
    assert kind == 10, kind
    out = {}
    while data[p]:
        child = data[p]
        name, p = read_value(data, p + 1, 8)
        v, p = read_value(data, p, child)
        out[name.decode()] = [child, v]
    return out, p + 1


def write_value(kind, value):
    if kind in SIZES:
        return struct.pack(SIZES[kind], value)
    if kind == 8:
        return struct.pack("<H", len(value)) + value
    if kind in (7, 11, 12):
        return value
    if kind == 9:
        item, items = value
        return struct.pack("<Bi", item, len(items)) + b"".join(write_value(item, v) for v in items)
    return b"".join(bytes([t]) + write_value(8, k.encode()) + write_value(t, v) for k, (t, v) in value.items()) + b"\0"


def read_compounds(data):
    """The compounds (empty root name) concatenated in a record."""
    p, out = 0, []
    while p < len(data):
        assert data[p:p + 3] == b"\x0a\0\0"
        value, p = read_value(data, p + 3, 10)
        out.append(value)
    return out


def write_compounds(compounds):
    return b"".join(b"\x0a\0\0" + write_value(10, c) for c in compounds)


# ---- sub-chunks ----

def block_name(tag):
    return tag["name"][1].decode().removeprefix("minecraft:")


def read_subchunk(data):
    """[[4096 palette indexes in x, z, y order, [palette compounds]]], one per layer."""
    assert data[0] == 9, f"sub-chunk version {data[0]}"
    p, out = 3, []
    for _ in range(data[1]):
        bits = data[p] >> 1
        p += 1
        cells, count = [0] * 4096, 1
        if bits:
            per = 32 // bits
            words = -(-4096 // per)
            raw = struct.unpack_from(f"<{words}I", data, p)
            cells = [w >> s & (1 << bits) - 1 for w in raw for s in range(0, per * bits, bits)][:4096]
            p += 4 * words
            count = struct.unpack_from("<i", data, p)[0]
            p += 4
        palette = []
        for _ in range(count):
            value, p = read_value(data, p + 3, 10)
            palette.append(value)
        out.append([cells, palette])
    assert p == len(data)
    return out


def write_subchunk(y, layers):
    out = bytes([9, len(layers), y & 255])
    for cells, palette in layers:
        bits = next(b for b in (1, 2, 3, 4, 5, 6, 8, 16) if len(palette) <= 1 << b)
        per = 32 // bits
        padded = cells + [0] * (-len(cells) % per)
        words = [sum(padded[i + j] << j * bits for j in range(per)) for i in range(0, len(padded), per)]
        out += bytes([bits << 1]) + struct.pack(f"<{len(words)}I", *words) + struct.pack("<i", len(palette))
        out += write_compounds(palette)
    return out


@functools.lru_cache(maxsize=4096)
def used_layers(body):
    """Whether a sub-chunk (without its y byte) holds anything but air; most are the same few bytes of air."""
    return any(block_name(t) != "air" for _, p in read_subchunk(bytes([9, body[0], 0]) + body[1:]) for t in p)


def is_used(data):
    return used_layers(data[1:2] + data[3:])


def chunk_key(cx, cz, tag, rest=b""):
    return struct.pack("<iiB", cx, cz, tag) + rest


def chunks_of(records):
    """{(cx, cz): {key without the position: value}} of the overworld."""
    out = {}
    for key, value in records.items():
        if len(key) in (9, 10) and 0x2B <= key[8] <= 0x77 and not key.startswith((b"digp", b"actorprefix")):
            out.setdefault(struct.unpack_from("<ii", key), {})[key[8:]] = value
    return out


def cells_of(chunk):
    """{(x, sy * 16 + y, z) inside the chunk: block name} of the first layer, whether any layer is not air, and
    {cell of a wall sign: offset to the block it hangs on}."""
    out, used, behind = {}, False, {}
    for key, value in chunk.items():
        if key[0] != SUBCHUNK:
            continue
        base = struct.unpack("<b", key[1:])[0] * 16
        if not is_used(value):
            continue
        used = True
        for n, (cells, palette) in enumerate(read_subchunk(value)):
            names = [block_name(t) for t in palette]
            if n == 0:
                for i, c in enumerate(cells):
                    if names[c] != "air":
                        at = i >> 8, base + (i & 15), i >> 4 & 15
                        out[at] = names[c]
                        if names[c].endswith("wall_sign"):
                            behind[at] = BEHIND[palette[c]["states"][1]["facing_direction"][1]]
    return out, used, behind


# ---- reading and writing databases ----

def open_db(path):
    from leveldb import LevelDB
    return LevelDB(str(path))


def records_of(path):
    db = open_db(path)
    records = {bytes(k): bytes(v) for k, v in db.iterate()}
    db.close()
    return records


def refuse_server(path):
    path = Path(path).resolve()
    for folder in (path, *path.parents):
        below = folder.parent.name.lower() == "mcbe" and "server" in folder.name.lower()
        if below or (folder / "server.properties").exists():
            sys.exit(f"{path} is inside a server folder: work on a copy of the db")


def dictionary_entries(data):
    p, out = 4, {}
    for _ in range(struct.unpack_from("<i", data)[0]):
        key = data[p:p + 8]
        _, end = read_value(data, p + 11, 10)
        out[key] = data[p + 8:end]
        p = end
    assert p == len(data)
    return out


# ---- the converted map ----

def add_frames(bare, full, stats):
    """Put Chunker's item frames into the chunks converted without entities, only where no block is.

    Chunker writes a frame (a block in Bedrock) over whatever block shares its cell; the block must win.
    """
    for at, chunk in full.items():
        entities = {(t["x"][1], t["y"][1], t["z"][1]): t for t in read_compounds(chunk.get(bytes([BLOCK_ENTITIES]), b""))}
        added = []
        for key, data in chunk.items():
            if key[0] != SUBCHUNK or not is_used(data):
                continue
            cells, palette = read_subchunk(data)[0]
            frames = [n for n, t in enumerate(palette) if block_name(t) in ("frame", "glow_frame")]
            if not frames:
                continue
            sy = struct.unpack("<b", key[1:])[0]
            old = bare[at].get(key)
            layers = read_subchunk(old) if old else []
            if not layers:
                layers = [[[0] * 4096, [{"name": [8, b"minecraft:air"], "states": [10, {}], "version": palette[0]["version"]}]]]
            target, names = layers[0]
            changed = False
            for i, n in enumerate(cells):
                if n not in frames:
                    continue
                under = block_name(names[target[i]])
                if under != "air":
                    stats[f"item frame lost, its cell holds {under}"] += 1
                    continue
                if palette[n] not in names:
                    names.append(palette[n])
                target[i] = names.index(palette[n])
                changed = True
                added.append(entities[at[0] * 16 + (i >> 8), sy * 16 + (i & 15), at[1] * 16 + (i >> 4 & 15)])
            if changed:
                bare[at][key] = write_subchunk(sy, layers)
        if added:
            key = bytes([BLOCK_ENTITIES])
            bare[at][key] = bare[at].get(key, b"") + write_compounds(added)


class Map:
    def __init__(self, name, work):
        self.name, self.shift, self.index = name, MAPS[name][1], MAPS[name][2]
        self.records = records_of_copy(work / "out" / f"{name}-bare" / "db", work)  # blocks: converted without entities
        full = records_of_copy(work / "out" / name / "db", work)
        self.actors = {k: v for k, v in full.items() if k.startswith(b"actorprefix")}
        self.chunks = chunks_of(self.records)
        self.frame_stats = Counter()
        add_frames(self.chunks, chunks_of(full), self.frame_stats)
        self.cells, self.behind, content = {}, {}, []  # keyed by world cell (x, y, z)
        for (cx, cz), chunk in self.chunks.items():
            cells, used, behind = cells_of(chunk)
            if used:
                content.append((cx, cz))
            for (x, y, z), block in cells.items():
                self.cells[cx * 16 + x + self.shift, y, cz * 16 + z] = block
            for (x, y, z), offset in behind.items():
                self.behind[cx * 16 + x + self.shift, y, cz * 16 + z] = offset
        self.empty = min(set(self.chunks) - set(content))
        xs, zs = [c[0] for c in content], [c[1] for c in content]
        self.box = min(xs), max(xs), min(zs), max(zs)  # in chunks, not yet shifted
        self.report = {"box_chunks": [self.box[0] + self.shift // 16, self.box[1] + self.shift // 16, *self.box[2:]]}


def records_of_copy(path, work):
    """Opening a db changes its files: keep Chunker's output untouched."""
    copy = work / "tmp-source"
    shutil.rmtree(copy, ignore_errors=True)
    shutil.copytree(path, copy)
    records = records_of(copy)
    shutil.rmtree(copy)
    return records


def supports(m, changes):
    """World cells that need a barrier: under sand and its kind, and behind wall signs that hang on nothing (the game
    drops those as soon as it loads them). The "barrier" lines of the change list name the cells that get none."""
    spared = {at for name, *_, cells, _ in changes if name.pattern == "barrier" for at in cells}
    barriers, falling, signs = [], Counter(), 0
    for (x, y, z), block in sorted(m.cells.items()):
        if block.endswith("wall_sign"):
            dx, _, dz = m.behind[x, y, z]
            if (x + dx, y, z + dz) not in m.cells:
                barriers.append([x + dx, y, z + dz])
                signs += 1
        if not FALLS.match(block):
            continue
        falling[block] += 1
        if (x, y - 1, z) not in m.cells and (x, y - 1, z) not in spared:
            barriers.append([x, y - 1, z])
    barriers = sorted(map(list, set(map(tuple, barriers))))
    m.report.update({"barriers_behind_signs": signs, "falling_blocks": dict(falling), "barriers": barriers})


def layout_cells(layout, m):
    """{world cell: block name} that the shared layout adds to the map `m`: barriers, and redstone under the sites."""
    design = layout[m.name]
    assert design["shift"] == m.shift, f"layout: {m.name} is shifted by {design['shift']}, not {m.shift}"
    if design["blocks"]:
        sys.exit(f"layout: {m.name} has \"blocks\", whose format is not defined yet: teach import and check about it")
    listed = [((x + m.shift, y, z), "barrier") for entry in design["barriers"] for x, y, z in entry["cells"]]
    listed += [((x + m.shift, site["y"], z), "redstone_block") for site in design["sites"].values()
               for x1, z1, x2, z2 in site["boxes"] for x in range(x1, x2 + 1) for z in range(z1, z2 + 1)]
    cells = dict(listed)
    if len(cells) != len(listed):
        sys.exit(f"layout: {m.name} lists {len(listed) - len(cells)} cells twice")
    x0, x1, z0, z1 = (v * 16 for v in m.box)
    outside = [(x, y, z) for x, y, z in cells if not (x0 <= x - m.shift < x1 + 16 and z0 <= z < z1 + 16)]
    if outside:
        sys.exit(f"layout: {m.name} has cells outside the map, e.g. {outside[0]}")
    return cells


def sanitize_item(item, stats):
    """Take names, lore and owners off an item that stays visible."""
    if "tag" in item:
        for key in ("display", "SkullOwner"):
            if item["tag"][1].pop(key, None):
                stats["item names or owners removed"] += 1
        if not item["tag"][1]:
            del item["tag"]


def block_entity(tag, shift, words, stats, signs):
    """The block entity to write (shifted, cleaned), or None."""
    kind = tag["id"][1].decode()
    assert not ABSOLUTE_LISTS & set(tag), (kind, list(tag))
    for key in ("x", "pairx"):
        if key in tag:
            tag[key][1] += shift
    at = tag["x"][1], tag["y"][1], tag["z"][1]
    if kind == "CommandBlock":
        return None
    for key in ("CustomName", "Owner", "SkullOwner", "ExtraData", "PlayerName"):
        if tag.pop(key, None):
            stats[f"{kind}: {key} removed"] += 1
    for side in ("FrontText", "BackText"):
        if side in tag:
            text = tag[side][1]["Text"][1].decode()
            plain = re.sub("§.", "", text)
            if PERSONAL.search(plain) or any(w.lower() in plain.lower() for w in words):
                tag[side][1]["Text"][1] = b""
                signs.append(f"{at[0]} {at[1]} {at[2]}\t{side}\t{plain.strip()!r}")
                stats["sign sides blanked"] += 1
            tag[side][1].pop("TextOwner", None)
    if kind in CONTAINERS and "Items" in tag and tag["Items"][1][1]:
        stats[f"{kind}: items removed"] += len(tag["Items"][1][1])
        tag["Items"][1] = (tag["Items"][1][0], [])
    for key in ("item", "RecordItem", "book", "Occupants"):
        if kind in ("DecoratedPot", "Jukebox", "Lectern", "Beehive") and tag.pop(key, None):
            stats[f"{kind}: {key} removed"] += 1
    if kind == "Shelf" or kind == "ChiseledBookshelf":
        for item in tag.get("Items", [9, (10, [])])[1][1]:
            sanitize_item(item, stats)
    for key in ("Item", "Item1", "Item2", "Item3", "Item4"):
        if key in tag and tag[key][0] == 10:
            sanitize_item(tag[key][1], stats)
    return tag


def read_changes():
    """[(block name pattern, {state: text} that must hold, new name or None, {state: text}, cells or None, why)]"""
    out = []
    for line in CHANGES.read_text("utf8").splitlines():
        if line and not line.startswith("#"):
            name, where, new, cells, why = line.split("\t")
            pairs = dict(p.split("=") for p in new.split(",") if p != "-")
            out.append((re.compile(name), dict(p.split("=") for p in where.split(",") if p != "-"),
                        pairs.pop("name", None), pairs,
                        None if cells == "*" else {tuple(map(int, c.split(","))) for c in cells.split()}, why))
    return out


def state_key(tag, key):
    """The name of a block state as stored: some carry a "minecraft:" prefix, which the change list leaves out."""
    return key if key in tag["states"][1] else "minecraft:" + key


def state_of(tag, key):
    value = tag["states"][1].get(state_key(tag, key))
    return None if value is None else value[1].decode() if value[0] == 8 else str(value[1])


def changed(tag, at, changes, stats):
    """The palette entry for the block at `at`: `tag` itself, or a new one that the listed changes give."""
    for name, where, new_name, states, cells, why in changes:
        if (not name.fullmatch(block_name(tag)) or (cells is not None and at not in cells)
                or any(state_of(tag, k) != v for k, v in where.items())):
            continue
        entry = dict(tag)
        if new_name:
            entry["name"], entry["states"] = [8, b"minecraft:" + new_name.encode()], [10, {}]
        for key, text in states.items():
            if not new_name:
                key = state_key(entry, key)
            # another block starts without states: the type follows from the name
            kind = entry["states"][1][key][0] if key in entry["states"][1] else 1 if key.endswith("_bit") else 3
            entry["states"] = [10, {**entry["states"][1], key: [kind, text.encode() if kind == 8 else int(text)]}]
        if entry != tag:
            stats[why] += 1
            tag = entry
    return tag


def apply_changes(layer, corner, changes, stats, removed):
    """Rewrite the first layer of a sub-chunk at `corner` (world x, y, z) by the listed changes; the cells that become
    air are added to `removed`."""
    cells, palette = layer
    listed = [n for n, t in enumerate(palette) if any(c[0].fullmatch(block_name(t)) for c in changes)]
    entries, changed_any = list(palette), False
    for i, n in enumerate(cells):
        if n in listed:
            at = corner[0] + (i >> 8), corner[1] + (i & 15), corner[2] + (i >> 4 & 15)
            entry = changed(palette[n], at, changes, stats)
            if entry is not palette[n]:
                if entry not in entries:
                    entries.append(entry)
                cells[i], changed_any = entries.index(entry), True
                if block_name(entry) == "air":
                    removed.add(at)
    if changed_any:
        used = sorted(set(cells))
        layer[0], layer[1] = [used.index(n) for n in cells], [entries[n] for n in used]
    return changed_any


def shelve_books(tag, books):
    """Chunker leaves a chiseled bookshelf empty; the game then clears the books its block state shows."""
    slots = tag["Items"][1][1]
    for n, slot in enumerate(slots):
        if books >> n & 1:
            slots[n] = {"Count": [1, 1], "Damage": [2, 0], "Name": [8, b"minecraft:book"], "WasPickedUp": [1, 0]}


def convert_chunk(m, cx, cz, added, changes, words, signs, stats):
    """{key without the position: value} to store at (cx + shift // 16, cz). added: {world cell: block to put in air}."""
    chunk, shift = m.chunks.get((cx, cz)), m.shift
    if chunk is None:
        return None
    wx, wz = (cx * 16) + shift, cz * 16
    out = {k: v for k, v in chunk.items() if k[0] in KEEP}
    out[bytes([FINALIZED])] = struct.pack("<i", 2)  # done, or the server updates every block once
    subs = {struct.unpack("<b", k[1:])[0]: v for k, v in chunk.items() if k[0] == SUBCHUNK}
    subs = {y: v for y, v in subs.items() if is_used(v)}
    wanted = {}  # sy: [(cell index, block name)]
    for (x, y, z), name in added.items():
        if x >> 4 == wx >> 4 and z >> 4 == wz >> 4:
            wanted.setdefault(y >> 4, []).append(((x & 15) << 8 | (z & 15) << 4 | y & 15, name))
    version, books, removed = None, {}, set()
    for sy in sorted(set(subs) | set(wanted)):
        data = subs.get(sy)
        layers = read_subchunk(data) if data else []
        version = version or next(t["version"][1] for v in subs.values() for _, p in read_subchunk(v) for t in p)
        dirty = False
        for layer in layers:
            for n, tag in enumerate(layer[1]):
                if block_name(tag).endswith("command_block"):
                    m.report.setdefault("command_blocks", []).extend(
                        [wx + (i >> 8), sy * 16 + (i & 15), wz + (i >> 4 & 15)] for i, c in enumerate(layer[0]) if c == n)
                    layer[1][n] = {"name": [8, b"minecraft:air"], "states": [10, {}], "version": tag["version"]}
                    dirty = True
        if layers:
            dirty |= apply_changes(layers[0], (wx, sy * 16, wz), changes, stats, removed)
            cells, palette = layers[0]
            for n, tag in enumerate(palette):
                if block_name(tag) == "chiseled_bookshelf":
                    for i, c in enumerate(cells):
                        if c == n:
                            books[wx + (i >> 8), sy * 16 + (i & 15), wz + (i >> 4 & 15)] = tag["states"][1]["books_stored"][1]
        if sy in wanted:
            def block(name):
                return {"name": [8, b"minecraft:" + name], "states": [10, {}], "version": [3, version]}
            if not layers:
                layers = [[[0] * 4096, [block(b"air")]]]
            cells, palette = layers[0]
            for i, name in wanted[sy]:
                held = block_name(palette[cells[i]])
                if held != "air" and not (name == "barrier" and held.startswith("light_block")):  # as empty as air
                    sys.exit(f"{m.name}: {(wx + (i >> 8), sy * 16 + (i & 15), wz + (i >> 4 & 15))} is to get {name} "
                             f"but holds {held}")
                entry = block(name.encode())
                if entry not in palette:
                    palette.append(entry)
                cells[i] = palette.index(entry)
            dirty = True
        out[bytes([SUBCHUNK, sy & 255])] = write_subchunk(sy, layers) if dirty else data
    entities = []
    for tag in read_compounds(chunk.get(bytes([BLOCK_ENTITIES]), b"")):
        tag = block_entity(tag, shift, words, stats, signs)
        if tag and (tag["x"][1], tag["y"][1], tag["z"][1]) not in removed:
            if tag["id"][1] == b"ChiseledBookshelf":
                shelve_books(tag, books[tag["x"][1], tag["y"][1], tag["z"][1]])
            if tag["id"][1] == b"Skull":
                tag["DoingAnimation"] = [1, 0]  # a powered head updates its neighbours when it is loaded
            entities.append(tag)
    out.pop(bytes([BLOCK_ENTITIES]), None)
    if entities:
        out[bytes([BLOCK_ENTITIES])] = write_compounds(entities)
    return out


def actors_of(m, stats):
    """{actor key: (chunk, NBT)} of the paintings; every other entity of Chunker's output is left out."""
    found = []
    for value in m.actors.values():
        (tag,) = read_compounds(value)
        kind = tag["identifier"][1].decode()
        if kind == "minecraft:painting":
            pos = tag["Pos"][1][1]
            pos[0] += m.shift
            found.append((tuple(pos), tag))
        else:
            stats[f"entity left out: {kind}"] += 1
    out = {}
    for n, (pos, tag) in enumerate(sorted(found, key=lambda f: (f[0], write_compounds([f[1]])))):
        high = ACTOR_WORLD + m.index
        tag["UniqueID"][1] = ((0x100000000 - high) << 32 | n) - (1 << 64)
        out[struct.pack(">II", high, n)] = (int(pos[0] // 16), int(pos[2] // 16)), write_compounds([tag])
    return out


def plan_map(world, m, extra, changes, words, signs):
    """(records to delete, records to put) that clear the target range of one map and write it there."""
    stats, shift = Counter(m.frame_stats), m.shift // 16
    x0, x1, z0, z1 = m.box
    inside = [(cx, cz) for cx in range(x0, x1 + 1) for cz in range(z0, z1 + 1)]
    added = {tuple(at): "barrier" for at in m.report["barriers"]}  # what holds things up
    if taken := added.keys() & extra.keys():
        sys.exit(f"{m.name}: the layout lists {min(taken)}, which already holds a barrier of the import")
    added |= extra
    new = {}
    for cx, cz in inside:
        chunk = convert_chunk(m, cx, cz, added, changes, words, signs, stats)
        assert chunk is not None, f"{m.name}: Chunker wrote no chunk {cx} {cz}"
        new[cx + shift, cz] = chunk

    # nothing but the old Inferno (or what this tool wrote before) may be thrown away
    old = chunks_of(world)
    ox0, ox1, oy0, oy1, oz0, oz1 = OLD_INFERNO
    cleared = Counter()
    for (cx, cz), chunk in new.items():
        was = old.get((cx, cz))
        if was is None:
            continue
        cells, used, _ = cells_of(was)
        cleared["chunks"] += 1
        cleared["chunks with blocks"] += used
        cleared["non-air blocks"] += len(cells)
        cleared["block entities"] += len(read_compounds(was.get(bytes([BLOCK_ENTITIES]), b"")))
        if was != chunk:
            stray = [(cx * 16 + x, y, cz * 16 + z) for x, y, z in cells]
            stray = [s for s in stray if not (ox0 <= s[0] <= ox1 and oy0 <= s[1] <= oy1 and oz0 <= s[2] <= oz1)]
            if stray:
                sys.exit(f"{m.name}: chunk {cx} {cz} holds blocks that are not the old Inferno's, e.g. {stray[0]}")
    batch, delete = {}, set()
    for (cx, cz), chunk in new.items():
        delete |= {chunk_key(cx, cz, k[0], k[1:]) for k in old.get((cx, cz), {})}
        digest = b"digp" + struct.pack("<ii", cx, cz)
        if digest in world:
            delete.add(digest)
            ids = world[digest]
            delete |= {b"actorprefix" + ids[i:i + 8] for i in range(0, len(ids), 8)}
            cleared["actors"] += len(ids) // 8
        batch |= {chunk_key(cx, cz, k[0], k[1:]): v for k, v in chunk.items()}

    digests = {}
    for ident, ((cx, cz), data) in actors_of(m, stats).items():
        assert (cx, cz) in new
        batch[b"actorprefix" + ident] = data
        digests.setdefault((cx, cz), []).append(ident)
    for (cx, cz), idents in digests.items():
        batch[b"digp" + struct.pack("<ii", cx, cz)] = b"".join(sorted(idents))

    empty = 0  # chunks around the map, so that looking over its edge does not make the server generate them
    for cx in range(x0 - MARGIN, x1 + MARGIN + 1):
        for cz in range(z0 - MARGIN, z1 + MARGIN + 1):
            here = cx + shift, cz
            if here in new or here in old:
                continue
            at = (cx, cz) if (cx, cz) in m.chunks else m.empty  # beyond Chunker's output: one of its empty chunks
            chunk = convert_chunk(m, *at, {}, changes, words, signs, stats)
            assert not cells_of(chunk)[1], f"{m.name}: a block outside the box at chunk {cx} {cz}"
            batch |= {chunk_key(*here, k[0], k[1:]): v for k, v in chunk.items()}
            empty += 1

    m.report.update({"chunks": len(new), "empty_margin_chunks_added": empty, "cleared": dict(cleared),
                     "paintings": sum(map(len, digests.values())), "changes": dict(stats)})
    return delete - set(batch), batch


# ---- the signs with writing ----

def read_signs():
    """{world cell: ("remove", "blank" or "keep", where)}"""
    out = {}
    for line in SIGNS.read_text("utf8").splitlines():
        if line and not line.startswith("#"):
            cell, word, where = line.split("\t")
            at = tuple(map(int, cell.split(",")))
            if word not in ("remove", "blank", "keep"):
                sys.exit(f"{SIGNS.name}: {at}: unknown word {word!r}")
            if at in out:
                sys.exit(f"{SIGNS.name}: {at} is listed twice")
            out[at] = word, where
    return out


def has_writing(tag):
    texts = [tag[side][1]["Text"] for side in ("FrontText", "BackText") if side in tag]
    texts += [tag["Text"]] if "Text" in tag else []  # signs saved by old versions
    return any(re.sub("§.", "", text.decode(errors="replace")).strip() for _, text in texts)


def blank_sign(tag):
    """Empty the text of a sign's block entity; everything else of it stays."""
    for holder in [tag] + [tag[side][1] for side in ("FrontText", "BackText") if side in tag]:
        for key in ("Text", "FilteredText"):
            if key in holder:
                holder[key][1] = b""


def strip_signs(world, delete, batch, listed):
    """Turn the signs marked "remove" into air and empty those marked "blank" in the records as they will be, adding
    to `delete` and `batch`.

    Returns the numbers removed and blanked per "where". No other record is touched, so that nothing gets a block
    update.
    """
    def record(key):
        return batch[key] if key in batch else None if key in delete else world.get(key)

    def place_of(x, y, z):
        """(sub-chunk key, its layers, cell index)"""
        key = chunk_key(x >> 4, z >> 4, SUBCHUNK, bytes([y >> 4 & 255]))
        if key not in subs:
            data = record(key)
            subs[key] = read_subchunk(data) if data else []
        return key, subs[key], (x & 15) << 8 | (z & 15) << 4 | y & 15

    def block_at(layers, i, n=0):
        return layers[n][1][layers[n][0][i]] if n < len(layers) else None

    def name_at(layers, i):
        return block_name(block_at(layers, i)) if layers else "air"

    def put(layer, i, tag):
        cells, palette = layer
        if tag not in palette:
            palette.append(tag)
        cells[i] = palette.index(tag)

    subs, entities, dirty, touched, removed, blanked = {}, {}, {}, set(), Counter(), Counter()
    for (x, y, z), (word, where) in listed.items():
        at = f"{SIGNS.name}: {(x, y, z)} ({where}, {word})"
        key, layers, i = place_of(x, y, z)
        if not name_at(layers, i).endswith("_sign"):
            sys.exit(f"{at} holds {name_at(layers, i)}, not a sign")
        record_key = chunk_key(x >> 4, z >> 4, BLOCK_ENTITIES)
        if record_key not in entities:
            entities[record_key] = read_compounds(record(record_key) or b"")
        found = [t for t in entities[record_key] if (t["x"][1], t["y"][1], t["z"][1]) == (x, y, z)]
        if len(found) != 1 or not has_writing(found[0]):
            sys.exit(f"{at} is a sign without writing")
        if word == "keep":
            continue
        touched.add(record_key)
        if word == "blank":
            blank_sign(found[0])
            blanked[where] += 1
            continue
        _, above, j = place_of(x, y + 1, z)
        if FALLS.match(name_at(above, j)):
            sys.exit(f"{at} holds up {name_at(above, j)}, which would fall")

        sign, water = block_at(layers, i), block_at(layers, i, 1)
        air = next((t for t in layers[0][1] if block_name(t) == "air"),
                   {"name": [8, b"minecraft:air"], "states": [10, {}], "version": sign["version"]})
        if water and block_name(water) in ("water", "flowing_water"):
            put(layers[0], i, water)
            put(layers[1], i, air)
            dirty.setdefault(key, set()).update((0, 1))
        else:
            put(layers[0], i, air)
            dirty.setdefault(key, set()).add(0)
        entities[record_key].remove(found[0])
        removed[where] += 1

    for key, numbers in dirty.items():
        for layer in (subs[key][n] for n in numbers):
            used = sorted(set(layer[0]))
            layer[0], layer[1] = [used.index(n) for n in layer[0]], [layer[1][n] for n in used]
        batch[key] = write_subchunk(key[-1], subs[key])
    for key in touched:
        if entities[key]:
            batch[key] = write_compounds(entities[key])
        else:
            batch.pop(key, None)
            if key in world:
                delete.add(key)
    return removed, blanked


def plan(world, args, java_world):
    """(records to delete, records to put, report, blanked signs) for the whole import; nothing is written."""
    work = Path(args.work)
    words = Path(args.hide_words).read_text("utf8").split()
    changes, signs, delete, batch = read_changes(), [], set(), {}
    listed = read_signs()
    maps = [Map(name, work) for name in MAPS]
    layout = json.loads(Path(args.layout).read_text("utf8"))
    dictionary = dictionary_entries(world[DICTIONARY])
    for m in maps:
        supports(m, changes)
        for key, value in dictionary_entries(m.records[DICTIONARY]).items():
            assert dictionary.setdefault(key, value) == value, "two dictionary entries with one hash"
        # what the Java original has as entities, and what of it is in the result
        java = java_world.World(Path(args.maps) / MAPS[m.name][0])
        kinds, framed, stack = Counter(), Counter(), list(java.free)
        while stack:
            entity = stack.pop()
            kind = entity["id"].removeprefix("minecraft:")
            kinds[kind] += 1
            if kind.endswith("item_frame"):
                framed[tuple(entity["block_pos"])] += 1
            stack += entity.get("Passengers", [])
        if extra := sum(framed.values()) - len(framed):
            m.frame_stats["item frame lost, second in its cell"] = extra
        extra = layout_cells(layout, m)
        m.report["layout"] = dict(Counter(extra.values()))
        gone, put = plan_map(world, m, extra, changes, words, signs)
        delete |= gone
        batch |= put
        m.report["java_entities"] = dict(kinds)
        m.report["entities_lost"] = {k: n for k, n in kinds.items()
                                     if k not in ("item_frame", "glow_item_frame", "painting")}
    batch[DICTIONARY] = struct.pack("<i", len(dictionary)) + b"".join(k + v for k, v in dictionary.items())
    hit = sum((Counter(m.report["changes"]) for m in maps), Counter())
    missed = [why for name, *_, why in changes if why not in hit and name.pattern != "barrier"]
    assert not missed, f"lines of the change list that changed nothing: {missed}"
    report = {m.name: m.report for m in maps}
    removed, blanked = strip_signs(world, delete, batch, listed)
    report |= {"signs_removed": dict(removed), "signs_blanked": dict(blanked)}
    return delete, batch, report, signs


def cmd_import(args):
    refuse_server(args.db)
    target, work = Path(args.db).resolve(), Path(args.work)
    new, old = target.with_name(target.name + ".new"), target.with_name(target.name + ".old")
    sys.path.insert(0, str(Path(args.root) / "java/tools/world"))
    import java_world

    if old.exists():
        sys.exit(f"{old} exists: an earlier import left the db as it was before there. Start from a copy of the original "
                 "db: one that was imported before has no signs left to remove.")
    shutil.rmtree(new, ignore_errors=True)
    shutil.copytree(target, new)
    db = open_db(new)
    try:
        world = {bytes(k): bytes(v) for k, v in db.iterate()}
        delete, batch, report, signs = plan(world, args, java_world)
        for key in delete:
            db.delete(key)
        db.putBatch(batch)
        db.close()
    except BaseException:
        db.close()
        shutil.rmtree(new)
        raise
    target.rename(old)
    try:
        new.rename(target)
    except OSError as error:
        old.rename(target)
        sys.exit(f"the result could not take the db's place ({error}); the db is as it was, the result is in {new}")
    (work / "removed-signs.txt").write_text("".join(s + "\n" for s in signs), "utf8")
    (work / "import-report.json").write_text(json.dumps(report, indent=1), "utf8")
    for name, r in report.items():
        print(name, json.dumps({k: len(v) if k in ("barriers", "command_blocks") else v for k, v in r.items()}))


# ---- the blocks changed by hand ----

def parse_state(text):
    """(block name, {state without "minecraft:": text})"""
    name, _, rest = text.partition("[")
    return name, dict(p.split("=") for p in rest.rstrip("]").split(",") if p)


def parsed(tag):
    return block_name(tag), {k.removeprefix("minecraft:"): state_of(tag, k) for k in tag["states"][1]}


def read_edits():
    """{world cell: (state before, state after)}, each as from parse_state"""
    out = {}
    for line in EDITS.read_text("utf8").splitlines():
        if line and not line.startswith("#"):
            cell, before, after = line.split("\t")
            at = tuple(map(int, cell.split(",")))
            if at in out:
                sys.exit(f"{EDITS.name}: {at} is listed twice")
            out[at] = parse_state(before), parse_state(after)
    return out


def edit_records(world, edits):
    """The records that change, {key: value, or None to delete it}."""
    subs, samples = {}, {}
    for key, value in world.items():
        if len(key) == 10 and key[8] == SUBCHUNK and any(key[:8] == struct.pack("<ii", x >> 4, z >> 4) for x, _, z in edits):
            subs[key] = read_subchunk(value)
            for _, palette in subs[key]:
                for tag in palette:
                    samples.setdefault(block_name(tag), tag)

    def made(name, states):
        """A palette entry: one of the same block nearby gives the keys, types and version."""
        if name not in samples:
            sys.exit(f"{EDITS.name}: no {name} nearby to take the kinds of its states from")
        tag = samples[name]
        new = {**tag, "states": [10, {k: [kind, states[k.removeprefix("minecraft:")].encode() if kind == 8 else
                                          int(states[k.removeprefix("minecraft:")])]
                                      for k, (kind, _) in tag["states"][1].items()}]}
        if parsed(new) != (name, states):
            sys.exit(f"{EDITS.name}: {name} has other states than {states}")
        return new

    out, emptied, used = {}, set(), set()
    for (x, y, z), (before, after) in edits.items():
        key = chunk_key(x >> 4, z >> 4, SUBCHUNK, bytes([y >> 4 & 255]))
        if key not in subs:
            sys.exit(f"{EDITS.name}: {(x, y, z)} is in an empty part of the world")
        cells, palette = subs[key][0]
        i = (x & 15) << 8 | (z & 15) << 4 | y & 15
        if parsed(palette[cells[i]]) != before:
            sys.exit(f"{EDITS.name}: {(x, y, z)} holds {parsed(palette[cells[i]])}, not {before}")
        entry = made(*after)
        if entry not in palette:
            palette.append(entry)
        cells[i] = palette.index(entry)
        used.add(key)
        if after[0] == "air":
            emptied.add((x, y, z))
    for key in used:
        layer = subs[key][0]
        left = sorted(set(layer[0]))
        layer[0], layer[1] = [left.index(n) for n in layer[0]], [layer[1][n] for n in left]
        out[key] = write_subchunk(key[-1], subs[key])
    for key in {chunk_key(x >> 4, z >> 4, BLOCK_ENTITIES) for x, _, z in emptied} & world.keys():
        found = read_compounds(world[key])
        kept = [t for t in found if (t["x"][1], t["y"][1], t["z"][1]) not in emptied]
        if len(kept) != len(found):
            out[key] = write_compounds(kept) if kept else None
    return out


def cmd_edit(args):
    refuse_server(args.db)
    edits, db = read_edits(), open_db(args.db)
    try:
        changed_records = edit_records({bytes(k): bytes(v) for k, v in db.iterate()}, edits)
        for key, value in changed_records.items():
            if value is None:
                db.delete(key)
        db.putBatch({k: v for k, v in changed_records.items() if v is not None})
    finally:
        db.close()
    print(f"{len(edits)} blocks changed by hand, in {len(changed_records)} records")


def cmd_convert(args):
    work = Path(args.work)
    for name, folder, bare in ((n + "-bare" * b, m[0], b) for n, m in MAPS.items() for b in (False, True)):
        source, out = work / "src" / name, work / "out" / name
        if out.exists() and not args.force:
            print(f"{name}: {out} exists, kept (--force to convert again)")
            continue
        shutil.rmtree(source, ignore_errors=True)
        partial = out.with_name(name + ".tmp")  # renamed only when Chunker succeeds, so a failed run is not reused
        shutil.rmtree(partial, ignore_errors=True)
        shutil.copytree(Path(args.maps) / folder, source)
        if bare:
            shutil.rmtree(source / "entities", ignore_errors=True)
        out.parent.mkdir(parents=True, exist_ok=True)
        log = work / "out" / f"{name}.log"
        with log.open("w") as f:
            subprocess.run([args.java, "-Xmx3g", "-jar", args.chunker, "-i", str(source), "-f", TARGET, "-o", str(partial)],
                           stdout=f, stderr=subprocess.STDOUT, check=True)
        shutil.rmtree(out, ignore_errors=True)
        partial.rename(out)
        print(f"{name}: converted, log {log}")


def cmd_diff(args):
    """Compare two dbs record by record (on copies: opening changes the files)."""
    import tempfile
    with tempfile.TemporaryDirectory() as tmp:
        a, b = (records_of_copy(Path(p), Path(tmp)) for p in (args.a, args.b))
    differ = [k for k in a.keys() | b.keys() if a.get(k) != b.get(k)]
    print(f"records {len(a)} / {len(b)}, different: {len(differ)}", *differ[:10])
    sys.exit(bool(differ))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(required=True)
    p = sub.add_parser("convert")
    for flag in ("--maps", "--work", "--java", "--chunker"):
        p.add_argument(flag, required=True)
    p.add_argument("--force", action="store_true")
    p.set_defaults(run=cmd_convert)
    p = sub.add_parser("import")
    p.add_argument("db")
    for flag in ("--work", "--maps", "--root", "--layout", "--hide-words"):
        p.add_argument(flag, required=True)
    p.set_defaults(run=cmd_import)
    p = sub.add_parser("edit")
    p.add_argument("db")
    p.set_defaults(run=cmd_edit)
    p = sub.add_parser("diff")
    p.add_argument("a")
    p.add_argument("b")
    p.set_defaults(run=cmd_diff)
    args = ap.parse_args()
    args.run(args)


if __name__ == "__main__":
    main()
