"""Draws the puffs of the smoke grenade (textures/particles/xbf_smoke.png): four of 16x16 in a row, opaque with hard edges,
so that nobody sees through them. The particle is particles/smoke_cloud.json. Needs numpy and Pillow."""
from pathlib import Path

import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parents[2] / "packs/resource_pack/textures/particles/xbf_smoke.png"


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


Image.fromarray(np.hstack([puff(seed) for seed in range(4)])).save(OUT)
