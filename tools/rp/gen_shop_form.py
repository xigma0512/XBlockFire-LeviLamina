"""Generate the one-page shop (buy menu) inside packs/resource_pack/ui/server_form.json.

Usage (from the repository root): python tools/rp/gen_shop_form.py [resource_pack_dir]   (default: packs/resource_pack)
Server side: src/xbf/game/ui/form/shop/ShopForm.cpp. The form is a plain SimpleForm:
  - the title starts with a marker that selects the layout (and hides the other two form layouts);
  - every button text is "xs" + category letter (P S T A) + state letter (O owned, N available, X not affordable) +
    ":" + the label. Each category group runs the same button factory and only shows its own letter (invisible
    controls take no room in a stack panel; the lobby menu's tabs rely on the same thing).
Only expressions already proven in game are used: '%.Ns' truncation, comparison, and subtracting a literal.
The script replaces its own xbf_shop_* controls and leaves the rest of the file alone; it is idempotent.
"""
import json
import re
import sys
from pathlib import Path

RP = Path(sys.argv[1] if len(sys.argv) > 1 else "packs/resource_pack")
PATH = RP / "ui" / "server_form.json"

TABBED = "§c§u§s§t§o§m"
SHOP = "§s§h§o§p"
MARKER = {"full": SHOP + "§b§r", "guns": SHOP + "§d§r"}

CARD_H, GAP, HEADER_H, TOP_H, PAD, COL_W, COL_GAP = 31, 2, 13, 26, 8, 124, 6
MAX_ROWS = 5
HEIGHT = TOP_H + HEADER_H + MAX_ROWS * (CARD_H + GAP) + PAD
WHITE = "textures/ui/white_background"
LAYOUTS = {  # columns of (category letter, heading)
    "full": [[("S", "副武器"), ("A", "護甲")], [("P", "主武器")], [("T", "投擲物")]],
    "guns": [[("S", "副武器")], [("P", "主武器")]],
}
HINT = {"full": "點一下購買，再點一次退還", "guns": ""}

BG, HEAD = [0.04, 0.05, 0.07], [0.09, 0.11, 0.14]
STATE = {"O": [0.56, 0.86, 0.36], "N": [0.19, 0.22, 0.27], "X": [0.12, 0.12, 0.14]}
ACCENT = {"O": [0.92, 1.0, 0.72], "N": [0.42, 0.48, 0.56], "X": [0.4, 0.16, 0.16]}


def fill(color, alpha=1.0, layer=1, size=("100%", "100%"), **extra):
    return {"type": "image", "texture": WHITE, "keep_ratio": False, "color": color, "alpha": alpha,
            "size": list(size), "layer": layer, **extra}


def text_binding():
    return {"binding_name": "#form_button_text", "binding_type": "collection", "binding_collection_name": "form_buttons"}


def view(source, target="#visible"):
    return {"binding_type": "view", "source_property_name": source, "target_property_name": target}


def card(cat):
    is_state = lambda s: [text_binding(), view(f"(('%.4s' * #form_button_text) = 'xs{cat}{s}')")]
    label = "#form_button_text"
    for s in STATE:
        label = f"({label} - 'xs{cat}{s}:')"
    controls = []
    for s in STATE:
        controls.append({f"bg_{s}": fill(STATE[s], 0.95, 1, bindings=is_state(s))})
        controls.append({f"accent_{s}": fill(ACCENT[s], 1.0, 2, (2, "100%"), anchor_from="left_middle",
                                             anchor_to="left_middle", bindings=is_state(s))})
    controls += [
        {"icon": {
            "type": "image", "size": [27, 27], "offset": [5, 0], "layer": 3,
            "anchor_from": "left_middle", "anchor_to": "left_middle",
            "bindings": [
                {"binding_name": "#form_button_texture", "binding_name_override": "#texture",
                 "binding_type": "collection", "binding_collection_name": "form_buttons"},
                {"binding_name": "#form_button_texture_file_system", "binding_name_override": "#texture_file_system",
                 "binding_type": "collection", "binding_collection_name": "form_buttons"},
                view("(not ((#texture = '') or (#texture = 'loading')))"),
            ]}},
        {"dim": fill([0, 0, 0], 0.5, 4, (32, "100%"), anchor_from="left_middle", anchor_to="left_middle",
                     offset=[2, 0], bindings=is_state("X"))},
        {"label": {
            "type": "label", "text": "#card_text", "color": [1, 1, 1], "layer": 5, "font_type": "smooth",
            "text_alignment": "left", "line_padding": 1, "size": ["100% - 40px", "default"], "offset": [37, 0],
            "anchor_from": "left_middle", "anchor_to": "left_middle",
            "bindings": [text_binding(), view(label, "#card_text")]}},
        {"hit@common.button": {
            "$pressed_button_name": "button.form_button_click", "size": ["100%", "100%"], "layer": 6,
            "controls": [
                {"default": {"type": "panel", "size": ["100%", "100%"]}},
                {"hover": fill([1, 1, 1], 0.18)},
                {"pressed": fill([1, 1, 1], 0.34)},
            ],
            "bindings": [{"binding_type": "collection_details", "binding_collection_name": "form_buttons"}]}},
    ]
    return {
        "type": "panel", "size": ["100%", CARD_H + GAP],
        "controls": [{"card": {"type": "panel", "size": ["100%", CARD_H], "anchor_from": "top_left",
                               "anchor_to": "top_left", "controls": controls}}],
        "bindings": [text_binding(), view(f"(('%.3s' * #form_button_text) = 'xs{cat}')")],
    }


def group(cat):
    return {
        "type": "stack_panel", "orientation": "vertical", "size": ["100%", "100%c"],
        "anchor_from": "top_left", "anchor_to": "top_left",
        "factory": {"name": "buttons", "control_name": f"server_form.xbf_shop_card_{cat}"},
        "collection_name": "form_buttons",
        "bindings": [{"binding_name": "#form_button_length", "binding_name_override": "#collection_length"}],
    }


def heading(text):
    return {"type": "panel", "size": ["100%", HEADER_H], "controls": [{"text": {
        "type": "label", "text": text, "color": [0.72, 0.78, 0.86], "font_type": "smooth", "layer": 3,
        "offset": [1, -1], "anchor_from": "left_middle", "anchor_to": "left_middle"}}]}


def column(index, groups):
    controls = []
    for cat, title in groups:
        controls += [{f"heading_{cat}": heading(title)}, {f"group_{cat}@server_form.xbf_shop_group_{cat}": {}}]
    return {"type": "stack_panel", "orientation": "vertical", "size": [COL_W, "100%c"], "layer": 2,
            "anchor_from": "top_left", "anchor_to": "top_left",
            "offset": [PAD + index * (COL_W + COL_GAP), TOP_H], "controls": controls}


def width(layout):
    n = len(LAYOUTS[layout])
    return 2 * PAD + n * COL_W + (n - 1) * COL_GAP


def panel(layout):
    marker = MARKER[layout]
    return {
        "type": "panel", "size": [width(layout), HEIGHT], "layer": 2,
        "bindings": [{"binding_name": "#title_text"}, view(f"(not ((#title_text - '{marker}') = #title_text))")],
        "controls": [
            {"bg": fill(BG, 0.93)},
            {"top": fill(HEAD, 0.97, 2, ("100%", TOP_H - 4), anchor_from="top_left", anchor_to="top_left")},
            {"title": {
                "type": "label", "text": "#shop_title", "color": [1, 1, 1], "layer": 4, "font_scale_factor": 1.2,
                "offset": [PAD, 5], "anchor_from": "top_left", "anchor_to": "top_left",
                "bindings": [{"binding_name": "#title_text"}, view(f"(#title_text - '{marker}')", "#shop_title")]}},
            {"hint": {
                "type": "label", "text": HINT[layout], "color": [0.55, 0.6, 0.67], "layer": 4, "font_type": "smooth",
                "offset": [PAD + 32, 7], "anchor_from": "top_left", "anchor_to": "top_left"}},
            {"points": {
                "type": "label", "text": "#shop_points", "color": [1, 1, 1], "layer": 4, "font_type": "smooth",
                "text_alignment": "right", "offset": [-26, 7], "anchor_from": "top_right", "anchor_to": "top_right",
                "bindings": [{"binding_name": "#form_text"}, view("#form_text", "#shop_points")]}},
            {"close@common.close_button": {"$close_button_offset": [0, 1], "layer": 10}},
            *[{f"column_{i}": column(i, groups)} for i, groups in enumerate(LAYOUTS[layout])],
        ],
    }


def main():
    raw = PATH.read_text(encoding="utf-8")
    raw = re.sub(r'("(?:\\.|[^"\\])*")|//[^\n]*|/\*.*?\*/', lambda m: m.group(1) or "", raw, flags=re.S)
    doc = {k: v for k, v in json.loads(raw).items() if not k.startswith("xbf_shop_")}

    forms = [c for c in doc["long_form"]["controls"] if not next(iter(c)).startswith("xbf_shop_")]
    # the default (untabbed) form hides itself when a layout marker is present
    default = next(iter(forms[0].values()))
    default["bindings"][1]["source_property_name"] = (
        f"(((#title_text - '{TABBED}') = #title_text) and ((#title_text - '{SHOP}') = #title_text))")
    for layout in LAYOUTS:
        forms.append({f"xbf_shop_{layout}@server_form.xbf_shop_panel_{layout}": {}})
        doc[f"xbf_shop_panel_{layout}"] = panel(layout)
    doc["long_form"]["controls"] = forms
    for cat in "SPTA":
        doc[f"xbf_shop_group_{cat}"] = group(cat)
        doc[f"xbf_shop_card_{cat}"] = card(cat)
    PATH.write_text(json.dumps(doc, indent=2, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
    print("ok", {k: (width(k), HEIGHT) for k in LAYOUTS})


if __name__ == "__main__":
    main()
