"""Make every sound of the resource pack from free recordings: packs/resource_pack/sounds/{gun,grenade,impact,c4,game}/*.ogg

Usage (from the repository root): python tools/rp/gen_sounds.py <source directory> [name filter, e.g. gun/fire]
Requires numpy and ffmpeg (libvorbis). The recordings are not in the repository: tools/rp/source/README.md lists where each
one comes from, under which licence, and the file name it must have here:
    snake/<name>.wav      gunshots and reloading     firearms/<name>.wav  blasts for the explosions
    sse/<name>.wav        mechanisms, explosions, gas
    kenney/<name>.*       clean metal and clicks    voice/<name>.wav  announcements made with Piper
"""
import subprocess
import sys
from pathlib import Path

import numpy as np

SOURCE, ONLY = Path(sys.argv[1]), sys.argv[2] if len(sys.argv) > 2 else ""
OUT = Path("packs/resource_pack/sounds")
RATE = 48000
NOISE = np.random.default_rng(1)

# ---- guns -----------------------------------------------------------------------------------------------------------
# The gun recordings are finished sounds: they are only cut, sped up or slowed down, layered,
# slightly equalized (tone_shape) and set to a loudness.
N = "snake/"
DEEP = 0.88  # speed of the other sounds compared with its recording: about two semitones lower
GUN_DEEP = 0.78  # the guns: about four semitones
C4_DEEP = {"c4/c4_planted": 0.82, "c4/c4_defused": 0.82, "c4/defusing": 0.74, "c4/c4_explosion": 0.78}  # voices stay clear
TONE_DEEP = 0.66  # the beeps of the C4
VARIANTS = (1.0, 1.025)  # speed of each file of a gun; the client picks one at random, so automatic fire is less uniform
# gun: ([(recording, speed (1.1 = higher and shorter), level)], length, loudness in dB, (Hz, level) of a low thump, which
#       the recordings hardly have)
FIRE = {
    "glock17": ([("9mm Single", 1.0, 1)], 0.55, -14, (80, 0.23)),
    "skorpion": ([("9mm Single", 1.18, 1), ("22LR Single WAV", 1.0, 0.4)], 0.42, -14.5, (85, 0.18)),
    "deagle": ([("308 Single", 1.15, 1), ("9mm Single", 0.75, 0.6)], 0.95, -12, (58, 0.3)),
    "ak47": ([("762x39 Single WAV", 1.0, 1)], 0.75, -12.5, (64, 0.26)),
    "m4a4": ([("556 Single WAV", 1.0, 1)], 0.70, -13, (70, 0.29)),
    "mdr": ([("308 Single", 1.2, 1), ("556 Single WAV", 1.0, 0.6)], 0.65, -13, (68, 0.29)),
    "m249": ([("556 Single WAV", 0.88, 1)], 0.65, -12.5, (62, 0.34)),
    "ump45": ([("9mm Single", 0.84, 1)], 0.50, -13.5, (72, 0.27)),
    "p90": ([("22LR Single WAV", 0.9, 1), ("9mm Single", 1.08, 0.7)], 0.42, -14, (82, 0.18)),
    "sg200": ([("20 Gauge Single", 0.95, 1)], 1.20, -12.5, (54, 0.31)),
    "sawed_off": ([("20 Gauge Single", 0.82, 1)], 1.40, -12, (50, 0.33)),
    "ssg08": ([("308 Single", 1.0, 1)], 1.80, -12, (55, 0.28)),
    "awp": ([("762x54r Single WAV", 0.92, 1), ("308 Single", 0.85, 0.4)], 2.00, -11.5, (46, 0.33)),
}

# A piece is (recording, the moment in it that belongs to the time of the part, start, end, speed, level).
PARTS = {
    "pistol_out": [("9mm Pistol Reload 1", 0.01, 0, 0.38, 1, 0.6)],
    "pistol_in": [("9mm Pistol Reload 2", 0.30, 0.05, 0.56, 1, 0.8)],
    "slide_rack": [("9mm Pistol Rack Full", 0.225, 0, 0.60, 1, 1)],
    "slide_release": [("9mm Pistol Slide Release", 0.02, 0, 0.31, 1, 1)],
    "ar_out": [("AR Reload Part 1 WAV", 0.215, 0.02, 0.56, 1, 0.8)],
    "ar_in": [("AR Reload Part 2 WAV", 0.37, 0, 0.90, 1, 0.9)],
    "ar_charge": [("AR Charging Handle WAV", 0.31, 0, 0.95, 1, 1)],
    "ar_bolt": [("AR Bolt Release WAV", 0.03, 0, 0.50, 1, 1)],
    "ak_out": [("AK Reload Part 1 WAV", 0.02, 0, 0.60, 1, 0.9)],
    "ak_in": [("AK Reload Part 2 WAV", 0.255, 0, 0.75, 1, 0.9)],
    "ak_rack": [("AK Rack WAV", 0.395, 0, 1.00, 1, 1)],
    "semi_out": [("Semi 22LR Reload Part 1 WAV", 0.15, 0, 0.70, 1, 0.8)],
    "semi_rack": [("Semi 22LR Rack WAV", 0.38, 0, 0.75, 1, 1)],
    "poly_out": [("AR PolyMag Unpack", 0.20, 0, 0.44, 1, 0.8)],
    "poly_in": [("AR PolyMag Pack", 0.265, 0, 0.52, 1, 0.9)],
    "bolt_mag_out": [("308 Magazine Part 1 WAV", 0.305, 0.10, 0.56, 1, 0.8)],
    "bolt_mag_in": [("308 Magazine Part 2 WAV", 0.545, 0.15, 0.81, 1, 0.9)],
    # the four sounds of a bolt (open, back, home, close), each on its own to follow the animation after a shot
    "bolt_open": [("308 Bolt Cycle WAV", 0.17, 0.13, 0.20, 1, 0.8)],
    "bolt_back": [("308 Bolt Cycle WAV", 0.245, 0.215, 0.35, 1, 1)],
    "bolt_home": [("308 Bolt Cycle WAV", 0.525, 0.49, 0.58, 1, 1)],
    "bolt_close": [("308 Bolt Cycle WAV", 0.68, 0.665, 0.77, 1, 0.8)],
    "awp_open": [("Mosin Bolt Cycle WAV", 0.13, 0.11, 0.21, 1, 0.8)],
    "awp_back": [("Mosin Bolt Cycle WAV", 0.33, 0.31, 0.45, 1, 1)],
    "awp_home": [("Mosin Bolt Cycle WAV", 0.63, 0.59, 0.70, 1, 1)],
    "awp_close": [("Mosin Bolt Cycle WAV", 0.80, 0.78, 0.90, 1, 0.8)],
    "bolt_cycle": [("308 Bolt Cycle WAV", 0.685, 0, 0.96, 1, 1)],
    "awp_mag_out": [("Angel Mag Reload Part 1 WAV", 0.27, 0.05, 0.75, 1, 0.8)],
    "awp_mag_in": [("Angel Mag Reload Part 2 WAV", 0.70, 0.40, 1.10, 1, 0.9)],
    "awp_cycle": [("Mosin Bolt Cycle WAV", 0.805, 0.05, 1.20, 1, 1)],
    "cylinder_open": [("44 Magnum Open Cylinder", 0.245, 0.05, 0.55, 1, 0.8)],
    "eject": [("44 Magnum Eject Empty Full", 0.145, 0, 0.42, 1, 0.7)],
    "cartridge": [("44 Magnum Single Load", 0.205, 0.05, 0.38, 1, 0.7)],
    "cylinder_shut": [("44 Magnum Close Cylinder", 0.12, 0, 0.34, 1, 1)],
    "hammer": [("44 Magnum Cock Hammer", 0.115, 0, 0.30, 1, 1)],
    "shell": [("Pump Shell Load WAV", 0.225, 0.05, 0.42, 1, 0.7)],
    "pump_back": [("Pump Reload Full Fast WAV", 0.035, 0.01, 0.21, 1, 1)],
    "pump_home": [("Pump Reload Full Fast WAV", 0.26, 0.21, 0.42, 1, 1)],
    "pump": [("Pump Reload Full Fast WAV", 0.03, 0, 0.80, 1, 1)],
    "break_open": [("Single Shot Reload Part 1 WAV", 0.265, 0.03, 0.56, 1, 0.9)],
    "break_shell": [("Single Shotgun Load", 0.17, 0, 0.45, 1, 0.7)],
    "break_shut": [("Single Shot Reload Part 2 WAV", 0.245, 0.03, 0.70, 1, 1)],
    "cover_open": [("Single Shot Reload Part 1 WAV", 0.265, 0.03, 0.56, 0.9, 0.8)],
    "belt": [("Mosin Top Load", 0.41, 0.20, 0.95, 1, 0.5)],
    "cover_shut": [("Bipod Impact One Leg", 0.01, 0, 0.50, 1, 1)],
    "cloth": [("noise/cloth", 0, 0, 0.22, 1, 0.22)],
}
OUT_, IN_, HOME = 0.24, 0.59, 0.86  # moments of the reload animation (gen_gun_anim.py magazine_reload)
RELOAD = {  # gun: (reload time in ms as in GunConfigs.cpp, [(moment 0..1, part)], pitch)
    "glock17": (1250, [(OUT_, "pistol_out"), (IN_, "pistol_in"), (HOME, "slide_release")], 1.0),
    "usp_s": (1400, [(OUT_, "pistol_out"), (IN_, "pistol_in"), (HOME, "slide_rack")], 0.94),
    "skorpion": (1600, [(OUT_, "semi_out"), (IN_, "pistol_in"), (HOME, "semi_rack")], 1.06),
    "deagle": (2000, [(0.14, "cylinder_open"), (0.28, "eject"), (0.44, "cartridge"), (0.54, "cartridge"), (0.64, "cartridge"),
                      (HOME, "cylinder_shut")], 0.95),
    "ak47": (2250, [(OUT_, "ak_out"), (IN_, "ak_in"), (HOME, "ak_rack")], 1.0),
    "m4a4": (2000, [(OUT_, "ar_out"), (IN_, "ar_in"), (HOME, "ar_bolt")], 1.0),
    "mdr": (2250, [(OUT_, "poly_out"), (IN_, "ar_in"), (HOME, "ar_charge")], 0.95),
    "m249": (4500, [(0.10, "cover_open"), (OUT_, "bolt_mag_out"), (0.42, "belt"), (IN_, "cover_shut"), (HOME, "ar_charge")], 0.85),
    "ump45": (2250, [(OUT_, "semi_out"), (IN_, "poly_in"), (HOME, "semi_rack")], 0.92),
    "p90": (2500, [(OUT_, "poly_out"), (IN_, "poly_in"), (HOME, "ar_charge")], 1.1),
    "sg200": (2000, [*[(0.14 + (i + 0.55) * 0.62 / 6, "shell") for i in range(6)], (0.80, "pump")], 1.0),
    "sawed_off": (2000, [(0.17, "break_open"), (0.48, "break_shell"), (0.64, "break_shell"), (0.82, "break_shut")], 0.95),
    "ssg08": (2500, [(OUT_, "bolt_mag_out"), (IN_ - 0.05, "bolt_mag_in"), (HOME, "bolt_cycle")], 1.0),
    "awp": (3000, [(OUT_, "awp_mag_out"), (IN_ - 0.05, "awp_mag_in"), (HOME, "awp_cycle")], 0.97),
}
# After a shot (GunAnimations.cpp plays it BOLT_DELAY_MS = 400 later): (seconds after the shot, part), as in gen_gun_anim.py
BOLT = {
    "ssg08": ([(0.43, "bolt_open"), (0.495, "bolt_back"), (0.585, "bolt_home"), (0.64, "bolt_close")], 1.15),
    "awp": ([(0.43, "awp_open"), (0.495, "awp_back"), (0.585, "awp_home"), (0.64, "awp_close")], 1.1),
    "sg200": ([(0.465, "pump_back"), (0.60, "pump_home")], 1.15),
}
RAISE = {  # shared by guns of a kind (sound_definitions.json): ([(seconds, part)], pitch, length)
    "glock17": ([(0, "cloth"), (0.14, "slide_release")], 1.0, 0.45),
    "deagle": ([(0, "cloth"), (0.20, "hammer")], 0.95, 0.45),
    "p90": ([(0, "cloth"), (0.24, "poly_out")], 1.05, 0.55),
    "m4a4": ([(0, "cloth"), (0.22, "ar_bolt")], 1.0, 0.75),
    "ak47": ([(0, "cloth"), (0.44, "ak_rack")], 1.05, 0.95),
    "sg200": ([(0, "cloth"), (0.18, "pump")], 1.0, 0.95),
    "awp": ([(0, "cloth"), (0.74, "bolt_cycle")], 1.0, 1.05),
}

# ---- everything else ------------------------------------------------------------------------------------------------
# Bands in Hz and the share of each in dB, for explosions:
BANDS = (30, 80, 160, 400, 1000, 2500, 6000, 12000, 20000)
SHARP = (-9.5, -7.5, -9, -9.5, -8, -7, -8, -14)
BLAST = (-7, -5.5, -7, -9, -9, -9, -11.5, -19)
BIG_BLAST = (-5, -4.5, -7, -10, -11, -12, -15, -23)
# Handling a grenade: spread like the sounds of CS:GO, with a little less above 2.5 kHz.
RUSTLE = (-26, -17, -9, -5, -5, -9, -14, -22)
CLICK = (-26, -18, -13, -8, -4, -6, -12, -20)
HIT = (-24, -14, -9, -6, -5, -8, -14, -22)

_cache = {}


def recording(name):
    if name == "noise/cloth":  # a sleeve: soft noise with an uneven swell
        t = np.arange(int(0.3 * RATE)) / RATE
        return band(NOISE.standard_normal(len(t)), 700, 5000) * np.sin(np.pi * np.minimum(t / 0.22, 1)) ** 2 * (
            1 + 0.5 * np.sin(2 * np.pi * 17 * t)) * 0.2
    if name not in _cache:
        path = next(p for p in (SOURCE / name).parent.glob(Path(name).name + ".*"))
        raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", str(path), "-ac", "1", "-ar", str(RATE), "-f", "f32le", "-"],
                             capture_output=True, check=True).stdout
        _cache[name] = np.frombuffer(raw, np.float32).astype(float)
    return _cache[name]


def take(name, start, length, speed=1.0):
    source = recording(name)
    return np.interp(start * RATE + np.arange(int(length * RATE)) * speed, np.arange(len(source)), source, left=0.0, right=0.0)


def onset(name, near=None):
    """First sample of the shot, or of the one at `near`, given to within a few hundredths of a second."""
    first = int(max(0, near - 0.05) * RATE) if near else 0
    x = np.abs(recording(name)[first:first + int(0.12 * RATE)] if near else recording(name))
    return (first + int(np.argmax(x > 0.1 * x.max()))) / RATE - 0.0005


def band(x, low, high):
    f = np.fft.rfftfreq(len(x), 1 / RATE)
    gain = 1 / np.sqrt((1 + (low / np.maximum(f, 1)) ** 6) * (1 + (f / high) ** 6))
    return np.fft.irfft(np.fft.rfft(x) * gain, len(x))


def envelope(x, release):
    level, state, fall = np.abs(x), 0.0, np.exp(-1 / (release * RATE))
    out = np.empty(len(x))
    for i, v in enumerate(level):
        state = max(v, state * fall)
        out[i] = state
    return out


def compress(x, ratio, release=0.03):
    """Evens the level out: a gunshot recorded close is a click of a few milliseconds and sounds thin on speakers."""
    e = envelope(x, release)
    return x / np.abs(x).max() * np.maximum(e / e.max(), 10 ** (-50 / 20)) ** (1 / ratio - 1)


def even(x, release):
    """Like compress, but it also sees peaks coming: single echoes do not stick out."""
    e = np.maximum(envelope(x, release), envelope(x[::-1], release)[::-1])
    return x / np.maximum(e, 1e-3 * e.max())


def tame(x):
    """Lowers single peaks after the blast (the bolt, one hard echo), which would be heard as a second shot."""
    e, step = envelope(x, 0.004), int(0.002 * RATE)
    blocks = np.array([e[i:i + step].max() for i in range(0, len(e), step)])
    usual = np.array([np.median(blocks[max(0, i - 15):i + 16]) for i in range(len(blocks))])
    gain = np.minimum(1, 1.2 * usual / np.maximum(blocks, 1e-9))
    gain[:15] = 1  # the blast itself
    gain = np.array([gain[max(0, i - 1):i + 2].min() for i in range(len(gain))])
    return x * np.interp(np.arange(len(x)), (np.arange(len(gain)) + 0.5) * step, gain)


def air(x, level):
    """Adds what tape does not hold (above 5 kHz) as noise that follows the sound."""
    return x + level * band(NOISE.standard_normal(len(x)), 5000, 15000) * envelope(x, 0.012)


def match(x, bands):
    """Brings the share of each band to `bands`, with a smooth curve and by at most 20 dB."""
    n = 2 * len(x)
    f, centres = np.fft.rfftfreq(n, 1 / RATE), np.sqrt(np.multiply(BANDS[:-1], BANDS[1:]))
    gain = np.zeros(len(centres))
    for _ in range(8):  # the bands overlap in the smooth curve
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


def finish(x, loud, fade=0.5):
    """Fades the last part out and sets the loudness by soft clipping, so that the peak stays below full scale (0.7: encoding adds up to 3 dB)."""
    n = len(x)
    tail = int(n * fade)
    x = x.copy()
    x[n - tail:] *= np.cos(np.linspace(0, np.pi / 2, tail)) ** 2
    x[:24] *= np.linspace(0, 1, 24)
    drive = 0.2
    for _ in range(80):
        y = 0.7 * np.tanh(x / np.abs(x).max() * drive)
        if loudness(y) >= loud:
            break
        drive *= 1.08
    return y * min(1, 10 ** ((loud - loudness(y)) / 20))


def thump(length, pitch, fall):
    t = np.arange(int(length * RATE)) / RATE
    f = pitch * (0.6 + 1.2 * np.exp(-t / 0.015))
    return np.sin(2 * np.pi * np.cumsum(f) / RATE) * np.minimum(t / 0.002, 1) * np.exp(-t / fall)


def add(x, at, piece, level=1.0):
    first = int(at * RATE)
    piece = piece[:max(0, len(x) - first)]
    x[first:first + len(piece)] += level * piece


def unit(x):
    return x / np.abs(x).max()


def tone_shape(x):
    """More weight, a little less of the range that sounds muffled."""
    f = np.log2(np.maximum(np.fft.rfftfreq(2 * len(x), 1 / RATE), 1))
    at = lambda hz: f - np.log2(hz)
    gain = 4 / (1 + np.exp(4 * at(170))) - 2.5 * np.exp(-(at(400) / 1.1) ** 2)
    return np.fft.irfft(np.fft.rfft(x, 2 * len(x)) * 10 ** (gain / 20))[:len(x)]


def duller(x, down=6, above=2200):
    """Takes `down` dB off everything above that pitch, at the loudness it had."""
    f = np.log2(np.maximum(np.fft.rfftfreq(2 * len(x), 1 / RATE), 1))
    y = np.fft.irfft(np.fft.rfft(x, 2 * len(x)) * 10 ** (-down / (1 + np.exp(-3 * (f - np.log2(above)))) / 20))[:len(x)]
    return y * min(10 ** ((loudness(x) - loudness(y)) / 20), 0.75 / np.abs(y).max())


def lower(x, speed=DEEP):
    """Plays a finished sound slower and brings out its low half, at the loudness it had."""
    y = np.interp(np.arange(int(len(x) / speed)) * speed, np.arange(len(x)), x)
    f = np.log2(np.maximum(np.fft.rfftfreq(2 * len(y), 1 / RATE), 1))
    gain = 3 / (1 + np.exp(4 * (f - np.log2(220))))
    y = np.fft.irfft(np.fft.rfft(y, 2 * len(y)) * 10 ** (gain / 20))[:len(y)]
    return y * min(10 ** ((loudness(x) - loudness(y)) / 20), 0.75 / np.abs(y).max())


def shot(gun, variant):
    layers, length, loud, (low, low_level) = FIRE[gun]
    x = np.zeros(int(length * RATE))
    for name, speed, level in layers:
        x += level * unit(take(N + name, onset(N + name), length, speed * variant * GUN_DEEP))
    return finish(unit(tame(tone_shape(x))) + low_level * thump(length, low, 0.05), loud, 0.8)


# File of the silenced USP-S: (speed, cutoff of the muffled blast in Hz, time the gas takes to leave, moment and level of the slide)
SILENCED = ((1.0, 2600, 0.055, 0.042, 0.9), (1.05, 3000, 0.040, 0.052, 0.6), (0.95, 2300, 0.070, 0.038, 1.0), (1.02, 2700, 0.048, 0.060, 0.75))


def silenced(speed, cutoff, gas, slide_at, slide_level):
    """The silencer keeps the crack in: a dull blast, gas rushing out, the slide, which is no longer drowned, and the echo."""
    length, speed = 0.62, speed * GUN_DEEP
    t = np.arange(int(length * RATE)) / RATE
    blast = take(N + "9mm Single", onset(N + "9mm Single"), length, speed)
    close = take(N + "22LR Single WAV", onset(N + "22LR Single WAV"), length, 0.85 * speed) * np.exp(-t / 0.03)
    x = unit(band(blast, 90, cutoff)) * np.exp(-t / 0.09) + 0.45 * unit(band(close, 200, 4500))
    x += 0.65 * unit(band(NOISE.standard_normal(len(t)), 900, 7500) * np.minimum(t / 0.004, 1) * np.exp(-t / gas))
    x += 0.30 * unit(band(even(blast, 0.05), 150, 1500) * np.minimum(t / 0.03, 1) * np.exp(-t / 0.16))  # echo
    add(x, slide_at, unit(take(N + "9mm Pistol Slide Release", 0.005, 0.10, speed)), 0.5 * slide_level)
    return finish(unit(x) + 0.16 * thump(length, 95, 0.045), -18.5, 0.6)


def assemble(length, parts, pitch, loud, fade=0.12):
    x = np.zeros(int(length * RATE))
    for at, part in parts:
        for name, moment, start, end, speed, level in PARTS[part]:
            speed *= pitch * GUN_DEEP
            piece = take(name if "/" in name else N + name, start, (end - start) / speed, speed)
            piece = unit(piece) if "/" not in name else piece / 0.25
            n = len(piece) // 3
            piece[-n:] *= np.linspace(1, 0, n)
            piece[:48] *= np.linspace(0, 1, 48)
            add(x, max(0, at - (moment - start) / speed), piece, level)
    return finish(x, loud, fade)


def save(name, x):
    path = OUT / f"{name}.ogg"
    path.parent.mkdir(parents=True, exist_ok=True)
    pcm = (np.clip(x, -1, 1) * 32767).astype("<i2").tobytes()
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "s16le", "-ar", str(RATE), "-ac", "1", "-i", "-", "-ar", "44100",
                    "-map_metadata", "-1", "-fflags", "+bitexact", "-flags:a", "+bitexact", "-c:a", "libvorbis", "-q:a", "5",
                    str(path)], input=pcm, check=True)
    print(f"{name}: {len(x) / RATE:.2f} s, {path.stat().st_size} bytes")


# ---- grenades and C4 --------------------------------------------------------------------------------------------------
def explosion(length, crack, body, pitch, fall, bands, loud, debris=None):
    t = np.arange(int(length * RATE)) / RATE
    x = unit(compress(take("firearms/" + crack[0], onset("firearms/" + crack[0], crack[1]), length, crack[2]), 3) * 10 ** (-t / 0.12))
    add(x, 0.004, air(unit(compress(take("sse/" + body[0], body[1], length, body[2]), 2.5, 0.08)) * 10 ** (-t / fall), 0.22), 1.0)
    x += 1.1 * thump(length, pitch, 0.12)
    if debris:
        add(x, 0.25, air(unit(take("sse/" + debris[0], debris[1], length - 0.3, 1.0)), 0.3), debris[2])
    return finish(match(x, bands), loud, 0.6)


def flash_explode():
    length = 1.6
    t = np.arange(int(length * RATE)) / RATE
    x = explosion(length, ("D_32P", 0.704, 0.8), ("exp-sharp", 0.045, 1.5), 90, 0.25, SHARP, -11)
    ring = np.sin(2 * np.pi * 3150 * t) + 0.5 * np.sin(2 * np.pi * 6310 * t)
    return x + 0.03 * ring * np.minimum(t / 0.05, 1) * np.exp(-t / 0.5) * np.minimum((length - t) / 0.2, 1)


def fire_explode():
    length = 3.5
    t = np.arange(int(length * RATE)) / RATE
    x = np.zeros(len(t))
    add(x, 0, unit(take("kenney/impact_glass_heavy_001", 0, 0.5)), 0.8)
    add(x, 0.02, unit(take("kenney/impact_glass_medium_003", 0, 0.5)), 0.5)
    roar = band(NOISE.standard_normal(len(t)), 60, 900) * (0.7 + 0.3 * band(NOISE.standard_normal(len(t)), 2, 9) * 40)
    x += 0.9 * unit(roar) * np.minimum(t / 0.12, 1) * (0.35 + 0.65 * np.exp(-t / 0.35))
    x += 0.5 * unit(band(NOISE.standard_normal(len(t)), 1200, 9000)) * np.minimum(t / 0.08, 1) * np.exp(-t / 0.3)
    for at in NOISE.uniform(0.3, length - 0.4, 90):  # crackle
        add(x, at, band(NOISE.standard_normal(400), 1500, 12000) * np.exp(-np.arange(400) / 60), NOISE.uniform(0.03, 0.16))
    x += 0.6 * thump(length, 70, 0.1)
    return finish(x, -12, 0.45)


def smoke_explode():
    length = 14.0 * DEEP  # 14 s once lowered: it fades out just before the smoke is gone (15 s, SmokeGrenade.cpp)
    n = int(length * RATE)
    x, piece, step = np.zeros(n), band(even(take("sse/co2-long", 1.6, 3.6), 0.15), 350, 12000), int(2.6 * RATE)
    window = np.sqrt(np.minimum(1, np.minimum(np.arange(len(piece)), np.arange(len(piece))[::-1]) / RATE))
    for first in range(-RATE // 2, n, step):  # the blast overlapped with itself
        a, b = max(0, first), min(n, first + len(piece))
        x[a:b] += (unit(piece) * window)[a - first:b - first]
    t = np.arange(n) / RATE
    x = air(unit(x), 0.1) * (0.35 + 0.65 * np.exp(-t / 1.2)) * np.minimum(t / 0.03, 1)
    add(x, 0, unit(take("sse/exp-sharp", 0.045, 0.3, 1.8)) * np.exp(-np.arange(int(0.3 * RATE)) / RATE / 0.05), 0.9)
    return finish(x, -18, 0.35)


def bounce(number, speed):
    """One hit without a ring. The game plays it at every bounce."""
    x = take(f"kenney/impact_plate_light_00{number}", 0, 0.30, speed)
    x *= np.exp(-np.arange(len(x)) / RATE / 0.07)
    return finish(match(x, HIT), -16, 0.4)


def bullet_wall(number):
    """A bullet on a block, without what flies past: a short dull knock and a little grit falling off."""
    x = np.zeros(int(0.24 * RATE))
    add(x, 0, unit(take(f"kenney/impact_mining_00{number}", 0, 0.20, 1.15)) * np.exp(-np.arange(int(0.20 * RATE)) / RATE / 0.035))
    add(x, 0, unit(take(f"kenney/impact_generic_light_00{number}", 0, 0.12, 0.8)) * np.exp(-np.arange(int(0.12 * RATE)) / RATE / 0.02), 0.5)
    t = np.arange(int(0.20 * RATE)) / RATE
    grit = band(NOISE.standard_normal(len(t)), 1800, 6000) * (NOISE.random(len(t)) > 0.997) * np.exp(-t / 0.06)
    add(x, 0.03, unit(grit), 0.12)
    return finish(match(x, HIT), -20, 0.5)


def knife_wall(number):
    """The blade scrapes over a block: a light knock of metal, then the scratch along the wall."""
    x = np.zeros(int(0.26 * RATE))
    knock = unit(take(f"kenney/impact_plate_light_00{number}", 0, 0.16, 1.25 + 0.06 * number))
    add(x, 0, knock * np.exp(-np.arange(len(knock)) / RATE / 0.03), 0.7)
    t = np.arange(int(0.17 * RATE)) / RATE
    scratch = band(NOISE.standard_normal(len(t)), 1500, 6500) * np.sin(np.pi * np.minimum(t / 0.16, 1)) ** 1.5
    scratch *= 1 + 0.6 * np.sin(2 * np.pi * (70 + 9 * number) * t + 3 * np.sin(2 * np.pi * 11 * t))  # the grain of the wall
    add(x, 0.01, unit(scratch), 0.45)
    return finish(x, -20, 0.4)


def pin(speed):
    """The pin is pulled: played when the throw is held. Two clicks close together over a little cloth."""
    x = np.zeros(int(0.30 * RATE))
    add(x, 0, unit(take("rpg/cloth4", 0.02, 0.30, speed)), 0.12)
    for at, name, start, level in ((0.03, "metalLatch", 0.030, 0.8), (0.075, "metalClick", 0.085, 1.0)):
        click = unit(take("rpg/" + name, start, 0.10, 0.8 * speed))
        add(x, at, click * np.exp(-np.arange(len(click)) / RATE / 0.03), level)
    return finish(match(x, CLICK), -18, 0.4)


def throw(speed):
    """The arm swings: played when the grenade leaves the hand. The sleeve and the webbing, and the hand letting go."""
    x = np.zeros(int(0.46 * RATE))
    add(x, 0, unit(take("rpg/cloth2", 0.08, 0.40, 0.9 * speed)), 0.8)
    add(x, 0.02, unit(take("rpg/clothBelt2", 0.05, 0.44, 0.9 * speed)) * np.exp(-np.arange(int(0.44 * RATE)) / RATE / 0.16), 0.5)
    x = match(x, RUSTLE)
    add(x, 0.07, unit(take("kenney/impact_generic_light_000", 0, 0.10, 1.2)), 0.45 * np.abs(x).max())
    return finish(x, -18, 0.5)


def tone(length, *partials):
    t = np.arange(int(length * RATE)) / RATE
    x = sum(level * np.sin(2 * np.pi * f * TONE_DEEP * t) for f, level in partials)
    return x * np.minimum(t / 0.002, 1) * np.minimum((length - t) / 0.012, 1)


def beep():
    x = np.zeros(int(0.30 * RATE))
    add(x, 0, tone(0.11, (2350, 1), (4700, 0.25), (7050, 0.08)))
    return finish(x, -18, 0.1)


def planting():
    """Seven keys, then the unit is armed. Heard by the planter for the 3.5 s (Planting.cpp); others hear defusing()."""
    x = np.zeros(int(3.4 * RATE))
    for i, key in enumerate((697, 770, 852, 770, 941, 697, 852)):
        at = 0.25 + i * 0.33
        add(x, at, unit(take("kenney/click_001", 0, 0.1)), 0.5)
        add(x, at + 0.01, tone(0.09, (key * 2, 1), (1336 * 2, 0.7)), 0.35)
    add(x, 2.75, tone(0.10, (2350, 1), (4700, 0.2)), 0.45)
    add(x, 2.93, tone(0.22, (3130, 1), (6260, 0.2)), 0.45)
    return finish(x, -18, 0.05)


def defusing():
    """A short cue at the start of planting and defusing: it is not stopped when either is interrupted."""
    x = np.zeros(int(1.0 * RATE))
    for at, start in ((0.0, 5.570), (0.26, 7.320), (0.47, 8.820), (0.72, 17.860)):
        add(x, at, air(unit(take("sse/lock", start, 0.20)), 0.1), 0.8)
    return finish(x, -18, 0.1)


def announce(name):
    """A spoken line as heard over a radio, between two short clicks of the transmitter."""
    voice = recording("voice/" + name)
    loud = np.flatnonzero(np.abs(voice) > 0.02 * np.abs(voice).max())
    voice = voice[loud[0]:loud[-1]]
    voice = np.tanh(unit(band(compress(voice, 1.8, 0.05), 330, 3800)) * 2.2)
    x = np.zeros(len(voice) + int(0.24 * RATE))
    add(x, 0.10, voice)
    x += 0.012 * band(NOISE.standard_normal(len(x)), 600, 5000) / 0.3
    for at in (0.0, len(x) / RATE - 0.07):
        add(x, at, unit(take("kenney/click_001", 0, 0.05, 1.3)), 0.5)
    return finish(x, -16, 0.04)


def knock(length, partials, noise):
    """Something hard is hit: (Hz, level, fall in s) of what it rings with, too short for a bell, and (low, high, level, fall) of noise."""
    t = np.arange(int(length * RATE)) / RATE
    x = sum(level * np.sin(2 * np.pi * f * t) * np.exp(-t / fall) for f, level, fall in partials)
    for low, high, level, fall in noise:
        x = x + level * unit(band(NOISE.standard_normal(len(t)), low, high)) * np.exp(-t / fall)
    return x * np.minimum(t / 0.0008, 1)


def kill(headshot):
    """Confirms a kill to the shooter only: two dry clacks; for a headshot something breaks on top of them. Most of the level is
    at 1-3 kHz, where it is above the gunshots (deeper it was lost in them) and small speakers play. Made without
    recordings, so any source directory will do."""
    x = np.zeros(int(0.34 * RATE))
    for at, pitch, level in ((0, 1.0, 1.0), (0.062, 1.26, 0.8)):
        add(x, at, knock(0.12, ((1350 * pitch, 1.0, 0.016), (2290 * pitch, 0.8, 0.012), (3480 * pitch, 0.5, 0.008)),
                         ((2000, 7000, 0.55, 0.006),)), level)
    if headshot:
        # Only noise: tones that ring on sound like a bell.
        for at, low, high, level, fall in ((0, 1800, 9000, 2.4, 0.016), (0.026, 1200, 6000, 1.8, 0.018), (0.052, 1600, 8000, 1.3, 0.022),
                                           (0.085, 1000, 5000, 0.85, 0.03)):
            add(x, at, knock(0.16, (), ((low, high, 1.0, fall),)), level)
    return finish(x, -12 if headshot else -12.5, 0.4)


def stabs(length, notes, bright, hits, hall):
    """The result of a round or match, made without recordings: (moment, seconds, MIDI notes) played hard by overdriven saw
    waves, and (moment, level) drum hits. `bright`: how many overtones there are; `hall`: level of the echo."""
    x = np.zeros(int(length * RATE))
    for at, hold, chord in notes:
        t = np.arange(int(min(length - at, hold + 0.3) * RATE)) / RATE
        level = np.minimum(t / 0.003, 1) * (0.5 + 0.5 * np.exp(-t / 0.09)) * np.exp(-np.maximum(t - hold, 0) / 0.05)
        piece = np.zeros(len(t))
        for note in chord:
            pitch = 440 * 2 ** ((note - 69) / 12)
            for detune in (0.995, 1.0, 1.005):
                for k in range(1, int(min(40, 9000 / pitch)) + 1):
                    piece += np.sin(2 * np.pi * pitch * detune * k * t) / k ** 0.45 * np.exp(-k * (1 / bright + t / 9))
        add(x, at, np.tanh(2.2 * unit(piece)) * level)
    dry = 0.62 * unit(x)
    for at, level in hits:
        t = np.arange(int(0.8 * RATE)) / RATE
        hit = 0.5 * thump(0.8, 88, 0.07) + 0.9 * unit(band(NOISE.standard_normal(len(t)), 700, 6500)) * np.exp(-t / 0.028)
        add(dry, at, hit, level)
    t = np.arange(int(2.0 * RATE)) / RATE
    echo = band(NOISE.standard_normal(len(t)), 250, 6000) * np.exp(-t / (0.12 + 1.2 * hall))
    n = len(dry) + len(echo)
    return unit(dry) + hall * unit(np.fft.irfft(np.fft.rfft(dry, n) * np.fft.rfft(echo, n), n)[:len(dry)])


def result(match, won):
    """A round: two quick stabs, up when won, down and duller when lost. The match: a whole phrase over drums."""
    if not match and won:
        x = stabs(0.85, [(0, 0.09, (45, 57, 64)), (0.14, 0.26, (50, 57, 62, 66, 69))], 16, [(0, 0.5), (0.14, 1.0)], 0.10)
    elif not match:
        x = stabs(0.85, [(0, 0.10, (50, 57, 62)), (0.17, 0.30, (39, 46, 51))], 8, [(0, 0.5), (0.17, 1.1)], 0.10)
    elif won:
        x = stabs(6.6, [(0, 0.12, (46, 53, 58)), (0.20, 0.12, (46, 53, 58)), (0.40, 0.34, (46, 58, 62, 65)),
                        (0.80, 0.12, (48, 55, 60)), (1.00, 0.12, (48, 55, 60)), (1.20, 0.34, (48, 60, 64, 67)),
                        (1.60, 0.12, (50, 57, 62)), (1.80, 0.12, (50, 57, 62)), (2.00, 2.9, (38, 50, 57, 62, 66, 69, 74))], 14,
                  [(0, 0.8), (0.40, 0.6), (0.80, 0.8), (1.20, 0.6), (1.60, 0.6), (1.70, 0.4), (1.80, 0.6),
                   (1.90, 0.5), (2.00, 1.2), (2.80, 0.6), (3.60, 0.8)], 0.28)
    else:
        x = stabs(6.6, [(0, 0.55, (50, 57, 62, 65)), (0.80, 0.55, (46, 53, 58, 62)), (1.60, 0.55, (43, 50, 55, 58)),
                        (2.40, 2.4, (38, 45, 50, 53))], 7,
                  [(0, 0.9), (0.80, 0.9), (1.60, 0.9), (2.20, 0.5), (2.40, 1.2), (3.60, 0.7)], 0.28)
    # Bite: the range every speaker plays, up by `edge` dB, instead of bass.
    f = np.log2(np.maximum(np.fft.rfftfreq(2 * len(x), 1 / RATE), 1))
    edge = 11 if won else 9
    gain = edge / (1 + np.exp(-3 * (f - np.log2(1100)))) - 7 / (1 + np.exp(4 * (f - np.log2(140))))
    x = np.fft.irfft(np.fft.rfft(x, 2 * len(x)) * 10 ** (gain / 20))[:len(x)]
    return finish(x, -14.5, 0.35)


def empty():
    return finish(take(N + "9mm Pistol Dry Fire", 0, 0.28, GUN_DEEP), -17, 0.4)


SOUNDS = {
    "gun/empty_gun": empty,
    "grenade/frag_explode": lambda: explosion(3.2, ("O_21P", 0.431, 0.55), ("exp-hand", 0.735, 1.0), 48, 0.9, BLAST, -9.5, ("exp-debris", 5.0, 0.10)),
    "grenade/flash_explode": flash_explode,
    "grenade/inc_explode": fire_explode,
    "grenade/smoke_explode": smoke_explode,
    "grenade/frag_bounce": lambda: bounce(0, 0.95),
    "grenade/flash_bounce": lambda: bounce(1, 1.15),
    "grenade/smoke_bounce": lambda: bounce(2, 0.85),
    "grenade/inc_bounce": lambda: bounce(3, 1.05),
    "grenade/throwing_frag": lambda: throw(0.95),
    "grenade/throwing_flash": lambda: throw(1.06),
    "grenade/throwing_smoke": lambda: throw(0.98),
    "grenade/throwing_inc": lambda: throw(1.02),
    "grenade/pin_1": lambda: pin(0.94),
    "grenade/pin_2": lambda: pin(0.98),
    "grenade/pin_3": lambda: pin(1.02),
    "grenade/pin_4": lambda: pin(1.06),
    "c4/c4_beep": beep,
    "c4/planting": planting,
    "c4/defusing": defusing,
    "c4/c4_explosion": lambda: explosion(6.0, ("N_30P", 1.690, 0.40), ("exp-violent", 0.590, 0.8), 38, 1.8, BIG_BLAST, -12, ("exp-debris", 4.0, 0.22)),
    "c4/c4_planted": lambda: announce("planted"),
    "c4/c4_defused": lambda: announce("defused"),
    "game/30_sec_left": lambda: announce("thirty"),
    "game/kill": lambda: kill(False),
    "game/kill_headshot": lambda: kill(True),
    "game/round_win": lambda: result(False, True),
    "game/round_lose": lambda: result(False, False),
    "game/match_win": lambda: result(True, True),
    "game/match_lose": lambda: result(True, False),
}
for _i in range(5):
    SOUNDS[f"impact/bullet_wall_{_i + 1}"] = lambda number=_i: bullet_wall(number)
for _i in range(4):
    SOUNDS[f"impact/knife_wall_{_i + 1}"] = lambda number=_i: knife_wall(number)
for _gun in FIRE:
    for _i, _speed in enumerate(VARIANTS):
        SOUNDS[f"gun/fire/{_gun}" + (f"_{_i + 1}" if _i else "")] = lambda gun=_gun, speed=_speed: shot(gun, speed)
for _i, _values in enumerate(SILENCED):
    SOUNDS["gun/fire/usp_s" + (f"_{_i + 1}" if _i else "")] = lambda values=_values: silenced(*values)
for _gun, (_ms, _parts, _pitch) in RELOAD.items():
    SOUNDS[f"gun/reload/{_gun}"] = lambda ms=_ms, parts=_parts, pitch=_pitch: assemble(
        ms / 1000 + 0.1, [(m * ms / 1000, p) for m, p in parts], pitch, -16)
for _gun, (_parts, _pitch) in BOLT.items():
    SOUNDS[f"gun/bolt/{_gun}"] = lambda a=(0.4, [(t - 0.4, p) for t, p in _parts], _pitch, -16.5): assemble(*a)
for _gun, (_parts, _pitch, _length) in RAISE.items():
    SOUNDS[f"gun/raise/{_gun}"] = lambda a=(_length, _parts, _pitch, -19): assemble(*a)

if __name__ == "__main__":
    if not any(name.startswith(ONLY) for name in SOUNDS):
        sys.exit("no sound has this name")
    for name, make in SOUNDS.items():
        if name.startswith(ONLY):
            NOISE = np.random.default_rng(sum(name.encode()))  # each sound on its own gives the same file as all of them
            x = make()
            if name.startswith("gun/"):  # slower already
                x = duller(x, 3 if "/fire/" in name else 6)  # a shot keeps its crack
            elif name in C4_DEEP:
                x = duller(lower(x, C4_DEEP[name]), 4)
            elif name in ("c4/c4_beep", "c4/planting"):
                x = duller(x)
            elif not (name.startswith(("grenade/throwing", "grenade/pin", "impact/")) or "bounce" in name):  # those have their pitch
                x = lower(x)
            save(name, x)
