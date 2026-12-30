"""Generate the XBlockFire resource-pack changes (HUD top bar, team outline/x-ray, C4 x-ray, predicted fire, arms in third person).

Usage (from the repository root): python tools/rp/gen_rp.py [resource_pack_dir]   (default: packs/resource_pack)
Inputs: tools/rp/base/vp2660.json (vanilla 26.60 player.entity.json), tools/rp/base/hud_resolved.json (vanilla 26.60
hud_screen.json merged with the pack's original customisations). Requires Pillow.
"""
import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw

from spline import spline

SCRATCH = Path(__file__).resolve().parent / "base"
RP = Path(sys.argv[1] if len(sys.argv) > 1 else "packs/resource_pack")


def dump(path: Path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(obj, indent=2, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")


# ---------------------------------------------------------------------------------------------------------------
# 1. HUD: vanilla 26.60 hud_screen.json + the pack's original customisations (already merged into hud_resolved.json)
#    + the XBlockFire top bar, built from the title payload of src/xbf/game/ui/hud/components/TopBar.cpp:
#
#      "xbfhud:" + 33 encoded chars + minimap (Minimap.cpp) + notification text
#      encoded part: OWN(2) ENEMY(2) TIME(5) TC OWN_PIPS(10) ENEMY_PIPS(10) SIDE BOMB MODE, every char mapped to G..S:
#      '0'..'9' -> G..P, ' ' -> Q, ':' -> R, '.' -> S; flags use G (0 / w / attacker / no bomb / bombplant) or H.
#
#    What evaluates in game (learned the hard way): truncation ('%.Ns' * #prop), subtracting a LITERAL string,
#    concatenation with a literal, comparisons, and a global binding copied into a property-bag property
#    (binding_name_override, like wiki.bedrock.dev "preserve title texts"). Subtracting a property / expression
#    (#a - #b) did not work, so nothing here needs it:
#      - a character is tested with ('%.{k+1}s' * #xt) = (('%.{k}s' * #xt) + 'L'), and each digit / symbol is its own
#        pre-made label that is only visible when it matches;
#      - the notification text is the title minus the literal marker and minus the letters G..S (the notifications
#        never contain them; keep it that way).
# ---------------------------------------------------------------------------------------------------------------
T = "#hud_title_text_string"
XT = "#xt"
MARKER = "xbfhud:"
M = len(MARKER)
ENC = {**{str(d): chr(ord("G") + d) for d in range(10)}, " ": "Q", ":": "R", ".": "S"}
PIPS = 10  # per team, TopBar.cpp PIPS
POS = {"own": 0, "enemy": 2, "time": 4, "tc": 9, "lpips": 10, "rpips": 10 + PIPS, "side": 10 + 2 * PIPS,
       "bomb": 11 + 2 * PIPS, "mode": 12 + 2 * PIPS}

IS_BAR = f"(('%.{M}s' * {XT}) = '{MARKER}')"
REST = f"({XT} - '{MARKER}')"
for ch in sorted(set(ENC.values())):
    REST = f"({REST} - '{ch}')"


def char_is(pos, letter):
    """The encoded char at payload offset M + pos equals `letter`."""
    k = M + pos
    return f"(('%.{k + 1}s' * {XT}) = (('%.{k}s' * {XT}) + '{letter}'))"


def all_of(*conds):
    return "(" + " and ".join(conds) + ")"


def bind(control, visible=None, text=None):
    control["property_bag"] = {XT: ""}
    b = [{"binding_name": T, "binding_name_override": XT, "binding_type": "global"}]
    if text is not None:
        b.append({"binding_type": "view", "source_property_name": text, "target_property_name": "#text"})
    if visible is not None:
        b.append({"binding_type": "view", "source_property_name": visible, "target_property_name": "#visible"})
    control["bindings"] = b
    return control


GREEN = [0.33, 0.9, 0.42]
RED = [1.0, 0.36, 0.36]
WHITE = [1, 1, 1]
GREEN_BG = [0.1, 0.42, 0.18]
RED_BG = [0.5, 0.11, 0.11]
GRAY = [0.32, 0.32, 0.32]
WHITE_TEX = "textures/ui/white_background"


def image(texture, size, offset, color=None, alpha=None, visible=None, layer=30):
    c = {"type": "image", "texture": texture, "size": size, "anchor_from": "top_middle", "anchor_to": "top_middle",
         "offset": offset, "layer": layer, "keep_ratio": False}
    if color is not None:
        c["color"] = color
    if alpha is not None:
        c["alpha"] = alpha
    if visible is not None:
        bind(c, visible=visible)
    return c


def label(text, offset, color, scale=1.0, visible=None, layer=32, font="smooth"):
    c = {"type": "label", "anchor_from": "top_middle", "anchor_to": "top_middle", "offset": offset,
         "color": color, "layer": layer, "font_type": font, "shadow": True, "localize": False,
         "text_alignment": "center", "font_scale_factor": scale, "text": text}
    if visible is not None:
        bind(c, visible=visible)
    return c


# Digits use the bitmap font: every digit advances 6 px at scale 1, so pre-placed glyphs line up like real text.
DIGIT_W = 6


def score_glyphs(prefix, x, pos):
    """A 0..99 score centred at x: tens char at pos (Q = space), units at pos + 1."""
    scale = 1.3
    w = DIGIT_W * scale
    out = []
    for d in range(10):  # units: centred when there is no tens digit, else right half
        out.append({f"{prefix}_u{d}_one": label(str(d), [x, 5], WHITE, scale, all_of(char_is(pos, "Q"), char_is(pos + 1, ENC[str(d)])), font="default")})
        out.append({f"{prefix}_u{d}_two": label(str(d), [round(x + w / 2, 2), 5], WHITE, scale, all_of(f"(not {char_is(pos, 'Q')})", char_is(pos + 1, ENC[str(d)])), font="default")})
    for d in range(1, 10):
        out.append({f"{prefix}_t{d}": label(str(d), [round(x - w / 2, 2), 5], WHITE, scale, char_is(pos, ENC[str(d)]), font="default")})
    return out


def time_glyphs(name, color, tc_letter):
    """Fixed 5-char time ("01:45" / "09.85") centred under the timer box, drawn when TC matches."""
    scale = 1.15
    w = DIGIT_W * scale
    sep_w = 2 * scale
    xs = [-(w * 1.5 + sep_w / 2), -(w * 0.5 + sep_w / 2), 0, w * 0.5 + sep_w / 2, w * 1.5 + sep_w / 2]
    tc = char_is(POS["tc"], tc_letter)
    out = []
    for i, x in enumerate(xs):
        p = POS["time"] + i
        chars = [":", "."] if i == 2 else [str(d) for d in range(10)]
        for ch in chars:
            key = {":": "colon", ".": "dot"}.get(ch, ch)
            out.append({f"{name}_{i}_{key}": label(ch, [round(x, 2), 6], color, scale, all_of(tc, char_is(p, ENC[ch])), font="default")})
    return out


def pips(name, x, start_pos, color):
    """Survival pips under a score box, one payload letter per slot: H = alive (bright), I = dead (grey),
    G = empty (hidden). A single char test per pip: long chained digit comparisons were evaluated unreliably.
    A team of up to five has square pips, a bigger one ten narrow ones: both rows are as wide as the score box, so they
    stay clear of the minimap, the kill feed and the notifications. The letter of the sixth slot tells which one."""
    small_team = char_is(start_pos + 5, "G")

    def row(count, slot_w, pip_w, visible, **anchor):
        slots = []
        for s in range(count):
            alive = image(WHITE_TEX, [pip_w, 6], [0, 0], color=color, visible=char_is(start_pos + s, "H"), layer=31)
            dead = image(WHITE_TEX, [pip_w, 6], [0, 0], color=GRAY, visible=char_is(start_pos + s, "I"), layer=31)
            for c in (alive, dead):
                del c["anchor_from"], c["anchor_to"], c["offset"]
                c.update(anchor)
            slots.append({f"slot{s}": {"type": "panel", "size": [slot_w, 6], "controls": [{"alive": alive}, {"dead": dead}]}})
        panel = {"type": "stack_panel", "orientation": "horizontal", "size": [count * slot_w, 6],
                 "anchor_from": "top_middle", "anchor_to": "top_middle", "offset": [x, 22], "controls": slots}
        return bind(panel, visible=all_of(char_is(POS["mode"], "G"), visible))

    # the narrow pips start at the left of their slot: centred they would lie on half pixels
    return [{name: row(5, 8, 6, small_team)},
            {f"{name}_many": row(PIPS, 4, 3, f"(not {small_team})", anchor_from="left_middle", anchor_to="left_middle")}]


ATTACKER = char_is(POS["side"], "G")
DEFENDER = char_is(POS["side"], "H")

# The box is as big as its text and only there while there is one. Not the smooth font (Chinese characters sit too high in
# it, see the kill feed); a line of the default font has its free row at the bottom, hence the offset. The messages are not
# bold either, so that the drawn width cannot differ from the measured one.
notify = label("#text", [0, 1], WHITE, 1.5, font="default")
notify["size"] = ["default", "default"]
notify["anchor_from"] = notify["anchor_to"] = "center"
bind(notify, text=REST)
notify_box = image("textures/ui/Black", ["100%c + 20px", "100%c + 8px"], [0, 38], alpha=0.6, visible=f"(not ({REST} = ''))", layer=31)
notify_box["controls"] = [{"text": notify}]
# or the text would be see-through as well
notify["locked_alpha"] = 1.0

TOP_BAR = {
    "type": "panel",
    "size": [240, 60],
    "anchor_from": "top_middle",
    "anchor_to": "top_middle",
    # same height as the pack's old top title (title_frame offset 24), which was visible in game; the area above it
    # is covered on the client
    "offset": [0, 24],
    "layer": 30,
    "controls": [
        # centre: round timer (white, or red in the last seconds / after the plant)
        {"timer_bg": image("textures/ui/Black", [54, 20], [0, 0], alpha=0.75)},
        *time_glyphs("time_w", WHITE, "G"),
        *time_glyphs("time_r", RED, "H"),
        {"bomb_icon": image("textures/items/c4", [12, 12], [0, 22], visible=char_is(POS["bomb"], "H"), layer=31)},
        # left: viewer's own team (always green)
        {"own_bg": image(WHITE_TEX, [40, 20], [-49, 0], color=GREEN_BG, alpha=0.85)},
        *score_glyphs("own", -49, POS["own"]),
        {"own_side_attacker": label("進攻方", [-92, 6], GREEN, 0.9, visible=ATTACKER)},
        {"own_side_defender": label("防守方", [-92, 6], GREEN, 0.9, visible=DEFENDER)},
        *pips("own_pips", -49, POS["lpips"], GREEN),
        # right: enemy team (always red)
        {"enemy_bg": image(WHITE_TEX, [40, 20], [49, 0], color=RED_BG, alpha=0.85)},
        *score_glyphs("enemy", 49, POS["enemy"]),
        {"enemy_side_defender": label("防守方", [92, 6], RED, 0.9, visible=ATTACKER)},
        {"enemy_side_attacker": label("進攻方", [92, 6], RED, 0.9, visible=DEFENDER)},
        *pips("enemy_pips", 49, POS["rpips"], RED),
        # notifications (round result, etc.) under the bar
        {"notify": notify_box},
    ],
}
bind(TOP_BAR, visible=IS_BAR)


# Minimap (payload: ui/hud/components/Minimap.h, pictures: tools/rp/gen_minimap.py). JSON UI has no computed offsets,
# so a marker is moved by stack panels: one spacer per position bit, and a hidden spacer takes no room.
MINIMAP_START = POS["mode"] + 1
MINIMAP_CELLS = 64
MINIMAP_SCALE = 1.75  # pixels per cell
MINIMAP_BITS = 6
MINIMAP_MARGIN = 2
MINIMAP_MAPS = (0, 2, 3, 4, 5)  # map ids (GameMaps.cpp)
MINIMAP_TEAMMATES = 5
MINIMAP_TEX = "textures/ui/xbf_minimap"


def minimap_image(texture, size, visible=None, layer=1):
    c = image(f"{MINIMAP_TEX}/{texture}", [size, size], [0, 0], visible=visible, layer=layer)
    c["anchor_from"] = c["anchor_to"] = "top_left"
    return c


def minimap_marker(slot, icons, size, layer):
    """`icons`: (payload letter, texture) pairs of marker number `slot`, `size` pixels wide."""
    start = MINIMAP_START + 1 + slot * (1 + 2 * MINIMAP_BITS)
    full = MINIMAP_CELLS * MINIMAP_SCALE + size

    def spacers(axis):
        out = []
        for i in range(MINIMAP_BITS):
            px = (1 << (MINIMAP_BITS - 1 - i)) * MINIMAP_SCALE
            spacer = {"type": "panel", "size": [px, full] if axis == 0 else [size, px]}
            out.append({f"bit{i}": bind(spacer, visible=char_is(start + 1 + axis * MINIMAP_BITS + i, "H"))})
        return out

    icon = {"type": "panel", "size": [size, size], "controls": [
        {f"icon_{letter}": minimap_image(texture, size, visible=char_is(start, letter), layer=layer)}
        for letter, texture in icons]}
    column = {"type": "stack_panel", "orientation": "vertical", "size": [size, full],
              "controls": [*spacers(1), {"icon": icon}]}
    row = {"type": "stack_panel", "orientation": "horizontal", "size": [full, full],
           "anchor_from": "top_left", "anchor_to": "top_left",
           "offset": [(MINIMAP_MARGIN + 0.5) * MINIMAP_SCALE - size / 2] * 2,  # centred on the cell
           "controls": [*spacers(0), {"column": column}]}
    return bind(row, visible=f"(not {char_is(start, 'S')})")


MINIMAP_SIZE = (MINIMAP_CELLS + 2 * MINIMAP_MARGIN) * MINIMAP_SCALE
minimap_bg = image("textures/ui/Black", [MINIMAP_SIZE, MINIMAP_SIZE], [0, 0], alpha=0.45, layer=0)
MINIMAP = {
    "type": "panel",
    "size": [MINIMAP_SIZE, MINIMAP_SIZE],
    "anchor_from": "top_left",
    "anchor_to": "top_left",
    "offset": [4, 24],  # level with the top bar
    "layer": 30,
    "controls": [
        {"background": minimap_bg},
        *({f"map_{i}": minimap_image(f"map_{i}", MINIMAP_SIZE, visible=char_is(MINIMAP_START, chr(ord("G") + i)))}
          for i in MINIMAP_MAPS),
        {"c4": minimap_marker(MINIMAP_TEAMMATES + 1, [("G", "c4")], 9, 2)},
        *({f"teammate_{i}": minimap_marker(i, [("G", "teammate")], 8, 3)} for i in range(1, MINIMAP_TEAMMATES + 1)),
        {"self": minimap_marker(0, [(chr(ord("G") + d), f"self_{d}") for d in range(12)], 13, 4)},
    ],
}
bind(MINIMAP, visible=all_of(IS_BAR, f"(not {char_is(MINIMAP_START, 'S')})"))

# Scope of the SSG 08 (ScopeSystem.cpp): shown while the subtitle holds the marker, which HudDriver::setScoped adds. The
# picture is four times as wide as high and black outside the lens, so one image covers every aspect ratio. The panel it is
# in (xbf_hud) sits 19 units above the screen's centre like the vanilla one, which the offset undoes.
SCOPE_MARKER = "§s§c§o§p§e§r"
SCOPE_SIZE = 512


def scope_picture(size=SCOPE_SIZE, smooth=3):
    n = size * smooth
    lens = Image.new("RGBA", (n, n), (0, 0, 0, 255))
    draw = ImageDraw.Draw(lens)
    centre, radius = n / 2, n * 0.47
    for i in range(24):  # soft inner rim
        r = radius - i * n * 0.0016
        draw.ellipse([centre - r, centre - r, centre + r, centre + r], fill=(0, 0, 0, round(235 * (1 - (i + 1) / 24) ** 2)))
    line, half = (8, 10, 12, 255), lambda w: w * smooth / 2
    def bar(a, b, w):  # one bar per arm of the cross, from a to b (parts of the radius)
        for sx, sy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            x0, y0, x1, y1 = (centre + v * radius for v in (sx * a, sy * a, sx * b, sy * b))
            draw.rectangle([min(x0, x1) - half(w) * abs(sy), min(y0, y1) - half(w) * abs(sx),
                            max(x0, x1) + half(w) * abs(sy), max(y0, y1) + half(w) * abs(sx)], fill=line)
    bar(0.03, 1.0, 1.2)   # thin lines with an open centre
    bar(0.55, 1.0, 5)     # thick posts
    for i in range(1, 5):  # range marks on the lower and the side lines
        for sx, sy in ((1, 0), (-1, 0), (0, 1)):
            x, y, tick = centre + sx * i * 0.11 * radius, centre + sy * i * 0.11 * radius, 5 * smooth
            draw.rectangle([x - (tick if sy else half(1)), y - (tick if sx else half(1)),
                            x + (tick if sy else half(1)), y + (tick if sx else half(1))], fill=line)
    draw.ellipse([centre - 1.6 * smooth, centre - 1.6 * smooth, centre + 1.6 * smooth, centre + 1.6 * smooth], fill=(210, 30, 30, 255))
    picture = Image.new("RGBA", (4 * size, size), (0, 0, 0, 255))
    picture.paste(lens.resize((size, size), Image.LANCZOS), (3 * size // 2, 0))
    return picture


path = RP / "textures" / "ui" / "xbf_scope.png"
scope_picture().save(path, optimize=True)
SCOPE = {
    "type": "image", "texture": "textures/ui/xbf_scope", "size": ["400%y", "100%"], "offset": [0, 19], "keep_ratio": False, "layer": 2,
    "property_bag": {"#xs": ""},
    "bindings": [
        {"binding_name": "#hud_subtitle_text_string", "binding_name_override": "#xs", "binding_type": "global"},
        {"binding_type": "view", "source_property_name": f"(not ((#xs - '{SCOPE_MARKER}') = #xs))",
         "target_property_name": "#visible"},
    ],
}

# Marks of a hit or a kill around the crosshair, from hidden markers in the subtitle (HitMarker.h).
# White pictures with a dark rim, coloured here. In the same panel as the scope, hence the offset of 19.
def cross_picture(inner, outer, width, size=128, smooth=4):
    """Four diagonal strokes around an empty centre; `inner` and `outer`: parts of half the picture, `width` in pixels."""
    n = size * smooth
    picture = Image.new("RGBA", (n, n), (255, 255, 255, 0))
    draw = ImageDraw.Draw(picture)
    for color, more in (((12, 12, 14, 200), 4 * smooth), ((255, 255, 255, 255), 0)):
        for sx, sy in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
            half, grow = (width * smooth / 2 + more) / 2 ** 0.5, more / 2 ** 0.5
            x0, y0, x1, y1 = (n / 2 * (1 + v) for v in (sx * inner, sy * inner, sx * outer, sy * outer))
            x0, y0, x1, y1 = x0 - sx * grow, y0 - sy * grow, x1 + sx * grow, y1 + sy * grow
            draw.polygon([(x0 - sy * half, y0 + sx * half), (x0 + sy * half, y0 - sx * half),
                          (x1 + sy * half, y1 - sx * half), (x1 - sy * half, y1 + sx * half)], fill=color)
    return picture.resize((size, size), Image.LANCZOS)


cross_picture(0.56, 0.86, 8).save(RP / "textures" / "ui" / "xbf_hit.png", optimize=True)
cross_picture(0.50, 0.90, 11).save(RP / "textures" / "ui" / "xbf_kill.png", optimize=True)

KILL_RED = [1.0, 0.2, 0.16]
MARKS = (  # kinds of HitMarker.cpp: (texture, colour, size, alpha of each step)
    ("xbf_hit", WHITE, 14, (0.9, 0.55, 0.25)),
    ("xbf_kill", KILL_RED, 18, (1, 0.6, 0.25)),
)


def overlay_if(control, marker):
    """Visible while the subtitle holds the marker."""
    return {**control, "property_bag": {"#xs": ""}, "bindings": [
        {"binding_name": "#hud_subtitle_text_string", "binding_name_override": "#xs", "binding_type": "global"},
        {"binding_type": "view", "source_property_name": f"(not ((#xs - '{marker}') = #xs))", "target_property_name": "#visible"}]}


# What the dead see below the crosshair (WatchHud.cpp): the subtitle's text in a box, drawn as the hidden marker in front of it
# says. In the same panel as the scope, hence the offset of 19.
WATCH_MARKER = "§u§"  # the beginning of all of them: such a text is not drawn at the usual place
WATCH_BAR, WATCH_KILLER, WATCH_CAUSE, WATCH_KILLER_2, WATCH_CAUSE_2 = (f"§u§{i}§r" for i in (1, 2, 3, 5, 6))
WATCH_DARK = {f"§u§4§{step:x}": round((step + 1) / 16, 3) for step in range(16)}  # the place of the own death turns black
# the flash that blinds the teammate, in the colour of the real one (FlashGlow.cpp)
WATCH_WHITE = {f"§u§7§{step // 16:x}§{step % 16:x}": round((step + 1) / 32, 3) for step in range(32)}
# The notice before and between the rounds, in the same box (WaitingView.cpp, ActionView.cpp): waiting and buying, and the
# countdown to the start.
HINT_WAIT, HINT_COUNT = "§u§a§r", "§u§b§r"
WATCH_BOTTOM = 82  # px: above the action bar, which has up to three lines (InvincibilitySystem.cpp)
WATCH_YELLOW, WATCH_RED = [1.0, 0.8, 0.2], [0.9, 0.22, 0.2]


# How far somebody is with the C4 (C4Progress.cpp): the first bytes of the subtitle, always as many. The watching bar, whose text
# comes behind them, has to leave them out.
C4_LEAD, C4_HEAD, C4_OWN_HEAD, C4_BITS = 128, "§u§8", "§u§9", 5  # both heads are as long
C4_FILLER = "`"
C4_SHOWN, C4_OWN_SHOWN = (f"(('%.{len(head.encode())}s' * #xs) = '{head}')" for head in (C4_HEAD, C4_OWN_HEAD))


def subtitle_bound(control, visible=None, text=None):
    """The subtitle is #xs."""
    bindings = [{"binding_name": "#hud_subtitle_text_string", "binding_name_override": "#xs", "binding_type": "global"}]
    for source, target in ((text, "#text"), (visible, "#visible")):
        if source is not None:
            bindings.append({"binding_type": "view", "source_property_name": source, "target_property_name": target})
    return {**control, "property_bag": {"#xs": ""}, "bindings": bindings}


def watch_box(marker, height, color, heading=None):
    """As wide as its text, which changes: the box takes the size of its neighbours (%sm) like the vanilla title's."""
    text = {"type": "label", "text": "#text", "font_type": "default", "font_scale_factor": 1.3, "color": WHITE, "shadow": True,
            "localize": False, "text_alignment": "center", "layer": 33, "size": ["default", "default"],
            "anchor_from": "bottom_middle", "anchor_to": "bottom_middle", "offset": [0, -3],
            "bindings": [{"binding_name": "#hud_subtitle_text_string", "binding_name_override": "#text", "binding_type": "global"}]}
    edge = {"type": "image", "texture": WHITE_TEX, "color": color, "keep_ratio": False, "size": ["100%", 2], "anchor_from": "top_middle",
            "anchor_to": "top_middle", "layer": 1}
    box = {"type": "image", "texture": "textures/ui/Black", "alpha": 0.7, "keep_ratio": False, "size": ["100%sm + 20px", "100%"],
           "layer": 31, "controls": [{"edge": edge}]}
    controls = [{"text": text}, {"box": box}]
    if heading:
        controls.append({"heading": label(heading, [0, 5], [0.75, 0.75, 0.75], 0.9, layer=33, font="default")})
    return overlay_if({"type": "panel", "size": ["100%", height], "anchor_from": "bottom_middle", "anchor_to": "bottom_middle",
                       "offset": [0, -WATCH_BOTTOM], "controls": controls}, marker)


def watch_bar(behind_c4):
    bar = watch_box(WATCH_BAR, 20, WATCH_YELLOW)
    if behind_c4:
        del bar["controls"][0]["text"]["bindings"]
        bar["controls"][0]["text"] = subtitle_bound(bar["controls"][0]["text"], text=f"(#xs - ('%.{C4_LEAD}s' * #xs))")
    c4 = C4_SHOWN if behind_c4 else f"(not {C4_SHOWN})"
    return subtitle_bound(bar, visible=all_of(f"(not ((#xs - '{WATCH_BAR}') = #xs))", c4))


WATCH = {"type": "panel", "size": ["100%", "100%"], "offset": [0, 19], "layer": 1, "controls": [
    *[{f"dark_{i}": overlay_if({"type": "image", "texture": "textures/ui/Black", "alpha": alpha, "keep_ratio": False,
                                "size": ["100%", "100%"], "layer": 1}, marker)}
      for i, (marker, alpha) in enumerate(WATCH_DARK.items())],
    *[{f"white_{i}": overlay_if({"type": "image", "texture": WHITE_TEX, "color": [1.0, 0.95, 0.95], "alpha": alpha,
                                 "keep_ratio": False, "size": ["100%", "100%"], "layer": 1}, marker)}
      for i, (marker, alpha) in enumerate(WATCH_WHITE.items())],
    {"bar": watch_bar(False)},
    {"bar_behind_c4": watch_bar(True)},
    {"hint_wait": watch_box(HINT_WAIT, 20, WATCH_YELLOW)},
    {"hint_count": watch_box(HINT_COUNT, 20, GREEN)},
    {"killer": watch_box(WATCH_KILLER, 34, WATCH_RED, "擊殺者")},
    {"cause": watch_box(WATCH_CAUSE, 34, WATCH_RED, "死因")},
    # two lines, the second one is the countdown to the respawn
    {"killer_2": watch_box(WATCH_KILLER_2, 48, WATCH_RED, "擊殺者")},
    {"cause_2": watch_box(WATCH_CAUSE_2, 48, WATCH_RED, "死因")},
]}


# The teammate's bar, under the match bar and its notifications. One white strip per bit of the step, side by side: a hidden one
# takes no room in the stack, so what is left is as long as the step says.
C4_UNIT, C4_HEIGHT = 4, 21  # px: of one step, and of the whole box
C4_COLORS = ([1.0, 0.72, 0.15], [0.35, 0.8, 1.0])  # planting, defusing: the colours of the two teams
C4_WIDTH = ((1 << C4_BITS) - 1) * C4_UNIT


def c4_char_is(index, letter):
    """The format code number `index` behind C4_HEAD is `letter`; all of them are § (two bytes) and a letter. No digits: a text of them
    may count as a number."""
    at = len(C4_HEAD.encode()) + 3 * index + len("§".encode())
    return f"(('%.{at + 1}s' * #xs) = (('%.{at}s' * #xs) + '{letter}'))"


def c4_fill(kind, y, height):
    strips = []
    for bit in range(C4_BITS):
        strip = {"type": "image", "texture": WHITE_TEX, "color": C4_COLORS[kind], "keep_ratio": False, "layer": 3,
                 "size": [C4_UNIT << (C4_BITS - 1 - bit), height]}
        strips.append({f"bit{bit}": subtitle_bound(strip, visible=c4_char_is(1 + bit, "b"))})
    return subtitle_bound({"type": "stack_panel", "orientation": "horizontal", "size": [C4_WIDTH, height], "anchor_from": "top_middle",
                           "anchor_to": "top_middle", "offset": [0, y], "layer": 1, "controls": strips}, visible=c4_char_is(0, "ab"[kind]))


C4_TEXT_AT = len(C4_HEAD.encode()) + 3 * (1 + C4_BITS) + len("§r".encode())


def c4_parts(text_y, scale, bar_y, bar_height):
    text = {**label("#text", [0, text_y], WHITE, scale, layer=4, font="default"), "size": ["default", "default"]}
    return [{"text": subtitle_bound(text, text=f"((('%.{C4_LEAD}s' * #xs) - ('%.{C4_TEXT_AT}s' * #xs)) - '{C4_FILLER}')")},
            {"track": image(WHITE_TEX, [C4_WIDTH, bar_height], [0, bar_y], color=GRAY, layer=2)},
            *[{f"fill_{kind}": c4_fill(kind, bar_y, bar_height)} for kind in range(len(C4_COLORS))]]


C4_BOX = subtitle_bound({"type": "panel", "size": ["100%", C4_HEIGHT], "controls": [
    *c4_parts(3, 1.0, 15, 3),
    # as wide as its widest neighbour: the bar, or a long name
    {"box": {"type": "image", "texture": "textures/ui/Black", "alpha": 0.6, "keep_ratio": False, "size": ["100%sm + 12px", "100%"],
             "layer": 1}},
]}, visible=C4_SHOWN)
C4_PROGRESS = {"type": "stack_panel", "orientation": "vertical", "size": [240, 60], "anchor_from": "top_middle", "anchor_to": "top_middle",
               "offset": [0, 62], "layer": 30, "controls": [
    # the room of a notification (notify_box), only while there is one
    {"below_notification": bind({"type": "panel", "size": ["100%", 27]}, visible=all_of(IS_BAR, f"(not ({REST} = ''))"))},
    {"box": C4_BOX},
]}
# The own one: the box of the watching bar at its place, which is free as long as the player lives, with the bar as a second line.
c4_own = watch_box(WATCH_BAR, 28, WATCH_YELLOW)
c4_own["controls"][0:1] = c4_parts(5, 1.3, 20, 4)
c4_own["controls"][-1]["box"]["layer"] = 1  # below the text
C4_OWN = {"type": "panel", "size": ["100%", "100%"], "offset": [0, 19], "layer": 30,
          "controls": [{"box": subtitle_bound(c4_own, visible=C4_OWN_SHOWN)}]}


def centred(texture, size, offset, color, alpha):
    return {"type": "image", "texture": f"textures/ui/{texture}", "size": [size, size], "offset": offset, "color": color,
            "alpha": alpha, "layer": 33}


HIT_MARKER = {"type": "panel", "size": ["100%", "100%"], "offset": [0, 19], "controls": [
    *[{f"mark_{kind}_{step}": overlay_if(centred(texture, size, [0, 0], color, alpha), f"§m§{kind}§{step}§r")}
      for kind, (texture, color, size, alphas) in enumerate(MARKS) for step, alpha in enumerate(alphas)],
]}


# Our crosshair instead of the vanilla one, which the server hides (HudDriver.cpp): that one inverts the colour behind it, so
# it is lost in front of grey. Four pixels of the picture are one of the interface.
def crosshair_picture(gap=6, length=12, width=2, rim=1, size=64):
    """Four bars around an empty centre, in pixels of the picture: where they begin, how long and wide they are."""
    picture = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw, centre = ImageDraw.Draw(picture), size // 2
    for more, color in ((rim, (0, 0, 0, 210)), (0, (60, 255, 90, 255))):
        near, far, half = gap - more, gap + length + more, width // 2 + more
        for sign in (1, -1):
            a, b = sorted((centre + sign * near, centre + sign * far))
            draw.rectangle([a, centre - half, b - 1, centre + half - 1], fill=color)
            draw.rectangle([centre - half, a, centre + half - 1, b - 1], fill=color)
    return picture


CROSSHAIR_MARKER = "§q§0§r"
crosshair_picture().save(RP / "textures" / "ui" / "xbf_crosshair.png", optimize=True)
CROSSHAIR = overlay_if({**centred("xbf_crosshair", 16, [0, 19], WHITE, 1), "layer": 32}, CROSSHAIR_MARKER)

hud = (SCRATCH / "hud_resolved.json").read_text(encoding="utf-8")

# a) hide the plain title (text + background) while the top bar payload is shown
old_bg = '''              "title_background": {
                "ignored": false,
                "type": "image",
                "size": [ "100%sm + 4px", "100%sm + 2px" ],
                "texture": "textures/ui/hud_tip_text_background",
                "alpha": "@hud.anim_title_background_alpha_in"
              }'''
new_bg = '''              "title_background": {
                "ignored": false,
                "type": "image",
                "size": [ "100%sm + 4px", "100%sm + 2px" ],
                "texture": "textures/ui/hud_tip_text_background",
                "alpha": "@hud.anim_title_background_alpha_in",
                "property_bag": { "#xt": "" },
                "bindings": [
                  { "binding_name": "#hud_title_text_string", "binding_name_override": "#xt", "binding_type": "global" },
                  { "binding_type": "view", "source_property_name": "(not (('%.7s' * #xt) = 'xbfhud:'))", "target_property_name": "#visible" }
                ]
              }'''
assert hud.count(old_bg) == 1, "title_background not found"
hud = hud.replace(old_bg, new_bg)

old_title_binding = '''                "offset": [ 3, 1 ],
                "bindings": [
                  {
                    "binding_name": "#hud_title_text_string",
                    "binding_name_override": "#text",
                    "binding_type": "global"
                  }
                ]'''
new_title_binding = '''                "offset": [ 3, 1 ],
                "bindings": [
                  {
                    "binding_name": "#hud_title_text_string",
                    "binding_name_override": "#text",
                    "binding_type": "global"
                  },
                  { "binding_type": "view", "source_property_name": "(not (('%.7s' * #text) = 'xbfhud:'))", "target_property_name": "#visible" }
                ]'''
assert hud.count(old_title_binding) == 1, "title label binding not found"
hud = hud.replace(old_title_binding, new_title_binding)

old_subtitle_binding = '''                "bindings": [
                  {
                    "binding_name": "#hud_subtitle_text_string",
                    "binding_name_override": "#text",
                    "binding_type": "global"
                  }
                ]'''
assert hud.count(old_subtitle_binding) == 1, "subtitle label binding not found"
hud = hud.replace(old_subtitle_binding, old_subtitle_binding.replace("""
                  }
                ]""", f"""
                  }},
                  {{ "binding_type": "view", "source_property_name": "((#text - '{WATCH_MARKER}') = #text)", "target_property_name": "#visible" }}
                ]"""))

# b) everything of ours that a title or subtitle controls: a panel of its own that is always there, beside the title and not
#    in it. The game makes the title's control with a factory; as part of it, more than 400 controls would be made again with
#    every title, several times a second. The offset, the layer and the alpha are those of the title, which the parts reckon with.
HUD_PARTS = ("xbf_scope", "xbf_watch", "xbf_crosshair", "xbf_hit_marker", "xbf_top_bar", "xbf_minimap", "xbf_c4_progress", "xbf_c4_own")
XBF_HUD = {"type": "panel", "size": ["100%", "100%"], "offset": [0, -19], "layer": 1, "alpha": 1, "propagate_alpha": True,
           "controls": [{f"{part}@hud.{part}": {}} for part in HUD_PARTS]}

old_area = '''              "hud_title_text": "hud_title_text@hud.hud_title_text"
            }
          }
        }
      },'''
assert hud.count(old_area) == 1, "hud_title_text_area not found"
hud = hud.replace(old_area, old_area + '''
      { "xbf_hud@hud.xbf_hud": {} },''')

# c) define the top bar and minimap controls in the hud namespace
def hud_control(control):
    text = json.dumps(control, indent=2, ensure_ascii=False)
    return "\n".join("  " + line for line in text.splitlines()).lstrip()


anchor = '''  "hud_title_text": {'''
assert hud.count(anchor) == 1
hud = hud.replace(anchor, '''  // XBlockFire top bar: rendered from the "xbfhud:" title payload (see ui/hud/components/TopBar.cpp).
  "xbf_top_bar": ''' + hud_control(TOP_BAR) + ''',

  // Minimap at the top left: the part of the same payload after the top bar (see ui/hud/components/Minimap.h).
  "xbf_minimap": ''' + hud_control(MINIMAP) + ''',

  // Scope overlay of the SSG 08 (see weapon/systems/gun/ScopeSystem.h).
  "xbf_scope": ''' + hud_control(SCOPE) + ''',

  // Who killed the player, and whom the dead are watching (see ui/hud/components/WatchHud.h); and the notices before and
  // between the rounds.
  "xbf_watch": ''' + hud_control(WATCH) + ''',

  // How far a teammate is with planting or defusing (see ui/hud/components/C4Progress.h).
  "xbf_c4_progress": ''' + hud_control(C4_PROGRESS) + ''',

  // The player's own planting or defusing, in the box of the watching bar.
  "xbf_c4_own": ''' + hud_control(C4_OWN) + ''',

  // The crosshair (see ui/hud/drivers/HudDriver.h).
  "xbf_crosshair": ''' + hud_control(CROSSHAIR) + ''',

  // Marks of a hit or a kill at the crosshair (see ui/hud/components/HitMarker.h).
  "xbf_hit_marker": ''' + hud_control(HIT_MARKER) + ''',

  // All of these, a child of the root panel.
  "xbf_hud": ''' + hud_control(XBF_HUD) + ''',

''' + anchor)
# A name of our own: a control with a vanilla name is merged with the vanilla one, whose "orientation" does not suit a panel.
# The offset was the only other thing that came from there.
hud = hud.replace(anchor, '''  "xbf_title_text": {
    "offset": [ 0, -19 ],''')
assert hud.count('"hud_title_text@hud.hud_title_text"') == 1
hud = hud.replace('"hud_title_text@hud.hud_title_text"', '"hud_title_text@hud.xbf_title_text"')

# d) a dark box behind the Chinese notices above the hotbar, not behind the ammunition and the reload progress. The game
#    makes the control with a variable for its text, so the plugin puts a hidden marker of format codes in front (HudDriver.h):
#    1 = behind the whole text, 2 = behind all but its last line, which is the ammunition below the invincibility. A child of
#    the label, so as big as the text; it fades with it.
def actionbar_box(marker, **place):
    return {"type": "image", "texture": "textures/ui/Black", "keep_ratio": False, "layer": -1,
            "alpha": "@hud.xbf_anim_actionbar_box_alpha_out",
            "visible": f"(not (($actionbar_text - '{marker}') = $actionbar_text))", **place}


HINT_ALL, HINT_ABOVE_LAST = "§t§1§r", "§t§2§r"
ACTIONBAR_BOXES = [
    {"xbf_box": actionbar_box(HINT_ALL, size=["100% + 12px", "100% + 5px"], anchor_from="center", anchor_to="center")},
    # a line of text is 10 px
    {"xbf_box_above": actionbar_box(HINT_ABOVE_LAST, size=["100% + 12px", "100% - 8px"], anchor_from="top_middle",
                                    anchor_to="top_middle", offset=[0, -2])},
]
old_actionbar = '''          "alpha": "@hud.anim_actionbar_text_alpha_out"
        }'''
assert hud.count(old_actionbar) == 1, "actionbar label not found"
hud = hud.replace(old_actionbar, '''          "alpha": "@hud.anim_actionbar_text_alpha_out",
          "controls": ''' + json.dumps(ACTIONBAR_BOXES, ensure_ascii=False) + '''
        }''')
old_fade = '''  "anim_actionbar_text_background_alpha_out": {'''
assert hud.count(old_fade) == 1, "actionbar animations not found"
# the fade of the text, from the alpha of the box; the text's own one destroys the whole control
hud = hud.replace(old_fade, '''  "xbf_anim_actionbar_box_alpha_out": {
    "anim_type": "alpha",
    "easing": "in_expo",
    "duration": 3,
    "from": 0.6,
    "to": 0
  },

''' + old_fade)

# e) kill feed: the boss bar's name, one line per kill, at the top right without the bar
#    (the game shows no real boss bar; text from KillFeed.cpp). Not the smooth font: it sets Chinese characters on the
#    baseline of the Latin ones, so they stick out above the names; in the default font both have the same height.
old_boss = '''    "size": [ 182, 20 ],
    "anchor_from": "top_middle",
    "anchor_to": "top_middle",
    "$progress_bar_collection": "boss_bars",
    "controls": [
      {
        "boss_name@boss_name_panel": {}
      },
      {
        "progress_bar_for_collections@common.progress_bar_for_collections": {
          "offset": [ 0, 10 ]
        }
      }
    ],'''
FEED_LINES = 5    # KillFeed.cpp MAX_LINES
FEED_LEVELS = 10  # KillFeed.cpp FADE_STEPS: 0 = solid, 9 = nearly gone
FEED_BOX, FEED_OWN = 0.5, 0.45  # how solid the black box is, and the colour on top of it on lines about the viewer
FEED_OWN_COLOR = [0.62, 0.62, 0.62]
FEED_TOP, FEED_ROW = 52, 13  # px; a line of text is 10 px, but the icons are higher than the letters
FEED_NAME = {"binding_name": "#bossName", "binding_type": "collection", "binding_collection_name": "boss_bars"}


def feed_if(marker):
    """Visible while the text holds the marker."""
    return [FEED_NAME, {"binding_type": "view", "target_property_name": "#visible",
                        "source_property_name": f"(not ((#bossName - '{marker}') = #bossName))"}]


def feed_level_marker(index, level):
    """Hidden in the text: there is a line `index`, at this step of its fade (KillFeed.cpp markers)."""
    return f"§1§{index}§{level}§r"


def feed_own_marker(index):
    """Hidden in the text: line `index` is about the viewer (KillFeed.cpp markers)."""
    return f"§a§{index}§r"


def feed_alpha(alpha, level):
    return round(alpha * (1 - level / FEED_LEVELS), 3)


def feed_label(text, alpha, **more):
    return {"type": "label", "anchor_from": "top_right", "anchor_to": "top_right", "text": text, "color": [1, 1, 1],
            "font_type": "default", "shadow": True, "localize": False, "text_alignment": "right", "layer": 3, "alpha": alpha, "locked_alpha": alpha, **more}


def feed_row(index, level):
    """One line at one step of its fade. JSON UI cannot cut a line out of the text: the row holds the whole text, moved up to
    its line, and clips the others. The empty lines that KillFeed.cpp puts between them give the icons room."""

    def box(texture, alpha, layer, **more):
        return {"type": "image", "texture": texture, "keep_ratio": False, "size": ["100%", "100%"], "layer": layer,
                "alpha": feed_alpha(alpha, level), **more}

    text = feed_label("#bossName", feed_alpha(1, level), offset=[-4, f"-{index * 200}%" if index else 0], bindings=[FEED_NAME])
    return {"type": "panel", "size": ["100%", "100%"], "clips_children": True, "bindings": feed_if(feed_level_marker(index, level)),
            "controls": [
                {"box": box("textures/ui/Black", FEED_BOX, 1)},
                {"own": box(WHITE_TEX, FEED_OWN, 2, color=FEED_OWN_COLOR, bindings=feed_if(feed_own_marker(index)))},
                {"content": {"type": "panel", "size": ["100%", "100%"], "offset": [0, 2], "controls": [
                    # not seen: makes its neighbour as high as one line of text, which the offset of the text counts in
                    {"ruler": feed_label("0", 0.0)},
                    {"line": {"type": "panel", "size": ["100%", "100%sm"], "anchor_from": "top_right", "anchor_to": "top_right",
                              "controls": [{"text": text}]}},
                ]}},
            ]}


FEED_ROWS = [{f"row_{index}": {"type": "panel", "size": ["100%", FEED_ROW], "controls": [
    {f"level_{level}": feed_row(index, level)} for level in range(FEED_LEVELS)]}} for index in range(FEED_LINES)]

new_boss = '''    "size": [ 240, 44 ],
    "anchor_from": "top_right",
    "anchor_to": "top_right",
    "controls": [
      {
        "xbf_kill_feed": {
          "type": "panel",
          "size": [ "100%cm", "100%cm" ],
          "anchor_from": "top_right",
          "anchor_to": "top_right",
          "layer": 31,
          "controls": [
            {
              "rows": {
                "type": "stack_panel",
                "orientation": "vertical",
                "size": [ "100%sm + 8px", ''' + str(FEED_LINES * FEED_ROW) + ''' ],
                "anchor_from": "top_right",
                "anchor_to": "top_right",
                "controls": ''' + json.dumps(FEED_ROWS, ensure_ascii=False) + '''
              }
            },
            {
              // not seen, only measured: the rows are as wide as the longest line
              "size": ''' + json.dumps(feed_label("#bossName", 0.0, bindings=[FEED_NAME]), ensure_ascii=False) + '''
            }
          ]
        }
      }
    ],'''
assert hud.count(old_boss) == 1, "boss_health_panel not found"
hud = hud.replace(old_boss, new_boss)
old_grid = '''    "collection_name": "boss_bars",
    "anchor_to": "top_middle",
    "anchor_from": "top_middle",
    "size": [ 182, "30%" ],'''
new_grid = '''    "collection_name": "boss_bars",
    "anchor_to": "top_right",
    "anchor_from": "top_right",
    "size": [ 240, "30%" ],'''
assert hud.count(old_grid) == 1, "boss_health_grid not found"
hud = hud.replace(old_grid, new_grid)
old_pos = '''                    "boss_health_grid@boss_health_grid": {
                      "offset": [ 0, 2 ]'''
assert hud.count(old_pos) == 1, "boss grid position not found"
# below the top bar (y 24-52), whose right side a long line would cover on small GUI sizes; five lines end
# 117 px from the top. The sidebar (Sidebar.cpp) is in the corner below, far from them, and 88 px wide: beside the hotbar,
# which is 182, from a screen of 366 px on. On a touch screen the hotbar is wider and the screen may be narrower: above it.
# The hints for a controller come from the same corner: above the sidebar, which is up to 64 px high.
hud = hud.replace(old_pos, old_pos.replace("[ 0, 2 ]", f"[ -4, {FEED_TOP} ]"))
old_sidebar = '''        "sidebar@scoreboard.scoreboard_sidebar": {
'''
assert hud.count(old_sidebar) == 1, "sidebar not found"
hud = hud.replace(old_sidebar, old_sidebar + '''          "anchor_from": "bottom_right",
          "anchor_to": "bottom_right",
          "$xbf_offset|default": [ -4, -4 ],
          "variables": [ { "requires": "$touch", "$xbf_offset": [ -4, -28 ] } ],
          "offset": "$xbf_offset",
''')
old_hints = '"right_helpers@hud.right_helpers": {}'
assert hud.count(old_hints) == 1, "right_helpers not found"
hud = hud.replace(old_hints, '"right_helpers@hud.right_helpers": { "offset": [ 0, -72 ] }')

(RP / "ui" / "hud_screen.json").write_text(hud, encoding="utf-8", newline="\n")

# ---------------------------------------------------------------------------------------------------------------
# 2. Team outline / x-ray
#    odd marks  = occluded -> silhouette drawn through walls
#    even marks = visible  -> inverted-hull outline
#    1, 2 teammate   3, 4 attacker, for spectators   5, 6 defender, for spectators   (markFor() in TeamXray.h)
# ---------------------------------------------------------------------------------------------------------------
XRAY_COLORS = {  # in the order of the marks: silhouette, outline
    "ally": ((60, 235, 90, 150), (70, 255, 100, 255)),
    "attacker": ((255, 170, 0, 150), (255, 185, 30, 255)),
    "defender": ((40, 170, 255, 150), (70, 195, 255, 255)),
}
XRAY_INDEX = "math.floor((query.mark_variant - 1) / 2)"
FLASH_LEVELS = 4  # FlashGlow::LEVELS

dump(RP / "materials" / "entity.material", {
    "materials": {
        "version": "1.0.0",
        # silhouette through walls
        "xbf_xray_always:entity_alphablend": {
            "+states": ["DisableDepthWrite"],
            "-states": ["DisableCulling"],
            "depthFunc": "Always",
        },
        # inverted hull: only the back faces of the inflated model are drawn -> a rim around the body
        "xbf_outline:entity_alphatest": {
            "+states": ["InvertCulling"],
            "-states": ["DisableCulling"],
        },
        # white light around a flashed head: blended, hidden by walls like the player
        # the outline of a gun on the ground where it fades out with the distance (gen_dropped_gun.py)
        "xbf_outline_fade:entity_alphablend": {
            "+states": ["InvertCulling", "DisableDepthWrite"],
            "-states": ["DisableCulling"],
        },
        "xbf_flash:entity_alphablend": {
            "+states": ["DisableDepthWrite"],
            "-states": ["DisableCulling"],
        },
    }
})

dump(RP / "render_controllers" / "xbf_xray.render_controllers.json", {
    "format_version": "1.8.0",
    "render_controllers": {
        "controller.render.player.xbf_xray": {
            "arrays": {"textures": {"Array.colors": [f"Texture.xbf_{who}_xray" for who in XRAY_COLORS]}},
            "geometry": "Geometry.default",
            "materials": [{"*": "Material.xbf_xray_always"}],
            "textures": [f"Array.colors[{XRAY_INDEX}]"],
            "part_visibility": [{"*": True}],
        },
        "controller.render.player.xbf_outline": {
            "arrays": {"textures": {"Array.colors": [f"Texture.xbf_{who}_outline" for who in XRAY_COLORS]}},
            "geometry": "Geometry.xbf_outline",
            "materials": [{"*": "Material.xbf_outline"}],
            "textures": [f"Array.colors[{XRAY_INDEX}]"],
        },
        # flashed player (FlashGlow.cpp): one texture per brightness level, unaffected by the light of the place
        "controller.render.player.xbf_flash": {
            "arrays": {"textures": {"Array.levels": [f"Texture.xbf_flash_{i}" for i in range(1, FLASH_LEVELS + 1)]}},
            "geometry": "Geometry.xbf_flash",
            "materials": [{"*": "Material.xbf_flash"}],
            "textures": [f"Array.levels[math.clamp(query.property('player:flash_glow') - 1, 0, {FLASH_LEVELS - 1})]"],
            "ignore_lighting": True,
        },
        # C4 seen through walls (attackers and spectators): an orange frame around it, not the C4 itself
        "controller.render.xbf_c4_xray": {
            "geometry": "Geometry.xbf_frame",
            "materials": [{"*": "Material.xbf_xray"}],
            "textures": ["Texture.xbf_c4_xray"],
            "part_visibility": [{"*": True}],
        },
    },
})

# Outline geometry: the player's bone hierarchy (so every player animation moves it), cubes inflated past the
# outer skin layer and worn armour (armour inflate is up to 1.0).
INFLATE = 1.15
bones = [
    {"name": "root", "pivot": [0, 0, 0]},
    {"name": "waist", "parent": "root", "pivot": [0, 12, 0]},
    {"name": "body", "parent": "waist", "pivot": [0, 24, 0],
     "cubes": [{"origin": [-4, 12, -2], "size": [8, 12, 4], "uv": [0, 0], "inflate": INFLATE}]},
    {"name": "head", "parent": "body", "pivot": [0, 24, 0],
     "cubes": [{"origin": [-4, 24, -4], "size": [8, 8, 8], "uv": [0, 0], "inflate": INFLATE}]},
    {"name": "rightArm", "parent": "body", "pivot": [-5, 22, 0],
     "cubes": [{"origin": [-8, 12, -2], "size": [4, 12, 4], "uv": [0, 0], "inflate": INFLATE}]},
    {"name": "leftArm", "parent": "body", "pivot": [5, 22, 0],
     "cubes": [{"origin": [4, 12, -2], "size": [4, 12, 4], "uv": [0, 0], "inflate": INFLATE}]},
    # Without cubes: first-person animations ask for these pivots, and a missing bone counts as [0, 0, 0].
    {"name": "rightItem", "parent": "rightArm", "pivot": [-6, 15, 1]},
    {"name": "leftItem", "parent": "leftArm", "pivot": [6, 15, 1]},
    {"name": "rightLeg", "parent": "root", "pivot": [-1.9, 12, 0],
     "cubes": [{"origin": [-3.9, 0, -2], "size": [4, 12, 4], "uv": [0, 0], "inflate": INFLATE}]},
    {"name": "leftLeg", "parent": "root", "pivot": [1.9, 12, 0],
     "cubes": [{"origin": [-0.1, 0, -2], "size": [4, 12, 4], "uv": [0, 0], "inflate": INFLATE}]},
]
dump(RP / "models" / "entity" / "xbf_outline.geo.json", {
    "format_version": "1.12.0",
    "minecraft:geometry": [{
        "description": {
            "identifier": "geometry.xbf_outline",
            "texture_width": 64, "texture_height": 64,
            "visible_bounds_width": 2, "visible_bounds_height": 3, "visible_bounds_offset": [0, 1.5, 0],
        },
        "bones": bones,
    }],
})

# Flash glow: a bright shell over the head (past helmets) and a wide faint one around it, on the same bones.
flash_bones = [{k: v for k, v in b.items() if k != "cubes"} for b in bones if not b["name"].endswith("Leg")]
next(b for b in flash_bones if b["name"] == "head")["cubes"] = [
    {"origin": [-4, 24, -4], "size": [8, 8, 8], "uv": [0, 0], "inflate": 1.3},
    {"origin": [-4, 24, -4], "size": [8, 8, 8], "uv": [0, 32], "inflate": 2.8},
]
dump(RP / "models" / "entity" / "xbf_flash.geo.json", {
    "format_version": "1.12.0",
    "minecraft:geometry": [{
        "description": {
            "identifier": "geometry.xbf_flash",
            "texture_width": 64, "texture_height": 64,
            "visible_bounds_width": 2, "visible_bounds_height": 3, "visible_bounds_offset": [0, 1.5, 0],
        },
        "bones": flash_bones,
    }],
})
flash_dir = RP / "textures" / "entity" / "xbf_flash"
flash_dir.mkdir(parents=True, exist_ok=True)
for i in range(1, FLASH_LEVELS + 1):
    glow = Image.new("RGBA", (64, 64), (255, 255, 255, round(235 * i / FLASH_LEVELS)))
    glow.paste((255, 255, 255, round(105 * i / FLASH_LEVELS)), (0, 32, 64, 64))
    glow.save(flash_dir / f"level_{i}.png")

tex_dir = RP / "textures" / "entity" / "xbf_xray"
tex_dir.mkdir(parents=True, exist_ok=True)
for who, (silhouette, outline) in XRAY_COLORS.items():
    Image.new("RGBA", (64, 64), silhouette).save(tex_dir / f"{who}.png")
    Image.new("RGBA", (64, 64), outline).save(tex_dir / f"{who}_outline.png")
Image.new("RGBA", (32, 32), (255, 140, 30, 255)).save(tex_dir / "c4.png")

# Overhead tags (OverheadTags.cpp): a health bar and the C4 icon above the head, always there and through walls. Not a name
# tag: the client shows those only while the crosshair is on the player, whatever the server says to a single viewer.
# query.variant = the health in percent, 1-100, plus TAG_C4 with the C4; 0 = no tag, as for every enemy.
TAG_C4 = 1000
TAG_HEALTH = f"math.mod(query.variant, {TAG_C4})"
TAG_COLORS = {"high": (70, 225, 80), "medium": (255, 205, 40), "low": (240, 60, 45)}  # above 50 %, above 25 %, below
TAG_Y = 40  # of the lower edge, in pixels of the model: the head ends at 32, the name is in between
BAR_WIDTH, BAR_HEIGHT, BAR_FRAME = 16, 2, 0.5


def tag_plane(x, y, width, height, u, v, size):
    """A plane that is seen from both sides; `u`, `v`, `size`: the square of the texture on it."""
    face = {"uv": [u, v], "uv_size": [size, size]}
    return {"origin": [x, y, 0], "size": [width, height, 0], "uv": {"north": face, "south": face}}


# Nothing lies on top of anything else: without depth the order would be left to chance. Plain colours are 4 x 4 squares, of
# which only the middle is used.
half, top = BAR_WIDTH / 2, TAG_Y + BAR_FRAME + BAR_HEIGHT
frame_width = BAR_WIDTH + 2 * BAR_FRAME
dump(RP / "models" / "entity" / "xbf_tag.geo.json", {
    "format_version": "1.12.0",
    "minecraft:geometry": [{
        "description": {
            "identifier": "geometry.xbf_tag",
            "texture_width": 32, "texture_height": 32,
            "visible_bounds_width": 12, "visible_bounds_height": 12, "visible_bounds_offset": [0, 3, 0],
        },
        "bones": [
            {"name": "xbf_tag", "pivot": [0, TAG_Y, 0], "cubes": [
                tag_plane(-half - BAR_FRAME, TAG_Y, frame_width, BAR_FRAME, 1, 17, 2),
                tag_plane(-half - BAR_FRAME, top, frame_width, BAR_FRAME, 1, 17, 2),
                tag_plane(-half - BAR_FRAME, TAG_Y + BAR_FRAME, BAR_FRAME, BAR_HEIGHT, 1, 17, 2),
                tag_plane(half, TAG_Y + BAR_FRAME, BAR_FRAME, BAR_HEIGHT, 1, 17, 2),
            ]},
            # The viewer sees the back (+z), where +x is on the left: the bar gets shorter towards the left.
            {"name": "xbf_tag_health", "parent": "xbf_tag", "pivot": [half, TAG_Y, 0],
             "cubes": [tag_plane(-half, TAG_Y + BAR_FRAME, BAR_WIDTH, BAR_HEIGHT, 5, 17, 2)]},
            {"name": "xbf_tag_lost", "parent": "xbf_tag", "pivot": [-half, TAG_Y, 0],
             "cubes": [tag_plane(-half, TAG_Y + BAR_FRAME, BAR_WIDTH, BAR_HEIGHT, 9, 17, 2)]},
            {"name": "xbf_tag_c4", "parent": "xbf_tag", "pivot": [0, TAG_Y, 0],
             "cubes": [tag_plane(-4, top + BAR_FRAME + 0.5, 8, 8, 0, 0, 16)]},
        ],
    }],
})
tag_dir = RP / "textures" / "entity" / "xbf_tag"
tag_dir.mkdir(parents=True, exist_ok=True)
for name, color in TAG_COLORS.items():
    tag = Image.new("RGBA", (32, 32), (0, 0, 0, 0))
    tag.paste(Image.open(RP / "font" / "glyph_E2.png").convert("RGBA").crop((0, 0, 16, 16)), (0, 0))  # C4, gen_glyphs.py
    tag.paste((15, 15, 18, 255), (0, 16, 4, 20))
    tag.paste((*color, 255), (4, 16, 8, 20))
    tag.paste((60, 60, 66, 255), (8, 16, 12, 20))
    tag.save(tag_dir / f"{name}.png")
dump(RP / "render_controllers" / "xbf_tag.render_controllers.json", {
    "format_version": "1.8.0",
    "render_controllers": {
        "controller.render.player.xbf_tag": {
            "arrays": {"textures": {"Array.health": [f"Texture.xbf_tag_{name}" for name in TAG_COLORS]}},
            "geometry": "Geometry.xbf_tag",
            "materials": [{"*": "Material.xbf_xray_always"}],
            "textures": [f"Array.health[{TAG_HEALTH} > 50 ? 0 : ({TAG_HEALTH} > 25 ? 1 : 2)]"],
            "part_visibility": [{"*": True}, {"xbf_tag_c4": f"query.variant > {TAG_C4}"}],
            "ignore_lighting": True,
        },
    },
})
dump(RP / "animations" / "xbf_tag.animation.json", {
    "format_version": "1.10.0",
    "animations": {
        "animation.xbf.tag": {"loop": True, "bones": {
            # As vanilla's animation.actor.billboard, without the turn of the body. Grows with the
            # distance, but slower: twice the size at 64 blocks, where it is still a quarter of what it is on the screen at 8.
            "xbf_tag": {
                "rotation": ["query.camera_rotation(0)", "query.camera_rotation(1) - query.body_y_rotation", 0],
                "scale": "math.clamp(math.sqrt(query.distance_from_camera / 16), 1, 3)",
            },
            "xbf_tag_health": {"scale": [f"{TAG_HEALTH} / 100", 1, 1]},
            "xbf_tag_lost": {"scale": [f"1 - {TAG_HEALTH} / 100", 1, 1]},
        }},
    },
})

# player.entity.json = vanilla 26.60 + the x-ray / outline additions
player = json.loads((SCRATCH / "vp2660.json").read_text(encoding="utf-8"))
desc = player["minecraft:client_entity"]["description"]
desc["materials"]["xbf_xray_always"] = "xbf_xray_always"
desc["materials"]["xbf_outline"] = "xbf_outline"
for who in XRAY_COLORS:
    desc["textures"][f"xbf_{who}_xray"] = f"textures/entity/xbf_xray/{who}"
    desc["textures"][f"xbf_{who}_outline"] = f"textures/entity/xbf_xray/{who}_outline"
desc["geometry"]["xbf_outline"] = "geometry.xbf_outline"
desc["materials"]["xbf_flash"] = "xbf_flash"
desc["geometry"]["xbf_flash"] = "geometry.xbf_flash"
for i in range(1, FLASH_LEVELS + 1):
    desc["textures"][f"xbf_flash_{i}"] = f"textures/entity/xbf_flash/level_{i}"


def marked(first):
    return "(" + " || ".join(f"query.mark_variant == {first + 2 * i}" for i in range(len(XRAY_COLORS))) + ")"


third_person = "!variable.is_first_person && !variable.map_face_icon && !query.is_spectator"
desc["render_controllers"].append({"controller.render.player.xbf_xray": f"{third_person} && {marked(1)}"})
desc["render_controllers"].append({"controller.render.player.xbf_outline": f"{third_person} && {marked(2)}"})
desc["geometry"]["xbf_tag"] = "geometry.xbf_tag"
for name in TAG_COLORS:
    desc["textures"][f"xbf_tag_{name}"] = f"textures/entity/xbf_tag/{name}"
desc["animations"]["xbf_tag"] = "animation.xbf.tag"
desc["scripts"]["animate"].append({"xbf_tag": "variable.xbf_in_world && query.variant > 0"})
desc["render_controllers"].append(
    {"controller.render.player.xbf_tag": f"{third_person} && variable.xbf_in_world && query.variant > 0"})
desc["render_controllers"].append({"controller.render.player.xbf_flash": f"{third_person} && variable.xbf_in_world && query.property('player:flash_glow') > 0"})

# Client-predicted gun fire (see src/xbf/game/combat/weapon/systems/gun/FirePrediction.h): the shooter's own client
# plays the fire sound for the first shot the moment the trigger is pressed. player:predict_gun (server-synced enum)
# names the gun a press would really fire now, or "none"; timing mirrors GunConfigs (fire mode / rate; 1 here = 50 ms).
GUNS = {  # id: (mode, fire rate in 50 ms)   mode: auto | semi | release
    "glock17": ("server", 1.6), "deagle": ("server", 3.6), "ak47": ("auto", 3), "m4a4": ("auto", 2.4),
    "awp": ("release", 20), "p90": ("auto", 1.6), "sg200": ("semi", 16),
    "ump45": ("auto", 2.8), "skorpion": ("auto", 2.4), "m249": ("auto", 2.2),
    "usp_s": ("server", 1.6), "mdr": ("server", 7), "sawed_off": ("server", 6), "ssg08": ("release", 18),
}


GUN_ITEMS = {"awp": "minecraft:spyglass"}  # all others: xblockfire:<id> (item ids: GunConfigs.cpp)


def holding(*guns):
    items = (GUN_ITEMS.get(g, f"xblockfire:{g}") for g in guns)
    return "query.is_item_name_any('slot.weapon.mainhand', 0, " + ", ".join(f"'{item}'" for item in items) + ")"


desc.setdefault("sound_effects", {})
for g in (g for g, (mode, _) in GUNS.items() if mode in ("auto", "semi")):  # the predicted ones
    desc["sound_effects"][f"xbf_fire_{g}"] = f"xblockfire.fire.{g}"
desc["animations"]["xbf_predicted_fire"] = "controller.animation.xbf.predicted_fire"
# The same player is also rendered as the HUD paper doll (shown while sneaking / sprinting), the inventory model and
# the map icon, each running the animation controllers again: only the real local player predicts, otherwise the
# predicted shot is heard twice. variable.is_paperdoll did not exclude the paper doll in game; query.is_in_ui does
# (MCPE-186553: 1.0 for the paper doll and the inventory).
desc["scripts"]["animate"].append(
    {"xbf_predicted_fire": "variable.xbf_in_world && query.is_local_player"})
# Third person: the arms of a player with a knife, and one slash per swing (player:shot_seq, KnifeSystem.cpp). First person:
# gen_gun_anim.py. Late in the list, as it replaces the pose built before it.
KNIFE_HELD = "query.is_item_name_any('slot.weapon.mainhand', 0, 'xblockfire:knife')"
desc["animations"]["xbf_knife_controller"] = "controller.animation.xbf.knife_arms"
for name in ("knife_hold", "knife_slash_a", "knife_slash_b"):
    desc["animations"][f"xbf_{name}"] = f"animation.xbf.{name}"
desc["scripts"]["animate"].append(
    {"xbf_knife_controller": "!variable.is_first_person && !variable.map_face_icon && !variable.is_paperdoll"})
# Third person: both arms level while a gun is held, following the view up and down. The guns' tpp_hold poses lie along the
# arm with the sights towards its front, so they need nothing. Last in the list, as it replaces the pose built before it.
desc["animations"]["xbf_gun_hold_controller"] = "controller.animation.xbf.gun_hold"
desc["animations"]["xbf_gun_hold"] = "animation.xbf.gun_hold"
desc["scripts"]["animate"].append(
    {"xbf_gun_hold_controller": "!variable.is_first_person && !variable.map_face_icon && !variable.is_paperdoll"})
desc["animations"]["xbf_gun_lowered"] = "animation.xbf.gun_lowered"
# Third person: pulling the pin and throwing a grenade, also last. First person: gen_gun_anim.py.
desc["animations"]["xbf_grenade_controller"] = "controller.animation.xbf.grenade_arms"
for name in ("free_arms", "grenade_pull", "grenade_pull_low", "grenade_throw", "grenade_throw_low"):
    desc["animations"][f"xbf_{name}"] = f"animation.xbf.{name}"
desc["scripts"]["animate"].append(
    {"xbf_grenade_controller": "!variable.is_first_person && !variable.map_face_icon && !variable.is_paperdoll"})
# Every shot (player:shot_seq, GunAnimations.cpp) kicks the muzzle up by variable.xbf_kick degrees: up in 0.03 s, then back,
# slower for the guns that kick more. The sizes are close to the first-person ones (FIRE in gen_gun_anim.py).
KICKS = {13: ("awp", "ssg08", "sg200", "sawed_off"), 8: ("glock17", "deagle", "usp_s", "skorpion")}  # all others: 5
kick_size = "5.0"
for size, guns in KICKS.items():
    kick_size = holding(*guns) + f" ? {size}.0 : ({kick_size})"
desc["scripts"]["initialize"] += ["variable.xbf_shot_seen = -1.0;", "variable.xbf_shot_time = -10.0;", "variable.xbf_swing_time = -10.0;",
                                 "variable.xbf_swing_age = 10.0;", "variable.xbf_kick = 0.0;",
                                 "variable.xbf_knife_was = 0.0;", "variable.xbf_swap_time = -10.0;"]
desc["scripts"]["pre_animation"] += [
    "variable.xbf_in_world ? {",
    # A count that comes right after switching between the knife and something else belongs to the weapon before; both need longer to raise.
    f"variable.xbf_knife_now = {KNIFE_HELD};",
    # not in the first frame of a player (xbf_shot_seen is still -1); the life time restarts on respawn
    "variable.xbf_swap_new = variable.xbf_shot_seen >= 0.0 && variable.xbf_knife_now != variable.xbf_knife_was;",
    "variable.xbf_swap_time = variable.xbf_swap_new ? query.life_time : (variable.xbf_swap_time > query.life_time ? -10.0 : variable.xbf_swap_time);",
    "variable.xbf_swing_time = (variable.xbf_swap_new || variable.xbf_swing_time > query.life_time) ? -10.0 : variable.xbf_swing_time;",
    "variable.xbf_knife_was = variable.xbf_knife_now;",
    "variable.xbf_shot_new = variable.xbf_shot_seen >= 0.0 && query.property('player:shot_seq') != variable.xbf_shot_seen "
    "&& query.life_time - variable.xbf_swap_time > 0.3;",
    "variable.xbf_swing_new = variable.xbf_shot_new && variable.xbf_knife_now;",  # the knife counts its swings the same way
    "variable.xbf_shot_time = (variable.xbf_shot_new && !variable.xbf_swing_new) ? query.life_time : variable.xbf_shot_time;",
    "variable.xbf_swing_time = variable.xbf_swing_new ? query.life_time : variable.xbf_swing_time;",
    "variable.xbf_swing_age = query.life_time - variable.xbf_swing_time;",
    "variable.xbf_shot_seen = query.property('player:shot_seq');",
    "variable.xbf_shot_age = query.life_time - variable.xbf_shot_time;",
    f"variable.xbf_kick_size = {kick_size};",
    "variable.xbf_kick = variable.xbf_kick_size * (variable.xbf_shot_age < 0.03 ? math.max(variable.xbf_shot_age, 0.0) / 0.03 "
    ": math.pow(math.clamp(1.0 - (variable.xbf_shot_age - 0.03) / (0.06 + 0.018 * variable.xbf_kick_size), 0.0, 1.0), 2.0));",
    "};",
]
# No vanilla arm swing: the client swings on every click, use and drop (Q), whatever is held. variable.attack_time (written by
# the engine each frame) drives all of these animations and the values derived from it below, so it is zeroed first. The
# knife has its own slashes (see above).
desc["scripts"]["pre_animation"].insert(0, "variable.attack_time = 0.0;")
# Not the paper doll, the inventory or the map: some of those have no player behind them, and the queries about items and
# properties are errors there.
desc["scripts"]["pre_animation"].insert(0, "variable.xbf_in_world = !(variable.is_paperdoll ?? 0.0) && "
                                           "!(variable.map_face_icon ?? 0.0) && !query.is_in_ui;")
# Asked for by the vanilla animations, which vp2660.json is older than. There are no spears in this game.
desc["scripts"]["initialize"] += ["variable.xbf_in_world = 0.0;", "variable.melee_spear_equipped = 0.0;"]
desc["scripts"]["pre_animation"] += [
    "variable.melee_spear_equipped = 0.0;",
    "variable.first_person_item_rotation_factor = variable.first_person_rotation_factor;",
]
# The hand in first person, and with it every gun, must be at the same place for everybody. Vanilla has two gaps:
# - empty_hand (the pose of the hand, also with an item in it) works out the place of the item from the pivots of the
#   player's model, and some clients read another geometry of this entity instead (MCPE-126660). Own copy with the result
#   for the normal model, which is the same with slim arms.
# - the correction for the arm height of the skin is part of the walk animation, which only runs with view bobbing on
#   (MCPE-129922).
# The other animations that always run in first person are unchanged copies of vanilla 1.26.60 under names of our own: a
# pack of the player that replaces the vanilla ones (low hands, "view models") would move the guns as well.
desc["animations"]["first_person_empty_hand"] = "animation.xbf.first_person_hand"
for name in ("base_pose", "walk", "swap_item", "breathing_bob"):
    desc["animations"][f"first_person_{name}"] = f"animation.xbf.first_person_{name}"
STEP = "query.walk_distance * 180.0"
desc["animations"]["xbf_arm_height"] = "animation.xbf.first_person_arm_height"
desc["scripts"]["animate"].append({"xbf_arm_height": "variable.is_first_person && !variable.bob_animation"})
arm_height = {side: [0, f"variable.short_arm_offset_{side} ?? 0.0", 0] for side in ("right", "left")}
dump(RP / "animations" / "xbf_first_person_hand.animation.json", {
    "format_version": "1.10.0",
    "animations": {
        "animation.xbf.first_person_hand": {"loop": True, "bones": {
            "rightarm": {"position": [13.5, -10.0, 12.0], "rotation": [
                "95.0 + variable.is_using_vr * 7.5", "-45.0 + variable.is_using_vr * 7.5", "115.0 + variable.is_using_vr * -2.5"]},
            "rightitem": {"position": [0.0, 0.0, -1.0]},
            "leftitem": {"position": [0.0, 0.0, -1.0]},
        }},
        "animation.xbf.first_person_arm_height": {"loop": True, "bones": {
            f"{side}arm": {"position": position} for side, position in arm_height.items()}},
        "animation.xbf.first_person_base_pose": {"loop": True, "bones": {
            "body": {"rotation": ["query.target_x_rotation", "query.target_y_rotation", 0.0]},
            "head": {"rotation": ["query.target_x_rotation", "query.target_y_rotation + 180", 0.0]},
        }},
        "animation.xbf.first_person_walk": {"loop": True, "bones": {
            f"{side}arm": {"position": [
                f"math.sin(-{STEP}) * variable.hand_bob * 9.75",
                f"-math.abs(math.cos(-{STEP})) * variable.hand_bob * 15.0 + variable.short_arm_offset_{side}", 0.0]}
            for side in ("left", "right")}},
        "animation.xbf.first_person_swap_item": {"loop": True, "bones": {
            "leftarm": {"position": [0.0, "(query.get_equipped_item_name('off_hand') == 'filled_map' || "
                                          "query.get_equipped_item_name('off_hand') == 'shield') ? 0.0 : "
                                          "-10.0 * (1.0 - context.player_offhand_arm_height)", 0.0]},
            "rightarm": {"position": [0.0, "-10.0 * (1.0 - variable.player_arm_height)", 0.0]},
        }},
        "animation.xbf.first_person_breathing_bob": {"loop": True, "override_previous_animation": False, "bones": {
            "rightitem": {"position": [0.0, "variable.bob_animation * math.sin(q.life_time * 45.0) * 0.5", 0.0]}}},
    },
})
dump(RP / "entity" / "player.entity.json", player)


def gun_is(g):
    return f"query.property('player:predict_gun') == '{g}'"


def shot_state(g, transitions):
    return {"sound_effects": [{"effect": f"xbf_fire_{g}"}], "transitions": transitions}


# Only the first shot of each press (AWP: the release) is predicted; later full-auto shots use the server's
# tick-exact sound. Like the server, which decides when the press arrives (PlayerUseItemEvent), the client decides on
# the frame the trigger goes down: player:predict_gun (published by FirePrediction.cpp, fire-rate cooldown included)
# names the gun then -> predicted shot; otherwise "held" until release, no prediction (a trigger held through the
# raise / reload / cooldown fires nothing on the server). Exception: the AWP arms on press whatever its state and fires
# on release once it can, so "held" still arms it. After a shot the state is kept for the fire rate and until release.
states = {"default": {"transitions": []}, "held": {"transitions": []}}
for g, (mode, rate) in GUNS.items():
    t = round(rate / 20, 3)
    if mode in ("release", "server"):  # snipers and quickly tapped guns: not predicted (FirePrediction publishes "none" for them)
        continue
    states["default"]["transitions"].append({f"{g}_fire": f"query.is_using_item && {gun_is(g)}"})
    states[f"{g}_fire"] = shot_state(g, [{"default": f"query.state_time >= {t} && !query.is_using_item"}])
states["default"]["transitions"].append({"held": "query.is_using_item"})
states["held"]["transitions"].append({"default": "!query.is_using_item"})

dump(RP / "animation_controllers" / "xbf_predicted_fire.animation_controllers.json", {
    "format_version": "1.10.0",
    "animation_controllers": {
        "controller.animation.xbf.predicted_fire": {"initial_state": "default", "states": states},
    },
})

# Which slash: odd = a, even = b. A swing starts one only while it is fresh, so none is played twice or left over; the slash lasts
# longer than that and shorter than the time between two swings.
KNIFE_SLASH_SECONDS = 0.7  # most of it is the way back, which the next swing may cut short
knife_ready = f"{KNIFE_HELD} && !query.is_sleeping && variable.swim_amount <= 0.0"
fresh_swing = "variable.xbf_swing_age >= 0.0 && variable.xbf_swing_age < 0.2 && math.mod(query.property('player:shot_seq'), 2.0)"
knife_swings = {"slash_a": f"{fresh_swing} > 0.5", "slash_b": f"{fresh_swing} < 0.5"}
dump(RP / "animation_controllers" / "xbf_knife_arms.animation_controllers.json", {
    "format_version": "1.10.0",
    "animation_controllers": {
        "controller.animation.xbf.knife_arms": {"initial_state": "default", "states": {
            "default": {"blend_transition": 0.15, "transitions": [{"hold": knife_ready}]},
            "leave": {"animations": ["xbf_knife_hold"], "blend_transition": 0.15, "transitions": [{"default": "1"}]},  # a slower fade out
            "hold": {"animations": ["xbf_knife_hold"], "blend_transition": 0.03,  # this is the fade into a slash
                     "transitions": [{"leave": f"!({knife_ready})"}, *({name: when} for name, when in knife_swings.items())]},
            **{name: {"animations": ["xbf_knife_hold", f"xbf_knife_{name}"], "blend_transition": 0.06, "transitions": [
                {"leave": f"!({knife_ready})"}, *({other: when} for other, when in knife_swings.items() if other != name),
                {"hold": f"query.state_time >= {KNIFE_SLASH_SECONDS}"}]} for name in knife_swings},
        }},
    },
})
# Arms as below at the grenades: x -90 = straight ahead, y below 0 = inwards. The item turns in the hand: x above 0 = the blade
# points along the arm. The slashes are given like the pose they start from and written as the difference to it.
KNIFE_POSE = {"rightArm": [-48, -14, 0], "leftArm": [-22, 14, 0], "rightItem": [0, 0, 0]}
# (seconds, rightArm, leftArm, rightItem); the hand comes a little after the arm, the other arm swings against it.
KNIFE_SLASHES = {
    "slash_a": [(0.04, [-122, 32, 0], [-14, 8, 0], [4, 0, 0]), (0.08, [-90, -10, 0], [-6, 16, 0], [36, 0, 0]),
                (0.13, [-50, -52, 0], [6, 24, 0], [62, 0, 0]), (0.19, [-36, -68, 0], [10, 26, 0], [54, 0, 0]),
                (0.28, [-34, -67, 0], [8, 25, 0], [42, 0, 0]), (0.40, [-37, -58, 0], [0, 22, 0], [30, 0, 0]),
                (0.51, [-42, -38, 0], [-11, 18, 0], [14, 0, 0]), (0.62, [-48.5, -13.5, 0], [-23, 13.5, 0], [-2, 0, 0])],
    "slash_b": [(0.04, [-50, -62, 0], [-18, 20, 0], [30, 0, 0]), (0.08, [-86, -18, 0], [-28, 12, 0], [58, 0, 0]),
                (0.13, [-114, 36, 0], [-40, 6, 0], [50, 0, 0]), (0.19, [-124, 52, 0], [-44, 4, 0], [30, 0, 0]),
                (0.28, [-122, 51, 0], [-43, 4.5, 0], [24, 0, 0]), (0.40, [-110, 40, 0], [-39, 6.5, 0], [17, 0, 0]),
                (0.51, [-82, 16, 0], [-31, 10.5, 0], [8, 0, 0]), (0.62, [-50, -12, 0], [-22.5, 13.8, 0], [-1, 0, 0])],
}


def knife_slash(keys):
    """The keys as differences to KNIFE_POSE, on a smooth curve through all of them."""
    bones = list(KNIFE_POSE)
    keys = [(0.0, *[0.0] * 9), *((t, *(a - b for bone, r in zip(bones, turns) for a, b in zip(r, KNIFE_POSE[bone]))) for t, *turns in keys),
            (KNIFE_SLASH_SECONDS, *[0.0] * 9)]
    frames = round(KNIFE_SLASH_SECONDS * 40)
    at = [(i / frames * KNIFE_SLASH_SECONDS) for i in range(frames + 1)]
    curve = [(f"{t:.3f}", [round(v, 2) + 0.0 for v in spline(keys, t)]) for t in at]
    return {"animation_length": KNIFE_SLASH_SECONDS,
            "bones": {bone: {"rotation": {t: v[i * 3:i * 3 + 3] for t, v in curve}} for i, bone in enumerate(bones)}}


x, y, _ = KNIFE_POSE["rightArm"]
dump(RP / "animations" / "xbf_knife_arms.animation.json", {
    "format_version": "1.8.0",
    "animations": {
        # the right arm as for the guns, following most of the view up and down; the left one goes on swinging with the steps
        "animation.xbf.knife_hold": {"loop": True, "bones": {
            "rightArm": {"rotation": [f"{x}.0 + query.target_x_rotation * 0.7 - query.is_sneaking * 28.0 - this",
                                      f"{y}.0 + query.target_y_rotation - this", "-this"]},
            "leftArm": {"rotation": KNIFE_POSE["leftArm"]},
        }},
        **{f"animation.xbf.knife_{name}": knife_slash(keys) for name, keys in KNIFE_SLASHES.items()},
    },
})

# Everybody sees the use of the item: held = pin out and arm back, released = the arm swings (the grenade itself appears about
# 0.2 s later). Sneaking throws low.
grenade_held = "query.is_item_name_any('slot.weapon.mainhand', 0, " + ", ".join(
    f"'xblockfire:{g}_item'" for g in ("flashbang", "smoke_grenade", "fragmentation", "incendiary_grenade")) + ")"
grenade_ready = f"{grenade_held} && query.property('player:can_use_item') && query.property('player:item_raised')"
# Letting go is a throw, also if the grenade has already left the hand; having something else in the hand is not.
pull_exits = [{"default": f"query.is_item_equipped('main_hand') && !({grenade_ready})"}, {"throw_low": "!query.is_using_item && query.is_sneaking"},
              {"throw": "!query.is_using_item"}]
dump(RP / "animation_controllers" / "xbf_grenade_arms.animation_controllers.json", {
    "format_version": "1.10.0",
    "animation_controllers": {
        "controller.animation.xbf.grenade_arms": {"initial_state": "default", "states": {
            "default": {"blend_transition": 0.15, "transitions": [
                {"pull_low": f"query.is_using_item && query.is_sneaking && {grenade_ready}"},
                {"pull": f"query.is_using_item && {grenade_ready}"}]},
            "pull": {"animations": ["xbf_free_arms", "xbf_grenade_pull"], "blend_transition": 0.05, "transitions": pull_exits},
            "pull_low": {"animations": ["xbf_free_arms", "xbf_grenade_pull_low"], "blend_transition": 0.05,
                         "transitions": pull_exits},
            **{throw: {"animations": ["xbf_free_arms", f"xbf_grenade_{throw}"], "blend_transition": 0.15,
                       "transitions": [{"default": "query.state_time >= 0.4"}]} for throw in ("throw", "throw_low")},
        }},
    },
})
# [x, y, z] of an arm: x -90 = straight ahead, -180 = up, above 0 = back; y turns it inwards (right arm: below 0, left arm: above 0).
MEET = {"rightArm": [-68, -28, 0], "leftArm": [-68, 38, 0]}    # both hands in front of the chest
TUG = {"rightArm": [-74, -24, 0], "leftArm": [-48, -22, 0]}    # the left hand takes the pin away
BACK = {"rightArm": [-196, 0, 12], "leftArm": [-72, 8, 0]}     # the left arm aims
BACK_LOW = {"rightArm": [42, 0, 8], "leftArm": [-40, 8, 0]}


def arm_keys(length, *keys):
    """keys: (seconds, pose)"""
    return {"loop": "hold_on_last_frame", "animation_length": length,
            "bones": {arm: {"rotation": {f"{t:.2f}": pose[arm] for t, pose in keys}} for arm in ("rightArm", "leftArm")}}


dump(RP / "animations" / "xbf_grenade_arms.animation.json", {
    "format_version": "1.8.0",
    "animations": {
        # as for the guns: takes back what walking, breathing and swinging did; sneaking leans the body forward
        "animation.xbf.free_arms": {"loop": True, "bones": {
            arm: {"rotation": ["-query.is_sneaking * 28.0 - this", "-this", "-this"]} for arm in ("rightArm", "leftArm")}},
        "animation.xbf.grenade_pull": arm_keys(0.45, (0, MEET), (0.19, MEET), (0.28, TUG), (0.45, BACK)),
        "animation.xbf.grenade_pull_low": arm_keys(0.45, (0, MEET), (0.19, MEET), (0.28, TUG), (0.45, BACK_LOW)),
        "animation.xbf.grenade_throw": arm_keys(
            0.4, (0, BACK), (0.05, {"rightArm": [-208, 0, 14], "leftArm": [-78, 8, 0]}),
            (0.18, {"rightArm": [-75, -8, 0], "leftArm": [-20, 0, 0]}), (0.28, {"rightArm": [-20, -18, 0], "leftArm": [15, 0, 0]}),
            (0.4, {"rightArm": [0, 0, 0], "leftArm": [0, 0, 0]})),
        "animation.xbf.grenade_throw_low": arm_keys(
            0.4, (0, BACK_LOW), (0.05, {"rightArm": [50, 0, 8], "leftArm": [-40, 8, 0]}),
            (0.18, {"rightArm": [-60, -4, 0], "leftArm": [-5, 0, 0]}), (0.28, {"rightArm": [-95, -8, 0], "leftArm": [10, 0, 0]}),
            (0.4, {"rightArm": [0, 0, 0], "leftArm": [0, 0, 0]})),
    },
})

gun_held = holding(*GUNS) + " && !query.is_sleeping && variable.swim_amount <= 0.0"
reloading = "query.property('player:state.reload') == 'reloading'"
dump(RP / "animation_controllers" / "xbf_gun_hold.animation_controllers.json", {
    "format_version": "1.10.0",
    "animation_controllers": {
        "controller.animation.xbf.gun_hold": {"initial_state": "default", "states": {
            "default": {"transitions": [{"hold": gun_held}], "blend_transition": 0.12},
            "hold": {"animations": ["xbf_gun_hold"], "blend_transition": 0.15,
                     "transitions": [{"default": f"!({gun_held})"}, {"lowered": reloading}]},
            "lowered": {"animations": ["xbf_gun_lowered"], "blend_transition": 0.15,
                        "transitions": [{"default": f"!({gun_held})"}, {"hold": f"!({reloading})"}]},
        }},
    },
})
# Like vanilla's crossbow_hold: "- this" takes back what walking, breathing and swinging did to the arm. Sneaking leans the
# whole body forward by 28 degrees. The left hand reaches across to the gun.
# A shot lifts the arms a little and turns the gun in the hand (rightItem) for the rest.
arm_pitch = "-90.0 + query.target_x_rotation - query.is_sneaking * 28.0 - variable.xbf_kick * 0.35 - this"
# Reloading: the gun points at the ground in front, whatever the view, and the left hand works on the magazine.
lowered = "query.is_sneaking * -28.0 - this"
dump(RP / "animations" / "xbf_gun_hold.animation.json", {
    "format_version": "1.8.0",
    "animations": {
        "animation.xbf.gun_hold": {
            "loop": True,
            "bones": {
                "rightArm": {"rotation": [arm_pitch, "query.target_y_rotation - this", "-this"]},
                "leftArm": {"rotation": [arm_pitch, "40.0 + query.target_y_rotation - this", "-this"]},
                "rightItem": {"rotation": ["-variable.xbf_kick * 0.65", 0, 0]},
            },
        },
        "animation.xbf.gun_lowered": {
            "loop": True,
            "bones": {
                "rightArm": {"rotation": [f"-38.0 + {lowered}", "-15.0 - this", "-this"]},
                "leftArm": {"rotation": [f"-52.0 + 14.0 * math.sin(query.anim_time * 450.0) + {lowered}", "32.0 - this", "-this"]},
            },
        },
    },
})

# ---------------------------------------------------------------------------------------------------------------
# 3. C4 x-ray: a frame around the planted / dropped C4, drawn through walls when the server marks it (attackers only).
#    Drawing the C4 model itself flat still showed its keypad and buttons; the frame is the 12 edges of its bounding
#    box. It uses the bones of the C4 model, so it follows the dropped C4's spin.
# ---------------------------------------------------------------------------------------------------------------
FRAME_MARGIN = 1.0


def c4_frame(name, edge):
    model = json.loads((RP / "models" / "entity" / "c4" / f"{name}.geo.json").read_text(encoding="utf-8"))
    bones = model["minecraft:geometry"][0]["bones"]
    cubes = [c for b in bones for c in b.get("cubes", [])]  # all in the space of the unrotated "ALL" bone
    lo = [min(c["origin"][i] for c in cubes) - FRAME_MARGIN for i in range(3)]
    hi = [max(c["origin"][i] + c["size"][i] for c in cubes) + FRAME_MARGIN for i in range(3)]
    edges = []
    for axis in range(3):
        a, b = [i for i in range(3) if i != axis]
        for at_a in (lo[a], hi[a] - edge):
            for at_b in (lo[b], hi[b] - edge):
                origin, size = [0, 0, 0], [edge] * 3
                origin[axis], origin[a], origin[b] = lo[axis], at_a, at_b
                size[axis] = hi[axis] - lo[axis]
                edges.append({"origin": [round(v, 3) for v in origin], "size": [round(v, 3) for v in size], "uv": [0, 0]})
    kept = [{k: v for k, v in b.items() if k != "cubes"} for b in bones if b["name"] in ("xbf_spin", "ALL")]
    next(b for b in kept if b["name"] == "ALL")["cubes"] = edges
    return {
        "description": {"identifier": f"geometry.xbf_{name}_frame", "texture_width": 32, "texture_height": 32,
                        "visible_bounds_width": 3, "visible_bounds_height": 2.5, "visible_bounds_offset": [0, 0.75, 0]},
        "bones": kept,
    }


dump(RP / "models" / "entity" / "c4" / "xbf_c4_frame.geo.json", {
    "format_version": "1.12.0",
    "minecraft:geometry": [c4_frame("planted_c4", 0.7), c4_frame("dropped_c4", 0.9)],
})

for name in ("planted_c4", "dropped_c4"):
    path = RP / "entity" / "c4" / f"{name}.entity.json"
    ent = json.loads(path.read_text(encoding="utf-8"))
    d = ent["minecraft:client_entity"]["description"]
    d["materials"]["xbf_xray"] = "xbf_xray_always"
    d["textures"]["xbf_c4_xray"] = "textures/entity/xbf_xray/c4"
    d["geometry"]["xbf_frame"] = f"geometry.xbf_{name}_frame"
    d["render_controllers"] = ["controller.render.default", {"controller.render.xbf_c4_xray": "query.mark_variant == 1"}]
    dump(path, ent)

print("ok")
