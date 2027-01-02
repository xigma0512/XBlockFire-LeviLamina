"""Gives every room its own copy of the maps: copies the world of slot 0 to the slots of the other rooms.

  python tools/world/copy_rooms.py <db copy>

The copy of slot n lies n * 2048 blocks further along z (MapRegister::kRoomSpacing). Slot 0 is what was built: the chunks
from z -1024 to 1023. Everything in it is copied, with its block entities, ticks, paintings and other entities (not
dropped items), so a map edited there reaches the other rooms by running this again.

Only on a copy of the db, with the server stopped. The db as it was stays beside the result as <db>.old. A chunk of a copy
that holds blocks other than those of slot 0 is never overwritten without --replace: it may have been edited there.
"""
import argparse
import shutil
import struct
import sys
from collections import Counter
from pathlib import Path

from import_java_maps import open_db, read_compounds, refuse_server, used_layers, write_compounds

SLOTS = 5          # kMaxRooms
SPACING = 2048     # MapRegister::kRoomSpacing
STEP = SPACING // 16
HALF = STEP // 2   # slot 0: the chunks -HALF <= cz < HALF
ACTOR_WORLD = 0x7F000010  # high half of the actor keys written here, plus the slot

SUBCHUNK, BLOCK_ENTITIES, PENDING_TICKS, RANDOM_TICKS = 0x2F, 0x31, 0x33, 0x3A
# Records of a chunk without a place of their own: heights and biomes, version, states, checksums.
PLACELESS = {0x2B, 0x2C, 0x2D, SUBCHUNK, 0x36, 0x3D, 0x3F, 0x40, 0x41, 0x76}
KNOWN = PLACELESS | {BLOCK_ENTITIES, PENDING_TICKS, RANDOM_TICKS}
LEFT_OUT = {"minecraft:item", "minecraft:xp_orb", "minecraft:arrow"}  # what lies around after playing
FAR = 100_000  # a key with a chunk position beyond this is a name, e.g. "scoreboard"


def chunk_records(world):
    """{(cx, cz): {key without the position: value}} of the overworld."""
    out = {}
    for key, value in world.items():
        if len(key) not in (9, 10) or key.startswith((b"digp", b"actorprefix")):
            continue
        cx, cz = struct.unpack_from("<ii", key)
        if abs(cx) < FAR and abs(cz) < FAR and (len(key) == 10) == (key[8] == SUBCHUNK):
            out.setdefault((cx, cz), {})[key[8:]] = value
    return out


def shift_places(tag, data, dz):
    """A record with the places in it moved by dz blocks along z."""
    if tag in PLACELESS:
        return data
    compounds = read_compounds(data)
    for compound in compounds:
        entries = [compound] if tag == BLOCK_ENTITIES else compound["tickList"][1][1]
        for entry in entries:
            for key in ("z", "pairz"):
                if key in entry:
                    entry[key][1] += dz
    return write_compounds(compounds)


def shifted(chunk, dz):
    unknown = {key[0] for key in chunk} - KNOWN
    if unknown:
        sys.exit(f"chunk records this script does not know: {sorted(map(hex, unknown))}")
    return {key: shift_places(key[0], value, dz) for key, value in chunk.items()}


def is_used(data):
    """Whether a sub-chunk holds anything but air. Version 9 has the height after the number of layers, 8 does not."""
    if data[0] not in (8, 9):
        sys.exit(f"sub-chunk version {data[0]} is not known to this script")
    return used_layers(data[1:2] + data[3 if data[0] == 9 else 2:])


def blocks_of(chunk):
    return {key: value for key, value in chunk.items() if key[0] == SUBCHUNK and is_used(value)}


def actor_ids(world, cx, cz):
    ids = world.get(b"digp" + struct.pack("<ii", cx, cz), b"")
    return [ids[i:i + 8] for i in range(0, len(ids), 8)]


def plan(world, replace):
    """(keys to delete, records to put, counts)"""
    chunks, stats = chunk_records(world), Counter()
    source = {at: c for at, c in chunks.items() if -HALF <= at[1] < HALF}
    outside = [at for at in chunks if not -HALF <= at[1] < STEP * SLOTS - HALF]
    if outside:
        sys.exit(f"{len(outside)} chunks lie outside all slots, e.g. {outside[0]}: they would be lost in no copy")

    delete, put = set(), {}
    number = [0] * SLOTS
    for (cx, cz), chunk in chunks.items():
        if (cx, cz) in source:
            continue
        origin = source.get((cx, (cz + HALF) % STEP - HALF))
        if not replace and blocks_of(chunk) and blocks_of(chunk) != blocks_of(origin or {}):
            sys.exit(f"chunk {cx} {cz} holds blocks that slot 0 does not: edited in a copy? --replace overwrites it")
        delete |= {struct.pack("<ii", cx, cz) + key for key in chunk}
    # every actor of the copies, also of a chunk that has no records of its own
    for key in list(world):
        if key.startswith(b"digp") and len(key) == 12:
            cx, cz = struct.unpack_from("<ii", key, 4)
            if not -HALF <= cz < HALF:
                delete.add(key)
                delete |= {b"actorprefix" + i for i in actor_ids(world, cx, cz)}

    actors = []  # (cx, cz, tag) of slot 0, in a fixed order
    for cx, cz in sorted({(cx, cz) for cx, cz in source}):
        for ident in actor_ids(world, cx, cz):
            data = world.get(b"actorprefix" + ident)
            if data is None:
                continue
            (tag,) = read_compounds(data)
            if tag["identifier"][1].decode() in LEFT_OUT:
                stats["dropped things left out"] += 1
                continue
            actors.append((cx, cz, data))

    for slot in range(1, SLOTS):
        dz = slot * SPACING
        for (cx, cz), chunk in source.items():
            for key, value in shifted(chunk, dz).items():
                put[struct.pack("<ii", cx, cz + slot * STEP) + key] = value
        digests = {}
        for cx, cz, data in actors:
            (tag,) = read_compounds(data)
            tag["Pos"][1][1][2] += dz
            high, n = ACTOR_WORLD + slot, number[slot]
            number[slot] += 1
            tag["UniqueID"][1] = ((0x100000000 - high) << 32 | n) - (1 << 64)
            ident = struct.pack(">II", high, n)
            put[b"actorprefix" + ident] = write_compounds([tag])
            digests.setdefault((cx, cz + slot * STEP), []).append(ident)
        for (cx, cz), idents in digests.items():
            put[b"digp" + struct.pack("<ii", cx, cz)] = b"".join(idents)

    stats.update({"chunks of slot 0": len(source), "chunks written": len(source) * (SLOTS - 1),
                  "entities per copy": len(actors)})
    return delete - set(put), put, stats


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("db", help="the db folder of a copy of the world")
    parser.add_argument("--replace", action="store_true", help="overwrite copies that differ from slot 0")
    args = parser.parse_args()
    refuse_server(args.db)
    target = Path(args.db).resolve()
    new, old = target.with_name(target.name + ".new"), target.with_name(target.name + ".old")
    if old.exists():
        sys.exit(f"{old} exists: an earlier run left the db as it was before there. Move it away first")
    shutil.rmtree(new, ignore_errors=True)
    shutil.copytree(target, new)
    db = open_db(new)
    try:
        world = {bytes(k): bytes(v) for k, v in db.iterate()}
        delete, put, stats = plan(world, args.replace)
        for key in delete:
            db.delete(key)
        db.putBatch(put)
        db.compact() # or the records stay uncompressed in the log until the server has read them
        db.close()
    except BaseException:
        db.close()
        shutil.rmtree(new)
        raise
    target.rename(old)
    new.rename(target)
    for name, count in stats.items():
        print(f"{name}: {count}")


if __name__ == "__main__":
    main()
