"""Draws the particles of the grenades. Needs numpy and Pillow.

Usage (from the repository root): python tools/rp/gen_grenade_particles.py [resource_pack_dir]   (default: packs/resource_pack)

xbf_smoke.png: the puffs of the smoke (particles/smoke_cloud.json, smoke_fade.json), four of 16x16 in a row, opaque with hard
edges, so that nobody sees through them. xbf_flash_burst.png: the light of an exploding flashbang (particles/flash_burst.json)."""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

RP = Path(sys.argv[1] if len(sys.argv) > 1 else "packs/resource_pack")
OUT = RP / "textures" / "particles"


def puff(seed):
    rng = np.random.default_rng(seed)
    y, x = np.mgrid[0:16, 0:16] + 0.5
    shape = np.zeros((16, 16), bool)
    for _ in range(9):  # overlapping discs
        turn, off, radius = rng.uniform(0, 2 * np.pi), rng.uniform(0, 3.6), rng.uniform(3.2, 4.6)
        shape |= (x - 8 - off * np.cos(turn)) ** 2 + (y - 8 - off * np.sin(turn)) ** 2 < radius ** 2
    shape &= (x - 8) ** 2 + (y - 8) ** 2 < 7.6 ** 2
    shade = 1 - 0.018 * (y - 3) + 0.05 * rng.standard_normal((16, 16))  # lit from above, in a few steps
    shade = np.clip(np.round(shade * 14) / 14, 0.68, 1)
    return np.dstack([shade * 250, shade * 250, shade * 255, shape * 255]).astype(np.uint8)


def burst(size=64):
    """A white core with a soft glow and eight rays."""
    y, x = (np.mgrid[0:size, 0:size] + 0.5) / size * 2 - 1
    r, turn = np.hypot(x, y), np.arctan2(y, x)
    rays = np.abs(np.cos(2 * turn)) ** 24 * np.clip(1 - r, 0, 1) ** 1.2 + 0.5 * np.abs(np.sin(2 * turn)) ** 24 * np.clip(1 - 1.5 * r, 0, 1)
    light = np.clip(1.6 * np.exp(-(r / 0.22) ** 2) + 0.55 * np.clip(1 - r, 0, 1) ** 2 + 0.8 * rays, 0, 1) * (r < 1)
    return np.dstack([np.full((size, size, 3), 255.0), light * 255]).astype(np.uint8)


Image.fromarray(np.hstack([puff(seed) for seed in range(4)])).save(OUT / "xbf_smoke.png")
Image.fromarray(burst()).save(OUT / "xbf_flash_burst.png")
