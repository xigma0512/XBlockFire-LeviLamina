"""Cut the fire and reload sounds of the newer guns from recordings: packs/resource_pack/sounds/gun/{fire,reload}/<gun>.ogg

Usage (from the repository root): python tools/rp/gen_gun_sounds.py <directory with the recordings>
Requires numpy and ffmpeg (libvorbis). The recordings are not in the repository: tools/rp/source/README.md lists where
each <name>.wav comes from and under which licence. The draw sounds are the ones of older guns (sound_definitions.json).
"""
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np

SOURCE = Path(sys.argv[1])
OUT = Path("packs/resource_pack/sounds/gun")
RATE = 48000

# gun: (recording, start of the shot in seconds, length, speed (1.1 = higher and shorter), drive, peak)
FIRE = {
    "ump45": ("pistol-ext", 0.010, 0.55, 0.82, 1.6, 0.75),
    "skorpion": ("pistol-nor", 0.025, 0.34, 1.22, 1.5, 0.6),
    "mdr": ("rifle-3030", 0.110, 0.60, 1.12, 1.7, 0.8),
    "m249": ("rifle-shots", 0.035, 0.42, 0.88, 1.8, 0.8),
    "ssg08": ("rifle-sharp", 0.018, 1.60, 1.0, 1.7, 0.85),
    "sawed_off": ("shotg2", 0.008, 1.30, 0.92, 1.5, 0.95),
    "usp_s": ("supp1", 0.028, 0.35, 1.0, 1.4, 0.45),
}
# gun: (reload ticks as in GunConfigs.cpp, [(part of the reload 0..1, recording, start, length, speed, peak)])
# The parts are where the animation has them (gen_gun_anim.py magazine_reload / break_reload).
OUT_, IN_, BOLT_BACK, BOLT_HOME = 0.24, 0.59, 0.78, 0.86
RELOAD = {
    "ump45": (45, [(OUT_, "reload-clip", 1.375, 0.30, 1.0, 0.5), (IN_, "reload-clip", 4.575, 0.45, 1.0, 0.8),
                   (BOLT_BACK, "reload-bolt", 0.600, 0.30, 1.0, 0.7)]),
    "mdr": (45, [(OUT_, "reload-clip", 1.375, 0.30, 0.9, 0.5), (IN_, "reload-clip", 4.840, 0.30, 0.9, 0.8),
                 (BOLT_BACK, "reload-clip", 5.660, 0.40, 1.0, 0.8)]),
    "m249": (90, [(0.10, "reload-shotg", 1.950, 0.30, 0.9, 0.6), (OUT_, "reload-clip", 1.375, 0.40, 0.75, 0.7),
                  (0.42, "reload-shotg", 4.635, 0.40, 0.8, 0.6), (IN_, "reload-shotg", 6.085, 0.45, 0.8, 0.9),
                  (BOLT_BACK, "reload-bolt", 2.420, 0.50, 0.8, 0.8)]),
    "ssg08": (50, [(OUT_, "reload-clip", 1.375, 0.30, 1.05, 0.5), (IN_, "reload-clip", 4.840, 0.30, 1.05, 0.7),
                   (BOLT_BACK - 0.04, "reload-bolt", 0.185, 0.28, 1.0, 0.7), (BOLT_HOME, "reload-bolt", 0.670, 0.35, 1.0, 0.8)]),
    "sawed_off": (40, [(0.17, "reload-shotg", 1.950, 0.30, 1.0, 0.8), (0.32, "reload-shotg", 3.340, 0.25, 1.0, 0.4),
                       (0.48, "reload-shotg", 9.570, 0.25, 1.0, 0.5), (0.64, "reload-shotg", 12.255, 0.25, 1.0, 0.5),
                       (0.82, "reload-shotg", 6.150, 0.40, 1.0, 0.9)]),
    "skorpion": (32, [(OUT_, "reload-pistol", 1.940, 0.20, 1.0, 0.5), (IN_, "reload-pistol", 5.540, 0.25, 1.0, 0.7),
                      (BOLT_BACK, "reload-pistol", 7.155, 0.45, 1.3, 0.8)]),
    "usp_s": (28, [(OUT_, "reload-pistol", 1.940, 0.20, 1.1, 0.5), (IN_, "reload-pistol", 5.540, 0.25, 1.1, 0.7),
                   (BOLT_BACK, "reload-pistol", 7.430, 0.25, 1.1, 0.8)]),
}
_cache = {}


def recording(name):
    if name not in _cache:
        with wave.open(str(SOURCE / f"{name}.wav")) as f:
            assert (f.getframerate(), f.getsampwidth(), f.getnchannels()) == (RATE, 3, 1), name
            raw = np.frombuffer(f.readframes(f.getnframes()), np.uint8).reshape(-1, 3).astype(np.int32)
        value = raw[:, 0] | raw[:, 1] << 8 | raw[:, 2] << 16
        _cache[name] = np.where(value & 0x800000, value - (1 << 24), value) / float(1 << 23)
    return _cache[name]


def cut(name, start, length, speed, peak, drive, shot):
    """`length` seconds of the result; faded out over its second half so that nothing is cut off."""
    n = int(length * RATE)
    first = int(max(0, start - 0.002) * RATE)
    source = recording(name)
    at = first + np.arange(n) * speed
    x = np.interp(at, np.arange(len(source)), source, right=0.0)
    x = np.tanh(x / np.abs(x).max() * drive)  # the recordings are peaky and quiet next to the sounds of the older guns
    fade = np.exp(-2.5 * np.arange(n) / n) if shot else np.ones(n)
    half = n // 2
    fade[half:] *= np.cos(np.linspace(0, np.pi / 2, n - half)) ** 2
    ramp = int(0.001 * RATE)
    fade[:ramp] *= np.linspace(0, 1, ramp)
    x = x * fade
    return x / np.abs(x).max() * peak


def save(kind, gun, x):
    path = OUT / kind / f"{gun}.ogg"
    pcm = (np.clip(x, -1, 1) * 32767).astype("<i2").tobytes()
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "s16le", "-ar", str(RATE), "-ac", "1", "-i", "-", "-ar", "44100",
                    "-map_metadata", "-1", "-fflags", "+bitexact", "-flags:a", "+bitexact", "-c:a", "libvorbis", "-q:a", "4", str(path)], input=pcm, check=True)
    print(f"{kind}/{gun}: {len(x) / RATE:.2f} s, {path.stat().st_size} bytes")


for gun, (name, start, length, speed, drive, peak) in FIRE.items():
    save("fire", gun, cut(name, start, length, speed, peak, drive, True))
for gun, (ticks, parts) in RELOAD.items():
    x = np.zeros(int((ticks / 20 + 0.1) * RATE))
    for part, name, start, length, speed, peak in parts:
        at, piece = int(part * ticks / 20 * RATE), cut(name, start, length, speed, peak, 3.0, False)
        piece = piece[:len(x) - at]
        x[at:at + len(piece)] += piece
    save("reload", gun, x)
