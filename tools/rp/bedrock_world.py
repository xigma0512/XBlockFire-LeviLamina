"""Read the block names of a Bedrock world (LevelDB) without the game. Needs `pip install amulet-leveldb numpy`.

Opening the database changes its log files: always work on a copy of worlds/<name>/db, with the server stopped.
"""
import struct

import numpy as np
from leveldb import LevelDB

SUBCHUNK = 0x2F
AIR = "minecraft:air"


def _nbt_name(data, pos):
    """Parse one little-endian NBT compound at `pos`; return (its "name" string, end position)."""
    found = {}

    def text(p):
        n = struct.unpack_from("<H", data, p)[0]
        return data[p + 2:p + 2 + n].decode("utf-8", "replace"), p + 2 + n

    def skip(tag, p, key=None):
        if tag in (1, 2, 3, 4, 5, 6):
            return p + {1: 1, 2: 2, 3: 4, 4: 8, 5: 4, 6: 8}[tag]
        if tag == 8:
            value, p = text(p)
            if key:
                found.setdefault(key, value)
            return p
        if tag in (7, 11, 12):
            n = struct.unpack_from("<i", data, p)[0]
            return p + 4 + n * {7: 1, 11: 4, 12: 8}[tag]
        if tag == 9:
            inner, n = data[p], struct.unpack_from("<i", data, p + 1)[0]
            p += 5
            for _ in range(n):
                p = skip(inner, p)
            return p
        if tag == 10:
            while data[p] != 0:
                child, p = data[p], p + 1
                name, p = text(p)
                p = skip(child, p, name if key == "" else None)
            return p + 1
        raise ValueError(f"NBT tag {tag}")

    assert data[pos] == 10
    _, p = text(pos + 1)
    end = skip(10, p, "")
    return found.get("name", AIR), end


def _subchunk(data):
    """(y index or None, uint16 array [x][z][y], palette names) of the first block layer."""
    version = data[0]
    if version not in (1, 8, 9):
        return None
    pos, y = (1, None) if version == 1 else (2, None)
    if version == 9:
        y, pos = struct.unpack_from("<b", data, 2)[0], 3
    if version != 1 and data[1] == 0:
        return None
    bits = data[pos] >> 1
    pos += 1
    if bits:
        per_word = 32 // bits
        words = -(-4096 // per_word)
        raw = np.frombuffer(data, "<u4", words, pos)
        pos += words * 4
        shifts = np.arange(per_word, dtype=np.uint32) * bits
        values = ((raw[:, None] >> shifts) & ((1 << bits) - 1)).reshape(-1)[:4096]
        count = struct.unpack_from("<i", data, pos)[0]
        pos += 4
    else:
        values, count = np.zeros(4096, np.uint32), 1
    names = []
    for _ in range(count):
        name, pos = _nbt_name(data, pos)
        names.append(name)
    return y, values.reshape(16, 16, 16), names


def load(db_path, x0, z0, x1, z1, y0=0, y1=160):
    """Blocks of the overworld box [x0,x1) x [y0,y1) x [z0,z1): (uint16 array [x][z][y], list of names)."""
    names, index = [AIR], {AIR: 0}
    out = np.zeros((x1 - x0, z1 - z0, y1 - y0), np.uint16)
    db = LevelDB(str(db_path))
    try:
        for cx in range(x0 >> 4, ((x1 - 1) >> 4) + 1):
            for cz in range(z0 >> 4, ((z1 - 1) >> 4) + 1):
                for sy in range(y0 >> 4, ((y1 - 1) >> 4) + 1):
                    try:
                        data = db.get(struct.pack("<iiBb", cx, cz, SUBCHUNK, sy))
                    except KeyError:
                        continue
                    sub = _subchunk(data)
                    if sub is None:
                        continue
                    _, values, palette = sub
                    table = np.array([index.setdefault(n, len(index)) for n in palette], np.uint16)
                    blocks = table[values]
                    ox, oz, oy = cx * 16 - x0, cz * 16 - z0, sy * 16 - y0
                    ax, az, ay = max(ox, 0), max(oz, 0), max(oy, 0)
                    bx, bz, by = (min(o + 16, n) for o, n in zip((ox, oz, oy), out.shape))
                    out[ax:bx, az:bz, ay:by] = blocks[ax - ox:bx - ox, az - oz:bz - oz, ay - oy:by - oy]
    finally:
        db.close()
    return out, sorted(index, key=index.get)
