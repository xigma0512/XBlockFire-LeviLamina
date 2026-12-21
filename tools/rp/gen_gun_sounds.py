"""Make the fire and reload sounds of the newer guns from recordings: packs/resource_pack/sounds/gun/{fire,reload}/<gun>.ogg

Usage (from the repository root):
    python tools/rp/gen_gun_sounds.py fire <directory with the recordings of the shots>
    python tools/rp/gen_gun_sounds.py reload <directory with the recordings of the mechanisms>
Requires numpy and ffmpeg (libvorbis). The recordings are not in the repository: tools/rp/source/README.md lists where
each <name>.wav comes from and under which licence. The draw sounds are the ones of older guns (sound_definitions.json).
"""
import subprocess
import sys
from pathlib import Path

import numpy as np

KIND, SOURCE = sys.argv[1], Path(sys.argv[2])
OUT = Path("packs/resource_pack/sounds/gun")
RATE = 48000

# A shot is built from two recordings of the same gun (Free Firearm Sound Library, FIREARMS): the muzzle blast next to the
# shooter, and the same gun from some distance for the space around it. Both are compressed, a short low thump is added and
# the balance of the bands is brought to that of the older guns of the pack.
# Bands in Hz and the share of each in dB, as measured on the older guns (ak47/m4a4, glock17, sg200, awp) and adapted.
ECHO = 0.10  # seconds
BANDS = (30, 80, 160, 400, 1000, 2500, 6000, 12000, 20000)
RIFLE = (-10, -8, -6, -6.5, -9, -10, -13, -22)
SMG = (-11, -8, -7, -6.5, -8, -10, -13, -21)
HEAVY = (-8, -6.5, -6, -7, -10, -12, -15, -24)
SHOTGUN = (-7, -6, -6, -8.5, -10, -11, -14, -23)
SNIPER = (-8, -8, -8, -8.5, -9, -9.5, -11, -18)
SILENCED = (-16, -10, -7, -6.5, -7, -9, -14, -26)
# gun: (near recording, its shots in seconds, distant recording, its shot, speed (1.1 = higher and shorter), level of the
#       echoes, thump (Hz, level), seconds until the echoes have fallen by 20 dB, length, bands, loudness in dB)
FIRE = {
    "ump45": ("A_42P", (0.9415, 5.0015), "A_34P", 1.5423, 0.94, 0.55, (75, 0.50), 0.26, 0.50, SMG, -13.5),
    "skorpion": ("X_39P", (6.4444, 10.6603), "X_31P", 1.0853, 1.14, 0.50, (95, 0.40), 0.18, 0.36, SMG, -15),
    "mdr": ("D_32P", (0.7037, 5.6474), "D_24P", 0.5489, 1.04, 0.60, (80, 0.50), 0.30, 0.60, RIFLE, -12.5),
    "m249": ("C_28P", (3.2574, 6.0207), "D_24P", 3.9100, 0.95, 0.60, (62, 0.70), 0.24, 0.55, HEAVY, -12),
    "ssg08": ("W_29P", (0.5774,), "W_24P", 0.7546, 1.05, 0.80, (62, 0.60), 0.90, 1.80, SNIPER, -11.5),
    "sawed_off": ("O_21P", (0.4311,), "O_17P", 0.6939, 0.88, 0.80, (55, 0.90), 0.55, 1.20, SHOTGUN, -11),
    "usp_s": ("R_35P", (0.4814, 4.4821), "X_31P", 5.2425, 0.80, 0.12, (100, 0.25), 0.10, 0.30, SILENCED, -20),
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
        raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", str(SOURCE / f"{name}.wav"), "-ac", "1", "-ar", str(RATE),
                              "-f", "f32le", "-"], capture_output=True, check=True).stdout
        _cache[name] = np.frombuffer(raw, np.float32).astype(float)
    return _cache[name]


def take(name, start, length, speed):
    source = recording(name)
    return np.interp((start - 0.001) * RATE + np.arange(int(length * RATE)) * speed, np.arange(len(source)), source, right=0.0)


def compress(x, ratio, release=0.03):
    """Evens the level out: a gunshot recorded close is a click of a few milliseconds and sounds thin on speakers."""
    level, state, fall = np.abs(x), 0.0, np.exp(-1 / (release * RATE))
    envelope = np.empty(len(x))
    for i, v in enumerate(level):
        state = max(v, state * fall)
        envelope[i] = state
    envelope /= envelope.max()
    return x / np.abs(x).max() * np.maximum(envelope, 10 ** (-50 / 20)) ** (1 / ratio - 1)


def match(x, bands):
    """Brings the share of each band to `bands`, with a smooth curve and by at most 20 dB."""
    n = 2 * len(x)
    f, centres = np.fft.rfftfreq(n, 1 / RATE), np.sqrt(np.multiply(BANDS[:-1], BANDS[1:]))
    gain = np.zeros(len(centres))
    for _ in range(6):  # the bands overlap in the smooth curve
        curve = np.interp(np.log(np.maximum(f, 1)), np.log(centres), gain)
        curve[f < BANDS[0]] = -60
        y = np.fft.irfft(np.fft.rfft(x, n) * 10 ** (curve / 20), n)[:len(x)]
        power = np.abs(np.fft.rfft(y, n)) ** 2
        share = [10 * np.log10(power[(f >= a) & (f < b)].sum() / power.sum()) for a, b in zip(BANDS, BANDS[1:])]
        gain = np.clip(gain + np.subtract(bands, share), -20, 20)
    return y


def loudness(x):
    """Loudest 50 ms in dB, without the lowest octaves, which small speakers do not play."""
    spectrum = np.fft.rfft(x)
    spectrum *= 1 / (1 + (150 / np.maximum(np.fft.rfftfreq(len(x), 1 / RATE), 1)) ** 2)
    power = np.convolve(np.fft.irfft(spectrum, len(x)) ** 2, np.ones(int(0.05 * RATE)) / (0.05 * RATE), "valid")
    return 10 * np.log10(power.max())


def shot(near, start, far, far_start, speed, far_level, thump, fall, length, bands, loud):
    n, t = int(length * RATE), np.arange(int(length * RATE)) / RATE
    x = compress(take(near, start, length, speed), 2.6) * 10 ** (-t / 0.08)
    x /= np.abs(x).max()
    if far:
        # Only the echoes, which start 60 to 100 ms after the shot: moved right behind the blast they fill the gap that
        # would otherwise be heard as a second shot.
        space = compress(take(far, far_start + ECHO, length, speed), 4, 0.08) * 10 ** (-t / fall)
        x += far_level * space / np.abs(space).max() * np.minimum(t / 0.006, 1)
    pitch = thump[0] * (0.6 + 1.2 * np.exp(-t / 0.015))
    x += thump[1] * np.sin(2 * np.pi * np.cumsum(pitch) / RATE) * np.minimum(t / 0.002, 1) * np.exp(-t / 0.035)
    x = match(x, bands)
    half = n // 2
    x[half:] *= np.cos(np.linspace(0, np.pi / 2, n - half)) ** 2
    x[:24] *= np.linspace(0, 1, 24)
    drive = 1.0
    for _ in range(40):  # loudness by soft clipping, so that the peak stays below full scale
        y = 0.8 * np.tanh(x / np.abs(x).max() * drive)
        if loudness(y) >= loud:
            break
        drive *= 1.08
    return y * min(1, 10 ** ((loud - loudness(y)) / 20))


def cut(name, start, length, speed, peak):
    """`length` seconds of the result; faded out over its second half so that nothing is cut off."""
    n = int(length * RATE)
    first = int(max(0, start - 0.002) * RATE)
    source = recording(name)
    at = first + np.arange(n) * speed
    x = np.interp(at, np.arange(len(source)), source, right=0.0)
    x = np.tanh(x / np.abs(x).max() * 3)  # the recordings are peaky and quiet next to the sounds of the older guns
    fade = np.ones(n)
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


def fire():
    for gun, (near, starts, *rest) in FIRE.items():
        for i, start in enumerate(starts):  # one file per recorded shot; the client picks one at random
            save("fire", gun + (f"_{i + 1}" if i else ""), shot(near, start, *rest))


def reload():
    for gun, (ticks, parts) in RELOAD.items():
        x = np.zeros(int((ticks / 20 + 0.1) * RATE))
        for part, name, start, length, speed, peak in parts:
            at, piece = int(part * ticks / 20 * RATE), cut(name, start, length, speed, peak)
            piece = piece[:len(x) - at]
            x[at:at + len(piece)] += piece
        save("reload", gun, x)


{"fire": fire, "reload": reload}[KIND]()
