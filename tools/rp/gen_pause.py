"""Generate the pause screen of the resource pack (packs/resource_pack/ui/pause_screen.json): the score and the players with
their kills, deaths and assists beside the buttons.

Usage (from the repository root): python tools/rp/gen_pause.py [resource_pack_dir]   (default: packs/resource_pack)
Server side: src/xbf/game/ui/hud/components/PauseTable.h, which describes the rows; PLACES must be the same.

A resource pack only has to hold what it changes: the client merges the file with its own by the names of the controls, so
no vanilla file is needed as a base. "controls" of pause_screen_content is replaced, everything else there stays.

The rows are the entries of the scoreboard's list (scoreboard_scored_list_collection), which every player gets from the
server for themselves. Each part of the page runs the same factory over all of them and only shows its own kind (invisible
controls take no room in a stack panel), like the shop in gen_shop_form.py. The values are cut out by their places:
('%.9s' * #row) - ('%.3s' * #row) are the bytes 3 to 8. The
subtraction takes out every copy of the shorter text, not only the one at the start, so that text must not come again in
the row: "W" alone would also vanish from the names of those who watch. No label may hold much more than it shows: a page whose columns each
held the text of the whole table was drawn at a few frames per second.
"""
import json
import sys
from pathlib import Path

RP = Path(sys.argv[1] if len(sys.argv) > 1 else "packs/resource_pack")
COLLECTION = "scoreboard_scored_list_collection"

# ---- the rows, as in PauseTable.h: first byte and the one after the last ----
PLACES = {"own": (1, 2), "size": (2, 3), "K": (3, 9), "D": (9, 15), "A": (15, 21), "P": (21, 28)}
NAME = 28
NAME_SCALES = {"a": 1.0, "b": 0.8, "c": 0.6, "d": 0.45}  # NAME_WIDTHS in PauseTable.cpp

# ---- sizes ----
ROW_H, HEAD_H = 14, 16
VALUE_W, PING_W, PAD, SCROLL_W = 18, 26, 4, 4
SCORE_W, SCORE_H, INFO_H = 206, 17, 11  # room for "Melon Map · 爆破模式 · 加時賽 第 12 回合"
BUTTON_H, MENU_W, MENU_GAP = 22, 80, 6
WHITE = "textures/ui/white_background"
GRAY = [0.67, 0.67, 0.67]
DARK, HEAD, OWN = [0.05, 0.06, 0.08], [0.13, 0.15, 0.19], [1, 0.85, 0.3]
TOP = {"anchor_from": "top_middle", "anchor_to": "top_middle"}
TOP_LEFT = {"anchor_from": "top_left", "anchor_to": "top_left"}
TOP_RIGHT = {"anchor_from": "top_right", "anchor_to": "top_right"}
LEFT = {"anchor_from": "left_middle", "anchor_to": "left_middle"}
RIGHT = {"anchor_from": "right_middle", "anchor_to": "right_middle"}
HALF = "50% - 3px"
MARGIN = 4  # of the page, both sides together
PAGE_W, PAGE_H = 476, 176  # at most: about eight players of a team fit without scrolling

# The names need the first of the widths in PauseTable.cpp, or their ends are cut off. 480 px are a 1080p screen with the
# largest GUI, 400 px about a 4:3 tablet.
for screen_w, name_w in {480: 100, 400: 60}.items():
    results_w = min(screen_w - MARGIN, PAGE_W) - MENU_W - MENU_GAP
    assert results_w / 2 - 3 - 2 * PAD - SCROLL_W - 3 * VALUE_W - PING_W >= name_w


def fill(color, alpha, layer, size=("100%", "100%"), **more):
    return {"type": "image", "texture": WHITE, "keep_ratio": False, "color": color, "alpha": alpha, "size": list(size),
            "layer": layer, **more}


def cut(start, end=None):
    """The bytes from start to end (or to the end of the row)."""
    return f"({'#row' if end is None else f'''('%.{end}s' * #row)'''} - ('%.{start}s' * #row))"


def bound(control, visible=None, text=None):
    """The row's text, and what depends on it."""
    bindings = [{"binding_name": "#player_name", "binding_name_override": "#row", "binding_type": "collection",
                 "binding_collection_name": COLLECTION}]
    if text:
        bindings.append({"binding_type": "view", "source_property_name": text, "target_property_name": "#text"})
    if visible:
        bindings.append({"binding_type": "view", "source_property_name": visible, "target_property_name": "#visible"})
    return {**control, "property_bag": {"#row": ""}, "bindings": bindings}


def label(text, visible=None, scale=1.0, **more):
    return bound({"type": "label", "text": "#text", "localize": False, "color": [1, 1, 1], "shadow": True, "layer": 5,
                  "font_type": "default", "font_scale_factor": scale, "size": ["default", "default"], **more}, visible, text)


def grid(kind, height, sizes, *behind):
    """A player, or the heading above them."""
    names = [{f"name_{size}": label(cut(NAME), f"({cut(*PLACES['size'])} = '{size}')", NAME_SCALES[size], **LEFT)} for size in sizes]
    values = [{key: {"type": "panel", "size": [VALUE_W if key != "P" else PING_W, "100%"], "controls": [
        {"text": label(cut(*PLACES[key]), **RIGHT)}]}} for key in "KDAP"]
    columns = {"type": "stack_panel", "orientation": "horizontal", "size": ["100%", "100%"], "layer": 3, "controls": [
        {"pad": {"type": "panel", "size": [PAD, "100%"]}},
        {"names": {"type": "panel", "size": ["fill", "100%"], "clips_children": True, "controls": names}},
        *values,
        {"end": {"type": "panel", "size": [PAD + SCROLL_W, "100%"]}},
    ]}
    return bound({"type": "panel", "size": ["100%", height], "controls": [*behind, {"columns": columns}]}, f"(('%.1s' * #row) = '{kind}')")


def rows(kind, **more):
    """All rows of one kind, below each other."""
    return {"type": "stack_panel", "orientation": "vertical", "size": ["100%", "100%c"], "collection_name": COLLECTION,
            "factory": {"name": "scored_list_factory", "control_name": f"pause.xbf_row_{kind}"},
            "bindings": [{"binding_name": "#scored_list_size", "binding_type": "global", "binding_name_override": "#collection_length"}],
            **more}


def button(pressed, caption, name, **more):
    return {f"{name}@common_buttons.light_text_button": {
        "size": [MENU_W, BUTTON_H], "$pressed_button_name": pressed, "$button_text": caption, "focus_identifier": f"xbf_{name}", **more}}


def gap(name, size):
    return {name: {"type": "panel", "size": size}}


def menu():
    names = ["continue", "settings", "social", "quit"]

    def moves(name):
        at = names.index(name)
        return {**({"focus_change_up": f"xbf_{names[at - 1]}"} if at else {}),
                **({"focus_change_down": f"xbf_{names[at + 1]}"} if at + 1 < len(names) else {})}

    return {"type": "stack_panel", "orientation": "vertical", "size": ["100%", "100%c"], "controls": [
        button("button.menu_continue", "menu.returnToGame", "continue", **moves("continue"),
               **{"$button_focus_precedence": 1, "default_focus_precedence": 1}),
        gap("gap_1", [0, 4]),
        button("button.menu_settings", "menu.settings", "settings", **moves("settings")),
        gap("gap_2", [0, 4]),
        {"social_panel": {"type": "panel", "size": [MENU_W, BUTTON_H], "controls": [
            button("button.friends_drawer", "#social_button_text", "social", **moves("social"),
                   **{"$button_text_binding_type": "global", "property_bag": {"#context": "ingame"}}),
            {"badge@friendsbutton.social_notification_icon_panel": {}},
        ]}},
        gap("gap_3", [0, 14]),  # not next to the others: it cannot be taken back
        button("button.menu_quit", "deathScreen.leaveServer", "quit", **moves("quit")),
    ]}


def results():
    return {
        "type": "stack_panel", "orientation": "vertical", "size": ["fill", "100%"],
        "controls": [
            {"score": {"type": "panel", "size": ["100%", SCORE_H + INFO_H + 2], "controls": [
                {"box": fill(DARK, 0.8, 1, (SCORE_W, "100%"))},
                {"text": rows("S", layer=2, **TOP)},
                {"info": rows("M", layer=2, **TOP, offset=[0, SCORE_H])},
            ]}},
            gap("gap_1", [0, 3]),
            {"headings": {"type": "panel", "size": ["100%", HEAD_H], "controls": [
                {"left": rows("H", **TOP_LEFT, size=[HALF, "100%c"])}, {"right": rows("I", **TOP_RIGHT, size=[HALF, "100%c"])}]}},
            {"tables": {"type": "panel", "size": ["100%", "fill"], "controls": [
                {"left": fill(DARK, 0.8, 1, (HALF, "100%"), **TOP_LEFT)},
                {"right": fill(DARK, 0.8, 1, (HALF, "100%"), **TOP_RIGHT)},
                {"scroll@common.scrolling_panel": {
                    "size": ["100%", "100%"], "layer": 2, "$show_background": False, "$scrolling_content": "pause.xbf_players",
                    "$scroll_size": [3, "100%"], "$scroll_size_touch": [3, "100%"], "$scroll_box_visible_touch": True,
                    "$scroll_bar_contained": True, "$allow_scrolling_even_when_content_fits": False}},
            ]}},
            gap("gap_2", [0, 2]),
            {"watching": rows("W")},
        ],
    }


def page():
    """The buttons on the left, the results beside them."""
    return {
        "type": "stack_panel", "orientation": "horizontal", "size": [f"100% - {MARGIN}px", "100% - 12px"], "max_size": [PAGE_W, PAGE_H],
        "anchor_from": "center", "anchor_to": "center", "layer": 2,
        "controls": [
            {"menu": {"type": "panel", "size": [MENU_W, "100%"], "controls": [{"buttons": menu()}]}},
            gap("gap", [MENU_GAP, 0]),
            {"results": results()},
        ],
    }


def main():
    stripe = {"stripe": fill([1, 1, 1], 0.05, 1, ("100%", ROW_H - 1), **TOP_LEFT)}
    own = {"own": bound(fill(OWN, 0.28, 2, ("100%", ROW_H - 1), **TOP_LEFT), f"({cut(*PLACES['own'])} = 'Y')")}
    doc = {
        "namespace": "pause",
        "xbf_row_S": bound({"type": "panel", "size": ["100%", SCORE_H], "controls": [{"text": label(cut(1), scale=1.2)}]}, "(('%.1s' * #row) = 'S')"),
        "xbf_row_M": bound({"type": "panel", "size": ["100%", INFO_H], "controls": [
            {"text": label(cut(len("M§7".encode())))}]}, "(('%.1s' * #row) = 'M')"),
        "xbf_row_W": bound({"type": "panel", "size": ["100%", "100%c"], "controls": [
            {"text": label(cut(len("W§7".encode())), text_alignment="center", size=["100%", "default"], color=GRAY)}]}, "(('%.1s' * #row) = 'W')"),
        **{f"xbf_row_{kind}": grid(kind, HEAD_H, "a", {"box": fill(HEAD, 0.95, 1)}) for kind in "HI"},
        **{f"xbf_row_{kind}": grid(kind, ROW_H, NAME_SCALES, stripe, own) for kind in "LR"},
        "xbf_players": {"type": "panel", "size": ["100%", "100%cm"], **TOP_LEFT, "controls": [
            {"left": rows("L", **TOP_LEFT, size=[HALF, "100%c"])}, {"right": rows("R", **TOP_RIGHT, size=[HALF, "100%c"])}]},
        "xbf_page": page(),
        "pause_screen_content": {"controls": [
            {"dim": fill([0, 0, 0], 0.45, 0)},
            {"xbf_page@pause.xbf_page": {}},
        ]},
    }
    path = RP / "ui" / "pause_screen.json"
    path.write_text(json.dumps(doc, indent=2, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
